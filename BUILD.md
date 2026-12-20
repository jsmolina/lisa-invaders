# Building Space Invaders for Lisa

Run all commands below from the repository root.

## Contents

The source-only build needs:

- `lisa/` — native 68000 engine and Lisa OS wrapper
- `reference/phaser-space-invaders/` — retained Phaser reference and source sprites
- `workshop/` — Lisa Workshop/Pascal host program
- `tools/` — asset conversion, cross-build, tests, disk preparation, and packaging

The generated `build/` directory is not a source dependency.

## 1. Install prerequisites

### Native 68000 toolchain

Install a GNU m68k cross-toolchain containing `gcc`, `objcopy`, `nm`, and
`readelf`.

- macOS with Homebrew: `brew install m68k-elf-binutils m68k-elf-gcc`
- Debian/Ubuntu: `apt install gcc-m68k-linux-gnu binutils-m68k-linux-gnu`
- Other systems: use a `m68k-elf` toolchain package or build one from GNU
  Binutils and GCC.

Set `CROSS` to the tool executable prefix. The default is `m68k-elf-`; examples:

```sh
export CROSS=m68k-elf-
# or, for a toolchain installed in a custom directory:
export CROSS=/opt/toolchains/m68k/bin/m68k-elf-
```

For the Debian triplet, set `CROSS=m68k-linux-gnu-` instead.

Python 3, Clang, and `make` are also required for the test suite.

### Lisa build support

The Lisa host-program build uses these public upstream repositories:

| Repository | Purpose |
| --- | --- |
| https://github.com/arcanebyte/lisaem | Lisa emulator and Musashi 68000 sources |
| https://github.com/TorZidan/LisaFileSystemTool | DC42/filesystem access |
| https://github.com/alexthecat123/los_minesweeper | Great work, Workshop base disk and packaged disk template |

The scripts expect a build support checkout with this layout:

```text
../lisa-os-work/
  lisaem/
  filesystem/
  minesweeper/
```

Create it on a clean machine:

```sh
mkdir -p ../lisa-os-work
git clone --depth 1 https://github.com/arcanebyte/lisaem.git ../lisa-os-work/lisaem
git clone --depth 1 https://github.com/TorZidan/LisaFileSystemTool.git ../lisa-os-work/filesystem
git clone --depth 1 https://github.com/alexthecat123/los_minesweeper.git ../lisa-os-work/minesweeper
```

If this support checkout is elsewhere, set:

```sh
export LISA_OS_WORK=/absolute/path/to/lisa-os-work
export MUSASHI_SOURCE=$LISA_OS_WORK/lisaem/src/lib/musashi
```

The packaged support directory must contain:

- `$LISA_OS_WORK/filesystem/LisaFileSystemToolPerFile.py`
- `$LISA_OS_WORK/lisaem/src/lib/musashi/m68kcpu.c`
- `$LISA_OS_WORK/minesweeper/LOS_Compilation_Base.image.zip`
- `$LISA_OS_WORK/minesweeper/los_minesweeper.dc42`

## 2. Build the native engine

```sh
python3 tools/build.py
```

This converts the reference PNG assets to monochrome Lisa bitmaps and cross-
compiles `lisa/engine.c` and `lisa/game.c`. Outputs include:

- `build/NP-ENGINE.BIN`
- `build/engine.bin`
- `build/engine.o`
- `build/game.o`
- `build/symbols.json`

Set `CROSS` before running this command if `m68k-elf-` is not your prefix.

## 3. Prepare the Workshop disk

```sh
python3 tools/prepare_dev.py
```

This imports `workshop/NP-*.TEXT` and `build/NP-ENGINE.BIN` into a copy of the
LOS 3.1 compilation base disk. The result is `build/development.dc42`.

`prepare_dev.py` reads `LISA_OS_WORK` when set and otherwise assumes it is
`../lisa-os-work`.

## 4. Build the Lisa Pascal host

Boot `build/development.dc42` in LisaEm or a Lisa with Lisa Workshop, then run:

```text
r<NP/MAKE
```

The script compiles and links the Pascal sources and writes:

- `NP/NP.OBJ`
- `{T207}PHRASE`

If using LisaEm automation, copy those files back from the development disk
with:

```sh
python3 - <<'PY'
import os, sys
from pathlib import Path

work = Path(os.getenv("LISA_OS_WORK", "../lisa-os-work")).resolve()
sys.path.insert(0, str(work / "filesystem"))
from LisaFileSystemToolPerFile import FileSystemWithPerFileCommands

fs = FileSystemWithPerFileCommands("build/development.dc42")
assert fs.get_file("NP/NP.OBJ", "build/NP.OBJ", binary=True) == 0
assert fs.get_file("{T207}PHRASE", "build/NP.PHRASE", binary=True) == 0
PY
```

## 5. Test

```sh
./tools/test.sh
```

The tests require:

- Clang
- The Musashi 68000 sources under `MUSASHI_SOURCE`
- A successful native-engine build first

The test script defaults `MUSASHI_SOURCE` to
`../lisa-os-work/lisaem/src/lib/musashi`.

## 6. Package the disk

```sh
python3 tools/package_disk.py
```

The script reads `LISA_OS_WORK` unless explicit paths are supplied:

```sh
python3 tools/package_disk.py \
  --filesystem-tools /path/to/LisaFileSystemTool \
  --template /path/to/los_minesweeper.dc42
```

Outputs:

- `build/space-invaders-los31.dc42` — Lisa DC42 disk image
- `build/space-invaders-los31.dc4` — MiSTer disk image

## Clean-room rebuild summary

```sh
export LISA_OS_WORK=/absolute/path/to/lisa-os-work
export MUSASHI_SOURCE=$LISA_OS_WORK/lisaem/src/lib/musashi
export CROSS=m68k-elf-

python3 tools/build.py
python3 tools/prepare_dev.py
./tools/test.sh
# Boot build/development.dc42 and run r<NP/MAKE
# Extract NP/NP.OBJ and {T207}PHRASE, as described above
python3 tools/package_disk.py
```
