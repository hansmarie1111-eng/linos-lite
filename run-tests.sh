#!/bin/sh
# LinOS-Lite portable test runner: builds the kernel and runs the full
# no-QEMU test gate on any machine. No admin rights required.
#
# Pipelines:
#   ELF (native): the machine's regular gcc + ld, NASM elf64 objects.
#     This is the default on Linux/macOS (KFORMAT auto-detects in the
#     Makefile) and what this script picks when a native compiler exists.
#   PE (cross):   x86_64 Windows COFF, needed for byte-stable release
#     images. Use a cross compiler:
#       x86_64-w64-mingw32-gcc            apt install gcc-mingw-w64-x86_64
#       zig cc -target x86_64-windows-gnu portable, no install
#       MSYS2 UCRT64 gcc                  Windows (run run-tests.ps1 instead)
#
# Everything else: NASM, GNU make, Python 3 with the `unicorn` package.
# No compiler at all? python3 tools/selftest.py tests the bundled
# dist/ artifacts with just Python + unicorn.
#
# Usage:
#   ./run-tests.sh                     auto-detect (native gcc -> ELF)
#   CC="zig cc -target x86_64-windows-gnu" ./run-tests.sh   (PE pipeline)
#   KFORMAT=pe ./run-tests.sh          force a pipeline
set -eu

cc="${CC:-}"
ld="${LD:-}"
nasm_bin="${NASM:-}"
python_bin="${PYTHON:-}"
make_bin="${MAKE_BIN:-}"
kformat="${KFORMAT:-}"

say() { printf '%s\n' "$*"; }

if [ -z "$make_bin" ]; then
  if command -v make >/dev/null 2>&1; then
    make_bin="make"
  elif command -v gmake >/dev/null 2>&1; then
    make_bin="gmake"
  else
    say "[ERROR] GNU make not found: apt install build-essential, or pass MAKE_BIN=/path/to/make"
    exit 1
  fi
fi

# Compiler selection. Explicit CC wins: cross/zig values imply the PE
# pipeline, anything else is treated as a native compiler (ELF).
if [ -z "$cc" ]; then
  if command -v gcc >/dev/null 2>&1; then
    cc="gcc"
  elif command -v x86_64-w64-mingw32-gcc >/dev/null 2>&1; then
    cc="x86_64-w64-mingw32-gcc"
    [ -z "$kformat" ] && kformat="pe"
  elif command -v zig >/dev/null 2>&1; then
    cc="zig cc -target x86_64-windows-gnu"
    [ -z "$kformat" ] && kformat="pe"
  else
    say "[ERROR] No C compiler found."
    say "Options:"
    say "  Debian/Ubuntu  : sudo apt install gcc nasm make python3-pip"
    say "  no root        : install Zig (https://ziglang.org/download), then"
    say "                   CC=\"zig cc -target x86_64-windows-gnu\" ./run-tests.sh"
    say "  no compiler at all: python3 tools/selftest.py (bundled artifacts)"
    exit 1
  fi
fi
case "$cc" in
  *mingw*|zig*) [ -z "$kformat" ] && kformat="pe" ;;
esac

# Linker: native pipelines use the plain system ld; PE cross builds use
# the mingw ld unless one was given explicitly.
if [ -z "$ld" ]; then
  if [ "$kformat" = "pe" ]; then
    if command -v x86_64-w64-mingw32-ld >/dev/null 2>&1; then
      ld="x86_64-w64-mingw32-ld"
    elif command -v ld >/dev/null 2>&1; then
      ld="ld"
    else
      say "[ERROR] ld (binutils) not found: apt install binutils"
      exit 1
    fi
  else
    if command -v ld >/dev/null 2>&1; then
      ld="ld"
    else
      say "[ERROR] ld (binutils) not found: apt install binutils / brew install binutils"
      exit 1
    fi
  fi
fi

if [ -z "$nasm_bin" ]; then
  if command -v nasm >/dev/null 2>&1; then
    nasm_bin="nasm"
  else
    say "[ERROR] nasm not found: apt install nasm / brew install nasm"
    exit 1
  fi
fi

if [ -z "$python_bin" ]; then
  if command -v python3 >/dev/null 2>&1; then
    python_bin="python3"
  elif command -v python >/dev/null 2>&1; then
    python_bin="python"
  else
    say "[ERROR] python3 not found: apt install python3 python3-pip"
    exit 1
  fi
fi

if ! $python_bin -c "import unicorn" >/dev/null 2>&1; then
  say "Installing unicorn for $python_bin ..."
  if ! $python_bin -m pip install --user -q unicorn >/dev/null 2>&1; then
    say "pip --user failed (externally-managed env?), creating .venv instead"
    $python_bin -m venv .venv
    .venv/bin/python -m pip install -q unicorn
    python_bin=".venv/bin/python"
  fi
fi

case "$0" in
  */*) cd "${0%/*}" ;;
esac

say "MAKE    = $make_bin"
say "CC      = $cc"
say "LD      = $ld"
say "NASM    = $nasm_bin"
say "PYTHON  = $python_bin"
[ -n "$kformat" ] && say "KFORMAT = $kformat"

# Each "VAR=value" is a single make argument so values containing spaces
# (e.g. `zig cc -target x86_64-windows-gnu`) stay intact. KFORMAT is only
# passed when a pipeline was actually selected, so the Makefile can still
# auto-detect (Windows -> pe, else elf) when left unset.
mk() {
  if [ -n "$kformat" ]; then
    $make_bin "CC=$cc" "LD=$ld" "NASM=$nasm_bin" "PYTHON=$python_bin" "KFORMAT=$kformat" "$@"
  else
    $make_bin "CC=$cc" "LD=$ld" "NASM=$nasm_bin" "PYTHON=$python_bin" "$@"
  fi
}

say ""
say "=== make clean ==="
mk clean

say ""
say "=== make ==="
mk

say ""
say "=== make test ==="
mk test

say ""
say "Portable test gate complete: ALL TESTS PASS."
