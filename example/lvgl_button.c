/*
 * Copyright (C) 2025 BlueKitchen GmbH
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 *
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 * 3. Neither the name of the copyright holders nor the names of
 *    contributors may be used to endorse or promote products derived
 *    from this software without specific prior written permission.
 * 4. Any redistribution, use, or modification is done solely for
 *    personal benefit and not for any commercial purpose or for
 *    monetary gain.
 *
 * THIS SOFTWARE IS PROVIDED BY BLUEKITCHEN GMBH AND CONTRIBUTORS
 * ``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS
 * FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL BLUEKITCHEN
 * GMBH OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT,
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING,
 * BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS
 * OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED
 * AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
 * OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF
 * THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
 * SUCH DAMAGE.
 *
 * Please inquire about commercial licensing options at 
 * contact@bluekitchen-gmbh.com
 *
 */

#define BTSTACK_FILE__ "lgvl_button.c"

#include "freertos/FreeRTOS.h"

#include "btstack.h"

#include "lvgl_port.h"

#include <stdio.h>
#include <stdint.h>

LV_IMG_DECLARE(bk_logo_square);

static lv_obj_t * bk_logo;
static lv_obj_t * label;

static void demo_update_text(const char * text){

    printf("Demo Update Text: %s\n", text);

    // remove splash if shown
    if (bk_logo != NULL) {
        lv_obj_del(bk_logo);
        bk_logo = NULL;

        label = lv_label_create(lv_scr_act());
        lv_obj_set_style_text_color(label, lv_color_hex(0x000000), LV_PART_MAIN);
        // lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);     /*Break the long lines*/
        lv_obj_set_width(label, 330);
        lv_obj_align(label, LV_ALIGN_CENTER, 0, 0);

        static lv_style_t style;
        lv_style_init(&style);
        lv_style_set_text_align(&style, LV_TEXT_ALIGN_CENTER);
        lv_obj_add_style(label, &style, 0);
    }

    // set new text
    lv_label_set_text(label, text);
}

static void demo_show_splash_screen(void) {
    bk_logo = lv_img_create(lv_scr_act());
    lv_img_set_src(bk_logo, &bk_logo_square);
    lv_obj_align(bk_logo, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(lv_scr_act(), lv_color_hex(0xffffff), LV_PART_MAIN);
}

static void btn_event_cb(lv_event_t * e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t * btn = lv_event_get_target(e);
    if(code == LV_EVENT_CLICKED) {
        static uint8_t cnt = 0;
        cnt++;

        /*Get the first child of the button which is the label and change its text*/
        lv_obj_t * label = lv_obj_get_child(btn, 0);
        lv_label_set_text_fmt(label, "Button: %d", cnt);
    }
}

/**
 * Create a button with a label and react on click event.
 */
static void lv_example_get_started_1(void)
{
    lv_obj_t * btn = lv_btn_create(lv_scr_act());     /*Add a button the current screen*/
    lv_obj_set_pos(btn, 180-120, 180-50);                            /*Set its position*/
    lv_obj_set_size(btn, 120, 50);                          /*Set its size*/
    lv_obj_add_event_cb(btn, btn_event_cb, LV_EVENT_ALL, NULL);           /*Assign a callback to the button*/

    lv_obj_t * label = lv_label_create(btn);          /*Add a label to the button*/
    lv_label_set_text(label, "Button");                     /*Set the labels text*/
    lv_obj_center(label);
}


int btstack_main(int argc, const char * argv[]);
int btstack_main(int argc, const char * argv[]){

    lvgl_port_board_init();

    //    demo_show_splash_screen();
    lv_example_get_started_1();

    // make sure the display is seen
    vTaskDelay(1000 / portTICK_PERIOD_MS);
    return 0;
}
