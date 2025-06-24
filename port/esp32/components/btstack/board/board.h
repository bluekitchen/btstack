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
#ifndef _BOARD_H_
#define _BOARD_H_

#include "sdkconfig.h"

#if !defined __has_include
# error __has_include required
#endif

#if defined(CONFIG_BOARD_ESPRESSIF_LYRAT_V4_3)
# include "BOARD_ESPRESSIF_LYRAT_V4_3.h"
#elif defined(CONFIG_BOARD_ESPRESSIF_ESP32_S3_KORVO_2)
# include "BOARD_ESPRESSIF_ESP32_S3_KORVO_2.h"
#elif defined(CONFIG_BOARD_GENERIC_ESP32_2432S028R)
# include "BOARD_GENERIC_ESP32_2432S028R.h"
#elif defined(CONFIG_BOARD_WAVESHARE_ESP32_S3_TOUCH_LCD_1_85C)
# include "BOARD_WAVESHARE_ESP32_S3_TOUCH_LCD_1_85C.h"
#elif defined(CONFIG_BOARD_ESPRESSIF_ESP32_P4_FUNCTION_EV_BOARD)
# include "BOARD_ESPRESSIF_ESP32_P4_FUNCTION_EV_BOARD.h"
#elif defined(CONFIG_BOARD_CUSTOM)
# include "board_custom.h"
#else
#error "No I2S configuration, if you don't use BTstack I2S audio please disable BTSTACK_AUDIO in Components->BTstack Configuration"
#endif

esp_err_t bsp_i2c_init(void);
esp_err_t bsp_i2c_deinit(void);

#if __has_include ("esp_codec_dev.h")
#include "esp_codec_dev.h"

esp_codec_dev_handle_t bsp_audio_codec_microphone_init();
esp_codec_dev_handle_t bsp_audio_codec_speaker_init();
#endif

#endif // _BOARD_H_
