#!/bin/sh
# Host-only regression test. Does not use the MCU SDK or physical hardware.
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
root=$(CDPATH= cd -- "$here/../.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
cp "$root/frdmmcxa156/board/lcd.c" "$root/frdmmcxa156/board/lcd.h" "$tmp/"
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -I"$here" -I"$tmp" \
    "$tmp/lcd.c" "$here/test_lcd.c" -o "$tmp/test_lcd"
"$tmp/test_lcd"
