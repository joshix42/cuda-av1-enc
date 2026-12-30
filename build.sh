#!/bin/sh
# Linux build of cuav1enc and of ffargs, the helper of ffcuav1.sh. Needs g++, the NVIDIA driver and NVRTC 12 (CUDA Toolkit 12, or NVIDIA's package nvidia-cuda-nvrtc-cu12, see README.md).
#   ./build.sh                                  looks in $CUDA_PATH, /usr/local/cuda and the system folders
#   NVRTC_DIR=/path/to/cuda_nvrtc ./build.sh    folder that holds include/nvrtc.h and lib/libnvrtc.so.12
cd "$(dirname "$0")" || exit 1
inc= lib=
for d in ${NVRTC_DIR:+"$NVRTC_DIR"} ${CUDA_PATH:+"$CUDA_PATH"} /usr/local/cuda /usr/local/cuda-12* /usr; do
    [ -f "$d/include/nvrtc.h" ] || continue
    for l in "$d/lib64" "$d/lib" "$d/lib/x86_64-linux-gnu"; do
        [ -e "$l/libnvrtc.so.12" ] && inc=$d/include && lib=$l/libnvrtc.so.12 && break 2
    done
done
[ -n "$lib" ] || { echo "NVRTC 12 not found: set NVRTC_DIR to the folder that holds include/nvrtc.h and lib/libnvrtc.so.12" >&2; exit 1; }
echo "using $lib"
# -fpermissive -w: the source is written for the Microsoft compiler. The other -f options give g++ the same rules for aliasing, overflow and floating point.
${CXX:-g++} -std=c++17 -O2 -mavx2 -mbmi -mlzcnt -fno-strict-aliasing -fwrapv -ffp-contract=off -fpermissive -w \
    -Isrc/linux -I"$inc" "-DNVRTC_LIB=\"$lib\"" src/enc.cpp -o cuav1enc -ldl -lpthread || exit 1
${CXX:-g++} -std=c++17 -O2 src/ffargs.cpp -o ffargs || exit 1
echo done
