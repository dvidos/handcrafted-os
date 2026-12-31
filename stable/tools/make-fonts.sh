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

    echo Importing $font, size $size
    # $F2C --font "$font" --size "$size" --preview-text-wide "123 ABC abc"
    $F2C --font "$font" --size "$size" --bpp "$bpp" --symbol "$sym" --header "$H_FILE" --out "$c_out"
}


SS3=$FONTS_DIR/source-sans-3
XWF=$FONTS_DIR/x-window-fixed
ADO=$FONTS_DIR/adobe-75

# one can preview fonts via:
# for d in ./resources/fonts/x-window-fixed/*.bdf; do echo $d; n=`basename $d`; echo $n; ./tools/font2c/font2c --font $d --preview-text-wide "Abicd 123 ${n%.*}"; done

import_font "$SS3/SourceSans3-Regular.ttf" 8 source_sans_12 12
import_font "$SS3/SourceSans3-Regular.ttf" 8 source_sans_16 16
import_font "$SS3/SourceSans3-Regular.ttf" 8 source_sans_24 24

import_font "$XWF/5x8.bdf"   1 x_window_fixed_8    8
import_font "$XWF/6x10.bdf"  1 x_window_fixed_10  10
import_font "$XWF/6x12.bdf"  1 x_window_fixed_12  12
import_font "$XWF/7x14.bdf"  1 x_window_fixed_14  14
import_font "$XWF/9x18.bdf"  1 x_window_fixed_18  15

import_font "$ADO/helvR08.bdf" 1 adobe_helvetica_8    8
import_font "$ADO/helvR10.bdf" 1 adobe_helvetica_10  10
import_font "$ADO/helvR12.bdf" 1 adobe_helvetica_12  12
import_font "$ADO/helvR14.bdf" 1 adobe_helvetica_14  14
import_font "$ADO/helvR18.bdf" 1 adobe_helvetica_18  18
import_font "$ADO/helvR24.bdf" 1 adobe_helvetica_24  24

import_font "$ADO/helvB08.bdf" 1 adobe_helvetica_bold_8    8
import_font "$ADO/helvB10.bdf" 1 adobe_helvetica_bold_10  10
import_font "$ADO/helvB12.bdf" 1 adobe_helvetica_bold_12  12
import_font "$ADO/helvB14.bdf" 1 adobe_helvetica_bold_14  14
import_font "$ADO/helvB18.bdf" 1 adobe_helvetica_bold_18  18
import_font "$ADO/helvB24.bdf" 1 adobe_helvetica_bold_24  24

import_font "$ADO/helvO08.bdf" 1 adobe_helvetica_oblique_8    8
import_font "$ADO/helvO10.bdf" 1 adobe_helvetica_oblique_10  10
import_font "$ADO/helvO12.bdf" 1 adobe_helvetica_oblique_12  12
import_font "$ADO/helvO14.bdf" 1 adobe_helvetica_oblique_14  14
import_font "$ADO/helvO18.bdf" 1 adobe_helvetica_oblique_18  18
import_font "$ADO/helvO24.bdf" 1 adobe_helvetica_oblique_24  24

import_font "$ADO/courR08.bdf" 1 adobe_courier_8    8
import_font "$ADO/courR10.bdf" 1 adobe_courier_10  10
import_font "$ADO/courR12.bdf" 1 adobe_courier_12  12
import_font "$ADO/courR14.bdf" 1 adobe_courier_14  14
import_font "$ADO/courR18.bdf" 1 adobe_courier_18  18
import_font "$ADO/courR24.bdf" 1 adobe_courier_24  24
