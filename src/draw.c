#include "kep_draw.h"

int kep_draw_fit(const kep_renderer *r, int width, int height, int *cols, int *rows) {
    if (!r || !cols || !rows || r->cell_width <= 0 || r->cell_height <= 0 ||
        width < 0 || height < 0) return -1;
    *cols = width / r->cell_width;
    *rows = height / r->cell_height;
    return 0;
}

static int cursor_changed(kep_cursor a, kep_cursor b) {
    return a.x != b.x || a.y != b.y || a.visible != b.visible || a.color != b.color ||
           a.focused != b.focused || a.shape != b.shape;
}

int kep_draw(kep_draw_state *state, const kep_renderer *r, kep_surface s, const kep_grid *g,
             int blink_on, kep_damage_fn damage, void *user) {
    int cols, rows;
    if (!state || !g || !s.pixels || s.stride < s.width ||
        kep_draw_fit(r, s.width, s.height, &cols, &rows) ||
        !r->draw_run || !r->draw_cursor || !g->cells || g->cols <= 0 || g->rows <= 0 ||
        (size_t)g->cols > SIZE_MAX / sizeof(kep_cell) / (size_t)g->rows ||
        (s.height && (size_t)s.stride > SIZE_MAX / sizeof(uint32_t) / (size_t)s.height)) return -1;
    if (cols > g->cols) cols = g->cols;
    if (rows > g->rows) rows = g->rows;
    blink_on = !!blink_on;
    kep_cursor cur = g->cursor;
    cur.visible = cur.visible && cur.x >= 0 && cur.x < cols && cur.y >= 0 && cur.y < rows &&
                  (!cur.blink || blink_on);
    int full = !state->valid || state->target.pixels != s.pixels || state->target.stride != s.stride ||
               state->columns != cols || state->rows != rows ||
               state->cell_width != r->cell_width || state->cell_height != r->cell_height;
    int moved = cursor_changed(cur, state->cursor);
    state->valid = 0;
    for (int y = 0; cols && y < rows; y++) {
        int paint = full || !g->dirty_rows || g->dirty_rows[y] ||
                    (moved && ((cur.visible && cur.y == y) ||
                               (state->cursor.visible && state->cursor.y == y)));
        int phase_changed = state->blink_on != blink_on;
        if (!paint && (phase_changed || g->combining_len > 1)) {
            const kep_cell *row = g->cells + (size_t)y * g->cols;
            for (int x = 0; x < cols; x++) {
                /* KEPM can replace a combining scalar at the same offset
                 * without changing the exported cell or its dirty flag. */
                if ((phase_changed && (row[x].attrs & KEP_ATTR_BLINK)) || row[x].extra) {
                    paint = 1;
                    break;
                }
            }
        }
        if (!paint) continue;
        if (r->draw_run(r, s, g, y, cols, blink_on)) return -1;
        if (cur.visible && cur.y == y && r->draw_cursor(r, s, g, cols)) return -1;
        if (damage) damage(user, (kep_rect){0, y * r->cell_height, cols * r->cell_width, r->cell_height});
    }
    *state = (kep_draw_state){s, cols, rows, r->cell_width, r->cell_height, blink_on, cur, 1};
    return 0;
}
