#ifndef BMP_H
#define BMP_H

#include "canvas.h"

#include <stdbool.h>
#include <stddef.h>

#define PAINTINGS_DIR "sdmc:/3ds/paintings"
#define BMP_MAX_FILES 64
#define BMP_MAX_NAME  64

bool bmp_ensure_dir(void);
bool bmp_save_file(const Canvas *c, const char *fullPath);
bool bmp_save_next(const Canvas *c, char *outPath, size_t outPathSize);
int  bmp_list_files(char files[][BMP_MAX_NAME], int maxFiles);
bool bmp_load_file(Canvas *c, const char *fullPath);

#endif /* BMP_H */
