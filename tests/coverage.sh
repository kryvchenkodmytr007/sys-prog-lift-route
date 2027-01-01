#!/bin/sh
set -eu
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
clang -std=c11 -Wall -Wextra -Werror -fprofile-instr-generate -fcoverage-mapping \
    -Ifirmware/Devices -Ifirmware/App firmware/Devices/*.c firmware/App/levels.c firmware/App/route.c tests/check.c -o "$dir/check"
LLVM_PROFILE_FILE="$dir/default.profraw" "$dir/check"
if command -v xcrun >/dev/null; then runner=xcrun; else runner=; fi
$runner llvm-profdata merge -sparse "$dir/default.profraw" -o "$dir/check.profdata"
$runner llvm-cov report "$dir/check" -instr-profile="$dir/check.profdata" firmware/Devices firmware/App
