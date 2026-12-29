#pragma once


typedef enum AuxStatus AuxStatus;

enum AuxStatus {
    AUX_OK = 0,
    AUX_ERR_NO_MEMORY,
    AUX_ERR_OUT_OF_BOUNDS,
    AUX_ERR_INVALID_ARGS,
};
