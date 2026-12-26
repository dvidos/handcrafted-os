# libgfx

This library to contain code that draws on RGBA buffers.

Rectangles, fonts, rounded corners, blurring, gradients, shadows, etc.

## important points

* It will implement both the server side and client side interface for the gui
* Internally, it will use ipc functions and shared memory for data exchange
* Besides the main graphics buffer (could be up to 4 MB easily),
* a second shared memory will be used as a message queue for serialized message data (e.g. dirty rectangle list)
* Later, at a higher level, it will provide all the UI widgets (label, textbox, button, etc) tied to variables

Sounds like we'll establish:

* `protocol.h` - for common numbers
* `client.h` - for clients
* `server.h` - for the server, mainly dispatching

## Ideas / Brainstorm

```c

struct gui_conn;      // opaque gui connection pointer
struct gui_surface;   // ...
struct gui_callbacks; // functions to be executed via 

// opens the IPC channel, executes the version/capability handshake, and maps the per-connection SHM segment (or receives its IDs).
int gui_connect(const char *endpoint, struct gui_conn **out);

// sends teardown, unmaps SHM leases, and closes the endpoint.
int gui_disconnect(struct gui_conn *conn);

// exposes the underlying waitable object for apps with custom event loops.
int gui_get_ipc_handle(const struct gui_conn *conn);

// allocates a surface ID and, if separate from the control pool, attaches the pixel-buffer SHM handle.
int gui_surface_create(struct gui_conn *conn, uint32_t w, uint32_t h, uint32_t fmt, struct gui_surface **out);

// releases surface resources and pending damage descriptors.
gui_surface_destroy(struct gui_surface *surf);

// serializes dirty rectangles into a C2S slot (or coalesces them).
gui_surface_damage(struct gui_surface *surf, const struct gui_rect *rects, size_t count);

// submits queued C2S descriptors and reclaims acknowledged slots.
gui_flush(struct gui_conn *conn);

// drains S2C slots (resize, focus, close, release acks) and returns their slots.
gui_dispatch(struct gui_conn *conn, const struct gui_callbacks *cbs, void *userdata);
```

Graphic apps may do something like the below:

```c
int main(void) {
    struct gui_client c;
    if (gui_connect(&c, SERVER_PID) < 0) return -1;

    for (;;) {
        struct gui_event ev;
        if (gui_wait_event(&c, &ev) < 0) break;
        switch (ev.type) {
            case GUI_EV_KEY:     app_on_key(ev.key); break;
            case GUI_EV_MOUSE:   app_on_mouse(ev.x, ev.y, ev.buttons); break;
            case GUI_EV_EXPOSE:  app_on_paint(&c); break;
            case GUI_EV_CLOSE:   goto done;
        }
    }
done:
    gui_disconnect(&c);
    return 0;
}
```
