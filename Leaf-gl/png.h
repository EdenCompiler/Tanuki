#ifndef LEAF_PNG_H
#define LEAF_PNG_H
#include <stdint.h>
#include <stdbool.h>
/* RGBA pixels in OpenGL bottom-up order. */
bool leaf_png_write(const char *path,const uint8_t *rgba,int width,int height);
#endif
