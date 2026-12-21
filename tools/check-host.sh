#!/usr/bin/env bash
set -u
printf 'Host: %s\n' "$(uname -sm)"
for tool in cc cmake ninja ctest git python codex lsusb idf.py esptool esptool.py openocd xtensa-esp-elf-gcc xtensa-esp32s3-elf-gcc xtensa-esp-elf-gdb; do
  printf '%-26s %s\n' "$tool" "$(command -v "$tool" || printf 'not on PATH')"
done
shopt -s nullglob
ports=(/dev/ttyACM* /dev/ttyUSB*)
printf 'Candidate serial ports: %s\n' "${ports[*]:-none}"
if command -v lsusb >/dev/null; then
  lsusb -d 303a:1001 || echo 'Native Espressif USB Serial/JTAG not detected or unavailable.'
fi
echo 'This inventory does not open serial ports or verify board firmware.'
