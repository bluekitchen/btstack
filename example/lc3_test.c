/*
 * Copyright (C) 2022 BlueKitchen GmbH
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
 * FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL MATTHIAS
 * RINGWALD OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT,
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

#define BTSTACK_FILE__ "lc3_test.c"

/*
 * Measure LC3 encoding load
 */

#include "btstack.h"


#include <btstack_debug.h>

#include "btstack_lc3plus_fraunhofer.h"
#include "btstack_lc3_google.h"

#ifdef HAVE_POSIX_FILE_IO
#include "wav_util.h"
#endif

#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>

#include "audio_player_demo_util.h"

// audio player and generator
btstack_audio_generator_sine_t sine_generator;

// max config
#define MAX_SAMPLES_PER_FRAME 480
#define MAX_NUM_BIS 2

// lc3 codec config
static uint32_t sampling_frequency_hz;
static btstack_lc3_frame_duration_t frame_duration;
static uint16_t number_samples_per_frame;
static uint16_t octets_per_frame;
static uint8_t  num_bis = 1;

// lc3 encoder
static const btstack_lc3_encoder_t * lc3_encoder;
static btstack_lc3_encoder_google_t encoder_contexts[MAX_NUM_BIS];
static int16_t pcm[MAX_NUM_BIS * MAX_SAMPLES_PER_FRAME];

// lc3 decoder
static bool use_lc3plus_decoder = false;
static const btstack_lc3_decoder_t * lc3_decoder;
static int16_t pcm[MAX_NUM_BIS * MAX_SAMPLES_PER_FRAME];

static btstack_lc3_decoder_google_t google_decoder_contexts[MAX_NUM_BIS];
#ifdef HAVE_LC3PLUS
static btstack_lc3plus_fraunhofer_decoder_t fraunhofer_decoder_contexts[MAX_NUM_BIS];
#endif
static void * decoder_contexts[MAX_NR_BIS];

// PLC
static uint16_t plc_frame_counter;
static uint16_t plc_dopped_frame_interval;

// codec menu
static uint8_t menu_sampling_frequency;
static uint8_t menu_variant;

// enumerate default codec configs
static struct {
    uint32_t samplingrate_hz;
    uint8_t  samplingrate_index;
    uint8_t  num_variants;
    struct {
        const char * name;
        btstack_lc3_frame_duration_t frame_duration;
        uint16_t octets_per_frame;
    } variants[6];
} codec_configurations[] = {
    {
        8000, 0x01, 2,
        {
            {  "8_1",  BTSTACK_LC3_FRAME_DURATION_7500US, 26},
            {  "8_2", BTSTACK_LC3_FRAME_DURATION_10000US, 30}
        }
    },
    {
       16000, 0x03, 2,
       {
            {  "16_1",  BTSTACK_LC3_FRAME_DURATION_7500US, 30},
            {  "16_2", BTSTACK_LC3_FRAME_DURATION_10000US, 40}
       }
    },
    {
        24000, 0x05, 2,
        {
            {  "24_1",  BTSTACK_LC3_FRAME_DURATION_7500US, 45},
            {  "24_2", BTSTACK_LC3_FRAME_DURATION_10000US, 60}
       }
    },
    {
        32000, 0x06, 2,
        {
            {  "32_1",  BTSTACK_LC3_FRAME_DURATION_7500US, 60},
            {  "32_2", BTSTACK_LC3_FRAME_DURATION_10000US, 80}
        }
    },
    {
        44100, 0x07, 2,
        {
            { "441_1",  BTSTACK_LC3_FRAME_DURATION_7500US,  97},
            { "441_2", BTSTACK_LC3_FRAME_DURATION_10000US, 130}
        }
    },
    {
        48000, 0x08, 6,
        {
            {  "48_1", BTSTACK_LC3_FRAME_DURATION_7500US, 75},
            {  "48_2", BTSTACK_LC3_FRAME_DURATION_10000US, 100},
            {  "48_3", BTSTACK_LC3_FRAME_DURATION_7500US, 90},
            {  "48_4", BTSTACK_LC3_FRAME_DURATION_10000US, 120},
            {  "48_5", BTSTACK_LC3_FRAME_DURATION_7500US, 117},
            {  "48_6", BTSTACK_LC3_FRAME_DURATION_10000US, 155}
        }
    },
};


static void show_usage(void);

static void print_config(void) {
    printf("Config '%s_%u': %" PRIu32 ", %s ms, %u octets - %s, drop frame interval %u, decoder %s\n",
           codec_configurations[menu_sampling_frequency].variants[menu_variant].name,
           num_bis,
           codec_configurations[menu_sampling_frequency].samplingrate_hz,
           codec_configurations[menu_sampling_frequency].variants[menu_variant].frame_duration == BTSTACK_LC3_FRAME_DURATION_7500US ? "7.5" : "10",
           codec_configurations[menu_sampling_frequency].variants[menu_variant].octets_per_frame,
           "SINE 440 hz",
           plc_dopped_frame_interval,
           use_lc3plus_decoder ? "LC3plus" : "LC3");
}

static void setup_lc3_encoder(void){
    uint8_t channel;
    for (channel = 0 ; channel < num_bis ; channel++){
        btstack_lc3_encoder_google_t * context = &encoder_contexts[channel];
        lc3_encoder = btstack_lc3_encoder_google_init_instance(context);
        lc3_encoder->configure(context, sampling_frequency_hz, frame_duration, octets_per_frame);
    }
    number_samples_per_frame = btstack_lc3_samples_per_frame(sampling_frequency_hz, frame_duration);
    btstack_assert(number_samples_per_frame <= MAX_SAMPLES_PER_FRAME);
    printf("LC3 Encoder config: %" PRIu32 " hz, frame duration %s ms, num samples %u, num octets %u\n",
           sampling_frequency_hz, frame_duration == BTSTACK_LC3_FRAME_DURATION_7500US ? "7.5" : "10",
           number_samples_per_frame, octets_per_frame);
}

static void setup_lc3_decoder(void){
    uint8_t channel;
        for (channel = 0 ; channel < num_bis ; channel++){
            // pick decoder
            void * decoder_context = NULL;
#ifdef HAVE_LC3PLUS
             if (use_lc3plus_decoder){
                decoder_context = &fraunhofer_decoder_contexts[channel];
                lc3_decoder = btstack_lc3plus_fraunhofer_decoder_init_instance(decoder_context);
            }
            else
#endif
            {
                decoder_context = &google_decoder_contexts[channel];
                lc3_decoder = btstack_lc3_decoder_google_init_instance(decoder_context);
            }
            decoder_contexts[channel] = decoder_context;
            lc3_decoder->configure(decoder_context, sampling_frequency_hz, frame_duration, octets_per_frame);
        }
    number_samples_per_frame = btstack_lc3_samples_per_frame(sampling_frequency_hz, frame_duration);
    btstack_assert(number_samples_per_frame <= MAX_SAMPLES_PER_FRAME);
}

static void test_encoder(){
#ifdef HAVE_POSIX_FILE_IO
    wav_writer_open("lc3_test.wav", 1, sampling_frequency_hz);
#endif

    // encode 10 seconds of music
    uint32_t audio_duration_in_seconds = 10;
    uint32_t total_samples = sampling_frequency_hz * audio_duration_in_seconds;
    uint32_t generated_samples = 0;
    uint32_t player_ms = 0;
    uint32_t encoder_ms = 0;
    uint32_t decoder_ms = 0;
    plc_frame_counter = 0;

    printf("Encoding and decoding %" PRIu32 " seconds of audio...\n", audio_duration_in_seconds);
    while (generated_samples < total_samples){

        // generate audio
        uint32_t block_start_ms = btstack_run_loop_get_time_ms();
        btstack_audio_generator_generate(&sine_generator.base, pcm, number_samples_per_frame);
        uint32_t block_generated_ms  = btstack_run_loop_get_time_ms();

        // encode frame
        uint8_t buffer[200];
        lc3_encoder->encode_signed_16(&encoder_contexts[0], pcm, 1, buffer);
        generated_samples += number_samples_per_frame;
        uint32_t block_encoded_ms  = btstack_run_loop_get_time_ms();
        plc_frame_counter++;

        uint8_t BFI = 0;
        // simulate dropped packets
        if ((plc_dopped_frame_interval != 0) && (plc_frame_counter == plc_dopped_frame_interval)){
            plc_frame_counter = 0;
            BFI = 1;
        }

        // decode codec frame
        uint8_t tmp_BEC_detect;
        (void) lc3_decoder->decode_signed_16(decoder_contexts[0], buffer, BFI, pcm, 1, &tmp_BEC_detect);

        uint32_t block_decoded_ms  = btstack_run_loop_get_time_ms();

#ifdef HAVE_POSIX_FILE_IO
        wav_writer_write_int16(number_samples_per_frame, pcm);
#endif

        // summary
        player_ms  += block_generated_ms - block_start_ms;
        encoder_ms += block_encoded_ms   - block_generated_ms;
        decoder_ms += block_decoded_ms   - block_encoded_ms;
    }
    printf("Player:  time %5" PRIu32 " ms, duty cycle %3" PRIu32" %%\n", player_ms,  player_ms  / audio_duration_in_seconds / 10);
    printf("Encoder: time %5" PRIu32 " ms, duty cycle %3" PRIu32" %%\n", encoder_ms, encoder_ms / audio_duration_in_seconds / 10);
    printf("Decoder: time %5" PRIu32 " ms, duty cycle %3" PRIu32" %%\n", decoder_ms, decoder_ms / audio_duration_in_seconds / 10);

#ifdef HAVE_POSIX_FILE_IO
    wav_writer_close();
#endif
}

static void show_usage(void){
    printf("\n--- LC3 Encoder Test Console ---\n");
    print_config();
    printf("---\n");
    printf("f - next sampling frequency\n");
    printf("v - next codec variant\n");
    printf("p - simulated dropped frames\n");
#ifdef HAVE_LC3PLUS
    printf("q - use LC3plus\n");
#endif
    printf("s - start test\n");
    printf("---\n");
}

static void stdin_process(char c){
    switch (c){
        case 'p':
            plc_dopped_frame_interval = 16 - plc_dopped_frame_interval;
            print_config();
            break;
#ifdef HAVE_LC3PLUS
        case 'q':
            use_lc3plus_decoder = true;
            // enforce 10ms as 7.5ms is not supported
            if ((menu_variant & 1) == 0){
                menu_variant++;
            }
            print_config();
            break;
#endif
        case 'f':
            menu_sampling_frequency++;
            if (menu_sampling_frequency >= 6){
                menu_sampling_frequency = 0;
            }
            if (menu_variant >= codec_configurations[menu_sampling_frequency].num_variants){
                menu_variant = 0;
            }
            print_config();
            break;
        case 'v':
            menu_variant++;
            if (menu_variant >= codec_configurations[menu_sampling_frequency].num_variants){
                menu_variant = 0;
            }
            print_config();
            break;
        case 's':
            // use values from table
            sampling_frequency_hz = codec_configurations[menu_sampling_frequency].samplingrate_hz;
            octets_per_frame      = codec_configurations[menu_sampling_frequency].variants[menu_variant].octets_per_frame;
            frame_duration        = codec_configurations[menu_sampling_frequency].variants[menu_variant].frame_duration;

            // get num samples per frame
            setup_lc3_encoder();
            setup_lc3_decoder();

            // init sine generator
            btstack_audio_generator_sine_init(&sine_generator, sampling_frequency_hz, 1, 440);

            // test encoder
            test_encoder();
            break;
        case '\n':
        case '\r':
            break;
        default:
            show_usage();
            break;
    }
}

int btstack_main(int argc, const char * argv[]);
int btstack_main(int argc, const char * argv[]){
    (void) argv;
    (void) argc;
    btstack_stdin_setup(stdin_process);
    // default config
    menu_sampling_frequency = 5;
    menu_variant = 5;
    show_usage();
    return 0;
}
