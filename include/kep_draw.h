#ifndef KEP_DRAW_H
#define KEP_DRAW_H

#include "kep_cells.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint32_t *pixels;
    int width, height, stride; /* stride in pixels, >= width */
} kep_surface;

typedef struct { int x, y, width, height; } kep_rect;
typedef void (*kep_damage_fn)(void *user, kep_rect rect);

/* The run spans one visible row, starting at column zero. The renderer
 * paints its background and text, then draw_cursor overlays the cursor.
 * Return zero on success. Renderer context is borrowed during the call. */
typedef struct kep_renderer {
    int cell_width, cell_height;
    void *context;
    int (*draw_run)(const struct kep_renderer *, kep_surface, const kep_grid *,
                    int row, int columns, int blink_on);
    int (*draw_cursor)(const struct kep_renderer *, kep_surface, const kep_grid *, int columns);
} kep_renderer;

/* Zero-initialize per target. Reset to zero when replacing the renderer,
 * changing its settings, changing grids or externally repainting the target. */
typedef struct {
    kep_surface target;
    int columns, rows, cell_width, cell_height, blink_on;
    kep_cursor cursor;
    int valid;
} kep_draw_state;

/* Report the number of whole cells that fit. Zero cells can fit. */
int kep_draw_fit(const kep_renderer *, int width, int height, int *cols, int *rows);

/* Paint the intersection of the grid and the whole cells that fit from (0,0).
 * The caller owns margins and any space vacated by a shrinking grid. Damage
 * reports rectangles in target pixels. blink_on controls text and cursor.
 * On a rendering error the next call repaints every visible row. */
int kep_draw(kep_draw_state *, const kep_renderer *, kep_surface, const kep_grid *,
             int blink_on, kep_damage_fn, void *user);

/* Optional adapters. Fontconfig resolves family (NULL selects monospace).
 * Only the system renderer owns a context and requires closing. */
int kep_system_renderer(kep_renderer *out, const char *family, int pixel_height);
void kep_system_close(kep_renderer *);
struct nsdk;
int kep_neuronte_renderer(kep_renderer *out, struct nsdk *, int cell_width, int cell_height);

#ifdef __cplusplus
}
#endif
#endif
