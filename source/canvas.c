#include "canvas.h"

#include <stdlib.h>
#include <string.h>

#define CANVAS_BYTE_SIZE (CANVAS_W * CANVAS_H * 3)

const PaletteEntry g_palette[PALETTE_SIZE] = {
    {"Negro",      {  0,   0,   0}},
    {"Gris osc.",  { 90,  90,  90}},
    {"Gris claro", {185, 185, 185}},
    {"Blanco",     {255, 255, 255}},
    {"Rojo",       {220,  40,  40}},
    {"Naranja",    {245, 130,  32}},
    {"Amarillo",   {250, 215,  35}},
    {"Lima",       {140, 215,  45}},
    {"Verde",      { 30, 155,  70}},
    {"Cian",       { 35, 195, 210}},
    {"Azul",       { 35,  95, 225}},
    {"Indigo",     { 75,  50, 165}},
    {"Morado",     {145,  55, 195}},
    {"Magenta",    {230,  65, 155}},
    {"Marron",     {130,  75,  35}},
    {"Piel",       {245, 195, 155}}
};

const int g_brushRadii[BRUSH_SIZE_COUNT] = {1, 2, 4, 7, 11};

static inline bool colors_equal(Color a, Color b) {
    return a.r == b.r && a.g == b.g && a.b == b.b;
}

bool canvas_init(Canvas *c) {
    memset(c, 0, sizeof(*c));
    c->bgColor = (Color){255, 255, 255};

    c->pixels = (uint8_t *)malloc(CANVAS_BYTE_SIZE);
    if (!c->pixels) {
        return false;
    }

    for (int i = 0; i < MAX_UNDO; i++) {
        c->undoRing[i] = (uint8_t *)malloc(CANVAS_BYTE_SIZE);
        if (!c->undoRing[i]) {
            canvas_free(c);
            return false;
        }
    }

    canvas_clear(c, c->bgColor);
    return true;
}

void canvas_free(Canvas *c) {
    if (c->pixels) {
        free(c->pixels);
        c->pixels = NULL;
    }
    for (int i = 0; i < MAX_UNDO; i++) {
        if (c->undoRing[i]) {
            free(c->undoRing[i]);
            c->undoRing[i] = NULL;
        }
    }
    c->undoTop = 0;
    c->undoCount = 0;
}

void canvas_clear(Canvas *c, Color bg) {
    c->bgColor = bg;
    for (int i = 0; i < CANVAS_W * CANVAS_H; i++) {
        int idx = i * 3;
        c->pixels[idx + 0] = bg.b;
        c->pixels[idx + 1] = bg.g;
        c->pixels[idx + 2] = bg.r;
    }
}

void canvas_set_pixel(Canvas *c, int x, int y, Color col) {
    if (x < 0 || x >= CANVAS_W || y < 0 || y >= CANVAS_H) {
        return;
    }
    int idx = (y * CANVAS_W + x) * 3;
    c->pixels[idx + 0] = col.b;
    c->pixels[idx + 1] = col.g;
    c->pixels[idx + 2] = col.r;
}

Color canvas_get_pixel(const Canvas *c, int x, int y) {
    if (x < 0 || x >= CANVAS_W || y < 0 || y >= CANVAS_H) {
        return (Color){255, 255, 255};
    }
    int idx = (y * CANVAS_W + x) * 3;
    Color col = {
        c->pixels[idx + 2],
        c->pixels[idx + 1],
        c->pixels[idx + 0]
    };
    return col;
}

void canvas_draw_disc(Canvas *c, int cx, int cy, int radius, Color col) {
    if (radius <= 1) {
        canvas_set_pixel(c, cx, cy, col);
        return;
    }
    int r = radius - 1;
    int r2 = r * r;
    for (int dy = -r; dy <= r; dy++) {
        int py = cy + dy;
        if (py < 0 || py >= CANVAS_H) {
            continue;
        }
        for (int dx = -r; dx <= r; dx++) {
            if (dx * dx + dy * dy <= r2) {
                int px = cx + dx;
                if (px >= 0 && px < CANVAS_W) {
                    int idx = (py * CANVAS_W + px) * 3;
                    c->pixels[idx + 0] = col.b;
                    c->pixels[idx + 1] = col.g;
                    c->pixels[idx + 2] = col.r;
                }
            }
        }
    }
}

void canvas_draw_line(Canvas *c, int x0, int y0, int x1, int y1, int radius, Color col) {
    int dx = abs(x1 - x0);
    int sx = (x0 < x1) ? 1 : -1;
    int dy = -abs(y1 - y0);
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx + dy;

    while (true) {
        canvas_draw_disc(c, x0, y0, radius, col);
        if (x0 == x1 && y0 == y1) {
            break;
        }
        int e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

bool canvas_flood_fill(Canvas *c, int startX, int startY, Color replacement) {
    if (startX < 0 || startX >= CANVAS_W || startY < 0 || startY >= CANVAS_H) {
        return false;
    }

    Color target = canvas_get_pixel(c, startX, startY);
    if (colors_equal(target, replacement)) {
        return false;
    }

    /* Heap-allocated BFS queue + visited bitmap to avoid stack overflow on 3DS */
    int total = CANVAS_W * CANVAS_H;
    uint32_t *queue = (uint32_t *)malloc((size_t)total * sizeof(uint32_t));
    if (!queue) {
        return false;
    }

    int head = 0;
    int tail = 0;

    canvas_set_pixel(c, startX, startY, replacement);
    queue[tail++] = (uint32_t)(startY * CANVAS_W + startX);

    while (head < tail) {
        uint32_t pos = queue[head++];
        int x = (int)(pos % CANVAS_W);
        int y = (int)(pos / CANVAS_W);

        const int nx[4] = {x - 1, x + 1, x, x};
        const int ny[4] = {y, y, y - 1, y + 1};

        for (int i = 0; i < 4; i++) {
            int cx = nx[i];
            int cy = ny[i];
            if (cx < 0 || cx >= CANVAS_W || cy < 0 || cy >= CANVAS_H) {
                continue;
            }
            if (colors_equal(canvas_get_pixel(c, cx, cy), target)) {
                canvas_set_pixel(c, cx, cy, replacement);
                queue[tail++] = (uint32_t)(cy * CANVAS_W + cx);
            }
        }
    }

    free(queue);
    return true;
}

void canvas_push_undo(Canvas *c) {
    memcpy(c->undoRing[c->undoTop], c->pixels, CANVAS_BYTE_SIZE);
    c->undoTop = (c->undoTop + 1) % MAX_UNDO;
    if (c->undoCount < MAX_UNDO) {
        c->undoCount++;
    }
}

bool canvas_undo(Canvas *c) {
    if (c->undoCount <= 0) {
        return false;
    }
    c->undoTop = (c->undoTop - 1 + MAX_UNDO) % MAX_UNDO;
    c->undoCount--;
    memcpy(c->pixels, c->undoRing[c->undoTop], CANVAS_BYTE_SIZE);
    return true;
}
