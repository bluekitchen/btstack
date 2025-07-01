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

#include <stdbool.h>
#include "board.h"
#include "esp_log.h"
#include "esp_check.h"

#if defined(USE_IDF_I2C_MASTER)
i2c_master_bus_handle_t i2c_bus_handle;
#endif

static const char *TAG = "I2C_BUS";

bool __attribute__((weak)) bsp_codec_i2c_bus_skip_init() {
    ESP_LOGI(TAG, "Default codec i2s skip check");
    return false;
}

static bool i2c_initialized = false;
esp_err_t bsp_i2c_init(void)
{
    /* I2C was initialized before */
    if (i2c_initialized||bsp_codec_i2c_bus_skip_init()) {
        return ESP_OK;
    }
    ESP_LOGI(TAG, "init");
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

audio_codec_data_if_t dummy_i2s_data_interface = {
        .open = data_if_open,
        .is_open = data_if_is_open,
        .enable = data_if_enable,
        .set_fmt = data_if_set_fmt,
        .read = data_if_read,
        .write = data_if_write,
        .close = data_if_close,
};
