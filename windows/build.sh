#!/usr/bin/env bash
# Builds hazza-camera-fix.exe. Needs the MinGW-w64 compiler: mingw-w64-gcc on Arch, gcc-mingw-w64-x86-64 on Debian/Ubuntu, MSYS2 on Windows.
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")"
x86_64-w64-mingw32-windres hazza-camera-fix.rc -O coff -o hazza-camera-fix.res
x86_64-w64-mingw32-gcc -O2 -Wall -Wextra -municode -mwindows -static -s -o hazza-camera-fix.exe hazza-camera-fix.c hazza-camera-fix.res -lwinmm
rm hazza-camera-fix.res
echo "Built $(pwd)/hazza-camera-fix.exe"
