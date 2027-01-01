#!/usr/bin/env bash
# Builds hazza-lead.exe. Needs the MinGW-w64 compiler: mingw-w64-gcc on Arch, gcc-mingw-w64-x86-64 on Debian/Ubuntu, MSYS2 on Windows.
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")"
x86_64-w64-mingw32-windres hazza-lead.rc -O coff -o hazza-lead.res
x86_64-w64-mingw32-gcc -O2 -Wall -Wextra -municode -mwindows -static -s -o hazza-lead.exe hazza-lead.c hazza-lead.res -lwinmm
rm hazza-lead.res
echo "Built $(pwd)/hazza-lead.exe"
