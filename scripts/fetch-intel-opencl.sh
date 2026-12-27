#!/usr/bin/env bash
# fetch-intel-opencl.sh: Intel's OpenCL driver 24.35 for its older graphics (5th to 10th generation), as Intel publishes it, into
# $LINDOBE_HOME/deps/intel-opencl. `lindobe setup` runs this on computers that need it, and bin/env.sh shows the driver to the apps.
# Take the folder away to get rid of it.
set -euo pipefail
source "$(cd "$(dirname "$0")/.." && pwd)/bin/env.sh"
D="$LINDOBE_HOME/deps/intel-opencl"; T="$D.part"
[ -f "$D/libigdrcl_legacy1.so" ] && { echo "already there: $D"; exit 0; }
mkdir -p "$T/lib"
fetch() {  # fetch <url> <sha256> <name in the package>=<name here>...: keeps these files of a Debian package
  local deb="$T/${1##*/}" sum="$2" data="$T/data.tar" pair; local url="$1"; shift 2
  echo "$sum  $deb" | sha256sum -c --status 2>/dev/null || curl -fL --retry 3 -o "$deb" "$url"
  echo "$sum  $deb" | sha256sum -c --quiet || { echo "checksum mismatch: ${url##*/}" >&2; rm -f "$deb"; exit 1; }
  # a .deb is an ar archive, and ar is missing on many systems
  python3 -I - "$deb" "$data" <<'PY'
import shutil, sys
with open(sys.argv[1], 'rb') as deb:
    deb.seek(8)
    while head := deb.read(60):
        size = int(head[48:58])
        if head.startswith(b'data.tar'):
            with open(sys.argv[2], 'wb') as out: out.write(deb.read(size))
            sys.exit()
        deb.seek(size + size % 2, 1)
sys.exit('no data in ' + sys.argv[1])
PY
  for pair in "$@"; do tar -xOf "$data" "./${pair%%=*}" > "$T/lib/${pair#*=}"; done
  rm -f "$data" "$deb"
}
neo=https://github.com/intel/compute-runtime/releases/download/24.35.30872.36
igc=https://github.com/intel/intel-graphics-compiler/releases/download/igc-1.0.17537.24
# The memory library is shared with Intel's other drivers: the system's own if there is one.
python3 -c 'import ctypes; ctypes.CDLL("libigdgmm.so.12")' 2>/dev/null ||
  fetch $neo/libigdgmm12_22.5.0_amd64.deb cc29d14df83cff1b3c6a66baa39257f0211b168ab43a99c2dc62a3734431bc23 \
    usr/lib/x86_64-linux-gnu/libigdgmm.so.12.5.0=libigdgmm.so.12
fetch $igc/intel-igc-core_1.0.17537.24_amd64.deb c1e1ecdfe2064c047c552651cfdcdafc504f2033afafba65654338b880048b67 \
  usr/local/lib/libigc.so.1.0.17537.24=libigc.so.1 usr/local/lib/igc/NOTICES.txt=NOTICES-compiler.txt
fetch $igc/intel-igc-opencl_1.0.17537.24_amd64.deb dd016400f87fa2b6a9fa9fbcca7eb4a2629174a29de679709f9bec5cede88b0e \
  usr/local/lib/libigdfcl.so.1.0.17537.24=libigdfcl.so.1 usr/local/lib/libopencl-clang.so.14=libopencl-clang.so.14
fetch $neo/intel-opencl-icd-legacy1_24.35.30872.36_amd64.deb bbe71e4f414259e06a10cde72c29a2bd78d41b2bb2f6f8463b1806797fe66e85 \
  usr/lib/x86_64-linux-gnu/intel-opencl/libigdrcl_legacy1.so=libigdrcl_legacy1.so
rm -rf "$D"; mv "$T/lib" "$D"; rm -rf "$T"
echo "Intel's OpenCL driver for older graphics is ready in $D"
