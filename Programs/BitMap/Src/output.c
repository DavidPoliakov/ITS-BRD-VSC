/**
 ******************************************************************************
 * @file    output.c 
 * @brief   macht den Output
 **/

#include "LCD_GUI.h"
#include "LCD_Touch.h"
#include "LCD_general.h"
#include "error.h"
#include "errorhandler.h" /* EOK */
#include "fileHeader.h"   /* input_file_header */
#include "fontsFLASH.h"
#include "init.h"
#include "input.h"        /* ask_transport, init_input */
#include "lcd.h"
#include "usb_clock_config.h"
#include <stdint.h>
#include <timer.h>
#include "BMP_types.h"
#include "fileHeader.h"
#include "LCD_general.h"


#define PALETTE_OFFSET 14
#define BLUE_SHIFT 3
#define GREEN_SHIFT 3
#define GREEN_CUTOFF 0xFC
#define RED_SHIFT 8
#define RED_CUTOFF 0xF8
#define BYTE_LENGTH 255
#define MAX_Y 320
#define MAX_X 480
#define MAX_PALETTE_SIZE 256
#define MAX_COMP 5

static uint16_t palette[MAX_PALETTE_SIZE];
static uint32_t palette_real_size = 0;
static uint16_t line[MAX_X];
Coordinate crd;
static uint16_t to_compress_lines[MAX_X*MAX_COMP][MAX_COMP];


uint16_t get_16t_color(RGBQUAD raw_color){
  return ((raw_color.rgbRed & RED_CUTOFF) << RED_SHIFT) | 
  ((raw_color.rgbGreen & GREEN_CUTOFF) << GREEN_SHIFT) | (raw_color.rgbBlue >> BLUE_SHIFT);
}

int create_palette(BITMAPINFOHEADER *info_hdr){
    RGBQUAD raw_color;
    palette_real_size = (uint16_t)info_hdr->biClrUsed;
    if(palette_real_size == 0){
        palette_real_size = MAX_PALETTE_SIZE;
    } 
    for(uint32_t i = 0; i < palette_real_size; i++){
        read_file((char *)&raw_color, (unsigned int) sizeof(raw_color), 1);
        palette[i] = get_16t_color(raw_color);
    }
    return EOK;
}

uint16_t get_color(int palette_index){
    return palette[palette_index];
}

int is_rle8(BITMAPINFOHEADER *info_hdr){
    if((info_hdr->biBitCount != 8) || (info_hdr->biCompression != 1)){
        return 0;
    }
    return 1;
}

int draw_color(uint16_t color, int rep, Coordinate *crd){
    int len = 0;
    while(len < rep){
        GUI_drawPoint(*crd, color, DOT_PIXEL_1X1, DOT_FILL_AROUND);
        len++;
        crd->x += 1;
    }
    return len;  
}

int draw_rle8_bmp(BITMAPINFOHEADER *info_hdr){
    int width = MAX_X < info_hdr->biWidth ? MAX_X : info_hdr->biWidth;
    int height = MAX_Y < info_hdr->biHeight ? MAX_Y : info_hdr->biHeight;
    for(int current_height = 0; current_height < height; current_height++){
        int current_width = 0;
        crd.y = current_height;
        crd.x = current_width;
        while(current_width < width){
            int rep = nxt_chr();
            if(rep != 0){
                uint16_t color = get_color(nxt_chr());
                current_width += draw_color(color, rep, &crd);
            }
        }
        crd.x = 0;
    }
    crd.y = 0;
    return 1;
}

void write_line(int width, uint16_t *line){
    int current_width = 0;
    while(current_width < width){
        int rep = nxt_chr();
        uint16_t color = get_color(nxt_chr());
        while(rep-- > 0){
            line[current_width++] = color;
        }
    }
}

void draw_rle8_bmp_fast(int width, int height){
    for(int current_height = 0; current_height < height; current_height++){
        int current_width = 0;
        crd.y = current_height;
        crd.x = current_width;
        write_line(width, line);
        GUI_WriteLine(crd, width, line);
        crd.x = 0;
    }
    crd.y = 0;
}

uint16_t mean_color(int comp, int x_pos){
    int sum = 0;
    for(int i = 0; i < comp; i++){
        for(int j = 0; j < comp; j++){
            sum += to_compress_lines[(x_pos*comp) + i][j];
        }
    }
    return (uint16_t) (sum/(comp*comp));
    
}


void draw_rle8_comp(BITMAPINFOHEADER *info_hdr){
    //bildbreite / höhe holen
    int width = info_hdr->biWidth;
    int height = info_hdr->biHeight;
    //wenn breite und höhe kleiner als Bildschirm sind kann normal verfahren werden
    if(width < MAX_X && height < MAX_Y){
        draw_rle8_bmp_fast(width, height);
    } else {
        //sonst: compression herausfinden:
        int x_comp = width / MAX_X;
        int y_comp = height / MAX_Y;
        //wir nehmen die größere der beiden um verzerrungen zu vermeiden:
        int comp = y_comp > x_comp ? y_comp : x_comp;
        //falls compression größer als MAX_COMP wird MAX_COMP = 5 als compression gesetzt.
        //der rest des Bildes wird abgeschnitten.
        comp = comp > MAX_COMP ? MAX_COMP : comp;
        //Da wir entweder über den gesamten Bildschirm oder über height/comp, bzw. width/comp iterieren,
        //setzen wir height und width neu, da wir aber width noch brauchen um nixht das 
        //eol byte auszulesen(buganfällig) deklarieren wir neues width mit comp_width
        height = height > comp*MAX_Y ? MAX_Y : height/comp;
        int comp_width = width > comp*MAX_X ? MAX_X : width/comp;
        for(int y_pos = 0; y_pos < height; y_pos++){
            //zunächst füllen wir die relevanten Zeilen, die compressed werden müssen:
            //y_comp iteriert über die Höhe des comp * width großen Array-Arrays.
            for(int y_comp = 0; y_comp < comp; y_comp++){
                int current_width = 0;
                //wir iterieren hier entweder über comp*width oder comp*MAX_X (s.o)
                while(current_width < comp*comp_width){
                    int rep = nxt_chr();
                    uint16_t color = get_color(nxt_chr());
                    while(rep-- > 0){
                        to_compress_lines[current_width++][y_comp] = color;
                    }   
                }
                //Um nicht in der nächsten iteration das ende der letzten Zeile zu lesen, 
                //falls wir das bild auf der x-achse abschneiden,
                //müssen wir diese noch "aufbrauchen", ohne dabei auf das eol byte zurückzugreifen
                //s.o. deswegen gehen wir bis width des Bildes, da dies genau vor dem eol byte stoppt.
                while(current_width++ < width){
                    nxt_chr();
                }
            }
            //jetzt erfolgt die eigentliche Compression, dafür iterieren wir über die auszugebende Breite
            // (die in comp_width ja schon berechnet wurde).
            //dazu muss zunächst der aktuelle stand wieder auf 0 gesetzt werden. 
            int current_width = 0;
            while(current_width < comp_width){
                line[current_width] = mean_color(comp, current_width);
                current_width++;
            }
            crd.y = y_pos;
            crd.x = 0;
            GUI_WriteLine(crd, comp_width*comp, line);
        }
    }
}
