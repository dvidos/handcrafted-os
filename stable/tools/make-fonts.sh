#!/bin/bash

set -eu


TTF_DIR=./resources/fonts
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

TTF=$TTF_DIR/source-sans-3/SourceSans3-Regular.ttf
BPP=1
SYM=source_sans_reg_${BPP}bpp
for s in 8 9; do
    C_OUT=$C_DIR/${SYM}_$s.c

    echo "#include \"../../include/bitmap_font.h\"" > $C_OUT
    echo "#include <stdint.h>" >> $C_OUT
    echo "" >> $C_OUT
    echo "// Generated from $TTF. Verify license in co-located files" >> $C_OUT
    echo "" >> $C_OUT

    $F2C --font $TTF --sizes $s --bpp $BPP --symbol $SYM --header $H_FILE --out $C_OUT
done

TTF=$TTF_DIR/source-sans-3/SourceSans3-Regular.ttf
BPP=8
SYM=source_sans_reg_${BPP}bpp
for s in 8 9 10 12 16 24; do
    C_OUT=$C_DIR/${SYM}_$s.c

    echo "#include \"../../include/bitmap_font.h\"" > $C_OUT
    echo "#include <stdint.h>" >> $C_OUT
    echo "" >> $C_OUT
    echo "// Generated from $TTF. Verify license in co-located files" >> $C_OUT
    echo "" >> $C_OUT

    $F2C --font $TTF --sizes $s --bpp $BPP --symbol $SYM --header $H_FILE --out $C_OUT
done
