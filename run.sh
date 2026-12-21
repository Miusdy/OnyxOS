#!/bin/sh
# Run the bundled prebuilt OnyxOS kernel and disk image without rebuilding.
# Usage: ./run.sh [CPUS]        (default CPUS=3)
#        IMG=fs-toys.img ./run.sh 1
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
cpus=${1:-${CPUS:-3}}
img=${IMG:-fs.img}
exec qemu-system-riscv64 -machine virt -bios none \
  -kernel "$here/kernel/kernel" -m 128M -smp "$cpus" -nographic \
  -global virtio-mmio.force-legacy=false \
  -drive "file=$here/$img,if=none,format=raw,id=x0" \
  -device virtio-blk-device,drive=x0,bus=virtio-mmio-bus.0
