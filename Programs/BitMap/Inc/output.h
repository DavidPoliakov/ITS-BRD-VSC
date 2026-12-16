#include <stdint.h>
#include <timer.h>
#include "BMP_types.h"

#ifndef OUTPUT_H
#define OUTPUT_H

#ifndef MAX_COMP
#define MAX_COMP 5
#endif

uint16_t get_16t_color(RGBQUAD raw_color);

int draw_rle8_bmp(BITMAPINFOHEADER *info_hdr);

int is_rle8(BITMAPINFOHEADER *info_hdr);

int create_palette(BITMAPINFOHEADER *info_hdr);

uint16_t get_color(int palette_index);

int write_line_help(uint16_t *line, int rep, int current_width);

int write_line(uint16_t *line, int max_x);

int draw_rle8_bmp_fast(BITMAPINFOHEADER *info_hdr);

uint16_t mean_color(uint16_t to_compress[][MAX_COMP], int compression, int x_pos);

void draw_rle8_comp(BITMAPINFOHEADER *info_hdr);

#endif