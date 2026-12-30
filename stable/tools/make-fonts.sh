#!/bin/bash

# based on the font2c tool
# --font    <ttf font file>
# --out     <out C fil>
# --header  <out header file>
# --sizes   <comma list of sizes, e.g. 9,10,12
# --include <extra header to include>
# --symbol  <source code variable name>

set -eux

echo "Importing TTF fonts into bitmap format..."

TTF_DIR=./resources/fonts
H_DIR=./libs/libgfx/include/fonts
C_DIR=./libs/libgfx/src/fonts
F2C=./tools/font2c/font2c

SS3=


rm -rf $H_DIR/*.h  $C_DIR/*.c

$F2C \
    --font      $TTF_DIR/source-sans-3/SourceSans3-Regular.ttf  \
    --out       $C_DIR/source_sans_regular.c  \
    --header    $H_DIR/source_sans_regular.h  \
    --sizes     8,9,10,12,16,24  \
    --include-h '<gfx/bitmap_font.h>'  \
    --include-c '"../../include/bitmap_font.h"'  \
    --symbol    source_sans_regular



