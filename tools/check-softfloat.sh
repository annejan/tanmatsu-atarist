#!/bin/sh
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# Fails when Musashi's SoftFloat got into the app: a 68000 has no FPU, and
# SoftFloat has a licence of its own (main/machine.c, NOTES.md).
# tools/check-softfloat.sh <build folder> <nm>
elf="$1/application.elf"
map="$1/application.map"
nm="${2:-nm}"
[ -f "$elf" ] && [ -f "$map" ] || { echo "check-softfloat: no ELF or map file in $1"; exit 1; }
if "$nm" "$elf" | grep -E ' (floatx80_|float32_|float64_|float128_|m68040_fpu_op|roundAndPackFloatx80)'; then
	echo "check-softfloat: SoftFloat is in the app"
	exit 1
fi
# What the linker placed from the file, in the map after the discarded sections
kept=$(awk '/^Linker script and memory map/ { on = 1 } on && /softfloat/ && $2 ~ /^0x/ && $3 !~ /^0x0$/ { print }
	on && /^ *0x[0-9a-f]+ +0x[0-9a-f]+ .*softfloat/ && $2 != "0x0" { print }' "$map" | sort -u)
if [ -n "$kept" ]; then
	echo "$kept" | head -5
	echo "check-softfloat: the map file has parts of softfloat"
	exit 1
fi
echo "check-softfloat: no SoftFloat in the app"
