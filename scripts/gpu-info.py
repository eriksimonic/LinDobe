#!/usr/bin/env python3
"""The graphics devices as the drivers themselves name them, for `lindobe report`: Vulkan and OpenCL devices with their
driver versions, and what AMD's OpenCL needs besides (/dev/kfd). vulkaninfo and clinfo are missing in the Flatpak and on
many systems. Every driver is asked in a process of its own: one that crashes or hangs costs only its own lines.
`gpu-info.py compute premiere` says what keeps an app from computing on the graphics card, or nothing if all is well."""
import ctypes, glob, grp, os, struct, subprocess, sys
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


def installed():
    """the OpenCL drivers that are installed, by the names of their files"""
    folder = os.environ.get('OCL_ICD_VENDORS') or '/etc/OpenCL/vendors'
    return sorted(os.listdir(folder)) if os.path.isdir(folder) else []


def platforms():
    """the OpenCL library, a function that asks it, and its platforms"""
    cl = ctypes.CDLL('libOpenCL.so.1')

    def ask(call, thing, what):
        buf = ctypes.create_string_buffer(4096)
        return buf.raw if call(c_void_p(thing), c_uint32(what), c_size_t(4096), buf, None) == 0 else b''

    n = c_uint32(); cl.clGetPlatformIDs(0, None, byref(n))
    found = (c_void_p * n.value)(); cl.clGetPlatformIDs(n, found, None)
    return cl, ask, found


def makers():
    """the makers of the OpenCL drivers that have a graphics card to compute with"""
    cl, ask, found = platforms()
    for platform in found:
        count = c_uint32(); cl.clGetDeviceIDs(c_void_p(platform), c_uint64(4), 0, None, byref(count))   # 4: graphics cards
        if count.value: print(text(ask(cl.clGetPlatformInfo, platform, 0x0903)))


def opencl():
    print('OpenCL drivers:', ' '.join(installed()) or 'none')
    cl, ask, found = platforms()
    if not found: print('OpenCL: no platform')
    for platform in found:
        name = text(ask(cl.clGetPlatformInfo, platform, 0x0902)); count = c_uint32()
        result = c_int32(cl.clGetDeviceIDs(c_void_p(platform), c_uint64(0xFFFFFFFF), 0, None, byref(count))).value
        if result or not count.value: print(f'OpenCL: {name}: no device ({result})'); continue
        devices = (c_void_p * count.value)()
        cl.clGetDeviceIDs(c_void_p(platform), c_uint64(0xFFFFFFFF), count, devices, None)
        for device in devices:
            chip, driver, version, board = (text(ask(cl.clGetDeviceInfo, device, x)) for x in (0x102B, 0x102D, 0x102F, 0x4038))
            memory = struct.unpack_from('=Q', ask(cl.clGetDeviceInfo, device, 0x101F) or bytes(8))[0]
            print(f'OpenCL: {name}: {chip}{f" ({board})" if board else ""}, driver {driver}, {version}, {memory / 2**30:.1f} GB')


def cards(sys_root='/sys'):
    """the makers of the graphics cards, as numbers of the PCI list"""
    return {w for p in glob.glob(f'{sys_root}/class/drm/card*/device/vendor') for w in words(p)}


def chips(sys_root='/sys'):
    """AMD's chips that the kernel offers for computing: (90010, 'gfx90a')"""
    found = []
    for p in sorted(glob.glob(f'{sys_root}/class/kfd/kfd/topology/nodes/*/properties')):
        w = words(p); v = int(w[w.index('gfx_target_version') + 1]) if 'gfx_target_version' in w else 0
        if v: found.append((v, f'gfx{v // 10000}{v // 100 % 100:x}{v % 100:x}'))
    return found


def access(kfd): return 'missing' if not os.path.exists(kfd) else 'usable' if os.access(kfd, os.R_OK | os.W_OK) else 'no permission'


def amd(sys_root='/sys', kfd='/dev/kfd'):
    """AMD's OpenCL works through /dev/kfd, not through Vulkan's device."""
    if '0x1002' in cards(sys_root):
        print(f'AMD compute: {kfd} {access(kfd)}, {" ".join(name for _, name in chips(sys_root)) or "no chip listed"}')


OLDER = {0x16: 'Broadwell', 0x19: 'Skylake', 0x59: 'Kaby Lake', 0x87: 'Amber Lake', 0x3e: 'Coffee Lake', 0x9b: 'Comet Lake',
         0x8a: 'Ice Lake'}


def older_intel(sys_root='/sys'):
    """the generation, if Intel's current OpenCL driver leaves this chip out: 5th to 10th (Atom chips lack AVX2, which Adobe needs)"""
    for p in glob.glob(f'{sys_root}/class/drm/card*/device/vendor'):
        number = int((words(p[:-len('vendor')] + 'device') or ['0'])[0], 16)
        if words(p) == ['0x8086'] and number >> 8 in OLDER: return OLDER[number >> 8]
    return ''


PACKAGES = {'AMD': {'arch': 'rocm-opencl-runtime', 'fedora': 'rocm-opencl', 'suse': 'rocm-opencl'},
            'Intel': {'arch': 'intel-compute-runtime', 'fedora': 'intel-opencl', 'suse': 'intel-opencl', 'debian': 'intel-opencl-icd'}}


def ready(root=''):
    """Has this computer a graphics card that Adobe can compute with? Also True when a driver crashes or hangs: unknown, so say nothing"""
    if os.path.exists(f'{root}/proc/driver/nvidia/version'): return True
    try: p = subprocess.run([sys.executable, '-B', __file__, 'makers'], capture_output=True, text=True, errors='replace', timeout=10)
    except subprocess.TimeoutExpired: return True
    return p.returncode < 0 or any(line.startswith(('Advanced Micro Devices', 'Intel', 'NVIDIA')) for line in p.stdout.splitlines())


def compute(app='premiere', root='', flatpak=os.path.exists('/.flatpak-info')):
    """Adobe computes on NVIDIA's cards with CUDA, on others with the OpenCL driver of the card's own maker; it refuses Mesa's.
    Without, Premiere and Media Encoder 2027 offer only "Exit", and After Effects renders on the processor."""
    if ready(root): return ''
    system = {}
    for path in f'{root}/etc/os-release', f'{root}/usr/lib/os-release':
        if os.path.exists(path):
            with open(path) as f: system = dict(line.strip().split('=', 1) for line in f if '=' in line)
            break
    family = f'{system.get("ID", "")} {system.get("ID_LIKE", "")}'.replace('"', '').split()
    found = cards(f'{root}/sys'); older = older_intel(f'{root}/sys'); drivers = ' '.join(installed()); why = []; missing = False

    def lacks(maker, other):
        package = next((name for f, name in PACKAGES[maker].items() if f in family), other)
        why.append(f"{maker}'s OpenCL driver is missing: install {package}.")

    if '0x10de' in found: why.append("NVIDIA's own driver is missing: Adobe computes on NVIDIA's cards with CUDA.")
    if '0x1002' in found:
        kfd = f'{root}/dev/kfd'; state = access(kfd); known = chips(f'{root}/sys')
        if known and max(known)[0] < 90000:
            why.append(f"AMD's OpenCL driver is for Radeon RX Vega (2017) and newer cards, this one is older ({max(known)[1]}).")
        elif 'amdocl' not in drivers: lacks('AMD', "ROCm's OpenCL from AMD's repository"); missing = True
        elif state == 'missing': why.append("AMD's OpenCL driver is there, but not /dev/kfd: the kernel offers no computing on this card.")
        elif state == 'usable': why.append("AMD's OpenCL driver is there, but finds no card that it can use.")
        else:
            try: group = grp.getgrgid(os.stat(kfd).st_gid).gr_name
            except KeyError: group = 'render'
            why.append(f"AMD's OpenCL driver may not open /dev/kfd. Join its group and sign in again: "
                       f"sudo usermod -aG {group} $USER")
    if '0x8086' in found:
        if older and 'legacy' not in os.environ.get('OCL_ICD_FILENAMES', '') + drivers:
            lindobe = 'flatpak run --command=lindobe io.github.le_birnes.LinDobe' if flatpak else 'lindobe'
            why.append(f"This Intel chip ({older}) needs Intel's older OpenCL driver. Run this once, it fetches it (150 MB): {lindobe} setup")
        elif 'intel' not in drivers and not older: lacks('Intel', 'intel-opencl-icd'); missing = True
        else: why.append("Intel's OpenCL driver is there, but finds no card that it can use.")
    if missing and not flatpak and not older: why.append("LinDobe's Flatpak has the drivers of AMD and Intel inside.")
    if app == 'aftereffects': start = 'After Effects will render on the processor, without Advanced 3D.'
    else: start = (f"{'Media Encoder' if app == 'encoder' else 'Premiere'} can't start without a graphics card to compute with: "
                   'it will only offer Exit.')
    return ' '.join([start] + (why or ['No card was found that Adobe can compute with.']))


if __name__ == '__main__':
    if sys.argv[1:2] == ['compute']: print(compute(*sys.argv[2:3])); sys.exit()
    if sys.argv[1:2] == ['older-intel']: print('' if ready() else older_intel()); sys.exit()   # for setup: fetch Intel's older driver?
    if len(sys.argv) > 1:
        {'vulkan': vulkan, 'opencl': opencl, 'amd': amd, 'makers': makers}[sys.argv[1]](); sys.exit()
    for name, label in ('vulkan', 'Vulkan'), ('opencl', 'OpenCL'), ('amd', 'AMD compute'):
        try:
            p = subprocess.run([sys.executable, '-B', __file__, name], capture_output=True, text=True, errors='replace', timeout=20)
            print(p.stdout, end='')
            if p.returncode < 0: print(f'{label}: the driver crashed (signal {-p.returncode})')
            elif p.returncode: print(f'{label}: {(p.stderr.strip().splitlines() or ["no answer"])[-1][:200]}')
        except subprocess.TimeoutExpired: print(f'{label}: no answer within 20 seconds')
