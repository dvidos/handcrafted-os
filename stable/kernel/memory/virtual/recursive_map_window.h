#ifndef _RECURSIVE_MAP_WINDOW
#define _RECURSIVE_MAP_WINDOW

#include "../../include/ctypes.h"


typedef struct recursive_map_window recursive_map_window_t;

struct recursive_map_window {
    virt_addr_t (*base_address)(recursive_map_window_t *rmw);
    virt_addr_t (*get_pd_address)(recursive_map_window_t *rmw);
    virt_addr_t (*get_pt_address)(recursive_map_window_t *rmw, u32 index);
    u32    (*get_pd_entry)(recursive_map_window_t *rmw, u32 index);
    void        (*set_pd_entry)(recursive_map_window_t *rmw, u32 index, u32 value);
    u32    (*get_pt_entry)(recursive_map_window_t *rmw, u32 pd_index, u32 pt_index);
    void        (*set_pt_entry)(recursive_map_window_t *rmw, u32 pd_index, u32 pt_index, u32 value);
    
    void *private_data;
};

recursive_map_window_t *create_recursive_map_window();



#endif // _RECURSIVE_MAP_WINDOW
