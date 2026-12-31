#!/bin/bash

set -eu


FONTS_DIR=./resources/fonts
H_FILE=./libs/libgfx/include/available_fonts.h
C_DIR=./libs/libgfx/src/available_fonts
F2C=./tools/font2c/font2c

echo "Importing fonts into bitmap format...($H_FILE and $C_DIR/*)"

rm -rf $H_FILE  $C_DIR/*.c

cat <<EOT > $H_FILE
// Note: Auto generated file, update the '$0' script to edit
// Generated from various font files. See source files for relevant license information.

#pragma once
#include <gfx/bitmap_font.h>

EOT


import_font() {
    local font="$1"
    local bpp="$2"
    local sym="$3"
    local size="$4"

    local c_out="${C_DIR}/${sym}_${size}.c"
    cat <<EOT > "$c_out"
#include "../../include/bitmap_font.h"
#include <stdint.h>

// Generated from ${font}. Verify license in co-located files

EOT

    $F2C --font "$font" --size "$size" --bpp "$bpp" --symbol "$sym" --header "$H_FILE" --out "$c_out"
}


SS3=$FONTS_DIR/source-sans-3
XWF=$FONTS_DIR/x-window-fixed

import_font "$SS3/SourceSans3-Regular.ttf" 8 source_sans_reg_8bpp_8 8
import_font "$SS3/SourceSans3-Regular.ttf" 8 source_sans_reg_8bpp_9 9
import_font "$SS3/SourceSans3-Regular.ttf" 8 source_sans_reg_8bpp_10 10
import_font "$SS3/SourceSans3-Regular.ttf" 8 source_sans_reg_8bpp_12 12
import_font "$SS3/SourceSans3-Regular.ttf" 8 source_sans_reg_8bpp_16 16
import_font "$SS3/SourceSans3-Regular.ttf" 8 source_sans_reg_8bpp_24 24

import_font "$XWF/4x6.bdf"   1 x_window_fixed_4x6    5
import_font "$XWF/5x7.bdf"   1 x_window_fixed_5x7    6
import_font "$XWF/5x8.bdf"   1 x_window_fixed_5x8    7
import_font "$XWF/6x9.bdf"   1 x_window_fixed_6x9    7
import_font "$XWF/6x10.bdf"  1 x_window_fixed_6x10   8
import_font "$XWF/6x12.bdf"  1 x_window_fixed_6x12   9
import_font "$XWF/7x13.bdf"  1 x_window_fixed_7x13  10
import_font "$XWF/8x13.bdf"  1 x_window_fixed_8x13  10
import_font "$XWF/9x15.bdf"  1 x_window_fixed_9x15  12
import_font "$XWF/9x18.bdf"  1 x_window_fixed_9x18  14
import_font "$XWF/10x20.bdf" 1 x_window_fixed_10x20 16

import_font "$XWF/clR6x12.bdf" 1 x_window_clean_6x12    10
import_font "$XWF/helvR12.bdf" 1 x_window_helvetica_12  10

