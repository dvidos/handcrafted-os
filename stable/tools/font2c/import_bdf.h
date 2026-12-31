#pragma once
#include "prepared_font.h"

int import_bdf(const char *bdf_file, const char *var_name, uint8_t nominal_px, PreparedFont **pf_ptr);
