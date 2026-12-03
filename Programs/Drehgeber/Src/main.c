/**
 ******************************************************************************
 * @file    main.c
 * @author  Franz Korf
 * @brief   Kleines Testprogramm fuer neu erstelle Fonts.
 ******************************************************************************
 */
/* Includes ------------------------------------------------------------------*/

#include "LCD_GUI.h"
#include "LCD_Touch.h"
#include "init.h"
#include "lcd.h"
#include "stm32f429xx.h"
#include "stm32f4xx_hal.h"
#include "phase.h"
#include "mathe.h"
#include "timer.h"
#include <stdint.h>
#include <stm32f4xx_hal.h>
#include "output.h"

//eingang GPraw_moder0/PF_0 GPraw_moder1/PF_1
#define MODER_MASK_6 64 //selektiert in auf S6
#define MODER_MASK_PH 3 //selektiert in auf 0-1
#define FLIP_MASK 0xFF //flippt das Ergebnis, da Eingänge bei logisch null auf high und andersherum
#define GPIOE_MASK 0x00FF
#define RESET_SHIFT 6 //shift um auf Reset zu prüfen
#define PHASE_ERROR 4 //s. phase.c Zustand 4 = Error
#define GPIOD_RES_MASK 0xFFFF000

#define TICKS_PER_US 90 //aktuelle Einstellung TIM2 = 90MHZ
#define INTERVAL       (TICKS_PER_US * 1000 * 300)
#define GPIOE_ERROR 32
 //update nach 300 ms

static Phase old;
//static uint8_t update_now = 0;

//init ausgelagert um das ganze System bei reset neuzustarten.
void init(){
   init_output(); 
   reset_counter(); // counter resetten
   initTimer(); //Zusatz hier: Timer wird neu initialisiert

   uint8_t raw_moder = GPIOF->IDR; //einlesen neuer Phase
   uint32_t time = TIM2->CNT; //einlesen neuer Zeit
   old = get_phase(((raw_moder ^ FLIP_MASK) & MODER_MASK_PH), time);
   update_output(1, old);
}

//void TIM2_IRQHandler(void){
   //TIM2->SR = ~TIM_SR_UIF;
   //arr_overflow = arr_overflow + 1;
   //update_now = 1;
//}

int main(void) {
   initITSboard();
   GUI_init(DEFAULT_BRIGHTNESS); 
   init();
   uint32_t last_update = 0;
   while (1) {
      GPIOE->BSRR |= 1;
      //relevante Daten einlesen: GPIOF register + Zeit
      uint32_t time = TIM2->CNT;
      uint8_t raw_moder = GPIOF->IDR;
      //Phase ermitteln
      uint8_t flip_moder = raw_moder ^ FLIP_MASK;
      Phase now = get_phase((flip_moder & MODER_MASK_PH), time);
      //phasenwechsel ermitteln
      int raw_phase_switch = phase_switch(now, old);
      if(!raw_phase_switch){
         //bei Fehler:
         now.val = PHASE_ERROR;
         GPIOE->BSRR = GPIOD_RES_MASK;
         GPIOE->BSRR = (GPIOE_ERROR & GPIOE_MASK);
      } else {
         //Counter updaten
         int counter = update_counter(raw_phase_switch, &now);
         //ausgabe updaten
         if(((time - last_update >= INTERVAL) && (now.count != old.count)) ||
            ((time - last_update >= 5 * INTERVAL))) {//wenn hier übersprungen wird bis time problem evtl.
         //if((GPIOF->IDR  ^ FLIP_MASK) & MODER_MASK_6){
         //if(update_now){

            update_output(counter, now);
            last_update = time;

            //update_now = 0;
         }
         inc_update_lcd();
      }
      //aktuelle Phase wird zur vergangenen für nächste iteration des Loops
      old = now; //speicherzug. 1
      //Verarbeitung mit S6 abfragen
      if((flip_moder & MODER_MASK_6) >> RESET_SHIFT){
         init();
      }
      GPIOE->BSRR |= 1<<16;
   }
}

// EOF
