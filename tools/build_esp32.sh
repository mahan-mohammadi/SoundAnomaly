#!/usr/bin/env bash
# Compile only. No upload, erase, or modification of the connected device.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
python3 "$root/tools/embed_dashboard.py" --check
command -v arduino-cli >/dev/null || { echo 'Install Arduino CLI first.' >&2; exit 127; }
url=https://espressif.github.io/arduino-esp32/package_esp32_index.json
version=3.2.1
if [[ ${1:-} == --install ]]; then
  arduino-cli core update-index --additional-urls "$url"
  arduino-cli core install "esp32:esp32@$version" --additional-urls "$url"
fi
arduino-cli core list | awk -v v="$version" '$1=="esp32:esp32" && $2==v{found=1} END{exit !found}' || { echo "Install esp32:esp32@$version (run with --install)." >&2; exit 1; }
fqbn='esp32:esp32:esp32s3:PSRAM=opi,FlashMode=qio,FlashSize=16M,PartitionScheme=custom,CPUFreq=240,LoopCore=1,USBMode=hwcdc,CDCOnBoot=cdc'
# Explicit output directory outside sketch (avoid including generated files in source).
out=${BUILD_DIR:-$(mktemp -d)}
mkdir -p "$out"
arduino-cli compile --fqbn "$fqbn" --warnings all --output-dir "$out" "$root"
# Check the actual binary against the smaller application-slot size, not the menu maximum.
python3 - "$out/SoundAnomalyV29.ino.bin" <<'PY'
import sys, pathlib
n=pathlib.Path(sys.argv[1]).stat().st_size
assert 0<n<=0x400000, f'Application image {n} bytes exceeds 4 MiB slot'
print(f'Application image: {n} / 4194304 bytes')
PY
printf 'Build output: %s\n' "$out"
