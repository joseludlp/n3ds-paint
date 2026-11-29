#ifndef N3DS_CANVAS_H
#define N3DS_CANVAS_H

#include <stdbool.h>
#include <stdint.h>

#define SCREEN_BOTTOM_W 320
#define SCREEN_BOTTOM_H 240

#define CANVAS_W 320
#define CANVAS_H 208
#define TOOLBAR_Y 208
#define TOOLBAR_H 32

#define PALETTE_SIZE 16
#define BRUSH_SIZE_COUNT 5
#define MAX_UNDO 10

typedef struct {
    uint8_t r;
    uint8_t g;
    uint8_t b;
} Color;

typedef enum {
    TOOL_BRUSH = 0,
    TOOL_ERASER,
    TOOL_FILL,
    TOOL_EYEDROPPER,
    TOOL_COUNT
} ToolType;

typedef struct {
    const char *name;
    Color color;
} PaletteEntry;

typedef struct {
    /* BGR888 row-major canvas: (y * CANVAS_W + x) * 3 */
    uint8_t *pixels;
    uint8_t *undoRing[MAX_UNDO];
    int undoTop;
    int undoCount;
    Color bgColor;
} Canvas;

extern const PaletteEntry g_palette[PALETTE_SIZE];
extern const int g_brushRadii[BRUSH_SIZE_COUNT];

bool canvas_init(Canvas *c);
void canvas_free(Canvas *c);

void canvas_clear(Canvas *c, Color bg);
void canvas_set_pixel(Canvas *c, int x, int y, Color col);
Color canvas_get_pixel(const Canvas *c, int x, int y);

void canvas_draw_disc(Canvas *c, int cx, int cy, int radius, Color col);
void canvas_draw_line(Canvas *c, int x0, int y0, int x1, int y1, int radius, Color col);
bool canvas_flood_fill(Canvas *c, int startX, int startY, Color replacement);

void canvas_push_undo(Canvas *c);
bool canvas_undo(Canvas *c);

#endif /* N3DS_CANVAS_H */
