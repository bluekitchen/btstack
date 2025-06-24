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
#ifndef _BOARD_ESPRISSIF_ESP32_F4_FUNCTION_EV_BOARD_H_
#define _BOARD_ESPRESSIF_ESP32_P4_FUNCTION_EV_BOARD_H_

#include "driver/gpio.h"

#define BTSTACK_AUDIO_I2S_NUM  (I2S_NUM_0)
#define BTSTACK_AUDIO_I2S_OUT  (GPIO_NUM_9)
#define BTSTACK_AUDIO_I2S_WS   (GPIO_NUM_10)
#define BTSTACK_AUDIO_I2S_IN   (GPIO_NUM_11)
#define BTSTACK_AUDIO_I2S_BCK  (GPIO_NUM_12)
#define BTSTACK_AUDIO_I2S_MCLK (GPIO_NUM_13)

#define BSP_I2C_NUM           (I2C_NUM_0)
#define BSP_I2C_SDA           (GPIO_NUM_7)
#define BSP_I2C_SCL           (GPIO_NUM_8)
#define BSP_POWER_AMP_IO      (GPIO_NUM_53)

#endif // _BOARD_ESPRESSIF_ESP32_P4_FUNCTION_EV_BOARD_H_
