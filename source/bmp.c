#include "bmp.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>

static void write_u16_le(uint8_t *dst, uint16_t v) {
    dst[0] = (uint8_t)(v & 0xFF);
    dst[1] = (uint8_t)((v >> 8) & 0xFF);
}

static void write_u32_le(uint8_t *dst, uint32_t v) {
    dst[0] = (uint8_t)(v & 0xFF);
    dst[1] = (uint8_t)((v >> 8) & 0xFF);
    dst[2] = (uint8_t)((v >> 16) & 0xFF);
    dst[3] = (uint8_t)((v >> 24) & 0xFF);
}

static uint16_t read_u16_le(const uint8_t *src) {
    return (uint16_t)src[0] | ((uint16_t)src[1] << 8);
}

static uint32_t read_u32_le(const uint8_t *src) {
    return (uint32_t)src[0]
         | ((uint32_t)src[1] << 8)
         | ((uint32_t)src[2] << 16)
         | ((uint32_t)src[3] << 24);
}

static int32_t read_s32_le(const uint8_t *src) {
    return (int32_t)read_u32_le(src);
}

static int make_dir_if_missing(const char *path) {
    if (mkdir(path, 0777) == 0) {
        return 0;
    }
    if (errno == EEXIST) {
        return 0;
    }
    return -1;
}

bool bmp_ensure_dir(void) {
    if (make_dir_if_missing("sdmc:/3ds") != 0) {
        return false;
    }
    if (make_dir_if_missing(PAINTINGS_DIR) != 0) {
        return false;
    }
    return true;
}

bool bmp_save_file(const Canvas *c, const char *fullPath) {
    FILE *f = fopen(fullPath, "wb");
    if (!f) {
        return false;
    }

    uint32_t rawRowBytes = CANVAS_W * 3;
    uint32_t padBytes = (4 - (rawRowBytes % 4)) % 4;
    uint32_t rowStride = rawRowBytes + padBytes;
    uint32_t imageSize = rowStride * CANVAS_H;
    uint32_t fileSize = 54 + imageSize;

    uint8_t header[54];
    memset(header, 0, sizeof(header));

    /* BITMAPFILEHEADER */
    header[0] = 'B';
    header[1] = 'M';
    write_u32_le(&header[2], fileSize);
    write_u32_le(&header[10], 54);

    /* BITMAPINFOHEADER */
    write_u32_le(&header[14], 40);
    write_u32_le(&header[18], (uint32_t)CANVAS_W);
    write_u32_le(&header[22], (uint32_t)CANVAS_H);
    write_u16_le(&header[26], 1);
    write_u16_le(&header[28], 24);
    write_u32_le(&header[30], 0);
    write_u32_le(&header[34], imageSize);
    write_u32_le(&header[38], 2835);
    write_u32_le(&header[42], 2835);

    if (fwrite(header, 1, sizeof(header), f) != sizeof(header)) {
        fclose(f);
        return false;
    }

    const uint8_t pad[3] = {0, 0, 0};
    /* BMP stores rows bottom-to-top */
    for (int y = CANVAS_H - 1; y >= 0; y--) {
        const uint8_t *row = &c->pixels[(size_t)y * rawRowBytes];
        if (fwrite(row, 1, rawRowBytes, f) != rawRowBytes) {
            fclose(f);
            return false;
        }
        if (padBytes > 0 && fwrite(pad, 1, padBytes, f) != padBytes) {
            fclose(f);
            return false;
        }
    }

    fclose(f);
    return true;
}

bool bmp_save_next(const Canvas *c, char *outPath, size_t outPathSize) {
    if (!bmp_ensure_dir()) {
        return false;
    }

    struct stat st;
    for (int num = 1; num <= 999; num++) {
        snprintf(outPath, outPathSize, "%s/dibujo_%03d.bmp", PAINTINGS_DIR, num);
        if (stat(outPath, &st) != 0) {
            return bmp_save_file(c, outPath);
        }
    }

    return false;
}

static bool ends_with_bmp(const char *name) {
    size_t len = strlen(name);
    if (len < 4) {
        return false;
    }
    const char *ext = name + (len - 4);
    return ext[0] == '.'
        && tolower((unsigned char)ext[1]) == 'b'
        && tolower((unsigned char)ext[2]) == 'm'
        && tolower((unsigned char)ext[3]) == 'p';
}

static int cmp_names_desc(const void *a, const void *b) {
    const char *sa = (const char *)a;
    const char *sb = (const char *)b;
    return strcmp(sb, sa);
}

int bmp_list_files(char files[][BMP_MAX_NAME], int maxFiles) {
    if (!bmp_ensure_dir()) {
        return 0;
    }

    DIR *dir = opendir(PAINTINGS_DIR);
    if (!dir) {
        return 0;
    }

    int count = 0;
    struct dirent *ent;
    while ((ent = readdir(dir)) != NULL && count < maxFiles) {
        if (ent->d_name[0] == '.') {
            continue;
        }
        if (!ends_with_bmp(ent->d_name)) {
            continue;
        }
        snprintf(files[count], BMP_MAX_NAME, "%s", ent->d_name);
        count++;
    }
    closedir(dir);

    if (count > 1) {
        qsort(files, (size_t)count, BMP_MAX_NAME, cmp_names_desc);
    }
    return count;
}

bool bmp_load_file(Canvas *c, const char *fullPath) {
    FILE *f = fopen(fullPath, "rb");
    if (!f) {
        return false;
    }

    uint8_t header[54];
    if (fread(header, 1, sizeof(header), f) != sizeof(header)) {
        fclose(f);
        return false;
    }

    if (header[0] != 'B' || header[1] != 'M') {
        fclose(f);
        return false;
    }

    uint32_t dataOffset = read_u32_le(&header[10]);
    uint32_t dibSize = read_u32_le(&header[14]);
    int32_t width = read_s32_le(&header[18]);
    int32_t height = read_s32_le(&header[22]);
    uint16_t bpp = read_u16_le(&header[28]);
    uint32_t compression = read_u32_le(&header[30]);

    bool topDown = (height < 0);
    int32_t absH = topDown ? -height : height;

    if (dibSize < 40 || bpp != 24 || compression != 0 || width <= 0 || absH <= 0 || width > 2048) {
        fclose(f);
        return false;
    }

    uint32_t fileRowBytes = (uint32_t)width * 3;
    uint32_t fileRowStride = (fileRowBytes + 3u) & ~3u;
    uint8_t *rowBuf = (uint8_t *)malloc(fileRowStride);
    if (!rowBuf) {
        fclose(f);
        return false;
    }

    if (fseek(f, (long)dataOffset, SEEK_SET) != 0) {
        free(rowBuf);
        fclose(f);
        return false;
    }

    canvas_clear(c, (Color){255, 255, 255});

    int copyW = (width < CANVAS_W) ? (int)width : CANVAS_W;
    for (int rowIdx = 0; rowIdx < absH; rowIdx++) {
        if (fread(rowBuf, 1, fileRowStride, f) != fileRowStride) {
            break;
        }
        int dstY = topDown ? rowIdx : (absH - 1 - rowIdx);
        if (dstY >= 0 && dstY < CANVAS_H) {
            memcpy(&c->pixels[(size_t)dstY * CANVAS_W * 3], rowBuf, (size_t)copyW * 3);
        }
    }

    free(rowBuf);
    fclose(f);
    return true;
}
