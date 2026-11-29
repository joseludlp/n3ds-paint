#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bmp.h"
#include "canvas.h"

/* --- Tiny 3x5 bitmap font for crisp touch-button labels --- */
typedef struct {
    char ch;
    uint8_t rows[5]; /* 3 bits per row, MSB = left pixel */
} Glyph3x5;

static const Glyph3x5 g_font3x5[] = {
    {'A', {0x2, 0x5, 0x7, 0x5, 0x5}},
    {'B', {0x6, 0x5, 0x6, 0x5, 0x6}},
    {'C', {0x3, 0x4, 0x4, 0x4, 0x3}},
    {'D', {0x6, 0x5, 0x5, 0x5, 0x6}},
    {'E', {0x7, 0x4, 0x6, 0x4, 0x7}},
    {'G', {0x3, 0x4, 0x5, 0x5, 0x3}},
    {'L', {0x4, 0x4, 0x4, 0x4, 0x7}},
    {'N', {0x5, 0x7, 0x7, 0x5, 0x5}},
    {'O', {0x2, 0x5, 0x5, 0x5, 0x2}},
    {'P', {0x6, 0x5, 0x6, 0x4, 0x4}},
    {'R', {0x6, 0x5, 0x6, 0x5, 0x5}},
    {'S', {0x3, 0x4, 0x2, 0x1, 0x6}},
    {'V', {0x5, 0x5, 0x5, 0x5, 0x2}},
    {'+', {0x0, 0x2, 0x7, 0x2, 0x0}},
    {'-', {0x0, 0x0, 0x7, 0x0, 0x0}},
    {'<', {0x1, 0x2, 0x4, 0x2, 0x1}},
};

static inline void fb_put_pixel(uint8_t *fb, int x, int y, Color col) {
    if (x < 0 || x >= SCREEN_BOTTOM_W || y < 0 || y >= SCREEN_BOTTOM_H) {
        return;
    }
    int idx = ((239 - y) + x * 240) * 3;
    fb[idx + 0] = col.b;
    fb[idx + 1] = col.g;
    fb[idx + 2] = col.r;
}

static void fb_fill_rect(uint8_t *fb, int x, int y, int w, int h, Color col) {
    for (int px = x; px < x + w; px++) {
        for (int py = y + h - 1; py >= y; py--) {
            fb_put_pixel(fb, px, py, col);
        }
    }
}

static void fb_draw_rect_border(uint8_t *fb, int x, int y, int w, int h, Color col) {
    for (int px = x; px < x + w; px++) {
        fb_put_pixel(fb, px, y, col);
        fb_put_pixel(fb, px, y + h - 1, col);
    }
    for (int py = y; py < y + h; py++) {
        fb_put_pixel(fb, x, py, col);
        fb_put_pixel(fb, x + w - 1, py, col);
    }
}

static void fb_draw_char_3x5(uint8_t *fb, int x, int y, char ch, Color col) {
    const size_t count = sizeof(g_font3x5) / sizeof(g_font3x5[0]);
    for (size_t i = 0; i < count; i++) {
        if (g_font3x5[i].ch == ch) {
            for (int r = 0; r < 5; r++) {
                uint8_t row = g_font3x5[i].rows[r];
                for (int c = 0; c < 3; c++) {
                    if (row & (1 << (2 - c))) {
                        fb_put_pixel(fb, x + c, y + r, col);
                    }
                }
            }
            return;
        }
    }
}

static void fb_draw_text_3x5(uint8_t *fb, int x, int y, const char *text, Color col) {
    int cx = x;
    while (*text) {
        fb_draw_char_3x5(fb, cx, y, *text, col);
        cx += 4;
        text++;
    }
}

static void fb_draw_text_centered(uint8_t *fb, int bx, int by, int bw, int bh, const char *text, Color col) {
    int len = (int)strlen(text);
    int tw = (len > 0) ? (len * 4 - 1) : 0;
    int tx = bx + (bw - tw) / 2;
    int ty = by + (bh - 5) / 2;
    fb_draw_text_3x5(fb, tx, ty, text, col);
}

static void fb_draw_button(uint8_t *fb, int x, int y, int w, int h, const char *label, bool active) {
    Color bg = active ? (Color){65, 145, 235} : (Color){56, 62, 74};
    Color border = active ? (Color){255, 255, 255} : (Color){98, 106, 122};
    Color fg = (Color){245, 248, 252};
    fb_fill_rect(fb, x, y, w, h, bg);
    fb_draw_rect_border(fb, x, y, w, h, border);
    fb_draw_text_centered(fb, x, y, w, h, label, fg);
}

typedef struct {
    Canvas canvas;
    ToolType tool;
    int brushIdx;
    int paletteIdx; /* -1 when custom color picked via eyedropper */
    Color activeColor;

    bool isDrawing;
    int lastTouchX;
    int lastTouchY;

    bool galleryMode;
    char files[BMP_MAX_FILES][BMP_MAX_NAME];
    int fileCount;
    int fileSelected;

    char status[64];
    bool uiDirty;
} AppState;

static const char *tool_name_es(ToolType t) {
    switch (t) {
        case TOOL_BRUSH:      return "Pincel";
        case TOOL_ERASER:     return "Borrador";
        case TOOL_FILL:       return "Relleno (Bote)";
        case TOOL_EYEDROPPER: return "Gotero";
        default:              return "Desconocido";
    }
}

static void set_status(AppState *app, const char *msg) {
    snprintf(app->status, sizeof(app->status), "%s", msg);
    app->uiDirty = true;
}

static void select_palette_index(AppState *app, int idx) {
    if (idx < 0) {
        idx = PALETTE_SIZE - 1;
    } else if (idx >= PALETTE_SIZE) {
        idx = 0;
    }
    app->paletteIdx = idx;
    app->activeColor = g_palette[idx].color;
    if (app->tool == TOOL_ERASER) {
        app->tool = TOOL_BRUSH;
    }
    app->uiDirty = true;
}

static void action_save(AppState *app) {
    char savedPath[128];
    if (bmp_save_next(&app->canvas, savedPath, sizeof(savedPath))) {
        char msg[64];
        const char *slash = strrchr(savedPath, '/');
        snprintf(msg, sizeof(msg), "Guardado: %.50s", slash ? slash + 1 : savedPath);
        set_status(app, msg);
    } else {
        set_status(app, "Error al guardar en SD (sdmc:/3ds/paintings)");
    }
}

static void action_undo(AppState *app) {
    if (canvas_undo(&app->canvas)) {
        set_status(app, "Paso deshecho");
    } else {
        set_status(app, "Nada que deshacer");
    }
}

static void action_clear(AppState *app) {
    canvas_push_undo(&app->canvas);
    canvas_clear(&app->canvas, (Color){255, 255, 255});
    set_status(app, "Lienzo limpiado");
}

static void open_gallery(AppState *app) {
    app->fileCount = bmp_list_files(app->files, BMP_MAX_FILES);
    app->fileSelected = 0;
    app->galleryMode = true;
    app->isDrawing = false;
    app->uiDirty = true;
    printf("\x1b[2J");
}

static void close_gallery(AppState *app) {
    app->galleryMode = false;
    app->uiDirty = true;
    printf("\x1b[2J");
}

static void render_top_screen(const AppState *app) {
    if (app->galleryMode) {
        printf("\x1b[0;0H");
        printf("\x1b[36m=== GALERIA DE DIBUJOS (SD) ===\x1b[0m                 \n");
        printf("Carpeta: %s\n\n", PAINTINGS_DIR);

        if (app->fileCount == 0) {
            printf("  (No hay archivos .bmp guardados todavia)      \n\n");
        } else {
            int maxShow = 14;
            int start = 0;
            if (app->fileSelected >= maxShow) {
                start = app->fileSelected - maxShow + 1;
            }
            for (int i = 0; i < maxShow; i++) {
                int idx = start + i;
                if (idx < app->fileCount) {
                    const char *prefix = (idx == app->fileSelected) ? "\x1b[33m> " : "  ";
                    printf("%s%-42s\x1b[0m\n", prefix, app->files[idx]);
                } else {
                    printf("                                              \n");
                }
            }
        }

        printf("\x1b[23;0H------------------------------------------------\n");
        printf("Arriba/Abajo: Elegir | A: Cargar | B/X: Volver  \n");
        printf("Estado: %-40s", app->status);
        return;
    }

    const char *colorName = (app->paletteIdx >= 0) ? g_palette[app->paletteIdx].name : "Personalizado";
    int radius = g_brushRadii[app->brushIdx];

    printf("\x1b[0;0H");
    printf("\x1b[36m=========== PINTURA NEW 3DS v1.0 ===========\x1b[0m\n\n");

    printf("  Herramienta : \x1b[33m%-24s\x1b[0m\n", tool_name_es(app->tool));
    printf("  Grosor      : \x1b[33mNivel %d (%d px)\x1b[0m            \n", app->brushIdx + 1, radius);
    printf("  Color       : \x1b[33m%-14s\x1b[0m (#%02X%02X%02X)   \n",
           colorName, app->activeColor.r, app->activeColor.g, app->activeColor.b);
    printf("  Deshacer    : %2d / %2d pasos disponibles      \n", app->canvas.undoCount, MAX_UNDO);
    printf("  Resolucion  : %d x %d (BMP 24-bit)         \n\n", CANVAS_W, CANVAS_H);

    printf("\x1b[32m--- Controles Fisicos ---\x1b[0m                       \n");
    printf("  Lapiz Tactil : Pintar / Elegir barra inferior \n");
    printf("  Cruceta Izq/Der (o L/R)   : Cambiar color     \n");
    printf("  Cruceta Arr/Abj (o ZL/ZR) : Cambiar grosor    \n");
    printf("  A      : Guardar pintura en SD                \n");
    printf("  B      : Deshacer ultimo trazo                \n");
    printf("  X      : Abrir galeria / cargar dibujo        \n");
    printf("  Y      : Alternar Pincel / Borrador           \n");
    printf("  SELECT : Limpiar lienzo (con deshacer)        \n");
    printf("  START  : Salir                                \n\n");

    printf("Guardado en: %s\n", PAINTINGS_DIR);
    printf("\x1b[36m------------------------------------------------\x1b[0m\n");
    printf("Estado: %-40s", app->status);
}

static void render_bottom_screen(const AppState *app) {
    uint8_t *fb = gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, NULL, NULL);
    if (!fb) {
        return;
    }

    /* 1. Blit 320x208 canvas sequentially along columns (fastest order for 3DS fb) */
    for (int x = 0; x < CANVAS_W; x++) {
        uint8_t *dst = fb + (x * 240 + (239 - (CANVAS_H - 1))) * 3;
        for (int y = CANVAS_H - 1; y >= 0; y--) {
            const uint8_t *src = &app->canvas.pixels[(y * CANVAS_W + x) * 3];
            dst[0] = src[0];
            dst[1] = src[1];
            dst[2] = src[2];
            dst += 3;
        }
    }

    /* 2. Toolbar background & top divider */
    fb_fill_rect(fb, 0, TOOLBAR_Y, SCREEN_BOTTOM_W, TOOLBAR_H, (Color){30, 34, 42});
    fb_fill_rect(fb, 0, TOOLBAR_Y, SCREEN_BOTTOM_W, 1, (Color){92, 98, 112});

    /* 3. 16 color swatches (8x2 grid on left) */
    for (int i = 0; i < PALETTE_SIZE; i++) {
        int col = i % 8;
        int row = i / 8;
        int sx = 2 + col * 20;
        int sy = TOOLBAR_Y + 2 + row * 15;
        fb_fill_rect(fb, sx, sy, 18, 13, g_palette[i].color);
        if (app->paletteIdx == i) {
            fb_draw_rect_border(fb, sx, sy, 18, 13, (Color){255, 255, 255});
            fb_draw_rect_border(fb, sx + 1, sy + 1, 16, 11, (Color){0, 0, 0});
        } else {
            fb_draw_rect_border(fb, sx, sy, 18, 13, (Color){70, 74, 86});
        }
    }

    /* 4. Active color preview box */
    fb_fill_rect(fb, 163, TOOLBAR_Y + 2, 12, 28, app->activeColor);
    fb_draw_rect_border(fb, 163, TOOLBAR_Y + 2, 12, 28, (Color){220, 224, 232});

    /* 5. Tool buttons row 1 (y = TOOLBAR_Y + 2, height 13) */
    int r1y = TOOLBAR_Y + 2;
    fb_draw_button(fb, 178, r1y, 26, 13, "P",   app->tool == TOOL_BRUSH);
    fb_draw_button(fb, 206, r1y, 26, 13, "B",   app->tool == TOOL_ERASER);
    fb_draw_button(fb, 234, r1y, 26, 13, "R",   app->tool == TOOL_FILL);
    fb_draw_button(fb, 262, r1y, 26, 13, "G",   app->tool == TOOL_EYEDROPPER);
    fb_draw_button(fb, 290, r1y, 27, 13, "DES", false);

    /* 6. Action & brush-size buttons row 2 (y = TOOLBAR_Y + 17, height 13) */
    int r2y = TOOLBAR_Y + 17;
    fb_draw_button(fb, 178, r2y, 20, 13, "-", false);

    /* Brush size visual dot box */
    fb_fill_rect(fb, 200, r2y, 16, 13, (Color){44, 48, 58});
    fb_draw_rect_border(fb, 200, r2y, 16, 13, (Color){98, 106, 122});
    int dotR = app->brushIdx + 1; /* 1..5 px visual preview */
    for (int dy = -dotR; dy <= dotR; dy++) {
        for (int dx = -dotR; dx <= dotR; dx++) {
            if (dx * dx + dy * dy <= dotR * dotR) {
                fb_put_pixel(fb, 208 + dx, r2y + 6 + dy, (Color){250, 250, 250});
            }
        }
    }

    fb_draw_button(fb, 218, r2y, 20, 13, "+",   false);
    fb_draw_button(fb, 240, r2y, 24, 13, "CLR", false);
    fb_draw_button(fb, 266, r2y, 25, 13, "SAV", false);
    fb_draw_button(fb, 293, r2y, 24, 13, "OPN", app->galleryMode);
}

static bool hit_rect(int px, int py, int x, int y, int w, int h) {
    return px >= x && px < (x + w) && py >= y && py < (y + h);
}

static void handle_toolbar_tap(AppState *app, int tx, int ty) {
    /* Color palette swatches */
    for (int i = 0; i < PALETTE_SIZE; i++) {
        int col = i % 8;
        int row = i / 8;
        int sx = 2 + col * 20;
        int sy = TOOLBAR_Y + 2 + row * 15;
        if (hit_rect(tx, ty, sx, sy, 18, 13)) {
            select_palette_index(app, i);
            char msg[64];
            snprintf(msg, sizeof(msg), "Color: %s", g_palette[i].name);
            set_status(app, msg);
            return;
        }
    }

    int r1y = TOOLBAR_Y + 2;
    if (hit_rect(tx, ty, 178, r1y, 26, 13)) {
        app->tool = TOOL_BRUSH;
        set_status(app, "Herramienta: Pincel");
    } else if (hit_rect(tx, ty, 206, r1y, 26, 13)) {
        app->tool = TOOL_ERASER;
        set_status(app, "Herramienta: Borrador");
    } else if (hit_rect(tx, ty, 234, r1y, 26, 13)) {
        app->tool = TOOL_FILL;
        set_status(app, "Herramienta: Relleno");
    } else if (hit_rect(tx, ty, 262, r1y, 26, 13)) {
        app->tool = TOOL_EYEDROPPER;
        set_status(app, "Herramienta: Gotero (toca el lienzo)");
    } else if (hit_rect(tx, ty, 290, r1y, 27, 13)) {
        action_undo(app);
    }

    int r2y = TOOLBAR_Y + 17;
    if (hit_rect(tx, ty, 178, r2y, 20, 13)) {
        if (app->brushIdx > 0) {
            app->brushIdx--;
            set_status(app, "Grosor reducido");
        }
    } else if (hit_rect(tx, ty, 200, r2y, 16, 13)) {
        app->brushIdx = (app->brushIdx + 1) % BRUSH_SIZE_COUNT;
        set_status(app, "Grosor cambiado");
    } else if (hit_rect(tx, ty, 218, r2y, 20, 13)) {
        if (app->brushIdx < BRUSH_SIZE_COUNT - 1) {
            app->brushIdx++;
            set_status(app, "Grosor aumentado");
        }
    } else if (hit_rect(tx, ty, 240, r2y, 24, 13)) {
        action_clear(app);
    } else if (hit_rect(tx, ty, 266, r2y, 25, 13)) {
        action_save(app);
    } else if (hit_rect(tx, ty, 293, r2y, 24, 13)) {
        if (app->galleryMode) {
            close_gallery(app);
            return;
        } else {
            open_gallery(app);
        }
    }
}

static void handle_touch_input(AppState *app, u32 kDown, u32 kHeld) {
    touchPosition touch;
    hidTouchRead(&touch);

    if (kDown & KEY_TOUCH) {
        if (touch.py >= TOOLBAR_Y) {
            handle_toolbar_tap(app, touch.px, touch.py);
            return;
        }

        if (app->galleryMode) {
            close_gallery(app);
            return;
        }

        if (touch.py < CANVAS_H) {
            if (app->tool == TOOL_FILL) {
                canvas_push_undo(&app->canvas);
                if (canvas_flood_fill(&app->canvas, touch.px, touch.py, app->activeColor)) {
                    set_status(app, "Area rellenada");
                } else {
                    canvas_undo(&app->canvas);
                }
            } else if (app->tool == TOOL_EYEDROPPER) {
                app->activeColor = canvas_get_pixel(&app->canvas, touch.px, touch.py);
                app->paletteIdx = -1;
                app->tool = TOOL_BRUSH;
                set_status(app, "Color capturado con gotero");
            } else {
                canvas_push_undo(&app->canvas);
                Color drawCol = (app->tool == TOOL_ERASER) ? app->canvas.bgColor : app->activeColor;
                canvas_draw_disc(&app->canvas, touch.px, touch.py, g_brushRadii[app->brushIdx], drawCol);
                app->isDrawing = true;
                app->lastTouchX = touch.px;
                app->lastTouchY = touch.py;
                app->uiDirty = true;
            }
        }
    } else if ((kHeld & KEY_TOUCH) && app->isDrawing) {
        int clampedY = (touch.py < CANVAS_H) ? touch.py : (CANVAS_H - 1);
        Color drawCol = (app->tool == TOOL_ERASER) ? app->canvas.bgColor : app->activeColor;
        canvas_draw_line(&app->canvas,
                         app->lastTouchX, app->lastTouchY,
                         touch.px, clampedY,
                         g_brushRadii[app->brushIdx], drawCol);
        app->lastTouchX = touch.px;
        app->lastTouchY = clampedY;
    } else {
        app->isDrawing = false;
    }
}

static void handle_gallery_buttons(AppState *app, u32 kDown) {
    if (kDown & (KEY_B | KEY_X)) {
        close_gallery(app);
        return;
    }
    if (app->fileCount == 0) {
        return;
    }
    if (kDown & KEY_UP) {
        app->fileSelected = (app->fileSelected - 1 + app->fileCount) % app->fileCount;
        app->uiDirty = true;
    } else if (kDown & KEY_DOWN) {
        app->fileSelected = (app->fileSelected + 1) % app->fileCount;
        app->uiDirty = true;
    } else if (kDown & KEY_A) {
        char path[160];
        snprintf(path, sizeof(path), "%s/%s", PAINTINGS_DIR, app->files[app->fileSelected]);
        canvas_push_undo(&app->canvas);
        if (bmp_load_file(&app->canvas, path)) {
            char msg[64];
            snprintf(msg, sizeof(msg), "Cargado: %s", app->files[app->fileSelected]);
            close_gallery(app);
            set_status(app, msg);
        } else {
            canvas_undo(&app->canvas);
            set_status(app, "Error al cargar BMP");
        }
    }
}

static void handle_paint_buttons(AppState *app, u32 kDown) {
    if (kDown & (KEY_LEFT | KEY_L)) {
        int next = (app->paletteIdx < 0) ? 0 : (app->paletteIdx - 1);
        select_palette_index(app, next);
        char msg[64];
        snprintf(msg, sizeof(msg), "Color: %s", g_palette[app->paletteIdx].name);
        set_status(app, msg);
    } else if (kDown & (KEY_RIGHT | KEY_R)) {
        int next = (app->paletteIdx < 0) ? 0 : (app->paletteIdx + 1);
        select_palette_index(app, next);
        char msg[64];
        snprintf(msg, sizeof(msg), "Color: %s", g_palette[app->paletteIdx].name);
        set_status(app, msg);
    } else if (kDown & (KEY_UP | KEY_ZR)) {
        if (app->brushIdx < BRUSH_SIZE_COUNT - 1) {
            app->brushIdx++;
            set_status(app, "Grosor aumentado");
        }
    } else if (kDown & (KEY_DOWN | KEY_ZL)) {
        if (app->brushIdx > 0) {
            app->brushIdx--;
            set_status(app, "Grosor reducido");
        }
    } else if (kDown & KEY_A) {
        action_save(app);
    } else if (kDown & KEY_B) {
        action_undo(app);
    } else if (kDown & KEY_X) {
        open_gallery(app);
    } else if (kDown & KEY_Y) {
        if (app->tool == TOOL_ERASER) {
            app->tool = TOOL_BRUSH;
            set_status(app, "Herramienta: Pincel");
        } else {
            app->tool = TOOL_ERASER;
            set_status(app, "Herramienta: Borrador");
        }
    } else if (kDown & KEY_SELECT) {
        action_clear(app);
    }
}

int main(int argc, char **argv) {
    (void)argc;
    (void)argv;

    /* Enable 804 MHz CPU + L2 cache on New 3DS (no-op on Old 3DS) */
    osSetSpeedupEnable(true);

    gfxInitDefault();
    consoleInit(GFX_TOP, NULL);

    AppState *app = (AppState *)calloc(1, sizeof(AppState));
    if (!app || !canvas_init(&app->canvas)) {
        printf("Error: No hay memoria suficiente.\nPulsa START para salir.\n");
        while (aptMainLoop()) {
            hidScanInput();
            if (hidKeysDown() & KEY_START) break;
            gfxFlushBuffers();
            gfxSwapBuffers();
            gspWaitForVBlank();
        }
        free(app);
        gfxExit();
        return 1;
    }

    bmp_ensure_dir();

    app->tool = TOOL_BRUSH;
    app->brushIdx = 2; /* Medium (4 px) */
    app->paletteIdx = 0; /* Black */
    app->activeColor = g_palette[0].color;
    set_status(app, "Listo para pintar!");

    while (aptMainLoop()) {
        hidScanInput();
        u32 kDown = hidKeysDown();
        u32 kHeld = hidKeysHeld();

        if (kDown & KEY_START) {
            break;
        }

        handle_touch_input(app, kDown, kHeld);

        if (app->galleryMode) {
            handle_gallery_buttons(app, kDown);
        } else {
            handle_paint_buttons(app, kDown);
        }

        if (app->uiDirty) {
            render_top_screen(app);
            app->uiDirty = false;
        }

        render_bottom_screen(app);

        gfxFlushBuffers();
        gfxSwapBuffers();
        gspWaitForVBlank();
    }

    canvas_free(&app->canvas);
    free(app);
    gfxExit();
    return 0;
}
