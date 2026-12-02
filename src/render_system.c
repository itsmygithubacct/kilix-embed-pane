/* System font selection, synthetic styling and coverage blending adapted
 * from PuzzLLM's draw.c. Copyright (c) 2026 itsmygithubacct, MIT license. */
#include "draw_internal.h"
#include <stdlib.h>
#include <fontconfig/fontconfig.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_SYNTHESIS_H

typedef struct {
    FT_Library library;
    FcConfig *config;
    FcFontSet *matches;
    FT_Face *faces;
    int height, baseline;
} system_font;

static FT_Face get_face(system_font *font, int index) {
    if (font->faces[index]) return font->faces[index];
    FcPattern *p = font->matches->fonts[index];
    FcChar8 *path;
    int face_index = 0;
    FcPatternGetInteger(p, FC_INDEX, 0, &face_index);
    FT_Face face;
    if (FcPatternGetString(p, FC_FILE, 0, &path) != FcResultMatch ||
        FT_New_Face(font->library, (const char *)path, face_index, &face)) return NULL;
    if (FT_Set_Pixel_Sizes(face, 0, (unsigned)font->height)) {
        FT_Done_Face(face);
        return NULL;
    }
    return font->faces[index] = face;
}

static uint32_t mix(uint32_t bg, uint32_t fg, unsigned alpha) {
    uint32_t color = 0xff000000u;
    for (unsigned shift = 0; shift < 24; shift += 8) {
        unsigned a = (bg >> shift) & 255, b = (fg >> shift) & 255;
        color |= ((a * (255 - alpha) + b * alpha) / 255) << shift;
    }
    return color;
}

static int system_scalar(void *context, kep_surface tile, uint32_t scalar, uint32_t fg, unsigned attrs) {
    system_font *font = context;
    FT_Face face = font->faces[0];
    FT_UInt glyph = FT_Get_Char_Index(face, scalar);
    for (int i = 1; !glyph && i < font->matches->nfont; i++) {
        FcCharSet *set;
        if (FcPatternGetCharSet(font->matches->fonts[i], FC_CHARSET, 0, &set) != FcResultMatch ||
            !FcCharSetHasChar(set, scalar)) continue;
        FT_Face fallback = get_face(font, i);
        if (fallback) {
            glyph = FT_Get_Char_Index(fallback, scalar);
            if (glyph) face = fallback;
        }
    }
    /* Glyph zero is the primary font's visible missing-character glyph. */
    if (FT_Load_Glyph(face, glyph, FT_LOAD_DEFAULT)) return -1;
    FT_GlyphSlot slot = face->glyph;
    if (attrs & KEP_ATTR_BOLD) FT_GlyphSlot_Embolden(slot);
    if (attrs & KEP_ATTR_ITALIC) FT_GlyphSlot_Oblique(slot);
    if (FT_Render_Glyph(slot, FT_RENDER_MODE_NORMAL)) return -1;
    FT_Bitmap *b = &slot->bitmap;
    if (b->pixel_mode != FT_PIXEL_MODE_GRAY && b->pixel_mode != FT_PIXEL_MODE_MONO) return -1;
    int advance = (int)(slot->advance.x / 64);
    int left = advance ? (tile.width - advance) / 2 + slot->bitmap_left :
                         (tile.width - (int)b->width) / 2;
    int top = font->baseline - slot->bitmap_top;
    for (unsigned j = 0; j < b->rows; j++) {
        int y = top + (int)j;
        if (y < 0 || y >= tile.height) continue;
        const unsigned char *line = b->buffer + (ptrdiff_t)j * b->pitch;
        for (unsigned i = 0; i < b->width; i++) {
            int x = left + (int)i;
            if (x < 0 || x >= tile.width) continue;
            unsigned alpha = b->pixel_mode == FT_PIXEL_MODE_GRAY ? line[i] :
                             ((line[i / 8] & (0x80 >> (i % 8))) ? 255 : 0);
            uint32_t *pixel = &tile.pixels[(size_t)y * tile.stride + x];
            *pixel = mix(*pixel, fg, alpha);
        }
    }
    return 0;
}

static int system_run(const kep_renderer *r, kep_surface s, const kep_grid *g, int y, int cols, int blink) {
    return kep_paint_row(r, s, g, y, cols, blink, system_scalar);
}

void kep_system_close(kep_renderer *r) {
    if (!r || !r->context) return;
    system_font *font = r->context;
    if (font->faces) {
        for (int i = 0; i < font->matches->nfont; i++)
            if (font->faces[i]) FT_Done_Face(font->faces[i]);
        free(font->faces);
    }
    if (font->matches) FcFontSetDestroy(font->matches);
    if (font->config) FcConfigDestroy(font->config);
    if (font->library) FT_Done_FreeType(font->library);
    free(font);
    *r = (kep_renderer){0};
}

int kep_system_renderer(kep_renderer *out, const char *family, int pixel_height) {
    if (!out || pixel_height < 1 || pixel_height > 4096) return -1;
    system_font *font = calloc(1, sizeof *font);
    if (!font) return -1;
    *out = (kep_renderer){.context = font};
    font->height = pixel_height;
    if (FT_Init_FreeType(&font->library)) goto fail;
    font->config = FcInitLoadConfigAndFonts();
    if (!font->config) goto fail;
    FcPattern *p = FcNameParse((const FcChar8 *)(family ? family : "monospace"));
    if (!p) goto fail;
    FcConfigSubstitute(font->config, p, FcMatchPattern);
    FcDefaultSubstitute(p);
    FcResult result;
    font->matches = FcFontSort(font->config, p, FcTrue, NULL, &result);
    FcPatternDestroy(p);
    if (!font->matches || !font->matches->nfont) goto fail;
    font->faces = calloc((size_t)font->matches->nfont, sizeof *font->faces);
    if (!font->faces) goto fail;
    FT_Face primary = get_face(font, 0);
    if (!primary || FT_Load_Char(primary, 'M', FT_LOAD_DEFAULT)) goto fail;
    int width = (int)((primary->glyph->advance.x + 63) / 64);
    int height = (int)((primary->size->metrics.height + 63) / 64);
    font->baseline = (int)((primary->size->metrics.ascender + 63) / 64);
    if (width < 1 || height < 1) goto fail;
    *out = (kep_renderer){width, height, font, system_run, kep_paint_cursor};
    return 0;
fail:
    kep_system_close(out);
    return -1;
}
