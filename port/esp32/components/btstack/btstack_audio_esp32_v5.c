/*
 * Copyright (C) 2023 BlueKitchen GmbH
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

#define BTSTACK_FILE__ "btstack_audio_esp32.c"

/*
 *  btstack_audio_esp32.c
 *
 *  Implementation of btstack_audio.h using polling ESP32 I2S driver
 *
 */

#include "btstack_config.h"
#include "btstack_debug.h"
#include "btstack_audio.h"
#include "btstack_run_loop.h"

#include "hal_audio.h"

#include "freertos/FreeRTOS.h"

#include "driver/gpio.h"
#include "driver/mcpwm_cap.h"
#include "driver/mcpwm_types.h"
#include "driver/pulse_cnt.h"
#include "driver/i2s_std.h"
#include "esp_log.h"

#include <inttypes.h>
#include <stdatomic.h>
#include <string.h>

#include "hal/mcpwm_hal.h"
#include "hal/mcpwm_ll.h"
#include "hal/pcnt_hal.h"
#include "hal/pcnt_ll.h"

#include "esp_codec_dev.h"
#include "board/board.h"

#define LOG_TAG "AUDIO"

#ifdef CONFIG_I2S_ISR_IRAM_SAFE
#error CONFIG_I2S_ISR_IRAM_SAFE not supported
#endif

// we use MCPWM to timestamp GPIO event as well as accurate playback
// accurate playback support is activated if HCI ISO Timestamps are enabled
#ifdef HAVE_HAL_AUDIO_EXTERNAL_TRIGGER
#define ENABLE_ACCURATE_PLAYBACK
#define ENABLE_MCPWM
#endif

static esp_codec_dev_handle_t play_dev_handle;
static esp_codec_dev_handle_t record_dev_handle;

#ifdef CONFIG_ESP_LYRAT_V4_3_BOARD
#include "driver/i2c.h"
#include "es8388.h"
#define IIC_DATA                    (GPIO_NUM_18)
#define IIC_CLK                     (GPIO_NUM_23)
#endif

// set MCLK unused
#ifndef BTSTACK_AUDIO_I2S_MCLK
#define BTSTACK_AUDIO_I2S_MCLK GPIO_NUM_NC
#endif

// half duplex only
#ifndef BTSTACK_AUDIO_I2S_IN
#define BTSTACK_AUDIO_I2S_IN GPIO_NUM_NC
#endif

#define DRIVER_BUFFER_SIZE_MS           10
#define DMA_BUFFER_COUNT                 2
#define BYTES_PER_SAMPLE_STEREO          4

// one DMA buffer for max sample rate
#define MAX_DMA_BUFFER_SAMPLES (48000 * DRIVER_BUFFER_SIZE_MS/ 1000)

// trigger time/pulse measurement before end of I2S buffer
#define PNCT_WATCHPOINT_SAMPLES_BEFORE_END 4

typedef enum {
    BTSTACK_AUDIO_ESP32_OFF = 0,
    BTSTACK_AUDIO_ESP32_INITIALIZED,
    BTSTACK_AUDIO_ESP32_STREAMING
} btstack_audio_esp32_state_t;

typedef struct {
    uint64_t mcpwm_capture_ticks;
    uint16_t pcnt_value;
#ifdef ENABLE_DEBUG_TIMESTAMPING
    uint16_t pcnt_value_2;
    uint16_t cycles_get_pcnp;
    uint16_t cycles_trigger_capture;
#endif
} time_sync_data_t;


static i2s_chan_handle_t tx_handle = NULL;
static i2s_chan_handle_t rx_handle = NULL;

static bool btstack_audio_esp32_i2s_installed;
static bool btstack_audio_esp32_i2s_streaming;
static uint32_t btstack_audio_esp32_i2s_samplerate;

static uint16_t btstack_audio_esp32_samples_per_buffer;
static uint8_t  btstack_audio_esp32_sink_num_channels;
static uint32_t btstack_audio_esp32_sink_samplerate;

static uint8_t  btstack_audio_esp32_source_num_channels;
static uint32_t btstack_audio_esp32_source_samplerate;

static btstack_audio_esp32_state_t btstack_audio_esp32_sink_state;
static btstack_audio_esp32_state_t btstack_audio_esp32_source_state;

// client
static void (*btstack_audio_esp32_sink_playback_callback)(int16_t * buffer, uint16_t num_samples, const btstack_audio_context_t * context);
static void (*btstack_audio_esp32_source_recording_callback)(const int16_t * buffer, uint16_t num_samples, const btstack_audio_context_t * contex);

// data source for integration with btstack run-loop
static btstack_data_source_t transport_data_source;
static volatile _Atomic uint32_t isr_bytes_read = 0;
static volatile _Atomic uint32_t isr_bytes_written = 0;


// Accurate Playback
static volatile uint8_t  sink_playback_dma_index;
static uint8_t  sink_playback_driver_index;

#ifdef ENABLE_ACCURATE_PLAYBACK

static void btstack_audio_esp32_mcpwm_init_for_i2s(void);
static void btstack_audio_esp32_mcpwm_deinit_for_i2s(void);

static void btstack_audio_esp32_init_pcnt(void);
static void btstack_audio_esp32_start_pcnt(void);
static void btstack_audio_esp32_stop_pcnt(void);
static void btstack_audio_esp32_deinit_pcnt(void);

// num I2S Bitclock pulses per DMA Buffer
static uint16_t pcnt_num_bits_per_frame = 0;
// pulse count/time measurement close to I2S TX Done per DMA buffer
static time_sync_data_t time_sync_data[DMA_BUFFER_COUNT];
// reconstructed time for I2S TX Done per DMA buffer
static uint32_t sink_playback_buffer_tx_done_us[DMA_BUFFER_COUNT];
// expected time first I2S sample per DMA buffer
static btstack_audio_context_t sink_playback_audio_contexts[DMA_BUFFER_COUNT];
#endif


#ifdef CONFIG_ESP_LYRAT_V4_3_BOARD

static bool btstack_audio_esp32_es8388_initialized;

static es8388_config_t es8388_i2c_cfg = AUDIO_CODEC_ES8388_DEFAULT();

void btstack_audio_esp32_es8388_init(void){
    if (btstack_audio_esp32_es8388_initialized) return;

    btstack_audio_esp32_es8388_initialized = true;

    ESP_ERROR_CHECK(es8388_init(&es8388_i2c_cfg));
    ESP_ERROR_CHECK(es8388_config_fmt(ES_MODULE_ADC_DAC, ES_I2S_NORMAL));
    ESP_ERROR_CHECK(es8388_set_bits_per_sample(ES_MODULE_ADC_DAC, BIT_LENGTH_16BITS));
    ESP_ERROR_CHECK(es8388_start(ES_MODULE_ADC_DAC));
    ESP_ERROR_CHECK(es8388_set_volume(70));
    ESP_ERROR_CHECK(es8388_set_mute(false));
}
#endif


static void btstack_audio_esp32_stream_start(void){
    if (btstack_audio_esp32_i2s_streaming) return;

    // check if needed
    bool needed = (btstack_audio_esp32_sink_state   == BTSTACK_AUDIO_ESP32_STREAMING)
               || (btstack_audio_esp32_source_state == BTSTACK_AUDIO_ESP32_STREAMING);
    if (!needed) return;

    // clear isr exchange variables to avoid data source activation
    atomic_store_explicit(&isr_bytes_written, 0, memory_order_relaxed);
    atomic_store_explicit(&isr_bytes_read, 0, memory_order_relaxed);

    // start data source
    btstack_run_loop_enable_data_source_callbacks(&transport_data_source, DATA_SOURCE_CALLBACK_POLL);
    btstack_run_loop_add_data_source(&transport_data_source);

    btstack_audio_esp32_i2s_streaming = true;
}

static void btstack_audio_esp32_stream_stop(void){
    if (btstack_audio_esp32_i2s_streaming == false) return;

    // check if still needed
    bool still_needed = (btstack_audio_esp32_sink_state   == BTSTACK_AUDIO_ESP32_STREAMING)
                     || (btstack_audio_esp32_source_state == BTSTACK_AUDIO_ESP32_STREAMING);
    if (still_needed) return;

    // stop data source
    btstack_run_loop_disable_data_source_callbacks(&transport_data_source, DATA_SOURCE_CALLBACK_POLL);
    btstack_run_loop_remove_data_source(&transport_data_source);

    atomic_store_explicit(&isr_bytes_written, 0, memory_order_relaxed);
    atomic_store_explicit(&isr_bytes_read, 0, memory_order_relaxed);

    btstack_audio_esp32_i2s_streaming = false;
}

static IRAM_ATTR bool i2s_rx_callback(i2s_chan_handle_t handle, i2s_event_data_t *event, void *user_ctx)
{
    size_t block_size = event->size;
    atomic_fetch_add_explicit(&isr_bytes_read, block_size, memory_order_relaxed);
    if( block_size > 0 ) {
        btstack_run_loop_poll_data_sources_from_irq();
        return true;
    }
    return false;
}

static IRAM_ATTR bool i2s_tx_callback(i2s_chan_handle_t handle, i2s_event_data_t *event, void *user_ctx)
{
    // track active dma buffer
    sink_playback_dma_index++;
    if (sink_playback_dma_index >= DMA_BUFFER_COUNT) {
        sink_playback_dma_index = 0;
    }

    // provide 'buffer credits' to application
    size_t block_size = event->size;
    atomic_fetch_add_explicit(&isr_bytes_written, block_size, memory_order_relaxed);
    if( block_size > 0 ) {
        btstack_run_loop_poll_data_sources_from_irq();
        return true;
    }
    return false;
}

static uint8_t btstack_audio_esp32_buffer[MAX_DMA_BUFFER_SAMPLES * BYTES_PER_SAMPLE_STEREO];

#ifdef ENABLE_MCPWM

static uint8_t mcpwm_resolution_mhz = 1;

static uint32_t mcpwm_ticks_to_us(uint64_t ticks){
    switch (mcpwm_resolution_mhz) {
        case 1:
            return (uint32_t) ticks;
        case 80:
            return (uint32_t) (ticks / 80);
        default:
            btstack_unreachable();
            return 0;
    }
}
#endif

static void i2s_data_process(btstack_data_source_t *ds, btstack_data_source_callback_type_t callback_type) {

    size_t bytes_written = 0;
    size_t bytes_read = 0;
    uint32_t write_block_size = atomic_load_explicit(&isr_bytes_written, memory_order_relaxed);
    // if this assert fires, all DMA buffers have been played without this callback getting executed
    // this can happen if hci transport uses a long delay during Bluetooth power cycle after playback has started
    btstack_assert(write_block_size <= (btstack_audio_esp32_samples_per_buffer * BYTES_PER_SAMPLE_STEREO * DMA_BUFFER_COUNT));
    uint32_t read_block_size = atomic_load_explicit(&isr_bytes_read, memory_order_relaxed);
    switch (callback_type){
        case DATA_SOURCE_CALLBACK_POLL: {
            uint16_t num_samples = write_block_size/BYTES_PER_SAMPLE_STEREO;
            while( num_samples > 0 ) {
                btstack_audio_context_t * audio_context = NULL;
                bool execute_callback = true;
#ifdef ENABLE_ACCURATE_PLAYBACK
                // calc end of frame time
                uint32_t bits_before_frame_end = pcnt_num_bits_per_frame - time_sync_data[sink_playback_driver_index].pcnt_value;
                // 1000000 / 32 = 31250
                uint32_t time_until_frame_end_us = bits_before_frame_end * 31250 / btstack_audio_esp32_i2s_samplerate;
                uint32_t mcpwm_capture_us = mcpwm_ticks_to_us(time_sync_data[sink_playback_driver_index].mcpwm_capture_ticks);
                uint32_t frame_end_us = mcpwm_capture_us + time_until_frame_end_us;
#ifdef ENABLE_DEBUG_TIMESTAMPING
                printf("PCNT1 %u, PCNT2 %u, Cycles PCNT %u, Cycles Trigger %u - Bits before %" PRId32 ", time until frame end %" PRId32 " us, capture %" PRIu32 " us frame end %" PRIu32 " us\n",
                    time_sync_data[sink_playback_driver_index].pcnt_value,
                    time_sync_data[sink_playback_driver_index].pcnt_value_2,
                    time_sync_data[sink_playback_driver_index].cycles_get_pcnp,
                    time_sync_data[sink_playback_driver_index].cycles_trigger_capture,
                    bits_before_frame_end, time_until_frame_end_us, mcpwm_capture_us, frame_end_us);
#endif
                // calc buffer time
                if (sink_playback_buffer_tx_done_us[sink_playback_driver_index] == 0) {
                    execute_callback = false;
                } else {
                    uint32_t circular_buffer_time = frame_end_us - sink_playback_buffer_tx_done_us[sink_playback_driver_index];
                    uint32_t playback_time_us = frame_end_us + circular_buffer_time * (DMA_BUFFER_COUNT-1) / DMA_BUFFER_COUNT;
                    sink_playback_audio_contexts[sink_playback_driver_index].timestamp = playback_time_us;
                    audio_context = &sink_playback_audio_contexts[sink_playback_driver_index];
                }
                sink_playback_buffer_tx_done_us[sink_playback_driver_index] = frame_end_us;
#endif
                btstack_assert(num_samples >= btstack_audio_esp32_samples_per_buffer);
                if (execute_callback) {
                    (*btstack_audio_esp32_sink_playback_callback)((int16_t *) btstack_audio_esp32_buffer, btstack_audio_esp32_samples_per_buffer, audio_context);
                } else {
                    memset(btstack_audio_esp32_buffer, 0, btstack_audio_esp32_samples_per_buffer * BYTES_PER_SAMPLE_STEREO);
                }

                // track playback buffer
                sink_playback_driver_index++;
                if (sink_playback_driver_index >= DMA_BUFFER_COUNT) {
                    sink_playback_driver_index = 0;
                }

                // duplicate samples for mono
                if (btstack_audio_esp32_sink_num_channels == 1){
                    int16_t *buffer16 = (int16_t *) btstack_audio_esp32_buffer;
                    for (int16_t i=btstack_audio_esp32_samples_per_buffer-1;i >= 0; i--){
                        buffer16[2*i  ] = buffer16[i];
                        buffer16[2*i+1] = buffer16[i];
                    }
                }

                // software volume control if needed
                const audio_codec_vol_if_t *vol = bsp_audio_codec_get_vol_if();
                if( vol != NULL ) {
                    vol->process(vol,
                            btstack_audio_esp32_buffer, btstack_audio_esp32_samples_per_buffer * BYTES_PER_SAMPLE_STEREO,
                            btstack_audio_esp32_buffer, btstack_audio_esp32_samples_per_buffer * BYTES_PER_SAMPLE_STEREO);
                }

                esp_err_t ret = i2s_channel_write(tx_handle, btstack_audio_esp32_buffer, btstack_audio_esp32_samples_per_buffer * BYTES_PER_SAMPLE_STEREO, &bytes_written, 0 );
                if( ret == ESP_OK ) {
                    btstack_assert( bytes_written == btstack_audio_esp32_samples_per_buffer * BYTES_PER_SAMPLE_STEREO );
                } else if( ret == ESP_ERR_TIMEOUT ) {
                    ESP_LOGW(LOG_TAG, "audio output buffer underrun");
                }
                atomic_fetch_sub_explicit( &isr_bytes_written, bytes_written, memory_order_relaxed );
                num_samples -= btstack_audio_esp32_samples_per_buffer;
            }

            num_samples = read_block_size/BYTES_PER_SAMPLE_STEREO;
            if( num_samples > 0 ) {
                esp_err_t ret = i2s_channel_read(rx_handle, btstack_audio_esp32_buffer, read_block_size, &bytes_read, 0 );
                if( ret == ESP_OK ) {
                    btstack_assert( bytes_read == read_block_size );
                } else if( ret == ESP_ERR_TIMEOUT ) {
                    ESP_LOGW(LOG_TAG, "audio input buffer overrun");
                }
                // drop second channel if configured for mono
                int16_t * buffer16 = (int16_t *)btstack_audio_esp32_buffer;
                if (btstack_audio_esp32_source_num_channels == 1){
                    for (uint16_t i=0;i<num_samples;i++){
                        buffer16[i] = buffer16[2*i];
                    }
                }
                (*btstack_audio_esp32_source_recording_callback)((int16_t *) btstack_audio_esp32_buffer, num_samples, NULL);
                atomic_fetch_sub_explicit(&isr_bytes_read, read_block_size, memory_order_relaxed);
            }
            break;
        }
        default:
            break;
    }
}

/**
 * dma_frame_num * slot_num * data_bit_width / 8 = dma_buffer_size <= 4092
 * dma_frame_num <= 511
 * interrupt_interval = dma_frame_num / sample_rate = 511 / 144000 = 0.003549 s = 3.549 ms
 * dma_desc_num > polling_cycle / interrupt_interval = cell(10 / 3.549) = cell(2.818) = 3
 * recv_buffer_size > dma_desc_num * dma_buffer_size = 3 * 4092 = 12276 bytes
 *
 */
static void btstack_audio_esp32_init(void) {
    if (btstack_audio_esp32_i2s_installed) {
        return;
    }

    // set i2s mode, sample rate and pins based on sink / source config
    btstack_audio_esp32_i2s_samplerate = 0;

    if (btstack_audio_esp32_sink_state != BTSTACK_AUDIO_ESP32_OFF){
        if (btstack_audio_esp32_i2s_samplerate != 0){
            btstack_assert(btstack_audio_esp32_i2s_samplerate == btstack_audio_esp32_sink_samplerate);
        }
        btstack_audio_esp32_i2s_samplerate = btstack_audio_esp32_sink_samplerate;
    }

    if (btstack_audio_esp32_source_state != BTSTACK_AUDIO_ESP32_OFF){
        if (btstack_audio_esp32_i2s_samplerate != 0){
            btstack_assert(btstack_audio_esp32_i2s_samplerate == btstack_audio_esp32_source_samplerate);
        }
        btstack_audio_esp32_i2s_samplerate = btstack_audio_esp32_source_samplerate;
    }

    uint16_t samples_per_buffer = DRIVER_BUFFER_SIZE_MS * btstack_audio_esp32_i2s_samplerate / 1000;
    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(BTSTACK_AUDIO_I2S_NUM, I2S_ROLE_MASTER);
    chan_cfg.dma_frame_num = samples_per_buffer;
    chan_cfg.dma_desc_num = DMA_BUFFER_COUNT;
    btstack_assert( chan_cfg.dma_frame_num <= 4092 ); // as of https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/peripherals/i2s.html
    chan_cfg.auto_clear = true; // Auto clear the legacy data in the DMA buffer
    ESP_ERROR_CHECK(i2s_new_channel(&chan_cfg, &tx_handle, &rx_handle));

    i2s_std_config_t std_cfg = {
        .clk_cfg = {
            .sample_rate_hz = btstack_audio_esp32_i2s_samplerate,
#if SOC_I2S_SUPPORTS_APLL
            .clk_src = I2S_CLK_SRC_APLL,
#else
            .clk_src = I2S_CLK_SRC_DEFAULT,
#endif
            .mclk_multiple = I2S_MCLK_MULTIPLE_256, // for 16bit data
        },
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = BTSTACK_AUDIO_I2S_MCLK,
            .bclk = BTSTACK_AUDIO_I2S_BCK,
            .ws = BTSTACK_AUDIO_I2S_WS,
            .dout = BTSTACK_AUDIO_I2S_OUT,
            .din = BTSTACK_AUDIO_I2S_IN,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv = false,
            },
        },
    };

    ESP_ERROR_CHECK(i2s_channel_init_std_mode(tx_handle, &std_cfg));
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(rx_handle, &std_cfg));

    // Get actual DMA buffer size from TX channel
    i2s_chan_info_t chan_info;
    i2s_channel_get_info(tx_handle, &chan_info);
    btstack_audio_esp32_samples_per_buffer = chan_info.total_dma_buf_size / ( DMA_BUFFER_COUNT * BYTES_PER_SAMPLE_STEREO);
    // printf("Samples per DMA buffer: %u\n", btstack_audio_esp32_samples_per_buffer);

    i2s_event_callbacks_t cbs = {
        .on_recv = i2s_rx_callback,
        .on_recv_q_ovf = NULL,
        .on_sent = i2s_tx_callback,
        .on_send_q_ovf = NULL,
    };
    ESP_ERROR_CHECK(i2s_channel_register_event_callback(rx_handle, &cbs, NULL));
    ESP_ERROR_CHECK(i2s_channel_register_event_callback(tx_handle, &cbs, NULL));

    log_info("i2s init samplerate %" PRIu32 ", samples per DMA buffer: %" PRIu32,
        btstack_audio_esp32_sink_samplerate, chan_cfg.dma_frame_num);

#ifdef CONFIG_ESP_LYRAT_V4_3_BOARD
    btstack_audio_esp32_es8388_init();
#endif
    play_dev_handle = bsp_audio_codec_speaker_init();
    btstack_assert((play_dev_handle) && "play_dev_handle not initialized");
    esp_codec_dev_sample_info_t sample_info = {
            .bits_per_sample = 16,
            .channel = btstack_audio_esp32_sink_num_channels,
            .sample_rate = btstack_audio_esp32_sink_samplerate,
    };
    esp_codec_dev_open(play_dev_handle, &sample_info);

    esp_codec_dev_set_out_vol(play_dev_handle, 60);

    record_dev_handle = bsp_audio_codec_microphone_init();
    btstack_assert((record_dev_handle) && "record_dev_handle not initialized");

    btstack_audio_esp32_i2s_installed = true;

    btstack_run_loop_set_data_source_handler(&transport_data_source, i2s_data_process);

    sink_playback_dma_index = 0;
    sink_playback_driver_index = 0;

#ifdef ENABLE_ACCURATE_PLAYBACK
    memset(sink_playback_buffer_tx_done_us, 0, sizeof(sink_playback_buffer_tx_done_us));
    btstack_audio_esp32_mcpwm_init_for_i2s();
    btstack_audio_esp32_init_pcnt();
#endif
}

static void btstack_audio_esp32_deinit(void){
    if  (btstack_audio_esp32_i2s_installed == false) return;

    // check if still needed
    bool still_needed = (btstack_audio_esp32_sink_state   != BTSTACK_AUDIO_ESP32_OFF)
                    ||  (btstack_audio_esp32_source_state != BTSTACK_AUDIO_ESP32_OFF);
    if (still_needed) return;

#ifdef ENABLE_ACCURATE_PLAYBACK
    btstack_audio_esp32_deinit_pcnt();
    btstack_audio_esp32_mcpwm_deinit_for_i2s();
#endif

    log_info("i2s close");

    ESP_ERROR_CHECK(i2s_del_channel(rx_handle));
    ESP_ERROR_CHECK(i2s_del_channel(tx_handle));

    btstack_run_loop_disable_data_source_callbacks(&transport_data_source, DATA_SOURCE_CALLBACK_POLL);
    btstack_run_loop_remove_data_source(&transport_data_source);

    btstack_audio_esp32_i2s_installed = false;
}

static int btstack_audio_esp32_sink_init(
    uint8_t channels,
    uint32_t samplerate,
    void (*playback)(int16_t * buffer, uint16_t num_samples, const btstack_audio_context_t * context)){

    btstack_assert(playback != NULL);
    btstack_assert((1 <= channels) && (channels <= 2));
    btstack_assert( samplerate <= 48000 );

    // store config
    btstack_audio_esp32_sink_playback_callback  = playback;
    btstack_audio_esp32_sink_num_channels       = channels;
    btstack_audio_esp32_sink_samplerate         = samplerate;

    btstack_audio_esp32_sink_state = BTSTACK_AUDIO_ESP32_INITIALIZED;

    // init i2s and codec
    btstack_audio_esp32_init();
    return 0;
}

static uint32_t btstack_audio_esp32_sink_get_samplerate(void) {
    return btstack_audio_esp32_sink_samplerate;
}

static void btstack_audio_esp32_sink_set_volume(uint8_t gain) {
#ifdef CONFIG_ESP_LYRAT_V4_3_BOARD
    if (!btstack_audio_esp32_es8388_initialized) return;
    uint8_t volume_0_100 = (uint8_t) ((((uint16_t) gain) * 100) / 128);
    es8388_set_volume( volume_0_100 );
#else
    esp_codec_dev_set_out_vol(play_dev_handle, gain);
#endif
}

static void btstack_audio_esp32_sink_start_stream(void){

    if (btstack_audio_esp32_sink_state != BTSTACK_AUDIO_ESP32_INITIALIZED) return;

    // validate samplerate
    btstack_assert(btstack_audio_esp32_sink_samplerate == btstack_audio_esp32_i2s_samplerate);

    // state
    btstack_audio_esp32_sink_state = BTSTACK_AUDIO_ESP32_STREAMING;

#ifdef ENABLE_ACCURATE_PLAYBACK
    btstack_audio_esp32_start_pcnt();
#endif

    // note: conceptually, it would make sense to pre-fill all I2S buffers and then feed new ones when they are
    // marked as complete. But the corresponding function i2s_channel_preload_data is not in the v5.0.1 release
    // version

    btstack_audio_esp32_stream_start();
    ESP_ERROR_CHECK(i2s_channel_enable(tx_handle));
}

static void btstack_audio_esp32_sink_stop_stream(void){

    if (btstack_audio_esp32_sink_state != BTSTACK_AUDIO_ESP32_STREAMING) return;

    // state
    btstack_audio_esp32_sink_state = BTSTACK_AUDIO_ESP32_INITIALIZED;

#ifdef ENABLE_ACCURATE_PLAYBACK
    btstack_audio_esp32_stop_pcnt();
#endif

    ESP_ERROR_CHECK(i2s_channel_disable(tx_handle));
    btstack_audio_esp32_stream_stop();
}

static void btstack_audio_esp32_sink_close(void){

    if (btstack_audio_esp32_sink_state == BTSTACK_AUDIO_ESP32_STREAMING) {
        btstack_audio_esp32_sink_stop_stream();
    }

    // state
    btstack_audio_esp32_sink_state = BTSTACK_AUDIO_ESP32_OFF;

    btstack_audio_esp32_deinit();
}

static const btstack_audio_sink_t btstack_audio_esp32_sink = {
    .init           = &btstack_audio_esp32_sink_init,
    .get_samplerate = &btstack_audio_esp32_sink_get_samplerate,
    .set_volume     = &btstack_audio_esp32_sink_set_volume,
    .start_stream   = &btstack_audio_esp32_sink_start_stream,
    .stop_stream    = &btstack_audio_esp32_sink_stop_stream,
    .close          = &btstack_audio_esp32_sink_close
};

const btstack_audio_sink_t * btstack_audio_esp32_sink_get_instance(void){
    return &btstack_audio_esp32_sink;
}

static int btstack_audio_esp32_source_init(
    uint8_t channels,
    uint32_t samplerate,
    void (*recording)(const int16_t * buffer, uint16_t num_samples, const btstack_audio_context_t * context)
){
    btstack_assert(recording != NULL);

    // store config
    btstack_audio_esp32_source_recording_callback = recording;
    btstack_audio_esp32_source_num_channels       = channels;
    btstack_audio_esp32_source_samplerate         = samplerate;

    btstack_audio_esp32_source_state = BTSTACK_AUDIO_ESP32_INITIALIZED;

    // init i2s and codec
    btstack_audio_esp32_init();
    return 0;
}

static uint32_t btstack_audio_esp32_source_get_samplerate(void) {
    return btstack_audio_esp32_source_samplerate;
}

static void btstack_audio_esp32_source_set_gain(uint8_t gain) {
#ifdef CONFIG_ESP_LYRAT_V4_3_BOARD
    if (!btstack_audio_esp32_es8388_initialized) return;
    // ES8388 supports 0..24 dB gain in 3 dB steps
    uint8_t gain_db = (uint8_t) ( ((uint16_t) gain) * 24 / 127);
    es8388_set_mic_gain( (es_codec_mic_gain_t) gain_db );
#else
    esp_codec_dev_set_in_gain(record_dev_handle, gain);
#endif
}

static void btstack_audio_esp32_source_start_stream(void){

    if (btstack_audio_esp32_source_state != BTSTACK_AUDIO_ESP32_INITIALIZED) return;

    // validate samplerate
    btstack_assert(btstack_audio_esp32_source_samplerate == btstack_audio_esp32_i2s_samplerate);

    // state
    btstack_audio_esp32_source_state = BTSTACK_AUDIO_ESP32_STREAMING;

    btstack_audio_esp32_stream_start();
    ESP_ERROR_CHECK(i2s_channel_enable(rx_handle));
}

static void btstack_audio_esp32_source_stop_stream(void){

    if (btstack_audio_esp32_source_state != BTSTACK_AUDIO_ESP32_STREAMING) return;

    // state
    btstack_audio_esp32_source_state = BTSTACK_AUDIO_ESP32_INITIALIZED;

    ESP_ERROR_CHECK(i2s_channel_disable(rx_handle));
    btstack_audio_esp32_stream_stop();
}

static void btstack_audio_esp32_source_close(void){

    if (btstack_audio_esp32_source_state == BTSTACK_AUDIO_ESP32_STREAMING) {
        btstack_audio_esp32_source_stop_stream();
    }

    // state
    btstack_audio_esp32_source_state = BTSTACK_AUDIO_ESP32_OFF;

    btstack_audio_esp32_deinit();
}

static const btstack_audio_source_t btstack_audio_esp32_source = {
    .init           = &btstack_audio_esp32_source_init,
    .get_samplerate = &btstack_audio_esp32_source_get_samplerate,
    .set_gain       = &btstack_audio_esp32_source_set_gain,
    .start_stream   = &btstack_audio_esp32_source_start_stream,
    .stop_stream    = &btstack_audio_esp32_source_stop_stream,
    .close          = &btstack_audio_esp32_source_close
};

const btstack_audio_source_t * btstack_audio_esp32_source_get_instance(void){
    return &btstack_audio_esp32_source;
}

// Accurate Playback using MCPWM and PCNT

static volatile uint64_t gpio_time_sync_ticks;

#ifdef ENABLE_MCPWM

// MCPWM general
static mcpwm_cap_timer_handle_t cap_timer = NULL;
static uint8_t  mcpwm_capture_high_bits = 0;
static uint32_t mcpwm_last_capture_value = 0;

static IRAM_ATTR uint64_t mcpwm_capture_time_in_ticks_for_event(const mcpwm_capture_event_data_t *edata){
    // Assumption: this function is called often enough to detect overruns, i.e. at least every 26 seconds on ESP32-S3

    // detect overrun and store last capture value
    if (edata->cap_value < mcpwm_last_capture_value){
        mcpwm_capture_high_bits++;
        if (mcpwm_capture_high_bits == mcpwm_resolution_mhz) {
            mcpwm_capture_high_bits = 0;
        }
    }
    mcpwm_last_capture_value = edata->cap_value;

    // reconstruct full capture value
    uint64_t capture_value = ((uint64_t) mcpwm_capture_high_bits << 32) + edata->cap_value ;
    return capture_value;
}

#ifdef HAVE_HAL_AUDIO_EXTERNAL_TRIGGER
// MCPWM Capture Channel for GPIO Time Sync
static mcpwm_cap_channel_handle_t gpio_time_sync_cap_channel;

static bool IRAM_ATTR gpio_time_sync_triggered(mcpwm_cap_channel_handle_t cap_channel, const mcpwm_capture_event_data_t *edata, void *user_data){
    gpio_time_sync_ticks = mcpwm_capture_time_in_ticks_for_event(edata);
    return true;
}

uint32_t hal_audio_external_trigger_get_time_us(void) {
    return mcpwm_ticks_to_us(gpio_time_sync_ticks);
}
#endif

#ifdef ENABLE_ACCURATE_PLAYBACK

// MCPWM used for GPIO Timestamps
static bool hal_audio_external_trigger_initialized;

// MCPWM Capture Channel for PCNT timestamp
static mcpwm_cap_channel_handle_t software_cap_channel;

// Pulse Counter Unit
static pcnt_unit_handle_t    pcnt_unit = NULL;
static pcnt_channel_handle_t pcnt_chan_a = NULL;

static bool IRAM_ATTR software_capture_triggered(mcpwm_cap_channel_handle_t cap_channel, const mcpwm_capture_event_data_t *edata, void *user_data){
    time_sync_data[sink_playback_dma_index].mcpwm_capture_ticks = mcpwm_capture_time_in_ticks_for_event(edata);

    int current_value = 0;
    pcnt_unit_get_count(pcnt_unit, &current_value);
#ifdef ENABLE_DEBUG_TIMESTAMPING
    time_sync_data[sink_playback_dma_index].pcnt_value_2 = current_value;
#endif
    return true;
}

// minimal copy of component/esp_driver_pcnt/include/driver/pulse_cnt.h
typedef struct  {
    int group_id;          // Group ID, index from 0
    int intr_priority;     // PCNT interrupt priority
    portMUX_TYPE spinlock; // to protect per-group register level concurrent access
    pcnt_hal_context_t hal;
    // ... other members
} pcnt_group_t ;

typedef  struct  {
    pcnt_group_t *group;                                  // which group the pcnt unit belongs to
    portMUX_TYPE spinlock;                                // Spinlock, stop one unit from accessing different parts of a same register concurrently
    int unit_id;                                          // allocated unit numerical ID
    // ... other members
} pcnt_unit_t;

// minimal copy of component/esp_driver_mcpwm/src/mcpwm_private.h
typedef struct  {
    int group_id;            // group ID, index from 0
    int intr_priority;       // MCPWM interrupt priority
    mcpwm_hal_context_t hal; // HAL instance is at group level
    // ... other members
} mcpwm_group_t;

typedef struct mcpwm_cap_timer_t {
    mcpwm_group_t *group;               // which group the capture timer belongs to
      // ... other members
} mcpwm_cap_timer_t;

typedef struct mcpwm_cap_channel_t {
    int cap_chan_id;                    // capture channel ID, index from 0
    mcpwm_cap_timer_t *cap_timer;       // which capture timer that the channel resides in
    // ... other members
} mcpwm_cap_channel_t;

static bool IRAM_ATTR pulse_count_match_triggered(pcnt_unit_handle_t unit_handle, const pcnt_watch_event_data_t *edata, void *user_data){
#ifdef ENABLE_DEBUG_TIMESTAMPING
    uint32_t start_cycles = esp_cpu_get_cycle_count();
#endif
    // Get Current Pulse Count
    int current_value = 0;
#if 0
    // API code that uses portENTER_CRITICAL_SAFE which causes indeterministic delay
    pcnt_unit_get_count(unit, &current_value);
#else
    // simplified version without portENTER_CRITICAL_SAFE or function call- we don't need the accum_value here
    pcnt_unit_t * pcnt_unit = (pcnt_unit_t *) unit_handle;
    pcnt_group_t *pcnt_group = pcnt_unit->group;
    current_value = pcnt_ll_get_count(pcnt_group->hal.dev, pcnt_unit->unit_id);
#endif
    time_sync_data[sink_playback_dma_index].pcnt_value = current_value;

#ifdef ENABLE_DEBUG_TIMESTAMPING
    uint32_t middle_cycles = esp_cpu_get_cycle_count();
    time_sync_data[sink_playback_dma_index].cycles_get_pcnp = (uint16_t)(middle_cycles - start_cycles);
#endif

    // Trigger MCPWM Capture
#if 0
    // API version - nothing special but the call causes indeterministic delay
    mcpwm_capture_channel_trigger_soft_catch(software_cap_channel);
#else
    // inlined function
    mcpwm_cap_timer_t *cap_timer = software_cap_channel->cap_timer;
    mcpwm_group_t   *mcpwm_group = cap_timer->group;
    mcpwm_ll_trigger_soft_capture(mcpwm_group->hal.dev, software_cap_channel->cap_chan_id);
#endif

#ifdef ENABLE_DEBUG_TIMESTAMPING
    uint32_t end_cycles = esp_cpu_get_cycle_count();
    time_sync_data[sink_playback_dma_index].cycles_trigger_capture = (uint16_t)(end_cycles - start_cycles);
#endif

    return true;
}

static void btstack_audio_esp32_init_mcpwm(void) {
    // configure MCPWM capture timers
    mcpwm_capture_timer_config_t cap_timer_config = {
        .group_id = 0,
        .clk_src = MCPWM_CAPTURE_CLK_SRC_DEFAULT,
        .resolution_hz = 1000000,
    };
    ESP_ERROR_CHECK(mcpwm_new_capture_timer(&cap_timer_config, &cap_timer));

    // while ESP32-P4 can set resolution_hz to 1 Mhz, this is not supported on ESP32-S3
    uint32_t out_resolution = 0;
    ESP_ERROR_CHECK(mcpwm_capture_timer_get_resolution(cap_timer, &out_resolution));
    mcpwm_resolution_mhz = out_resolution / 1000000;
    ESP_LOGW(LOG_TAG, "MCPWM Capture Timer resolution: %u", mcpwm_resolution_mhz);

    mcpwm_capture_high_bits = 0;
    mcpwm_last_capture_value = 0;

    mcpwm_capture_channel_config_t cap_channel_config = {
        .prescale = 1,
        .flags.pull_up = true,
        .flags.neg_edge = true,
        .flags.pos_edge = true,
    };
    mcpwm_capture_event_callbacks_t cbs = { 0 };

#ifdef HAVE_HAL_AUDIO_EXTERNAL_TRIGGER
    // GPIO Time Sync Capture
    cap_channel_config.gpio_num = CONFIG_BTSTACK_UART_TIMESYNC_PIN;
    ESP_ERROR_CHECK(mcpwm_new_capture_channel(cap_timer, &cap_channel_config, &gpio_time_sync_cap_channel));
    cbs.on_cap = gpio_time_sync_triggered;
    ESP_ERROR_CHECK(mcpwm_capture_channel_register_event_callbacks(gpio_time_sync_cap_channel, &cbs, NULL));
#endif

    // MCPWM Software Capture
    cap_channel_config.gpio_num = GPIO_NUM_NC;
    ESP_ERROR_CHECK(mcpwm_new_capture_channel(cap_timer, &cap_channel_config, &software_cap_channel));
    cbs.on_cap = software_capture_triggered;
    ESP_ERROR_CHECK(mcpwm_capture_channel_register_event_callbacks(software_cap_channel, &cbs, NULL));

    // enable all
#ifdef HAVE_HAL_AUDIO_EXTERNAL_TRIGGER
    ESP_ERROR_CHECK(mcpwm_capture_channel_enable(gpio_time_sync_cap_channel));
#endif
    ESP_ERROR_CHECK(mcpwm_capture_channel_enable(software_cap_channel));
    ESP_ERROR_CHECK(mcpwm_capture_timer_enable(cap_timer));
    ESP_ERROR_CHECK(mcpwm_capture_timer_start(cap_timer));
}

static void btstack_audio_esp32_deinit_mcpwm(void) {
    ESP_ERROR_CHECK(mcpwm_capture_timer_stop(cap_timer));
    ESP_ERROR_CHECK(mcpwm_capture_channel_disable(software_cap_channel));
    ESP_ERROR_CHECK(mcpwm_del_capture_channel(software_cap_channel));
    software_cap_channel = NULL;
#ifdef HAVE_HAL_AUDIO_EXTERNAL_TRIGGER
    ESP_ERROR_CHECK(mcpwm_capture_channel_disable(gpio_time_sync_cap_channel));
    ESP_ERROR_CHECK(mcpwm_del_capture_channel(gpio_time_sync_cap_channel));
    gpio_time_sync_cap_channel = NULL;
#endif
    ESP_ERROR_CHECK(mcpwm_del_capture_timer(cap_timer));
    cap_timer = NULL;
}

static void btstack_audio_esp32_init_pcnt(void) {
    btstack_assert(pcnt_unit == NULL);
    btstack_assert(pcnt_chan_a == NULL);

    pcnt_num_bits_per_frame = btstack_audio_esp32_samples_per_buffer * 32;

    pcnt_unit_config_t unit_config = {
        .low_limit = -1,    // unused, must be < 0
        .high_limit = pcnt_num_bits_per_frame,
    };
    ESP_ERROR_CHECK(pcnt_new_unit(&unit_config, &pcnt_unit));

    pcnt_chan_config_t chan_a_config = {
        .edge_gpio_num = BTSTACK_AUDIO_I2S_BCK,
        .level_gpio_num = GPIO_NUM_NC,
        .flags = {
            .virt_level_io_level = 0,
        }
    };
    ESP_ERROR_CHECK(pcnt_new_channel(pcnt_unit, &chan_a_config, &pcnt_chan_a));

    ESP_ERROR_CHECK(pcnt_channel_set_edge_action(pcnt_chan_a, PCNT_CHANNEL_EDGE_ACTION_INCREASE, PCNT_CHANNEL_EDGE_ACTION_HOLD));

    // trigger interrupt a few samples before end of frame
    uint16_t pcnt_watchpoint = pcnt_num_bits_per_frame - (PNCT_WATCHPOINT_SAMPLES_BEFORE_END * 32);
    ESP_ERROR_CHECK(pcnt_unit_add_watch_point(pcnt_unit, pcnt_watchpoint));

    pcnt_event_callbacks_t cbs = {
        .on_reach = pulse_count_match_triggered,
    };
    ESP_ERROR_CHECK(pcnt_unit_register_event_callbacks(pcnt_unit, &cbs, NULL));

}
static void btstack_audio_esp32_start_pcnt(void){
    btstack_assert(pcnt_unit != NULL);
    btstack_assert(pcnt_chan_a != NULL);
    ESP_ERROR_CHECK(pcnt_unit_enable(pcnt_unit));
    ESP_ERROR_CHECK(pcnt_unit_clear_count(pcnt_unit));
    ESP_ERROR_CHECK(pcnt_unit_start(pcnt_unit));
}

static void btstack_audio_esp32_stop_pcnt(void) {
    btstack_assert(pcnt_unit != NULL);
    btstack_assert(pcnt_chan_a != NULL);
    pcnt_unit_stop(pcnt_unit);
    pcnt_unit_disable(pcnt_unit);
}

static void btstack_audio_esp32_deinit_pcnt(void) {
    btstack_assert(pcnt_unit != NULL);
    btstack_assert(pcnt_chan_a != NULL);
    pcnt_del_channel(pcnt_chan_a);
    pcnt_del_unit(pcnt_unit);
    pcnt_unit = NULL;
    pcnt_chan_a = NULL;
}

// hal_audio_external_trigger_init or btstack_audio_esp32_mcpwm_init_for_i2s cause MCPWM setup

static void btstack_audio_esp32_mcpwm_init_for_i2s(void) {
    if (cap_timer == NULL) {
        btstack_audio_esp32_init_mcpwm();
    }
}

void hal_audio_external_trigger_init(void) {
    if (!hal_audio_external_trigger_initialized) {
        hal_audio_external_trigger_initialized = true;
        if (cap_timer == NULL) {
            btstack_audio_esp32_init_mcpwm();
        }
    }
}

// MCPWM can only be deinitialized if no external trigger is used
static void btstack_audio_esp32_mcpwm_deinit_for_i2s(void) {
    btstack_assert(cap_timer != NULL);
    if (!hal_audio_external_trigger_initialized) {
        btstack_audio_esp32_deinit_mcpwm();
    }
}


#endif

#endif
