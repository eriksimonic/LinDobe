#!/usr/bin/env python3
"""The graphics devices as the drivers themselves name them, for `lindobe report`: Vulkan and OpenCL devices with their
driver versions, and what AMD's OpenCL needs besides (/dev/kfd). vulkaninfo and clinfo are missing in the Flatpak and on
many systems. Every driver is asked in a process of its own: one that crashes or hangs costs only its own lines."""
import ctypes, glob, os, struct, subprocess, sys
from ctypes import byref, c_char_p, c_int32, c_size_t, c_uint32, c_uint64, c_void_p


def text(raw): return raw.split(b'\0')[0].decode(errors='replace').strip()


def words(path):
    with open(path) as f: return f.read().split()


def vulkan():
    vk = ctypes.CDLL('libvulkan.so.1')

    class App(ctypes.Structure):
        _fields_ = [('type', c_uint32), ('next', c_void_p), ('name', c_char_p), ('version', c_uint32),
                    ('engine', c_char_p), ('engine_version', c_uint32), ('api', c_uint32)]

    class Create(ctypes.Structure):
        _fields_ = [('type', c_uint32), ('next', c_void_p), ('flags', c_uint32), ('app', ctypes.POINTER(App)),
                    ('layers', c_uint32), ('layer_names', c_void_p), ('extensions', c_uint32), ('extension_names', c_void_p)]

    app = App(0, api=1 << 22 | 2 << 12); instance = c_void_p()         # 1.2: driver names are part of it
    result = vk.vkCreateInstance(byref(Create(1, app=ctypes.pointer(app))), None, byref(instance))
    if result: return print(f'Vulkan: no driver (vkCreateInstance {result})')
    n = c_uint32(); vk.vkEnumeratePhysicalDevices(instance, byref(n), None)
    devices = (c_void_p * n.value)(); vk.vkEnumeratePhysicalDevices(instance, byref(n), devices)
    if not n.value: print('Vulkan: no device')
    for device in devices:
        driver = ctypes.create_string_buffer(1024); struct.pack_into('=I', driver, 0, 1000196000)
        props = ctypes.create_string_buffer(4096); struct.pack_into('=IIQ', props, 0, 1000059001, 0, ctypes.addressof(driver))
        vk.vkGetPhysicalDeviceProperties2(c_void_p(device), props)
        api, _, vendor, pci = struct.unpack_from('=IIII', props, 16)
        print(f'Vulkan: {text(props.raw[36:292])} ({vendor:04x}:{pci:04x}), {text(driver.raw[20:276])} {text(driver.raw[276:532])}, '
              f'Vulkan {api >> 22}.{api >> 12 & 1023}.{api & 4095}')


def opencl():
    folder = os.environ.get('OCL_ICD_VENDORS') or '/etc/OpenCL/vendors'
    print('OpenCL drivers:', ' '.join(sorted(os.listdir(folder)) if os.path.isdir(folder) else []) or 'none')
    cl = ctypes.CDLL('libOpenCL.so.1')

    def ask(call, thing, what):
        buf = ctypes.create_string_buffer(4096)
        return buf.raw if call(c_void_p(thing), c_uint32(what), c_size_t(4096), buf, None) == 0 else b''

    n = c_uint32(); cl.clGetPlatformIDs(0, None, byref(n))
    platforms = (c_void_p * n.value)(); cl.clGetPlatformIDs(n, platforms, None)
    if not n.value: print('OpenCL: no platform')
    for platform in platforms:
        name = text(ask(cl.clGetPlatformInfo, platform, 0x0902)); count = c_uint32()
        result = c_int32(cl.clGetDeviceIDs(c_void_p(platform), c_uint64(0xFFFFFFFF), 0, None, byref(count))).value
        if result or not count.value: print(f'OpenCL: {name}: no device ({result})'); continue
        devices = (c_void_p * count.value)()
        cl.clGetDeviceIDs(c_void_p(platform), c_uint64(0xFFFFFFFF), count, devices, None)
        for device in devices:
            chip, driver, version, board = (text(ask(cl.clGetDeviceInfo, device, x)) for x in (0x102B, 0x102D, 0x102F, 0x4038))
            memory = struct.unpack_from('=Q', ask(cl.clGetDeviceInfo, device, 0x101F) or bytes(8))[0]
            print(f'OpenCL: {name}: {chip}{f" ({board})" if board else ""}, driver {driver}, {version}, {memory / 2**30:.1f} GB')


def amd(sys_root='/sys', kfd='/dev/kfd'):
    """AMD's OpenCL works through /dev/kfd, not through Vulkan's device."""
    if not any(words(p) == ['0x1002'] for p in glob.glob(f'{sys_root}/class/drm/card*/device/vendor')): return
    chips = []
    for p in sorted(glob.glob(f'{sys_root}/class/kfd/kfd/topology/nodes/*/properties')):
        w = words(p); v = int(w[w.index('gfx_target_version') + 1]) if 'gfx_target_version' in w else 0
        if v: chips.append(f'gfx{v // 10000}{v // 100 % 100:x}{v % 100:x}')
    state = 'missing' if not os.path.exists(kfd) else 'usable' if os.access(kfd, os.R_OK | os.W_OK) else 'no permission'
    print(f'AMD compute: {kfd} {state}, {" ".join(chips) or "no chip listed"}')


if __name__ == '__main__':
    if len(sys.argv) > 1:
        {'vulkan': vulkan, 'opencl': opencl, 'amd': amd}[sys.argv[1]](); sys.exit()
    for name, label in ('vulkan', 'Vulkan'), ('opencl', 'OpenCL'), ('amd', 'AMD compute'):
        try:
            p = subprocess.run([sys.executable, '-B', __file__, name], capture_output=True, text=True, errors='replace', timeout=20)
            print(p.stdout, end='')
            if p.returncode < 0: print(f'{label}: the driver crashed (signal {-p.returncode})')
            elif p.returncode: print(f'{label}: {(p.stderr.strip().splitlines() or ["no answer"])[-1][:200]}')
        except subprocess.TimeoutExpired: print(f'{label}: no answer within 20 seconds')
