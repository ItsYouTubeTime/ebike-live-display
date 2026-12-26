#!/bin/sh
# Erzeugt die Schriften neu: npm i lv_font_conv @fontsource/barlow-semi-condensed
set -e
F=node_modules/@fontsource/barlow-semi-condensed/files; O=${1:-main/ui/fonts}
gen() { node_modules/.bin/lv_font_conv --font $F/barlow-semi-condensed-latin-$1-normal.woff --size $2 --bpp 4 --no-compress --format lvgl --lv-include lvgl.h -r "$3" -o $O/$4_$2.c --lv-font-name $4_$2; }
for s in 230 170 120; do gen 600 $s '0x20,0x2C,0x2D,0x2E,0x30-0x3A,0x2013' num; done
for s in 88 60; do gen 600 $s '0x20-0x7E,0xC4,0xD6,0xDC,0xE4,0xF6,0xFC,0xDF,0x2013' num; done
for s in 24 30; do gen 500 $s '0x20-0x7E,0xA0-0xFF,0x2013,0x201C,0x201E' txt; done
