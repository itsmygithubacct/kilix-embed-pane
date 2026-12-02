#include "kep_draw.h"
#include "../src/draw_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef TEST_NEURONTE
#include "neuronte_sdk.h"
#endif

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); } } while (0)

enum { W = 13, H = 10, STRIDE = 16, CW = 4, CH = 5 };
static const uint32_t untouched = 0x12789abc;
static unsigned damaged;
static int fail_once;

static void damage(void *user, kep_rect rect) {
    (void)user;
    CHECK(rect.x == 0 && rect.width == 12 && rect.height == CH);
    CHECK(rect.y == 0 || rect.y == CH);
    damaged |= 1u << (rect.y / CH);
}

static int mark(void *context, kep_surface tile, uint32_t cp, uint32_t fg, unsigned attrs) {
    (void)context;
    (void)attrs;
    if (fail_once) { fail_once = 0; return -1; }
    if (cp == 'W') tile.pixels[tile.width - 1] = fg;
    else if (cp == 0x301) tile.pixels[1] = fg;
    else if (cp == 0x308) tile.pixels[2] = fg;
    else tile.pixels[0] = fg;
    return 0;
}

static int run(const kep_renderer *r, kep_surface s, const kep_grid *g, int row, int cols, int blink) {
    return kep_paint_row(r, s, g, row, cols, blink, mark);
}

static void core(void) {
    const uint32_t fg = 0xffabcdef, bg = 0xff102030;
    kep_renderer r = {CW, CH, NULL, run, kep_paint_cursor};
    uint32_t pixels[STRIDE * H];
    for (size_t i = 0; i < STRIDE * H; i++) pixels[i] = untouched;
    kep_surface target = {pixels, W, H, STRIDE};
    kep_cell cells[6] = {0};
    for (int i = 0; i < 6; i++) {
        cells[i].fg = fg & 0xffffff;
        cells[i].bg = bg & 0xffffff;
    }
    cells[0].ch = 'W'; cells[0].attrs = KEP_ATTR_WIDE;
    cells[1].ch = 'X'; cells[1].attrs = KEP_ATTR_WIDE_TAIL;
    cells[2].ch = 'A'; cells[2].extra = 1; cells[2].attrs = KEP_ATTR_BLINK;
    cells[3].attrs = KEP_ATTR_INVISIBLE; cells[3].ch = 'X';
    cells[4].underline = KEP_UL_DOUBLE; cells[4].ul_color = 0x334455;
    cells[5].attrs = KEP_ATTR_DIM; cells[5].ch = 'D';
    uint32_t combining[] = {0, 1, 0x301};
    uint8_t dirty[] = {0, 0};
    kep_grid grid = {.cols=3, .rows=2, .cells=cells, .dirty_rows=dirty,
                     .combining=combining, .combining_len=3};
    kep_draw_state state = {0};
    int cols, rows;
    CHECK(kep_draw_fit(&r, W, H, &cols, &rows) == 0 && cols == 3 && rows == 2);
    CHECK(kep_draw_fit(&r, 3, 4, &cols, &rows) == 0 && cols == 0 && rows == 0);
    CHECK(kep_draw(&state,&r,target,&grid,1,damage,NULL) == 0 && damaged == 3);
    CHECK(pixels[7] == fg && pixels[4] == bg);
    CHECK(pixels[8] == fg && pixels[9] == fg);
    CHECK(pixels[CH * STRIDE] == bg);
    CHECK(pixels[(H-1)*STRIDE+4] == 0xff334455 && pixels[(H-3)*STRIDE+4] == 0xff334455);
    CHECK(pixels[CH*STRIDE+8] == 0xff5d768fU);
    for (int y = 0; y < H; y++)
        for (int x = 12; x < STRIDE; x++) CHECK(pixels[y*STRIDE+x] == untouched);
    combining[2] = 0x308;
    damaged = 0;
    CHECK(kep_draw(&state,&r,target,&grid,1,damage,NULL) == 0 && damaged == 1);
    CHECK(pixels[9] == bg && pixels[10] == fg);
    cells[2].extra = 0; dirty[0] = 1;
    CHECK(kep_draw(&state,&r,target,&grid,1,damage,NULL) == 0);
    dirty[0] = 0; damaged = 0;
    CHECK(kep_draw(&state,&r,target,&grid,1,damage,NULL) == 0 && damaged == 0);
    CHECK(kep_draw(&state,&r,target,&grid,0,damage,NULL) == 0 && damaged == 1);
    CHECK(pixels[8] == bg && pixels[9] == bg);
    grid.cursor = (kep_cursor){.x=0,.y=0,.shape=KEP_CURSOR_BEAM,.visible=1,.focused=1,
                               .color=KEP_COLOR_SAME_AS_FG};
    CHECK(kep_draw(&state,&r,target,&grid,0,damage,NULL) == 0 && pixels[0] == fg);
    damaged = 0;
    grid.cursor.y = 1; grid.cursor.shape = KEP_CURSOR_UNDERLINE;
    CHECK(kep_draw(&state,&r,target,&grid,0,damage,NULL) == 0 && damaged == 3);
    CHECK(pixels[0] == bg && pixels[(H-1)*STRIDE] == fg);
    grid.cursor.focused = 0;
    CHECK(kep_draw(&state,&r,target,&grid,0,damage,NULL) == 0);
    CHECK(pixels[(CH+1)*STRIDE] == fg && pixels[(CH+1)*STRIDE+1] == bg);
    grid.cursor.focused = 1; grid.cursor.shape = KEP_CURSOR_BLOCK;
    CHECK(kep_draw(&state,&r,target,&grid,0,damage,NULL) == 0 && pixels[(CH+1)*STRIDE+1] == fg);
    grid.cursor.visible = 0;
    dirty[0] = 1;
    fail_once = 1;
    CHECK(kep_draw(&state,&r,target,&grid,1,damage,NULL) != 0);
    dirty[0] = 0; damaged = 0;
    CHECK(kep_draw(&state,&r,target,&grid,1,damage,NULL) == 0 && damaged == 3);
    puts("core: fit, stride, damage, wide cells, combining, styling, cursor, blink, retry passed");
}

#if defined(TEST_SYSTEM_FONT) || defined(TEST_NEURONTE)
static void real_renderer(const kep_renderer *r) {
    const int w = r->cell_width * 2, h = r->cell_height, stride = w+5;
    uint32_t *pixels = malloc((size_t)stride*h*sizeof *pixels);
    CHECK(pixels);
    for (int i = 0; i < stride*h; i++) pixels[i] = untouched;
    kep_cell cells[] = {{.ch='A',.fg=0xffffff,.bg=0x111111},{.ch=' ',.bg=0x223344}};
    kep_grid g = {.cols=2,.rows=1,.cells=cells};
    kep_draw_state state = {0};
    CHECK(kep_draw(&state,r,(kep_surface){pixels,w,h,stride},&g,1,NULL,NULL) == 0);
    int ink = 0;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < stride; x++) {
            uint32_t p = pixels[y*stride+x];
            if (x < r->cell_width) {
                CHECK(p >> 24 == 255);
                ink += p != 0xff111111;
            } else if (x < w) CHECK(p == 0xff223344);
            else CHECK(p == untouched);
        }
    }
    CHECK(ink > 0 && ink < r->cell_width*h);
    free(pixels);
}
#endif

int main(void) {
    core();
#ifdef TEST_SYSTEM_FONT
    kep_renderer system;
    CHECK(kep_system_renderer(&system,NULL,16) == 0);
    real_renderer(&system);
    kep_system_close(&system);
    puts("FreeType rendered a system glyph into a padded target");
#endif
#ifdef TEST_NEURONTE
    nsdk *sdk;
    CHECK(nsdk_open(NULL,&sdk) == 0);
    kep_renderer neural;
    CHECK(kep_neuronte_renderer(&neural,sdk,12,24) == 0);
    real_renderer(&neural);
    nsdk_close(sdk);
    puts("Neuronte rendered a glyph with loaded weights into a padded target");
#endif
    return 0;
}
