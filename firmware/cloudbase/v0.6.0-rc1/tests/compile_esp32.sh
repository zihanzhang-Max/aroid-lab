#!/usr/bin/env bash
set -euo pipefail
# Compile-only in a temporary copy; never upload. Real credentials unnecessary.
root=$(cd "$(dirname "$0")/.." && pwd)
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
cp -R "$root/AroidController" "$work/AroidController"
cd "$work/AroidController"
cp secrets.example.h secrets.h
python3 - <<'PY'
from pathlib import Path
p=Path('secrets.h');s=p.read_text().replace('AROID_CLOUD_CONFIGURED 0','AROID_CLOUD_CONFIGURED 1').replace('REPLACE_WITH_64_HEX_DEVICE_KEY','0'*64);p.write_text(s)
PY
arduino-cli compile --fqbn 'esp32:esp32:esp32c3:CDCOnBoot=cdc,FlashSize=4M,PartitionScheme=default' "$work/AroidController"
