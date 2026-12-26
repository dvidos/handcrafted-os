# libgfx

This library to contain code that draws on RGBA buffers.

Rectangles, fonts, rounded corners, blurring, gradients, shadows, etc.

## roadmap

> Try satisfying depth first, not exhausting breadth

* blit_copy
* base bitmap font (geneva 9px)
* base single-colored icons (16x16)
* tiled tricks: 3d borders, rounded corners, rounded borders, shadow, etc
* advanced: blit_scale, blit_blend


## high level overview

`GBuffer` is the lowest carpet. It tracks lifecycle of the buffer. The underlying buffer can be any of:

* Bytes allocated in heap
* Mapped shared memory, from owned shm_id
* Mapped shared memory, from borrowed shm_id
* Arbitrary memory address
* Subview of another buffer (e.g. different origin, size)

`span_xxxx()` methods are the base primitives. They take addresses and perform.

* `span_fill32()` sets a color to all pixels
* `span_copy32()` copies from one buffer to another (fast)
* `span_blend32()` blends one buffer on top of another, honoring alpha channel (slow)

`GDrawing` is the drawing object. Holds clipping and drawing state, and offers drawing capabilities

* `fill()`
* `rect()`
* `border()`
* etc

For borders, solid, 3D, rounded etc, as well as for rounded corners,
we can reuse a nine-sliced tile set, with precalculated values.
