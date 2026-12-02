#include "draw_internal.h"
#include <neuronte_sdk.h>

static int scalar(void *sdk, kep_surface tile, uint32_t ch, uint32_t fg, unsigned attrs) {
    (void)attrs; /* The scalar SDK does not take font-face style flags. */
    return nsdk_draw_scalar(sdk, tile.pixels, tile.stride, tile.width, tile.height,
                            0, 0, tile.width, tile.height, ch, fg);
}

static int run(const kep_renderer *r, kep_surface s, const kep_grid *g, int row, int cols, int blink) {
    return kep_paint_row(r, s, g, row, cols, blink, scalar);
}

int kep_neuronte_renderer(kep_renderer *out, nsdk *sdk, int width, int height) {
    if (!out || !sdk || width <= 0 || height <= 0) return -1;
    *out = (kep_renderer){width, height, sdk, run, kep_paint_cursor};
    return 0;
}
