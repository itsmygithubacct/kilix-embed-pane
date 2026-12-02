#ifndef KEP_DRAW_INTERNAL_H
#define KEP_DRAW_INTERNAL_H
#include "kep_draw.h"

/* A tile is a subview with the target stride, bounded to the glyph span. */
typedef int (*kep_scalar_fn)(void *, kep_surface tile, uint32_t scalar, uint32_t fg, unsigned attrs);
int kep_paint_row(const kep_renderer *, kep_surface, const kep_grid *, int row, int cols,
                  int blink_on, kep_scalar_fn);
int kep_paint_cursor(const kep_renderer *, kep_surface, const kep_grid *, int cols);
#endif
