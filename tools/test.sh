#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
clang -std=c99 -O1 -g -fsanitize=address,undefined -Ilisa lisa/game.c tools/game_test.c -o build/game-test
./build/game-test
MUSASHI_SOURCE=${MUSASHI_SOURCE:-../lisa-os-work/lisaem/src/lib/musashi}
if [ ! -f "$MUSASHI_SOURCE/m68kcpu.c" ]; then
  echo "Missing Musashi source: $MUSASHI_SOURCE" >&2
  echo "Set MUSASHI_SOURCE or install lisaem/lisaem under ../lisa-os-work/lisaem." >&2
  exit 1
fi
clang -O2 -I"$MUSASHI_SOURCE" tools/cpu_test.c "$MUSASHI_SOURCE/m68kcpu.c" "$MUSASHI_SOURCE/m68kops.c" "$MUSASHI_SOURCE/softfloat/softfloat.c" -lm -o build/cpu-test
python3 - <<'PYCODE'
import json,subprocess
from pathlib import Path
s=json.loads(Path('build/symbols.json').read_text());subprocess.run(['build/cpu-test','build/NP-ENGINE.BIN',*[str(s[k]) for k in ('objects','ticks','art_ship','art_shot')]],check=True)
PYCODE
