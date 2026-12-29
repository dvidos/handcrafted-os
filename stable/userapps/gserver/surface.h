#pragma once
#include <gfx/rect.h>
#include <gfx/gbuffer.h>
#include <gfx/gdrawing.h>
#include <gui/server.h>

typedef struct Surface Surface;
typedef struct SurfaceList SurfaceList;
typedef enum SurfaceLayer SurfaceLayer;

struct Surface {
    int id;
    int flags;  // e.g. OPAQUE, PASSTHROUGH, etc
    Point screen_pos;
    Size size;

    int shmem_id;
    GBuffer *buffer;
    GDrawing *drawing;

    Surface *lower;
    Surface *upper;
};

struct SurfaceList {
    Surface *top;
    Surface *bottom; // most probably the background
};

enum SurfaceLayer {
    LAYER_BG = 0,
    LAYER_NORMAL,
    LAYER_DOCK,
    LAYER_POPUP,
};

// getting identity and O(1) finding & operations
#define MAX_SURFACES   32

int surface_find_empty_slot();
int surface_create(int width, int height, int *out_surface_id);
int surface_present(int id);
int surface_destroy(int id);

void surface_list_add_surface(SurfaceList *list, Surface *s);
void surface_list_remove_surface(SurfaceList *list, Surface *s);
void surface_list_move_surface_up(SurfaceList *list, Surface *s);
void surface_list_move_surface_down(SurfaceList *list, Surface *s);

Surface *surface_list_hit_test(SurfaceList *list, int x, int y);
SurfaceList *surface_list_of_layer(SurfaceLayer layer);

