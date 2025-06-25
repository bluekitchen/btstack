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

#define BTSTACK_FILE__ "demo.c"

#include "demo.h"
#include "lvgl_port.h"

#include <stdio.h>

LV_IMG_DECLARE(bk_logo_square);

static lv_obj_t * bk_logo;
static lv_obj_t * label;

void demo_splash_screen_show(void) {
    bk_logo = lv_img_create(lv_scr_act());
    lv_img_set_src(bk_logo, &bk_logo_square);
    lv_obj_align(bk_logo, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(lv_scr_act(), lv_color_hex(0xffffff), LV_PART_MAIN);
}
void demo_splash_screen_hide(void) {
    if (bk_logo != NULL) {
        lv_obj_del(bk_logo);
        bk_logo = NULL;
    }
}

void demo_text_update(const char * text){

    printf("Demo Update Text: %s\n", text);

    // remove splash if shown
    if (bk_logo != NULL) {
        demo_splash_screen_hide();

        // show text label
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
