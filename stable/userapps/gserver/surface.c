#include "surface.h"
#include "surface_list.h"

Surface surfaces[MAX_SURFACES];
int surface_slot_hint;

SurfaceList surfaces_bg;
SurfaceList surfaces_normal;
SurfaceList surfaces_dock;
SurfaceList surfaces_popup;

// ----------------------------------------------

int surface_find_empty_slot() {
    // slot 0 is skipped, id=0 means none
    for (int slot = 1; slot < MAX_SURFACES; slot++) {
        if (surfaces[slot].id == 0)
            return slot;
    }
    return -1;
}

int surface_create(int width, int height, int flags, int *out_surface_id) {
    int sid = surface_find_empty_slot();
    if (sid == -1)
        return -1;

    Surface *surface = &surfaces[sid];
    surface->id = sid;
    surface->width = width;
    surface->height = height;
    surface->flags = flags;

    SurfaceLayer layer = LAYER_POPUP;
    if      (flags & SURF_LAYER_BG)     { layer = LAYER_BG; }
    else if (flags & SURF_LAYER_NORMAL) { layer = LAYER_NORMAL; }
    else if (flags & SURF_LAYER_NORMAL) { layer = LAYER_NORMAL; }
    else if (flags & SURF_LAYER_NORMAL) { layer = LAYER_NORMAL; }
    else layer = LAYER_NORMAL;

    SurfaceList *list = surface_list_of_layer(layer);
    surface_list_add_surface(list, surface);

    *out_surface_id = sid;
    return 0;
}

int surface_present(int id) {
    // redraw everything?
}

int surface_destroy(int id) {
    Surface *s = &surfaces[id];
    if (s->id != id)
        return -1;
    
    // find the surfacelist
    SurfaceList *list = surface_list_of_layer(...);
    surface_list_remove_surface(list, s);

    memset(s, 0, sizeof(Surface));
    return 0;
}

// ----------------------------------------------------------------------------

void surface_list_add_surface(SurfaceList *list, Surface *s) {
    if (list->top == NULL) {
        list->top = s;
        list->bottom = s;
        s->upper = NULL;
        s->lower = NULL;
    } else {
        s->lower = list->top;
        list->top->upper = s;
        list->top = s;
        s->upper = NULL;
    }
}

void surface_list_remove_surface(SurfaceList *list, Surface *s) {
    if (s == list->top) {
        if (s == list->bottom) {
            // it's the only one
            list->top = NULL;
            list->bottom = NULL;
        } else {
            list->top = s->lower;
            list->top->upper = NULL;
        }
    } else if (s == list->bottom) {
        list->bottom = s->upper;
        list->bottom->lower = NULL;
    } else {
        s->upper->lower = s->lower;
        s->lower->upper = s->upper;
    }
    s->upper = NULL;
    s->lower = NULL;
}

void surface_list_move_surface_up(SurfaceList *list, Surface *s) {

}

void surface_list_move_surface_down(SurfaceList *list, Surface *s) {

}

Surface *surface_list_hit_test(SurfaceList *list, Point p) {
    for (Surface *s = list->top; s != NULL; s = s->lower) {
        if (s->flags & SURF_PASSTHROUGH)
            continue;
        if (rect_contains(s->screen_bounds, p))
            return s;
    }
    return NULL;
}

SurfaceList *surface_list_of_layer(SurfaceLayer layer) {
    switch (layer) {
        case LAYER_BG:     return &surfaces_bg;
        case LAYER_NORMAL: return &surfaces_normal;
        case LAYER_DOCK:   return &surfaces_dock;
        case LAYER_POPUP:  return &surfaces_popup;
        default:           return NULL;
    }
}


