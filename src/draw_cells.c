#include "draw_internal.h"

static kep_surface tile_at(kep_surface s, int x, int y, int width, int height) {
    return (kep_surface){s.pixels + (size_t)y * s.stride + x, width, height, s.stride};
}

static void line(kep_surface t, int y, int width, uint32_t color) {
    uint32_t *p = t.pixels + (size_t)y * t.stride;
    for (int x = 0; x < width; x++) p[x] = color;
}

static void decorate(kep_surface t, const kep_cell *c, uint32_t fg) {
    int bottom = t.height - 1;
    uint32_t ul = c->ul_color == KEP_COLOR_SAME_AS_FG ? fg : (0xff000000u | c->ul_color);
    if (c->attrs & KEP_ATTR_OVERLINE) line(t, 0, t.width, fg);
    if (c->attrs & KEP_ATTR_STRIKE) line(t, t.height / 2, t.width, fg);
    if (!c->underline) return;
    if (c->underline == KEP_UL_DOUBLE && bottom >= 2) line(t, bottom - 2, t.width, ul);
    for (int x = 0; x < t.width; x++) {
        if (c->underline == KEP_UL_DOTTED && x % 2) continue;
        if (c->underline == KEP_UL_DASHED && x % 6 >= 4) continue;
        int y = bottom - (c->underline == KEP_UL_CURLY && bottom && x % 4 >= 2);
        t.pixels[(size_t)y * t.stride + x] = ul;
    }
}

int kep_paint_row(const kep_renderer *r, kep_surface s, const kep_grid *g, int row, int cols,
                  int blink_on, kep_scalar_fn glyph) {
    const kep_cell *cells = g->cells + (size_t)row * g->cols;
    int cw = r->cell_width, ch = r->cell_height;
    for (int x = 0; x < cols; x++) {
        kep_surface t = tile_at(s, x * cw, row * ch, cw, ch);
        for (int y = 0; y < ch; y++) line(t, y, cw, 0xff000000u | cells[x].bg);
    }
    for (int x = 0; x < cols; x++) {
        const kep_cell *c = &cells[x];
        if (c->attrs & (KEP_ATTR_WIDE_TAIL | KEP_ATTR_INVISIBLE)) continue;
        if ((c->attrs & KEP_ATTR_BLINK) && !blink_on) continue;
        int wide = (c->attrs & KEP_ATTR_WIDE) && x + 1 < cols;
        kep_surface t = tile_at(s, x * cw, row * ch, wide ? cw * 2 : cw, ch);
        uint32_t fg = c->fg;
        if (c->attrs & KEP_ATTR_DIM)
            fg = ((fg & 0xfefefe) >> 1) + ((c->bg & 0xfefefe) >> 1);
        fg |= 0xff000000u;
        if (c->ch && c->ch != ' ' && glyph(r->context, t, c->ch, fg, c->attrs)) return -1;
        size_t e = c->extra;
        if (e && g->combining && e < g->combining_len) {
            size_t count = g->combining[e];
            if (count > g->combining_len - e - 1) return -1;
            for (size_t j = 1; j <= count; j++)
                if (glyph(r->context, t, g->combining[e+j], fg, c->attrs)) return -1;
        }
        decorate(t, c, fg);
    }
    return 0;
}

int kep_paint_cursor(const kep_renderer *r, kep_surface s, const kep_grid *g, int cols) {
    (void)cols;
    kep_cursor c = g->cursor;
    const kep_cell *cell = &g->cells[(size_t)c.y * g->cols + c.x];
    uint32_t color = 0xff000000u | (c.color == KEP_COLOR_SAME_AS_FG ? cell->fg : c.color);
    kep_surface t = tile_at(s, c.x * r->cell_width, c.y * r->cell_height, r->cell_width, r->cell_height);
    int shape = c.focused ? c.shape : KEP_CURSOR_HOLLOW;
    for (int y = 0; y < t.height; y++) {
        uint32_t *p = t.pixels + (size_t)y * t.stride;
        if (shape == KEP_CURSOR_BEAM) p[0] = color;
        else if (shape == KEP_CURSOR_UNDERLINE) {
            if (y == t.height - 1) line(t, y, t.width, color);
        } else if (shape == KEP_CURSOR_HOLLOW) {
            if (!y || y == t.height - 1) line(t, y, t.width, color);
            else p[0] = p[t.width - 1] = color;
        } else {
            /* Preserve glyph coverage when the cursor replaces the background. */
            uint32_t bg = 0xff000000u | cell->bg;
            for (int x = 0; x < t.width; x++) p[x] ^= bg ^ color;
        }
    }
    return 0;
}
