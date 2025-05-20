/*
 * Copyright (C) 2020 BlueKitchen GmbH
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
 */

/*
 *  main.c
 *
 *  Minimal main application that initializes BTstack, prepares the example and enters BTstack's Run Loop.
 *
 *  If needed, you can create other threads. Please note that BTstack's API is not thread-safe and can only be
 *  called from BTstack timers or in response to its callbacks, e.g. packet handlers.
 */

#include <stddef.h>
#include <stdio.h>

#include "freertos/FreeRTOS.h"

#include "esp_check.h"
#include "esp_display_panel.hpp"
#include "esp_lib_utils.h"

#include "lvgl.h"
#include "lvgl_v8_port.h"

#include "btstack_port_esp32.h"
#include "btstack_run_loop.h"
#include "btstack_stdio_esp32.h"
#include "hci_dump.h"
#include "hci_dump_embedded_stdout.h"

static const char *TAG = "port_main";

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

using namespace esp_panel::drivers;
using namespace esp_panel::board;

static void board_init() {
    Board *board = new Board();
    assert(board);

    ESP_LOGI(TAG, "Initializing board");
    ESP_UTILS_CHECK_FALSE_EXIT(board->init(), "Board init failed");
#if LVGL_PORT_AVOID_TEARING_MODE
    auto lcd = board->getLCD();
    // When avoid tearing function is enabled, the frame buffer number should be set in the board driver
    lcd->configFrameBufferNumber(LVGL_PORT_DISP_BUFFER_NUM);
#if ESP_PANEL_DRIVERS_BUS_ENABLE_RGB && CONFIG_IDF_TARGET_ESP32S3
    auto lcd_bus = lcd->getBus();
    /**
     * As the anti-tearing feature typically consumes more PSRAM bandwidth, for the ESP32-S3, we need to utilize the
     * "bounce buffer" functionality to enhance the RGB data bandwidth.
     * This feature will consume `bounce_buffer_size * bytes_per_pixel * 2` of SRAM memory.
     */
    if (lcd_bus->getBasicAttributes().type == ESP_PANEL_BUS_TYPE_RGB) {
        static_cast<BusRGB *>(lcd_bus)->configRGB_BounceBufferSize(lcd->getFrameWidth() * 10);
    }
#endif
#endif
    ESP_UTILS_CHECK_FALSE_EXIT(board->begin(), "Board begin failed");

    ESP_LOGI(TAG, "Initializing LVGL");
    ESP_UTILS_CHECK_FALSE_EXIT(lvgl_port_init(board->getLCD(), board->getTouch()), "LVGL init failed");
}

extern "C" int btstack_main(int argc, const char * argv[]);
extern "C" int app_main(void);
int app_main(void){

    // optional: enable packet logger
    // hci_dump_init(hci_dump_embedded_stdout_get_instance());

#ifdef CONFIG_ESP_CONSOLE_UART
    // Enable buffered stdout
    btstack_stdio_init();
#endif

    // Configure BTstack for ESP32 VHCI Controller
    btstack_init();

    board_init();

//    demo_show_splash_screen();
    lv_example_get_started_1();

    // make sure the display is seen
    vTaskDelay(1000 / portTICK_PERIOD_MS);

    // Setup example
    btstack_main(0, NULL);

    // Enter run loop (forever)
    btstack_run_loop_execute();

    return 0;
}
