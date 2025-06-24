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
#include "esp_err.h"
#include "esp_log.h"
#include "esp_check.h"

#include "esp_codec_dev.h"
#include "esp_codec_dev_defaults.h"

#define USE_IDF_I2C_MASTERx

#if defined(USE_IDF_I2C_MASTER)
#include "driver/i2c_master.h"
static i2c_master_bus_handle_t i2c_bus_handle;
#else
#include "driver/i2c.h"
#endif

#include "BOARD_ESPRESSIF_ESP32_P4_FUNCTION_EV_BOARD.h"

static const char *TAG = "BSP";

static bool i2c_initialized = false;
extern bool i2c_used();
esp_err_t bsp_i2c_init(void)
{
    /* I2C was initialized before */
    if (i2c_initialized||i2c_used()) {
        return ESP_OK;
    }
#if defined(USE_IDF_I2C_MASTER)
    i2c_master_bus_config_t i2c_bus_conf = {
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .sda_io_num = BSP_I2C_SDA,
        .scl_io_num = BSP_I2C_SCL,
        .i2c_port = BSP_I2C_NUM,
        .flags.enable_internal_pullup = true,
    };
    ESP_RETURN_ON_ERROR(i2c_new_master_bus(&i2c_bus_conf, &i2c_bus_handle), TAG, "failed to create i2c bus!");

    i2c_initialized = true;

    return ESP_OK;
#else
    i2c_port_t port = BSP_I2C_NUM;
    i2c_config_t i2c_cfg = {
        .mode = I2C_MODE_MASTER,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = 100000,
    };
    i2c_cfg.sda_io_num = BSP_I2C_SDA;
    i2c_cfg.scl_io_num = BSP_I2C_SCL;
    ESP_RETURN_ON_ERROR(i2c_param_config(port, &i2c_cfg), TAG, "failed to test i2c params!");
    ESP_RETURN_ON_ERROR(i2c_driver_install(port, i2c_cfg.mode, 0, 0, 0), TAG, "failed to install i2c driver!");
    i2c_initialized = true;
    return ESP_OK;
#endif
}

esp_err_t bsp_i2c_deinit(void)
{
#if defined(USE_IDF_I2C_MASTER)
    ESP_RETURN_ON_ERROR(i2c_del_master_bus(i2c_bus_handle), TAG, "failed to delete i2c bus!");
    i2c_initialized = false;
    return ESP_OK;
#else
    return i2c_driver_delete(BSP_I2C_NUM);
#endif
}


static int data_if_open(const audio_codec_data_if_t *h, void *data_cfg, int cfg_size) { /*!< Open data interface */
    return ESP_OK;
}

static bool data_if_is_open(const audio_codec_data_if_t *h) { /*!< Check whether data interface is opened */
    return true;
}

static int data_if_enable(const audio_codec_data_if_t *h,
                esp_codec_dev_type_t dev_type,
                bool enable) {  /*!< Enable input or output channel */
    return ESP_OK;
}

static int data_if_set_fmt(const audio_codec_data_if_t *h,
                esp_codec_dev_type_t dev_type,
                esp_codec_dev_sample_info_t *fs) {                       /*!< Set audio format to data interface */
    return ESP_OK;
}

static int data_if_read(const audio_codec_data_if_t *h, uint8_t *data, int size) {
    return ESP_OK;
}

static int data_if_write(const audio_codec_data_if_t *h, uint8_t *data, int size) {
    return ESP_OK;
}

static int data_if_close(const audio_codec_data_if_t *h) {                          /*!< Close data interface */
    return ESP_OK;
}

static audio_codec_data_if_t i2s_data_interface = {
        .open = data_if_open,
        .is_open = data_if_is_open,
        .enable = data_if_enable,
        .set_fmt = data_if_set_fmt,
        .read = data_if_read,
        .write = data_if_write,
        .close = data_if_close,
};

esp_codec_dev_handle_t bsp_audio_codec_speaker_init(void)
{
//    if (i2s_data_if == NULL) {
//        /* Initilize I2C */
//        ESP_ERROR_CHECK(bsp_i2c_init());
//        /* Configure I2S peripheral and Power Amplifier */
//        ESP_ERROR_CHECK(bsp_audio_init(NULL));
//    }
//    assert(i2s_data_if);

    const audio_codec_gpio_if_t *gpio_if = audio_codec_new_gpio();

    audio_codec_i2c_cfg_t i2c_cfg = {
        .port = BSP_I2C_NUM,
        .addr = ES8311_CODEC_DEFAULT_ADDR,
#if defined(USE_IDF_I2C_MASTER)
        .bus_handle = i2c_bus_handle,
#endif
    };
    const audio_codec_ctrl_if_t *i2c_ctrl_if = audio_codec_new_i2c_ctrl(&i2c_cfg);
    assert(i2c_ctrl_if);

    esp_codec_dev_hw_gain_t gain = {
        .pa_voltage = 5.0,
        .codec_dac_voltage = 3.3,
    };

    es8311_codec_cfg_t es8311_cfg = {
        .ctrl_if = i2c_ctrl_if,
        .gpio_if = gpio_if,
        .codec_mode = ESP_CODEC_DEV_TYPE_OUT,
        .pa_pin = BSP_POWER_AMP_IO,
        .pa_reverted = false,
        .master_mode = false,
        .use_mclk = true,
        .digital_mic = false,
        .invert_mclk = false,
        .invert_sclk = false,
        .hw_gain = gain,
    };
    const audio_codec_if_t *es8311_dev = es8311_codec_new(&es8311_cfg);
    assert(es8311_dev);

    esp_codec_dev_cfg_t codec_dev_cfg = {
        .dev_type = ESP_CODEC_DEV_TYPE_IN_OUT,
        .codec_if = es8311_dev,
        .data_if = &i2s_data_interface,
    };
    return esp_codec_dev_new(&codec_dev_cfg);
}

esp_codec_dev_handle_t bsp_audio_codec_microphone_init(void)
{
//    if (i2s_data_if == NULL) {
//        /* Initilize I2C */
//        ESP_ERROR_CHECK(bsp_i2c_init());
//        /* Configure I2S peripheral and Power Amplifier */
//        ESP_ERROR_CHECK(bsp_audio_init(NULL));
//    }
//    assert(i2s_data_if);

    const audio_codec_gpio_if_t *gpio_if = audio_codec_new_gpio();

    audio_codec_i2c_cfg_t i2c_cfg = {
        .port = BSP_I2C_NUM,
        .addr = ES8311_CODEC_DEFAULT_ADDR,
#if defined(USE_IDF_I2C_MASTER)
        .bus_handle = i2c_bus_handle,
#endif
    };
    const audio_codec_ctrl_if_t *i2c_ctrl_if = audio_codec_new_i2c_ctrl(&i2c_cfg);
    assert(i2c_ctrl_if);

    esp_codec_dev_hw_gain_t gain = {
        .pa_voltage = 5.0,
        .codec_dac_voltage = 3.3,
    };

    es8311_codec_cfg_t es8311_cfg = {
        .ctrl_if = i2c_ctrl_if,
        .gpio_if = gpio_if,
        .codec_mode = ESP_CODEC_DEV_WORK_MODE_BOTH,
        .pa_pin = BSP_POWER_AMP_IO,
        .pa_reverted = false,
        .master_mode = false,
        .use_mclk = true,
        .digital_mic = false,
        .invert_mclk = false,
        .invert_sclk = false,
        .hw_gain = gain,
    };

    const audio_codec_if_t *es8311_dev = es8311_codec_new(&es8311_cfg);
    assert(es8311_dev);

    esp_codec_dev_cfg_t codec_es8311_dev_cfg = {
        .dev_type = ESP_CODEC_DEV_TYPE_IN,
        .codec_if = es8311_dev,
        .data_if = &i2s_data_interface,
    };
    return esp_codec_dev_new(&codec_es8311_dev_cfg);
}
