#pragma once
#include "prepared_font.h"

int import_ttf(const char *ttf_file, const char *var_name, uint8_t nominal_px, uint8_t bpp, PreparedFont **pf_ptr);
