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

#define BTSTACK_FILE__ "le_audio_broadcast_source.c"

/*
 * LE Audio Broadcast Source
 */

#include <stdint.h>
#include <stdio.h>
#include <btstack_debug.h>
#include <getopt.h>
#include <inttypes.h>
#include <string.h>

#include "audio_player_demo_util.h"
#include "bluetooth_data_types.h"
#include "btstack_audio_player.h"
#include "btstack_stdin.h"
#include "btstack_event.h"
#include "btstack_run_loop.h"
#include "gap.h"
#include "hci.h"
#include "hci_cmd.h"
#include "hci_dump.h"
#include "btstack_lc3.h"
#include "btstack_lc3_google.h"
#include "le-audio/le_audio.h"
#include "le-audio/le_audio_base_builder.h"
#include "le-audio/broadcast_audio_uri_builder.h"

#include "mods/mod.h"

#include "le_audio_demo_util_source.h"
#include "qrcodegen.h"

#ifdef ENABLE_BOX_DEMO
#include "demo_ui.h"
#endif

// Interoperability with Nordic LE Audio demo
//#define NRF5340_BROADCAST_MODE

// max config
#define MAX_NUM_BIS 4
#define MAX_SAMPLES_PER_FRAME 480
#define MAX_LC3_FRAME_BYTES   155

#define ADVERTISING_SID  0

typedef enum {
    BROADCAST_SOURCE_PLAYER = 0,
    BROADCAST_SOURCE_COUNTER,
    BROADCAST_SOURCE_LOOPBACK,
} broadcast_source_t;
static broadcast_source_t broadcast_source = BROADCAST_SOURCE_PLAYER;

#ifndef ENABLE_BOX_DEMO
static btstack_audio_player_t audio_player[MAX_NUM_BIS];;
#endif

static int num_iso_generators;
static le_audio_demo_source_generator_t iso_gen[MAX_NUM_BIS];

static le_advertising_set_t le_advertising_set;

static le_extended_advertising_parameters_t extended_params = {
        .advertising_event_properties = 0,
        .primary_advertising_interval_min = 0x4b0, // 750 ms
        .primary_advertising_interval_max = 0x4b0, // 750 ms
        .primary_advertising_channel_map = 7,
        .own_address_type = BD_ADDR_TYPE_LE_PUBLIC,
        .peer_address_type = 0,
        .peer_address =  { 0 },
        .advertising_filter_policy = 0,
        .advertising_tx_power = 10, // 10 dBm
        .primary_advertising_phy = 1, // LE 1M PHY
        .secondary_advertising_max_skip = 0,
        .secondary_advertising_phy = 1, // LE 1M PHY
        .advertising_sid = ADVERTISING_SID,
        .scan_request_notification_enable = 0,
};

// Random Broadcast ID, valid for lifetime of BIG
#define BROADCAST_ID (0x112233u)

static const uint8_t extended_adv_data[] = {
        // 16 bit service data, ORG_BLUETOOTH_SERVICE_BASIC_AUDIO_ANNOUNCEMENT_SERVICE, Broadcast ID
        6, BLUETOOTH_DATA_TYPE_SERVICE_DATA_16_BIT_UUID, 0x52, 0x18,
        BROADCAST_ID >> 16,
        (BROADCAST_ID >> 8) & 0xff,
        BROADCAST_ID & 0xff,
        // name
#if defined(NRF5340_BROADCAST_MODE)
        20, BLUETOOTH_DATA_TYPE_COMPLETE_LOCAL_NAME, 'N','R','F','5','3','4','0','_','B','R','O','A','D','C','A','S','T','E','R',
        20, BLUETOOTH_DATA_TYPE_BROADCAST_NAME,      'N','R','F','5','3','4','0','_','B','R','O','A','D','C','A','S','T','E','R',
#else
         7, BLUETOOTH_DATA_TYPE_COMPLETE_LOCAL_NAME, 'S', 'o', 'u', 'r', 'c', 'e',
         7, BLUETOOTH_DATA_TYPE_BROADCAST_NAME,      'S', 'o', 'u', 'r', 'c', 'e',
#endif
};

static const le_periodic_advertising_parameters_t periodic_params = {
        .periodic_advertising_interval_min = 0x258, // 375 ms
        .periodic_advertising_interval_max = 0x258, // 375 ms
        .periodic_advertising_properties = 0
};

static btstack_packet_callback_registration_t hci_event_callback_registration;
static uint8_t period_adv_data[255];
static uint16_t period_adv_data_len;

static uint8_t adv_handle = 0;
static hci_con_handle_t bis_con_handles[MAX_NUM_BIS];
static bool bis_read_tx_time[MAX_NUM_BIS];

static le_audio_big_t big_storage;
static le_audio_big_params_t big_params;
static bd_addr_t local_addr;
static uint8_t local_addr_type;

// time stamping
#ifdef COUNT_MODE
#define MAX_PACKET_INTERVAL_BINS_MS 50
static uint32_t send_time_bins[MAX_PACKET_INTERVAL_BINS_MS];
static uint32_t send_last_ms;
#endif

static uint16_t counter_packet_sequence_number;

// lc3 codec config
static uint16_t sampling_frequency_hz;
static btstack_lc3_frame_duration_t frame_duration;
static uint16_t number_samples_per_frame;
static uint16_t octets_per_frame;

static uint8_t num_stereo_streams = 0;
static uint8_t num_mono_streams   = 1;
static uint8_t num_bis            = 1;

// codec menu
static uint8_t menu_sampling_frequency;
static uint8_t menu_variant;

// encryption
static uint8_t encryption = 0;
static uint8_t broadcast_code [] = {0x01, 0x02, 0x68, 0x05, 0x53, 0xF1, 0x41, 0x5A, 0xA2, 0x65, 0xBB, 0xAF, 0xC6, 0xEA, 0x03, 0xB8, };

static enum {
    APP_IDLE,
    APP_W4_CREATE_BIG_COMPLETE,
    APP_STREAMING,
} app_state = APP_IDLE;

// enumerate default codec configs
static struct {
    uint16_t samplingrate_hz;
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

typedef struct {
    const char *set_name;
    const char *codec_config_name;
    uint16_t sampling_frequency_hz;
    uint8_t sampling_frequency_index;
    uint8_t channels;
    btstack_lc3_frame_duration_t frame_duration;
    uint16_t octets_per_frame;
    uint16_t max_transport_latency_ms;
    uint8_t retransmissions;
    uint32_t presentation_delay_ms;
} stream_config_t;

// qos config, defaults for high-reliability 48_4_2
static stream_config_t speaker_stream_config = {
    .set_name = "48_4_2",
    .codec_config_name = "48_4",
    .sampling_frequency_hz = 48000,
    .sampling_frequency_index = 8,
    .channels = 2,
    .frame_duration = BTSTACK_LC3_FRAME_DURATION_10000US,
    .octets_per_frame = 120,
    .max_transport_latency_ms = 75,
    .retransmissions = 13,
    .presentation_delay_ms = 40000,
};


typedef struct {
    const char *set_name;
    const char *codec_config;
    unsigned retransmissions;
    unsigned max_transport_latency;
    unsigned presentation_delay;
} qos_config_t;

static const qos_config_t qos_configs[] = {
    {  "48_1_g",  "48_1", 13,  75, 40000 },
    {  "48_2_g",  "48_2", 13, 100, 40000 },
    {  "48_3_g",  "48_3", 13,  75, 40000 },
    {  "48_4_g",  "48_4", 13, 100, 40000 },
};

#define AUDIO_CONFIX_MAX_CIS_COUNT 2
enum {
    CIS_BID, // bidirectional
    CIS_UNI, // unidirectional
};
typedef struct {
    const char *name;
    uint8_t cis_count;
    uint8_t dev_count;
    uint8_t speaker_channels_per_cis[AUDIO_CONFIX_MAX_CIS_COUNT];
    uint8_t microphone_channels_per_cis[AUDIO_CONFIX_MAX_CIS_COUNT];
    uint8_t cis_type[AUDIO_CONFIX_MAX_CIS_COUNT];
} audio_config_t;
static const audio_config_t audio_configs[] = {
    {    "ac3", 1, 1, {1}, {1},  {CIS_BID} },
    {    "ac5", 1, 1, {2},  {1}, {CIS_BID} },
    {  "ac6ii", 2, 2, {1, 1}, {0, 0},{CIS_UNI, CIS_UNI} },
    {  "ac7ii", 2, 2, {1, 0}, {0, 1},{CIS_UNI, CIS_UNI} },
    {   "ac8i", 2, 1, {1, 1}, {0, 1},{CIS_UNI, CIS_BID} },
    {  "ac8ii", 2, 2, {1, 1}, {0, 1},{CIS_UNI, CIS_BID} },
    {  "ac8ii", 2, 2, {1, 1}, {0, 1},{CIS_UNI, CIS_BID} },
    {  "ac11i", 2, 1, {1, 1}, {1, 1},{CIS_BID, CIS_BID} },
    { "ac11ii", 2, 2, {1, 1}, {1, 1},{CIS_BID, CIS_BID} },
    { "ac11ii", 2, 2, {1, 1}, {1, 1},{CIS_BID, CIS_BID} },
};

static const audio_config_t *audio_config = NULL;
static uint32_t measurement_disconnect_time_ms = 15000;
static btstack_timer_source_t measurement_disconnect_timer;
static btstack_timer_source_t loopback_single_packet_timer;
#ifndef ENABLE_BOX_DEMO
static void show_usage(void);
#endif

static void print_config(void) {
    printf("Stereo streams: %2d Mono streams: %2d\n", num_stereo_streams, num_mono_streams);
    static const char * generator[] = { "Audio Player", "Counter Mode (test)", "Loopback (test)"};
    printf("Config '%s_%u': %u, %s ms, %u octets - %s%s\n",
           codec_configurations[menu_sampling_frequency].variants[menu_variant].name,
           num_bis,
           codec_configurations[menu_sampling_frequency].samplingrate_hz,
           codec_configurations[menu_sampling_frequency].variants[menu_variant].frame_duration == BTSTACK_LC3_FRAME_DURATION_7500US ? "7.5" : "10",
           codec_configurations[menu_sampling_frequency].variants[menu_variant].octets_per_frame,
           generator[broadcast_source],
           encryption ? " (encrypted)" : "");
}

#ifdef ENABLE_BROADCAST_QRCODE
// QR stuff
#define OUTPUT_UTF8
#define xOUTPUT_INVERT
#define OUTPUT_BORDER (4)

#ifdef OUTPUT_ANSI
// Prints the given QR Code to the console.
static void printQr(const uint8_t qrcode[]) {
    int size = qrcodegen_getSize(qrcode);
    int border = OUTPUT_BORDER;
    const char *white = "\e[47m";
    const char *black = "\e[40m";
    const char *reset = "\e[0m";
    const char *full = "  ";
    for (int y = -border; y < size + border; y++) {
        fputs(white, stdout);
        bool current_color = true;
        for (int x = -border; x < size + border; x++) {
            bool pixel = qrcodegen_getModule(qrcode, x, y);
#ifdef OUTPUT_INVERT
            pixel = !pixel;
#endif
            if( pixel && !current_color ) {
                fputs( white, stdout );
            } else if( !pixel && current_color ) {
                fputs( black, stdout );
            }
            current_color = pixel;
            fputs(full, stdout);
        }
        fputs(reset, stdout);
        fputs("\n", stdout);
    }
    fputs("\n", stdout);
}
#endif
#ifdef OUTPUT_UTF8
// Prints the given QR Code to the console.
static void printQr(const uint8_t qrcode[]) {
    int size = qrcodegen_getSize(qrcode);
    int border = OUTPUT_BORDER;
#if 0
    const char *white = "\e[40;37;1m";
    const char *black = "\e[40m";
    const char *reset = "\e[0m";
#else
    const char *white = "";
//    const char *black = "";
    const char *reset = "";
#endif
    const char *empty = " ";
    const char *lowhalf = "\342\226\204";
    const char *uphalf  = "\342\226\200";
    const char *full    = "\342\226\210";
    for (int y = -border; y < size + border; y += 2) {
        fputs(white, stdout);
        for (int x = -border; x < size + border; x++) {
            bool pixelHigh = qrcodegen_getModule(qrcode, x, y);
            bool pixelLow = qrcodegen_getModule(qrcode, x, y+1);
#ifdef OUTPUT_INVERT
            pixelHigh = !pixelHigh;
            pixelLow = !pixelLow;
#endif
            if( !pixelHigh && !pixelLow ) {
                fputs( empty, stdout );
            } else if( !pixelHigh && pixelLow ) {
                fputs( lowhalf, stdout );
            } else if( pixelHigh && !pixelLow ) {
                fputs( uphalf, stdout );
            } else {
                fputs( full, stdout );
            }
        }
        fputs(reset, stdout);
        fputs("\n", stdout);
    }
    fputs("\n", stdout);
}
#endif

static void build_and_show_broadcast_uri() {
    broadcast_audio_uri_builder_t uri;
    char uri_buffer[256];

    for( int i=0, bis_index=0, bis_count=num_bis; bis_count>0; ++i ) {
        le_audio_demo_source_generator_t *gen = &iso_gen[i];
        uint8_t channels = gen->num_channels;
        const mod_title_t *title = &mod_titles[i];

        broadcast_audio_uri_builder_init(&uri, uri_buffer, sizeof(uri_buffer));
        broadcast_audio_uri_builder_append_broadcast_name(&uri, title->name);
        broadcast_audio_uri_builder_append_standard_quality(&uri, true);
        broadcast_audio_uri_builder_append_advertiser_address_type(&uri, local_addr_type);
        broadcast_audio_uri_builder_append_advertiser_address(&uri, local_addr);
//        broadcast_audio_uri_builder_append_advertising_sid(&uri, 1);
//        broadcast_audio_uri_builder_append_broadcast_id(&uri, 0xDE51E9);
//        broadcast_audio_uri_builder_append_pa_interval(&uri, 0xFFFF);
//        broadcast_audio_uri_builder_append_num_subgroups(&uri, 1);

        uint32_t bis_mask = 0;
        for( int j=0; j<channels; ++j ) {
            bis_mask |= (UINT32_C(1)<<(bis_index+j));
        }
        broadcast_audio_uri_builder_append_bis_sync(&uri, bis_mask);

        broadcast_audio_uri_builder_finalize(&uri);
        printf("%s\n", uri_buffer );

        uint8_t qrcode[qrcodegen_BUFFER_LEN_MAX];
        uint8_t tempBuffer[qrcodegen_BUFFER_LEN_MAX];
        bool ok = qrcodegen_encodeText((char*)uri_buffer, tempBuffer, qrcode,
                qrcodegen_Ecc_HIGH, qrcodegen_VERSION_MIN, qrcodegen_VERSION_MAX, qrcodegen_Mask_AUTO, true);
        if (ok) {
            printQr(qrcode);
        }
        bis_count -= channels;
        bis_index += channels;
    }
}
#endif

static void setup_advertising() {
    gap_le_get_own_address(&local_addr_type, local_addr);

    extended_params.own_address_type = local_addr_type;
    gap_extended_advertising_setup(&le_advertising_set, &extended_params, &adv_handle);
    if( local_addr_type == BD_ADDR_TYPE_LE_RANDOM ) {
        gap_extended_advertising_set_random_address( adv_handle, local_addr );
    }
    gap_extended_advertising_set_adv_data(adv_handle, sizeof(extended_adv_data), extended_adv_data);
    gap_periodic_advertising_set_params(adv_handle, &periodic_params);
    gap_periodic_advertising_set_data(adv_handle, period_adv_data_len, period_adv_data);
    gap_periodic_advertising_start(adv_handle, 0);
    gap_extended_advertising_start(adv_handle, 0, 0);

#ifdef ENABLE_BROADCAST_QRCODE
    build_and_show_broadcast_uri();
#endif
}

static void setup_big(void){
    // Create BIG
    big_params.big_handle = 0;
    big_params.advertising_handle = adv_handle;
    big_params.num_bis = num_bis;
    big_params.max_sdu = octets_per_frame;
    big_params.max_transport_latency_ms = 31;
    big_params.rtn = 1;
    big_params.phy = 2;
    big_params.packing = 0;
    big_params.encryption = encryption;
    if (encryption) {
        memcpy(big_params.broadcast_code, &broadcast_code[0], 16);
    } else {
        memset(big_params.broadcast_code, 0, 16);
    }
    if (sampling_frequency_hz == 44100){
        // same config as for 48k -> frame is longer by 48/44.1
        big_params.sdu_interval_us = frame_duration == BTSTACK_LC3_FRAME_DURATION_7500US ? 8163 : 10884;
        big_params.framing = 1;
    } else {
        big_params.sdu_interval_us = frame_duration == BTSTACK_LC3_FRAME_DURATION_7500US ? 7500 : 10000;
        big_params.framing = 0;
    }
    app_state = APP_W4_CREATE_BIG_COMPLETE;
    gap_big_create(&big_storage, &big_params);
}

static void stop_broadcast(void) {
    printf("Terminate BIG\n");
    gap_big_terminate(big_params.big_handle);
}

static void measurement_disconnect_handler(btstack_timer_source_t * ts){
    UNUSED(ts);
    stop_broadcast();
}

#define U8_TO_BYTES(v)  ((v)&0xFF)
#define U16_TO_BYTES(v) U8_TO_BYTES(v), U8_TO_BYTES((v)>>8)
#define U24_TO_BYTES(v) U16_TO_BYTES(v), U8_TO_BYTES(v>>16)
#define U32_TO_BYTES(v) U16_TO_BYTES(v), U16_TO_BYTES((v)>>16)
#define LANG_TO_BYTES(v) v[2], v[1], v[0]

#define LE_AUDIO_CODEC_CONFIGURATION_TYPE_SAMPLING_FREQUENCY_LENGTH 2
#define LE_AUDIO_CODEC_CONFIGURATION_TYPE_SAMPLING_FREQUENCY_DT(v) U8_TO_BYTES(v)

#define LE_AUDIO_CODEC_CONFIGURATION_TYPE_FRAME_DURATION_LENGTH 2
#define LE_AUDIO_CODEC_CONFIGURATION_TYPE_FRAME_DURATION_DT(v) U8_TO_BYTES(v)

#define LE_AUDIO_CODEC_CONFIGURATION_TYPE_OCTETS_PER_CODEC_FRAME_LENGTH 3
#define LE_AUDIO_CODEC_CONFIGURATION_TYPE_OCTETS_PER_CODEC_FRAME_DT(v) U16_TO_BYTES(v)

#define LE_AUDIO_METADATA_TYPE_STREAMING_AUDIO_CONTEXTS_LENGTH 3
#define LE_AUDIO_METADATA_TYPE_STREAMING_AUDIO_CONTEXTS_DT(v) U16_TO_BYTES(v)

#define LE_AUDIO_METADATA_TYPE_LANGUAGE_LENGTH 4
#define LE_AUDIO_METADATA_TYPE_LANGUAGE_DT(v) LANG_TO_BYTES(v)

#define LE_AUDIO_CODEC_CONFIGURATION_TYPE_AUDIO_CHANNEL_ALLOCATION_LENGTH 5
#define LE_AUDIO_CODEC_CONFIGURATION_TYPE_AUDIO_CHANNEL_ALLOCATION_DT(v) U32_TO_BYTES(v)

#define LTV(n, v) LE_AUDIO_##n##_LENGTH, LE_AUDIO_##n, LE_AUDIO_##n##_DT(v)

#ifndef ENABLE_BOX_DEMO
static void update_demo_util_source(int i) {
    le_audio_demo_source_generator_t *gen = &iso_gen[i];

    switch (broadcast_source) {
        case BROADCAST_SOURCE_PLAYER:
            le_audio_demo_util_source_set_audio_generator(gen, btstack_audio_player_get_generator(&audio_player[i]));
            break;
        case BROADCAST_SOURCE_COUNTER:
            printf("BROADCAST_SOURCE_COUNTER not supported yet\n");
            btstack_unreachable();
            break;
        case BROADCAST_SOURCE_LOOPBACK:
            printf("BROADCAST_SOURCE_LOOPBACK not supported yet\n");
            btstack_unreachable();
            break;
        default:
            btstack_unreachable();
            break;
    };
    // prepare first frame
    le_audio_demo_util_source_generate_iso_frame(gen);
}
#endif

static void setup_periodic_advertising_data(const char *program_info) {
    // setup base
    uint8_t codec_id[] = { 0x06, 0x00, 0x00, 0x00, 0x00 }; // LC3
    uint8_t subgroup_codec_specific_configuration[] = {
        LTV(CODEC_CONFIGURATION_TYPE_SAMPLING_FREQUENCY, codec_configurations[menu_sampling_frequency].samplingrate_index),
        LTV(CODEC_CONFIGURATION_TYPE_FRAME_DURATION, (frame_duration == BTSTACK_LC3_FRAME_DURATION_7500US) ? LE_AUDIO_CODEC_FRAME_DURATION_INDEX_7500US : LE_AUDIO_CODEC_FRAME_DURATION_INDEX_10000US),
        LTV(CODEC_CONFIGURATION_TYPE_OCTETS_PER_CODEC_FRAME, octets_per_frame),
    };
    const char *subgroup_languages[] = {
        "spa",
        "eng",
        "deu",
        "ell",
        "fra",
    };
    uint8_t bis_codec_specific_configuration_1[] = {
        LTV(CODEC_CONFIGURATION_TYPE_AUDIO_CHANNEL_ALLOCATION, LE_AUDIO_LOCATION_MASK_FRONT_LEFT),
    };
    uint8_t bis_codec_specific_configuration_2[] = {
        LTV(CODEC_CONFIGURATION_TYPE_AUDIO_CHANNEL_ALLOCATION, LE_AUDIO_LOCATION_MASK_FRONT_RIGHT)
    };
    le_audio_base_builder_t builder;
    le_audio_base_builder_init(&builder, period_adv_data, sizeof(period_adv_data), 40000);

    for(int bis_count=num_bis, bis_index=1, stereo_streams=num_stereo_streams; bis_count>0;) {
        uint8_t peer_stream_index = bis_index-1;
        const char *subgroup_language = subgroup_languages[peer_stream_index];
        uint8_t subgroup_metadata[32];
        uint8_t subgroup_metadata_len = 0;
        uint16_t streaming_audio_contexts = LE_AUDIO_CONTEXT_MASK_MEDIA;

        subgroup_metadata[subgroup_metadata_len++] = LE_AUDIO_METADATA_TYPE_STREAMING_AUDIO_CONTEXTS_LENGTH;
        subgroup_metadata[subgroup_metadata_len++] = LE_AUDIO_METADATA_TYPE_STREAMING_AUDIO_CONTEXTS;
        subgroup_metadata[subgroup_metadata_len++] = (uint8_t)(streaming_audio_contexts & 0xFF);
        subgroup_metadata[subgroup_metadata_len++] = (uint8_t)((streaming_audio_contexts >> 8) & 0xFF);

        subgroup_metadata[subgroup_metadata_len++] = LE_AUDIO_METADATA_TYPE_LANGUAGE_LENGTH;
        subgroup_metadata[subgroup_metadata_len++] = LE_AUDIO_METADATA_TYPE_LANGUAGE;
        subgroup_metadata[subgroup_metadata_len++] = (uint8_t)subgroup_language[2];
        subgroup_metadata[subgroup_metadata_len++] = (uint8_t)subgroup_language[1];
        subgroup_metadata[subgroup_metadata_len++] = (uint8_t)subgroup_language[0];

        if (program_info != NULL) {
            size_t program_info_len = btstack_min( strlen(program_info), sizeof(subgroup_metadata) - subgroup_metadata_len - 2);
            subgroup_metadata[subgroup_metadata_len++] = (uint8_t)(1 + program_info_len);
            subgroup_metadata[subgroup_metadata_len++] = LE_AUDIO_METADATA_TYPE_PROGRAM_INFO;
            memcpy(&subgroup_metadata[subgroup_metadata_len], program_info, program_info_len);
            subgroup_metadata_len += (uint8_t)program_info_len;
        }

        printf("add subgroup\n");
        le_audio_base_builder_add_subgroup(&builder, codec_id,
                                           sizeof(subgroup_codec_specific_configuration),
                                           subgroup_codec_specific_configuration,
                                           subgroup_metadata_len, subgroup_metadata);
        printf("add bis %d\n", bis_index);
        le_audio_base_builder_add_bis(&builder, bis_index, sizeof(bis_codec_specific_configuration_1),
                                      bis_codec_specific_configuration_1);
        --bis_count; ++bis_index;
        if( stereo_streams > 0) {
            --stereo_streams;
            printf("add bis %d\n", bis_index);
            le_audio_base_builder_add_bis(&builder, bis_index, sizeof(bis_codec_specific_configuration_2),
                                          bis_codec_specific_configuration_2);
            --bis_count; ++bis_index;
        }
    }
    period_adv_data_len = le_audio_base_builder_get_ad_data_size(&builder);
}

static void start_broadcast() {
    // use values from table
    sampling_frequency_hz = codec_configurations[menu_sampling_frequency].samplingrate_hz;
    octets_per_frame      = codec_configurations[menu_sampling_frequency].variants[menu_variant].octets_per_frame;
    frame_duration        = codec_configurations[menu_sampling_frequency].variants[menu_variant].frame_duration;

    number_samples_per_frame = btstack_lc3_samples_per_frame(sampling_frequency_hz, frame_duration);

    const char * song_title;
#ifdef ENABLE_BOX_DEMO
    // simplified version from below for single stereo audio generator
    btstack_audio_generator_t * audio_generator = demo_playback_get_audio_generator();
    uint8_t channels = 2;
    num_iso_generators = 1;
    le_audio_demo_source_generator_t *gen = &iso_gen[0];
    le_audio_demo_util_source_configure(gen, channels, 1, sampling_frequency_hz, frame_duration, octets_per_frame);
    le_audio_demo_util_source_set_audio_generator(gen, audio_generator);
    le_audio_demo_util_source_generate_iso_frame(gen);

    song_title = demo_playback_info_get()->title;
#else
    // generate playlist for audio player
    btstack_linked_list_t playlist = audio_player_demo_util_get_playlist_instance();

    num_iso_generators = 0;
    for( int i=0, bis_count=num_bis, stereo_stream=num_stereo_streams; bis_count>0; ++i ) {
        uint8_t channels = (stereo_stream>0)?2:1;
        printf("gen[%d]( %d ) ", i, channels);
        btstack_audio_player_init(&audio_player[i], sampling_frequency_hz, channels, playlist);
        btstack_audio_player_play(&audio_player[i]);

        le_audio_demo_source_generator_t *gen = &iso_gen[i];
        le_audio_demo_util_source_configure(gen, channels, 1, sampling_frequency_hz, frame_duration, octets_per_frame);
        num_iso_generators++;

        printf(" %" PRIu32 "Hz\n", gen->sampling_frequency_hz);

        // configure and prepare first iso frame
        update_demo_util_source(i);

        if( stereo_stream > 0 ) {
            --stereo_stream;
        }
        bis_count -= channels;
    }
    song_title = btstack_audio_player_get_current_song(&audio_player[0])->title;
    printf("Song: %s\n", song_title);
#endif


    setup_periodic_advertising_data(song_title);

    // setup extended and periodic advertising
#ifdef ENABLE_BOX_DEMO
    demo_text_update("Setup extended and periodic advertising");
#endif
    setup_advertising();

    // setup big
#ifdef ENABLE_BOX_DEMO
    demo_text_update("Setup BIG");
#endif
    setup_big();

    // set timer for counter mode
    switch (broadcast_source) {
        case BROADCAST_SOURCE_COUNTER:
        case BROADCAST_SOURCE_LOOPBACK:
            btstack_run_loop_set_timer_handler(&measurement_disconnect_timer, measurement_disconnect_handler);
            btstack_run_loop_set_timer(&measurement_disconnect_timer, measurement_disconnect_time_ms);
            printf("Terminate BIG after %" PRIu32 " s\n", measurement_disconnect_time_ms / 1000);
            btstack_run_loop_add_timer(&measurement_disconnect_timer);
            break;
        default:
            break;
    }
}

static void loopback_source_count_send( hci_con_handle_t con_handle ) {
    hci_reserve_packet_buffer();

    uint16_t frame_len = speaker_stream_config.octets_per_frame;

    //    printf("%s\n", __func__);
    uint8_t * buffer = hci_get_outgoing_packet_buffer();
    // complete SDU, no TimeStamp
    little_endian_store_16(buffer, 0, ((uint16_t) con_handle) | (2 << 12));
    // len
    little_endian_store_16(buffer, 2, 0 + 4 + frame_len);
    // TimeStamp if TS flag is set
    // packet seq nr
    little_endian_store_16(buffer, 4, counter_packet_sequence_number);
    // iso sdu len
    little_endian_store_16(buffer, 6, frame_len);
    uint16_t offset = 8;
    // copy encoded payload
    memset( &buffer[offset], (uint8_t) counter_packet_sequence_number, frame_len );
    offset += frame_len;
    counter_packet_sequence_number += 1;
    //    printf("iso_packet_size: %d\n", offset );
    // send
    hci_send_iso_packet_buffer(offset);
}

static void looback_single_packet_handler(btstack_timer_source_t * ts) {
    UNUSED(ts);
    hci_request_bis_can_send_now_events(big_params.big_handle);
}

static void handle_bis_can_send_now_event(const uint8_t * packet, uint16_t size) {
    UNUSED(size);
    uint8_t bis_index = hci_event_bis_can_send_now_get_bis_index(packet);
    le_audio_demo_source_generator_t *gen = NULL;
    int channels = 0;
    uint8_t stream_index = 0;
    for(int i=0;i<num_bis;++i) {
        gen = &iso_gen[i];
        // calculate stream index relative to generator
        stream_index = bis_index - channels;
        channels += gen->num_channels;
        if( bis_index < channels ) {
            break;
        }
    }
    switch (broadcast_source) {
        case BROADCAST_SOURCE_LOOPBACK:
            loopback_source_count_send(bis_con_handles[bis_index]);
            break;
        default:
            le_audio_demo_util_source_send(gen, stream_index, bis_con_handles[bis_index]);
            break;
    }
    if ((bis_index+1) == channels ){
        // HCI LE Read TX ISO Sync does not work on NCS 2.7 or 2.7
        // bis_read_tx_time[0] = true;
        // we use timer to send individual packets
		if (broadcast_source == BROADCAST_SOURCE_LOOPBACK) {
            btstack_run_loop_set_timer_handler(&loopback_single_packet_timer, &looback_single_packet_handler);
            btstack_run_loop_set_timer(&loopback_single_packet_timer, 50);
            btstack_run_loop_add_timer(&loopback_single_packet_timer);
        } else {
            le_audio_demo_util_source_generate_iso_frame(gen);
#ifdef ENABLE_BOX_DEMO
			demo_handle_playback_audio(channels, gen->num_samples_per_frame, gen->pcm);
#endif
            hci_request_bis_can_send_now_events(big_params.big_handle);
        }
    }
}

static void packet_handler (uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    UNUSED(channel);
    UNUSED(size);
    if (packet_type != HCI_EVENT_PACKET) return;
    uint8_t bis_index;
    uint8_t i;

    switch (packet[0]) {
        case BTSTACK_EVENT_STATE:
            switch(btstack_event_state_get_state(packet)) {
                case HCI_STATE_WORKING:
#ifdef ENABLE_DEMO_MODE
                    // start broadcast automatically, mod player, 48_5_1
                    num_bis = 1;
                    menu_sampling_frequency = 5;
                    menu_variant = 4;
                    start_broadcast();
#elif defined(ENABLE_BOX_DEMO)
                    demo_text_update("BTstack up and running");
                    start_broadcast();
#elif defined( NRF5340_BROADCAST_MODE )
                    num_bis = 1;
                    menu_sampling_frequency = 5;
                    menu_variant = 1;
#else
                    show_usage();
                    printf("Please select sample frequency and variation, then start broadcast\n");
#endif
                    break;
                case HCI_STATE_OFF:
                    printf("Goodbye\n");
                    exit(0);
                    break;
                default:
                    break;
            }
            break;
        case HCI_EVENT_COMMAND_COMPLETE:
            if ((hci_event_command_complete_get_command_opcode(packet)) == HCI_OPCODE_HCI_LE_READ_ISO_TX_SYNC) {
                const uint8_t * return_params = hci_event_command_complete_get_return_parameters(packet);
                hci_con_handle_t handle = little_endian_read_16(return_params, 1);
                uint16_t packet_sequence_number = little_endian_read_16(return_params, 3);
                // we sent READ ISO TX after sending a packet. We expect it to return the packet sequence number
                // of the previously sent packet, so we'll use this number + 1 as the new outgoing sequence number
                for (i=0;i<num_bis;i++) {
                    if (handle == bis_con_handles[i]) {
                        log_info("our seq %u, tx seq %u", counter_packet_sequence_number, packet_sequence_number);
                        counter_packet_sequence_number = packet_sequence_number + 1;
                    }
                }
            }
            break;
        case HCI_EVENT_META_GAP:
            switch (hci_event_gap_meta_get_subevent_code(packet)){
                case GAP_SUBEVENT_BIG_CREATED: {
                    uint8_t event_num_bis = gap_subevent_big_created_get_num_bis(packet);
                    printf("BIG Created\n");
                    printf("- ISO Interval: %u us\n", gap_subevent_big_created_get_iso_interval_1250us(packet) * 1250);
                    printf("- BIS Connection handles: ");
                    for (bis_index=0;bis_index<event_num_bis;bis_index++){
                        bis_con_handles[bis_index] = gap_subevent_big_created_get_bis_con_handles(packet, bis_index);
                        printf("0x%04x ", bis_con_handles[bis_index]);
                    }
                    printf("\n");

                    app_state = APP_STREAMING;

#ifdef ENABLE_BOX_DEMO
                    demo_text_update("Start streaming");
#else
                    printf("Start streaming\n");
#endif
                    hci_request_bis_can_send_now_events(big_params.big_handle);
#ifdef ENABLE_BOX_DEMO
                    demo_handle_playback_started();
#endif
                    break;
                }
                case GAP_SUBEVENT_BIG_TERMINATED:
#ifdef ENABLE_BOX_DEMO
                    demo_text_update("BIG terminated");
#else
                    printf("BIG TERMINATED\n");
#endif

                    switch (broadcast_source) {
                        case BROADCAST_SOURCE_COUNTER:
                        case BROADCAST_SOURCE_LOOPBACK:
                            // shut down
                            printf("EXIT\n");
                            btstack_run_loop_trigger_exit();
                            break;
                        default:
                            break;
                    }
                    break;
                default:
                    break;
            }
            break;
        case HCI_EVENT_BIS_CAN_SEND_NOW:
            handle_bis_can_send_now_event(packet, size);
            break;
        default:
            break;
    }

    // Read TX ISO Time
    for (i=0;i<num_bis;i++) {
        if (bis_read_tx_time[i]) {
            if (hci_can_send_command_packet_now()) {
                bis_read_tx_time[i] = false;
                hci_send_cmd(&hci_le_read_iso_tx_sync, bis_con_handles[i]);
            }
        }
    }
}

#ifndef ENABLE_BOX_DEMO
static void show_usage(void){
    printf("\n--- LE Audio Broadcast Source Test Console ---\n");
    print_config();
    printf("---\n");
    printf("m - add mono subgroup\n");
    printf("r - add stereo subgroup (reset mono subgroups)\n");
    printf("e - toggle encryption\n");
    printf("f - next sampling frequency\n");
    printf("v - next codec variant\n");
    printf("x - next song\n");
    printf("s - start broadcast\n");
    printf("q - stop broadcast\n");
    printf("---\n");
}

static void update_num_bis(void) {
    num_bis = num_mono_streams + 2 * num_stereo_streams;
    if (num_bis > MAX_NUM_BIS) {
        num_mono_streams = 0;
        num_stereo_streams = 0;
        num_bis = 0;
    }
}

static void stdin_process(char c){
    switch (c){
        case 'm':
            if (app_state != APP_IDLE){
                printf("Codec configuration can only be changed in idle state\n");
                break;
            }
            num_mono_streams++;
            update_num_bis();
            print_config();
            break;
        case 'r':
            if (app_state != APP_IDLE){
                printf("Codec configuration can only be changed in idle state\n");
                break;
            }
            if (num_mono_streams) {
                printf("Reset Mono subgroups\n");
                num_mono_streams = 0;
            }
            num_stereo_streams++;
            update_num_bis();
            print_config();
            break;
        case 'e':
            if (app_state != APP_IDLE){
                printf("Encryption can only be changed in idle state\n");
                break;
            }
            encryption = 1 - encryption;
            print_config();
            break;
        case 'f':
            if (app_state != APP_IDLE){
                printf("Codec configuration can only be changed in idle state\n");
                break;
            }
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
            if (app_state != APP_IDLE){
                printf("Codec configuration can only be changed in idle state\n");
                break;
            }
            menu_variant++;
            if (menu_variant >= codec_configurations[menu_sampling_frequency].num_variants){
                menu_variant = 0;
            }
            print_config();
            break;
        case 's':
            if (app_state != APP_IDLE){
                printf("Cannot start broadcast - not in idle state\n");
                break;
            }
            start_broadcast();
            break;
        case 'x':
            for (int i=0;i<num_iso_generators;i++) {
                btstack_audio_player_next_song(&audio_player[i]);
            }
            printf("Next song: %s\n", btstack_audio_player_get_current_song(&audio_player[0])->title);
            setup_periodic_advertising_data(btstack_audio_player_get_current_song(&audio_player[0])->title);
            gap_periodic_advertising_set_data(adv_handle, period_adv_data_len, period_adv_data);
            break;
        case 'q':
            stop_broadcast();
            break;
        case '\n':
        case '\r':
            break;
        default:
            show_usage();
            break;
    }
}
#endif

static const char short_options[] = "c:e:o:t:vVha:";

static const struct option long_options[] = {
    {"audio_config",            required_argument, NULL, 'a'},
    {"codec_config",            required_argument, NULL, 'c'},
    {"qos_setting",             required_argument, NULL, 'e'},
    {"mode",                    required_argument, NULL, 'o'},
    {"timeout",                 required_argument, NULL, 't'},
    {"verbose",                 no_argument,       NULL, 'v'},
    {"version",                 no_argument,       NULL, 'V'},
    {"help",                    no_argument,       NULL, 'h'},
    {NULL,                      no_argument,       NULL, '\0'}
};

static const char *help_options[] = {
    "audio configuration",
    "specify Codec configuration according to specification eg. \"48_1\"",
    "specify QoS Setting according to specification eg. \"48_4_g\"",
    "operation mode eg. sine, mod, recording or counter",
    "terminate timeout in counter mode in ms",
    "verbose mode",
    "display version number",
    "give this help",
};

static void usage(const char* filename)
{
    int i;
    printf( "Usage: %s [OPTION]...\n", filename );
    printf("Connect to a LE audio headset sending/receiving audio.\n");
    for( i=0; long_options[i].name != 0; i++)
    {
        printf("--%s|-%c\t\t%s\n", long_options[i].name, long_options[i].val, help_options[i] );
    }
}

static void set_codec_config( const char *name ) {
    stream_config_t *stream_config = &speaker_stream_config;
    for( int i=0; i<6; ++i ) {
        for( int j=0; j<codec_configurations[i].num_variants; ++j ) {
            if( !strcmp( codec_configurations[i].variants[j].name, name) ) {
                menu_sampling_frequency = i;
                menu_variant = j;

                stream_config->codec_config_name = codec_configurations[i].variants[j].name;
                stream_config->sampling_frequency_hz = codec_configurations[i].samplingrate_hz;
                stream_config->sampling_frequency_index = codec_configurations[i].samplingrate_index;
                stream_config->frame_duration = codec_configurations[i].variants[j].frame_duration;
                stream_config->octets_per_frame = codec_configurations[i].variants[j].octets_per_frame;
                return;
            }
        }
    }
    printf("unknown codec config: \"%s\"\n", name);
}

static void set_qos_config( const char *set_name ) {
    stream_config_t *stream_config = &speaker_stream_config;
    for( uint8_t i=0; i < (uint8_t)(sizeof(qos_configs)/sizeof(qos_config_t)); ++i ) {
        if( !strcmp(qos_configs[i].set_name, set_name) ) {
            set_codec_config( qos_configs[i].codec_config );
            stream_config->set_name = qos_configs[i].set_name;
            stream_config->max_transport_latency_ms = qos_configs[i].max_transport_latency;
            stream_config->retransmissions = qos_configs[i].retransmissions;
            stream_config->presentation_delay_ms = qos_configs[i].presentation_delay;
            return;
        }
    }
    printf("unknown qos config:\"%s\"\n", set_name);
}

static void set_audio_config( const char *name ) {
    for( uint8_t i=0; i<(uint8_t)(sizeof(audio_configs)/sizeof(audio_config_t)); ++i ) {
        if( !strcmp(audio_configs[i].name, name) ) {
            audio_config = &audio_configs[i];
            return;
        }
    }
    printf("unknown audio config \"%s\"!\n", name);
}

typedef struct {
    const char *name;
    int id;
} broadcast_source_type_t;

static const broadcast_source_type_t broadcast_source_types[] = {
    { "player",    BROADCAST_SOURCE_PLAYER    },
    { "counter",   BROADCAST_SOURCE_COUNTER   },
    { "loopback",  BROADCAST_SOURCE_LOOPBACK  },
};

#ifdef ENABLE_BOX_DEMO
void le_audio_broadcast_source_update_playback_info(void) {
    if (app_state == APP_STREAMING) {
        // get current song, update periodic advertising
        const char * song_title = demo_playback_info_get()->title;
        setup_periodic_advertising_data(song_title);
        gap_periodic_advertising_set_data(adv_handle, period_adv_data_len, period_adv_data);
    }
}
#define btstack_main btstack_main_broadcast_source
#endif

int btstack_main(int argc, char * argv[]);
int btstack_main(int argc, char * argv[]){

    // default config: 48_4_2
    menu_sampling_frequency = 5;
    menu_variant = 3;
    num_bis = 2;
    num_stereo_streams = 1;
    num_mono_streams = 0;

    opterr = 0;
    int opt;
    while ((opt = getopt_long(argc, argv, short_options, long_options, NULL)) != -1)
    {
        if( opt == '?' ) {
            optind++;
            continue;
        }
        switch (opt)
        {
            case 'a':
                set_audio_config( optarg );
                break;
            case 'c':
                set_codec_config( optarg );
                break;
            case 'e':
                set_qos_config( optarg );
                break;
            case 'o':
                for( uint8_t i=0; i<(uint8_t)(sizeof(broadcast_source_types)/sizeof(broadcast_source_type_t)); ++i ) {
                    if( !strcmp( broadcast_source_types[i].name, optarg ) ) {
                        broadcast_source = broadcast_source_types[i].id;
                        break;
                    }
                }
                break;
            case 't': {
                int value = atoi(optarg);
                if( value != 0 ) {
                    measurement_disconnect_time_ms = value;
                } else {
                    printf("invalid timeout value specified: %s\n", optarg);
                }
                break;
            }
            case 'h':
                default:
                    usage(argv[0]);
            exit(EXIT_FAILURE);
        }
    }
    print_config();

    // register for HCI events
    hci_event_callback_registration.callback = &packet_handler;
    hci_add_event_handler(&hci_event_callback_registration);

    // register for BIS Can Send Now events
    hci_register_iso_packet_handler(&packet_handler);

    // setup audio processing
    for( int i=0; i<MAX_NUM_BIS; ++i) {
        le_audio_demo_source_generator_t *gen = &iso_gen[i];
        le_audio_demo_util_source_init(gen);
    }

    // queue upt to 2 iso packets
    hci_set_num_iso_packets_to_queue(2);

    // turn on!
    hci_power_control(HCI_POWER_ON);

#ifndef ENABLE_BOX_DEMO
    btstack_stdin_setup(stdin_process);
#endif
    return 0;
}
