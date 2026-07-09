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

#define BTSTACK_FILE__ "le_audio_unicast_gateway.c"

/*
 * LE Audio Unicast Gateway
 */

#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <getopt.h>

#include "btstack.h"
#include "btstack_tlv.h"

#include "le_audio_demo_util_sink.h"
#include "le_audio_demo_util_source.h"

#include "le_audio_unicast_gateway.h"

#include "audio_player_demo_util.h"

#ifdef ENABLE_BOX_DEMO
#include "demo_ui.h"
#endif

static le_audio_demo_source_generator_t iso_gen;

// test configuration
// #define READ_TX_ISO_TIME

#define USE_HEADSET_QOS_CONFIGURATION

// max config
#define MAX_NUM_CIS 5
#define MAX_NUM_SERVERS 5
#define MAX_SAMPLES_PER_FRAME 480
#define MAX_LC3_FRAME_BYTES   155

#define NR_RSI_ENTRIES 5

#define SET_DISCOVERY_TIMEOUT_MS 15000

#define PEER_NAME_LEN 31

#define CIG_ID_INVALID 0xff

// support for multi-channel audio using custom input device
#ifdef HAVE_PORTAUDIO
// #define INPUT_DEVICE_NAME "4-chan"
#endif

#define ANSI_COLOR_RED     "\x1b[31m"
#define ANSI_COLOR_GREEN   "\x1b[32m"
#define ANSI_COLOR_YELLOW  "\x1b[33m"
#define ANSI_COLOR_BLUE    "\x1b[34m"
#define ANSI_COLOR_MAGENTA "\x1b[35m"
#define ANSI_COLOR_CYAN    "\x1b[36m"
#define ANSI_COLOR_RESET   "\x1b[0m"

// known headsets
static const char * known_headsets[] = {
    "ZenHybridPro",
    "NRF5340_AUDIO"
};

static btstack_packet_callback_registration_t hci_event_callback_registration;
static btstack_packet_callback_registration_t sm_event_callback_registration;

static void ascs_client_event_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size);
static void csis_client_event_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size);

static enum {
    APP_W4_WORKING,
    APP_IDLE,
    APP_W4_UNICAST_SINK_ADV,
    APP_W4_COORDINATED_SET_INFO,
    APP_W4_COORDINATED_SET_ADV,
    APP_CONNECT_TO_NEXT_MEMBER,
    APP_W4_MEMBER_CONNECTED,
    APP_SET_CONNECTED,
    APP_CIG_CREATED,
    APP_STREAMING,
    APP_DISCONNECTING,
} app_state = APP_W4_WORKING;

// remote devices
typedef enum {
    SERVER_IDLE,
    SERVER_READY,
    SERVER_W4_CONNECTED,
    SERVER_W4_ENCRYPTED,
    SERVER_ENCRYPTED,
    SERVER_W4_CSIS_CONNECTED,
    SERVER_CSIS_QUERY_COMPLETED,
    SERVER_W4_ALL_MEMBERS,
    SERVER_VCS_W2_CONNECT,
    SERVER_VCS_W4_CONNECTED,
    SERVER_PACS_W2_CONNECT,
    SERVER_PACS_W4_CONNECTED,
    SERVER_PACS_W4_SUPPORTED_CONTEXTS,
    SERVER_PACS_W4_AVAILABLE_CONTEXTS,
    SERVER_PACS_W4_AUDIO_LOCATIONS_SINK,
    SERVER_PACS_W4_AUDIO_LOCATIONS_SOURCE,
    SERVER_PACS_W4_SINK_PACS,
    SERVER_PACS_W4_SOURCE_PACS,
    SERVER_ASCS_W2_CONNECT,
    SERVER_ASCS_W4_CONNECTED,
    SERVER_ASCS_CONNECTED,
    SERVER_ASCS_W2_CONFIGURE_CODEC,
    SERVER_ASCS_W4_CODEC_CONFIGURED,
    SERVER_ASCS_CODEC_CONFIGURED,
    SERVER_ASCS_W4_QOS_CONFIGURED,
    SERVER_ASCS_QOS_CONFIGURED,
    SERVER_ASCS_W2_ENABLE,
    SERVER_ASCS_W4_ENABLING,
    SERVER_ASCS_ENABLING,
    SERVER_ASCS_W2_RECEIVER_READY,
    SERVER_ASCS_W4_RECEIVER_READY_COMPLETE,
    SERVER_ASCS_W4_STREAMING,
    SERVER_ASCS_STREAMING,
    SERVER_DISCONNECT,
    SERVER_W4_DISCONNECTED
} server_state_t;


// debugging
#define ENUM_TO_STRING(value) [value] = #value
#ifdef DEBUG_APP_STATE
static const char *app_state_to_string[] = {
    ENUM_TO_STRING(APP_W4_WORKING),
    ENUM_TO_STRING(APP_IDLE),
    ENUM_TO_STRING(APP_W4_UNICAST_SINK_ADV),
    ENUM_TO_STRING(APP_W4_COORDINATED_SET_INFO),
    ENUM_TO_STRING(APP_W4_COORDINATED_SET_ADV),
    ENUM_TO_STRING(APP_CONNECT_TO_NEXT_MEMBER),
    ENUM_TO_STRING(APP_W4_MEMBER_CONNECTED),
    ENUM_TO_STRING(APP_SET_CONNECTED),
    ENUM_TO_STRING(APP_CIG_CREATED),
    ENUM_TO_STRING(APP_STREAMING),
    ENUM_TO_STRING(APP_DISCONNECTING),
};
#endif

static const char *server_state_to_string[] = {
    ENUM_TO_STRING(SERVER_IDLE),
    ENUM_TO_STRING(SERVER_READY),
    ENUM_TO_STRING(SERVER_W4_CONNECTED),
    ENUM_TO_STRING(SERVER_W4_ENCRYPTED),
    ENUM_TO_STRING(SERVER_ENCRYPTED),
    ENUM_TO_STRING(SERVER_W4_CSIS_CONNECTED),
    ENUM_TO_STRING(SERVER_CSIS_QUERY_COMPLETED),
    ENUM_TO_STRING(SERVER_W4_ALL_MEMBERS),
    ENUM_TO_STRING(SERVER_PACS_W2_CONNECT),
    ENUM_TO_STRING(SERVER_PACS_W4_CONNECTED),
    ENUM_TO_STRING(SERVER_PACS_W4_SUPPORTED_CONTEXTS),
    ENUM_TO_STRING(SERVER_PACS_W4_AVAILABLE_CONTEXTS),
    ENUM_TO_STRING(SERVER_PACS_W4_AUDIO_LOCATIONS_SINK),
    ENUM_TO_STRING(SERVER_PACS_W4_AUDIO_LOCATIONS_SOURCE),
    ENUM_TO_STRING(SERVER_PACS_W4_SINK_PACS),
    ENUM_TO_STRING(SERVER_PACS_W4_SOURCE_PACS),
    ENUM_TO_STRING(SERVER_ASCS_W2_CONNECT),
    ENUM_TO_STRING(SERVER_ASCS_W4_CONNECTED),
    ENUM_TO_STRING(SERVER_ASCS_CONNECTED),
    ENUM_TO_STRING(SERVER_ASCS_W4_CODEC_CONFIGURED),
    ENUM_TO_STRING(SERVER_ASCS_CODEC_CONFIGURED),
    ENUM_TO_STRING(SERVER_ASCS_W4_QOS_CONFIGURED),
    ENUM_TO_STRING(SERVER_ASCS_QOS_CONFIGURED),
    ENUM_TO_STRING(SERVER_ASCS_W2_ENABLE),
    ENUM_TO_STRING(SERVER_ASCS_W4_ENABLING),
    ENUM_TO_STRING(SERVER_ASCS_ENABLING),
    ENUM_TO_STRING(SERVER_ASCS_W2_RECEIVER_READY),
    ENUM_TO_STRING(SERVER_ASCS_W4_RECEIVER_READY_COMPLETE),
    ENUM_TO_STRING(SERVER_ASCS_W4_STREAMING),
    ENUM_TO_STRING(SERVER_ASCS_STREAMING),
    ENUM_TO_STRING(SERVER_DISCONNECT),
    ENUM_TO_STRING(SERVER_W4_DISCONNECTED),
};

#ifdef DEBUG_SUBEVENT
static const char *subevent_to_string[] = {
    ENUM_TO_STRING(LEAUDIO_SUBEVENT_ASCS_CLIENT_CONNECTED),
    ENUM_TO_STRING(LEAUDIO_SUBEVENT_ASCS_CLIENT_DISCONNECTED),
    ENUM_TO_STRING(LEAUDIO_SUBEVENT_ASCS_CLIENT_CODEC_CONFIGURATION),
    ENUM_TO_STRING(LEAUDIO_SUBEVENT_ASCS_CLIENT_QOS_CONFIGURATION),
    ENUM_TO_STRING(LEAUDIO_SUBEVENT_ASCS_CLIENT_METADATA),
    ENUM_TO_STRING(LEAUDIO_SUBEVENT_ASCS_CLIENT_CONTROL_POINT_OPERATION_RESPONSE),
    ENUM_TO_STRING(LEAUDIO_SUBEVENT_ASCS_CLIENT_STREAMENDPOINT_STATE),
};
#endif

static void print_server_state( int state ) {
#ifdef DEBUG_SERVER_STATE
    printf( ANSI_COLOR_BLUE "%s" ANSI_COLOR_RESET "\n", server_state_to_string[state] );
#else
    UNUSED(state);
#endif
}

static void print_subevent( int event ) {
#ifdef DEBUG_SUBEVENT
    printf( ANSI_COLOR_GREEN "%s" ANSI_COLOR_RESET "\n", subevent_to_string[event] );
#else
    UNUSED(event);
#endif
}

#define VCS_CONNECTIONS_MAX_NUM 5

typedef struct {
    // CSIS
    uint8_t  sirk[16];
    uint8_t  coordinated_set_size;

    // PACS
    uint16_t pacs_available_contexts_sink;
    uint16_t pacs_available_contexts_source;
    uint32_t pacs_audio_locations_sink;
    uint32_t pacs_audio_locations_source;
    uint32_t pacs_max_audio_channels_sink;
} le_audio_unicast_gateway_cache_t;

typedef struct {
    uint8_t server_id;

    bd_addr_t        remote_addr;
    bd_addr_type_t   remote_type;

    hci_con_handle_t acl_con_handle;

    server_state_t server_state;

    // cached csis / pacs / ..
    le_audio_unicast_gateway_cache_t cached;
    bool cache_restored;

    // csis
    csis_client_connection_t csis_connection;
    uint16_t csis_cid;

    // pacs
    pacs_client_connection_t pacs_connection;
    uint16_t pacs_cid;

    // ascs
    ascs_client_connection_t ascs_connection;
    ascs_streamendpoint_characteristic_t streamendpoint_characteristics[ASCS_CLIENT_STREAMENDPOINTS_MAX_COUNT];
    uint16_t ascs_cid;

    uint8_t  ascs_num_sink_ases_available;
    uint8_t  ascs_num_source_ases_available;
    uint8_t  ascs_sink_ase_ids[MAX_NR_ASCS_CLIENT_SINK_ENDPOINTS];
    uint8_t  ascs_source_ase_ids[MAX_NR_ASCS_CLIENT_SOURCE_ENDPOINTS];

    uint8_t  ascs_num_sink_ases_used;
    uint8_t  ascs_num_source_ases_used;
    uint8_t  ascs_ase_ids[ASCS_CLIENT_STREAMENDPOINTS_MAX_COUNT];
    uint8_t  ascs_ase_roles[ASCS_CLIENT_STREAMENDPOINTS_MAX_COUNT];
    bool     ascs_ase_streaming[ASCS_CLIENT_STREAMENDPOINTS_MAX_COUNT];
    uint8_t  ascs_ase_cis_ids[ASCS_CLIENT_STREAMENDPOINTS_MAX_COUNT];
    uint32_t ascs_ase_audio_locations_sink[ASCS_CLIENT_STREAMENDPOINTS_MAX_COUNT];

    uint8_t  ascs_selected_ases_num;
    bool     ascs_have_sink_ase;
    bool     ascs_have_source_ase;
    uint8_t  ascs_sink_audio_location_index;

    // used to perform operation on all ASEs
    uint8_t  ascs_operation_ase_index;

    uint8_t sink_channel_allocation;

    //vcs 
    uint16_t vcs_cid;
    vcs_client_connection_t vcs_connection;
    aics_client_connection_t vcs_aics_connections[VCS_CONNECTIONS_MAX_NUM];
    vocs_client_connection_t vcs_vocs_connections[VCS_CONNECTIONS_MAX_NUM];
} server_t;

static server_t servers[MAX_NUM_SERVERS];
static uint8_t num_active_servers;
static bool enable_microphone;
static bool enable_speaker;

// CSIS Find Set Members
static csis_client_rsi_entry_t rsi_entries[NR_RSI_ENTRIES];

// Timeout for Set Discovery
static btstack_timer_source_t set_discovery_timer;

// MCS
typedef struct {
    media_control_service_server_t media_server;
    uint16_t id;
    uint8_t playback_speed_index;
    uint8_t seeking_speed_index;
    bool    seeking_forward;
    // mcs_media_state_t media_state;
} mcs_media_player_t;

static mcs_media_player_t generic_media_player;

// ascs client
static ascs_client_codec_configuration_t ascs_codec_configuration_request;
static le_audio_metadata_t ascs_metadata;
static ascs_server_codec_configuration_t codec_configuration;

static le_audio_cig_t        cig;
static le_audio_cig_params_t cig_params;
static uint16_t              cig_id;

static uint16_t iso_interval_1250us;
static uint8_t  flush_timeout;

static hci_con_handle_t cis_con_handles[MAX_NUM_CIS];
static hci_con_handle_t acl_con_handles[MAX_NUM_CIS];
static bool cis_established[MAX_NUM_CIS];
static bool cis_read_tx_time[MAX_NUM_CIS];

static ascs_qos_configuration_t ascs_qos_configuration;


// sink configuration
static uint8_t num_servers = 1;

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

static stream_config_t microphone_stream_config = {
    .set_name = "16_2_1",
    .codec_config_name = "16_2",
    .sampling_frequency_hz = 16000,
    .sampling_frequency_index = 3,
    .channels = 1,
    .frame_duration = BTSTACK_LC3_FRAME_DURATION_10000US,
    .octets_per_frame = 40,
    .max_transport_latency_ms = 10,
    .retransmissions = 2,
    .presentation_delay_ms = 40000,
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
    {    "ac1", 1, 1, {1}, {0},  {CIS_UNI} },
    {    "ac2", 1, 1, {0}, {1},  {CIS_UNI} },
    {    "ac3", 1, 1, {1}, {1},  {CIS_BID} },
    {    "ac4", 1, 1, {2}, {0},  {CIS_UNI} },
    {    "ac5", 1, 1, {2},  {1}, {CIS_BID} },
    {   "ac6i", 2, 1, {1, 1}, {0, 0},{CIS_UNI, CIS_UNI} },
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

// codec menu
static uint8_t menu_sampling_frequency;
static uint8_t menu_variant;

// audio producer
static uint32_t loopback_disconnect_time_ms = 10000;
static btstack_timer_source_t loopback_disconnect_timer;
static void loopback_init();
static uint8_t loopback_in_cis_id;
static uint8_t loopback_out_cis_id;
static hci_con_handle_t loopback_in_cis_handle;
static hci_con_handle_t loopback_out_cis_handle;
typedef enum {
    UNICAST_SOURCE_PLAYER = 0,
    UNICAST_SOURCE_COUNTER,
    UNICAST_SOURCE_LOOPBACK,
} unicast_source_t;
static unicast_source_t unicast_source = UNICAST_SOURCE_PLAYER;

#ifndef ENABLE_BOX_DEMO
static btstack_audio_player_t audio_player;;
#endif

// enumerate default codec configs
static const struct {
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
    const char *codec_config;
    unsigned retransmissions;
    unsigned max_transport_latency;
    unsigned presentation_delay;
} qos_config_t;

static const qos_config_t qos_configs[] = {
    // GMAP QOS configs
    { "16_1_gs",  "16_1",  1,  15, 60000 },
    { "16_2_gs",  "16_2",  1,  20, 60000 },
    { "32_1_gs",  "32_1",  1,  15, 60000 },
    { "32_2_gs",  "32_2",  1,  20, 60000 },
    { "48_1_gs",  "48_1",  1,  15, 60000 },
    { "48_2_gs",  "48_2",  1,  20, 60000 },
    { "32_1_gr",  "32_1",  1,  15, 10000 },
    { "32_2_gr",  "32_2",  1,  20, 10000 },
    { "48_1_gr",  "48_1",  1,  15, 10000 },
    { "48_2_gr",  "48_2",  1,  20, 10000 },
    { "48_3_gr",  "48_3",  1,  15, 10000 },
    { "48_4_gr",  "48_4",  1,  20, 10000 },
    // BAP QOS configs
    // low latency
    {   "8_1_1",   "8_1",  2,   8, 40000 },
    {   "8_2_1",   "8_2",  2,  10, 40000 },
    {  "16_1_1",  "16_1",  2,   8, 40000 },
    {  "16_2_1",  "16_2",  2,  10, 40000 },
    {  "24_1_1",  "24_1",  2,   8, 40000 },
    {  "24_2_1",  "24_2",  2,  10, 40000 },
    {  "32_1_1",  "32_1",  2,   8, 40000 },
    {  "32_2_1",  "32_2",  2,  10, 40000 },
    { "441_1_1", "441_1",  5,  24, 40000 },
    { "441_2_1", "441_2",  5,  31, 40000 },
    {  "48_1_1",  "48_1",  5,  15, 40000 },
    {  "48_2_1",  "48_2",  5,  20, 40000 },
    {  "48_3_1",  "48_3",  5,  15, 40000 },
    {  "48_4_1",  "48_4",  5,  20, 40000 },
    {  "48_5_1",  "48_5",  5,  15, 40000 },
    {  "48_6_1",  "48_6",  5,  20, 40000 },
    // high-reliability
    {   "8_1_2",   "8_1", 13,  75, 40000 },
    {   "8_2_2",   "8_2", 13,  95, 40000 },
    {  "16_1_2",  "16_1", 13,  75, 40000 },
    {  "16_2_2",  "16_2", 13,  95, 40000 },
    {  "24_1_2",  "24_1", 13,  75, 40000 },
    {  "24_2_2",  "24_2", 13,  95, 40000 },
    {  "32_1_2",  "32_1", 13,  75, 40000 },
    {  "32_2_2",  "32_2", 13,  95, 40000 },
    { "441_1_2", "441_1", 13,  80, 40000 },
    { "441_2_2", "441_2", 13,  85, 40000 },
    {  "48_1_2",  "48_1", 13,  75, 40000 },
    {  "48_2_2",  "48_2", 13,  95, 40000 },
    {  "48_3_2",  "48_3", 13,  75, 40000 },
    {  "48_4_2",  "48_4", 13, 100, 40000 },
    {  "48_5_2",  "48_5", 13,  75, 40000 },
    {  "48_6_2",  "48_6", 13, 100, 40000 },
};

#ifndef ENABLE_BOX_DEMO
static void show_usage(void);
static void le_audio_unicast_gateway_previous_song(void);
static void le_audio_unicast_gateway_next_song(void);
#endif
static void app_run(void);
static void loopback_disconnect_handler(btstack_timer_source_t * ts);
static void vcs_client_event_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size);
static void set_audio_config( const char *name );
static void pacs_client_event_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size);
static void ascs_client_event_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size);
static void app_start_unicast(void);

static void print_config(void) {
    static const char * generator[] = { "Audio Player", "Counter Mode (test)", "Loopback (test)"};
    if( audio_config != NULL ) {
        printf("Audio Config selected: %s\n", audio_config->name );
    }
    if( enable_speaker ) {
        printf("Speaker Config '%s' -> %u, %s ms, %u octets - %s\n",
            speaker_stream_config.codec_config_name,
            speaker_stream_config.sampling_frequency_hz,
            speaker_stream_config.frame_duration == BTSTACK_LC3_FRAME_DURATION_7500US ? "7.5" : "10",
            speaker_stream_config.octets_per_frame,

            generator[unicast_source]);
    }
    if( enable_microphone ) {
        printf("Microphone Config '%s' -> %u, %s ms, %u octets\n",
            microphone_stream_config.codec_config_name,
            microphone_stream_config.sampling_frequency_hz,
            microphone_stream_config.frame_duration == BTSTACK_LC3_FRAME_DURATION_7500US ? "7.5" : "10",
            microphone_stream_config.octets_per_frame);
    }
}

static server_t * server_for_acl_con_handle(hci_con_handle_t acl_con_handle){
    uint8_t i;
    for (i=0; i < num_active_servers; i++){
        server_t * server = &servers[i];
        if (server->acl_con_handle == acl_con_handle){
            return server;
        }
    }
    return NULL;
}

static server_t * server_for_ascs_cid(uint16_t ascs_cid){
    uint8_t i;
    for (i=0; i < num_active_servers; i++){
        server_t * server = &servers[i];
        if (server->ascs_cid == ascs_cid){
            return server;
        }
    }
    return NULL;
}

static server_t * server_for_pacs_cid(uint16_t ascs_cid){
    uint8_t i;
    for (i=0; i < num_active_servers; i++){
        server_t * server = &servers[i];
        if (server->pacs_cid == ascs_cid){
            return server;
        }
    }
    return NULL;
}

static server_t * server_for_csis_cid(uint16_t csis_cid){
    uint8_t i;
    for (i=0; i < num_active_servers; i++){
        server_t * server = &servers[i];
        if (server->csis_cid == csis_cid){
            return server;
        }
    }
    return NULL;
}

static server_t * server_for_vcs_cid(uint16_t vcs_cid){
    uint8_t i;
    for (i=0; i < num_active_servers; i++){
        server_t * server = &servers[i];
        if (server->vcs_cid == vcs_cid){
            return server;
        }
    }
    return NULL;
}

static bool servers_in_state(server_state_t state){
    uint8_t i;
    for (i=0; i < num_active_servers; i++){
        server_t * server = &servers[i];
        if (server->server_state != state){
            return false;
        }
    }
    return true;
}

static void servers_set_state(server_state_t state){
    uint8_t i;
    for (i=0; i < num_active_servers; i++){
        server_t * server = &servers[i];
        server->server_state = state;
    }
}

// Application-level caching
#ifdef ENABLE_APP_CACHING
static uint32_t le_audio_unicast_gateway_tag_for_index(uint8_t index) {
    return (((uint8_t)'L') << 24u) | (((uint8_t)'A') << 16u) | (((uint8_t)'G') << 8u) | index;
}
#endif

static void le_audio_unicast_gateway_handle_deleted_bonding(int device_index) {
#ifdef ENABLE_APP_CACHING
    log_info("Delete application level caching for %u", device_index);
    const btstack_tlv_t * tlv_impl = NULL;
    void * tlv_context;
    btstack_tlv_get_instance(&tlv_impl, &tlv_context);
    if (!tlv_impl) return;
    uint32_t tag = le_audio_unicast_gateway_tag_for_index(device_index);
    int len = tlv_impl->get_tag(tlv_context, tag, NULL, 0);
    if (len != 0) {
        tlv_impl->delete_tag(tlv_context, tag);
    }
#else
    UNUSED(device_index);
#endif
}

static void le_audio_unicast_gateway_csis_and_pacs_completed(server_t *server) {
#ifdef ENABLE_APP_CACHING
    int index = sm_le_device_index(server->acl_con_handle);
    if (index >= 0) {
        log_info("Cache application-level data for %u", index);
        const btstack_tlv_t * tlv_impl = NULL;
        void * tlv_context;
        btstack_tlv_get_instance(&tlv_impl, &tlv_context);
        if (!tlv_impl) return;
        uint32_t tag = le_audio_unicast_gateway_tag_for_index(index);
        tlv_impl->store_tag(tlv_context, tag, (const uint8_t *) &server->cached, sizeof(le_audio_unicast_gateway_cache_t));
    }
#else
    UNUSED(server);
#endif
}

static void le_audio_unicast_gateway_restore_cache(server_t * server) {
#ifdef ENABLE_APP_CACHING
    int index = sm_le_device_index(server->acl_con_handle);
    if (index >= 0) {
        log_info("Restore application-level data for %u", index);
        const btstack_tlv_t * tlv_impl = NULL;
        void * tlv_context;
        btstack_tlv_get_instance(&tlv_impl, &tlv_context);
        if (!tlv_impl) return;
        uint32_t tag = le_audio_unicast_gateway_tag_for_index(index);
        int len = tlv_impl->get_tag(tlv_context, tag, NULL, 0);
        if (len != 0) {
            tlv_impl->get_tag(tlv_context, tag,  (uint8_t *) &server->cached, sizeof(le_audio_unicast_gateway_cache_t));
            server->cache_restored = true;
        }
    }
#else
    UNUSED(server);
#endif
}

static void configure_audio_stream(void) {
    btstack_audio_generator_t * audio_generator;

#ifdef ENABLE_BOX_DEMO
    // get audio generator from demo
    audio_generator = demo_playback_get_audio_generator();
#else
    // generate playlist for audio player
    btstack_linked_list_t playlist = audio_player_demo_util_get_playlist_instance();

    // setup audio player
    btstack_audio_player_init(&audio_player, speaker_stream_config.sampling_frequency_hz, speaker_stream_config.channels, playlist);
    btstack_audio_player_play(&audio_player);

    // get audio generator from player
    audio_generator = btstack_audio_player_get_generator(&audio_player);
#endif

    uint8_t num_streams = cig_params.num_cis;
    uint8_t num_channels_per_stream = speaker_stream_config.channels / num_streams;
    printf("Audio Configuration Source:\n");
    printf(" - num_streams                            %d\n", num_streams);
    printf(" - num_channels_per_stream                %d\n", num_channels_per_stream);
    printf(" - speaker_stream_config.octets_per_frame %d\n", speaker_stream_config.octets_per_frame);
    le_audio_demo_util_source_configure(&iso_gen,
            num_streams, num_channels_per_stream,
            speaker_stream_config.sampling_frequency_hz,
            speaker_stream_config.frame_duration,
            speaker_stream_config.octets_per_frame);
    le_audio_demo_util_source_set_audio_generator(&iso_gen, audio_generator);
    le_audio_demo_util_source_generate_iso_frame(&iso_gen);

    // init sink
    if (!enable_microphone) {
        return;
    }

    le_audio_demo_util_sink_init("gateway.wav");
    le_audio_demo_util_sink_configure_unicast(1, 1,
            microphone_stream_config.sampling_frequency_hz,
            microphone_stream_config.frame_duration,
            microphone_stream_config.octets_per_frame,
            iso_interval_1250us, flush_timeout);
}

static void run_for_server(server_t * server){
    uint8_t status;
    uint8_t ase_id;
    uint16_t audio_contexts_mask;
    print_server_state( server->server_state);
    switch (server->server_state){
        case SERVER_READY:
            server->server_state = SERVER_W4_CONNECTED;
            printf("GAP Client %u: connect to %s (%s)\n",
                   server->server_id,
                   bd_addr_to_str(server->remote_addr),
                   server->remote_type == BD_ADDR_TYPE_LE_PUBLIC ? "public" : "random");
            gap_connect(server->remote_addr, server->remote_type);
#ifdef ENABLE_BOX_DEMO
            demo_text_update("Connecting");
#endif
            break;
        case SERVER_ENCRYPTED:
            if (((audio_config == NULL) || (audio_config->dev_count > 1)) &&
                (server->cache_restored == false)){
                // connect to CSIS
                printf("CSIS Client %u: connect\n", server->server_id);
                server->server_state = SERVER_W4_CSIS_CONNECTED;
                status = coordinated_set_identification_service_client_connect(server->acl_con_handle, &csis_client_event_handler, &server->csis_connection, &server->csis_cid);
#ifdef ENABLE_BOX_DEMO
                demo_text_update("Query CSIS");
#endif
            } else {
                // skip CSIS queries
                printf("Skipping CSIS queries\n");
                server->server_state = SERVER_CSIS_QUERY_COMPLETED;
                // TODO: avoid recursion here
                app_run();
            }
            break;
        case SERVER_VCS_W2_CONNECT:
            // connect to PACS
            printf("VCS Client %u: connect\n", server->server_id);
            server->server_state = SERVER_VCS_W4_CONNECTED;
            status = volume_control_service_client_connect(server->acl_con_handle, vcs_client_event_handler, &server->vcs_connection,
                server->vcs_aics_connections, VCS_CONNECTIONS_MAX_NUM, server->vcs_vocs_connections, VCS_CONNECTIONS_MAX_NUM, &server->vcs_cid);
            break;
        case SERVER_PACS_W2_CONNECT:
            // connect to PACS
            if (server->cache_restored == false) {
                printf("PACS Client %u: connect\n", server->server_id);
                server->server_state = SERVER_PACS_W4_CONNECTED;
                published_audio_capabilities_service_client_connect(server->acl_con_handle, &pacs_client_event_handler, &server->pacs_connection, &server->pacs_cid);
                break;
            }

            printf("PACS Client %u: skip - use cached data\n", server->server_id);
            server->server_state = SERVER_ASCS_W2_CONNECT;

            /* fall through */

        case SERVER_ASCS_W2_CONNECT:
            // connect to ASCS
            printf("ASCS Client %u: connect\n", server->server_id);
            server->server_state = SERVER_ASCS_W4_CONNECTED;
            audio_stream_control_service_client_connect(server->acl_con_handle, &ascs_client_event_handler,
                                                        &server->ascs_connection,
                                                        &server->ascs_cid);
            break;
        case SERVER_ASCS_W2_CONFIGURE_CODEC:
            // print_server_state( server->server_state );
            // configure codec
            ase_id = server->ascs_ase_ids[server->ascs_operation_ase_index];
            ascs_codec_configuration_request.target_latency = LE_AUDIO_CLIENT_TARGET_LATENCY_LOW_LATENCY;
            ascs_codec_configuration_request.target_phy = LE_AUDIO_CLIENT_TARGET_PHY_BALANCED;

            ascs_codec_configuration_request.codec_configuration.coding_format = HCI_AUDIO_CODING_FORMAT_LC3;
            ascs_codec_configuration_request.codec_configuration.company_id = 0;
            ascs_codec_configuration_request.codec_configuration.vendor_specific_codec_id = 0;
            ascs_codec_configuration_request.codec_configuration.specific_codec_configuration.codec_configuration_mask = 0x3e;

            switch (unicast_source) {
                case UNICAST_SOURCE_COUNTER:
                    ascs_codec_configuration_request.codec_configuration.coding_format = HCI_AUDIO_CODING_FORMAT_VENDOR_SPECIFIC;
                    ascs_codec_configuration_request.codec_configuration.company_id = BLUETOOTH_COMPANY_ID_BLUEKITCHEN_GMBH;
                    ascs_codec_configuration_request.codec_configuration.vendor_specific_codec_id = BTSTACK_CODEC_ID_COUNTER;
                    break;
                case UNICAST_SOURCE_LOOPBACK:
                    ascs_codec_configuration_request.codec_configuration.coding_format = HCI_AUDIO_CODING_FORMAT_VENDOR_SPECIFIC;
                    ascs_codec_configuration_request.codec_configuration.company_id = BLUETOOTH_COMPANY_ID_BLUEKITCHEN_GMBH;
                    ascs_codec_configuration_request.codec_configuration.vendor_specific_codec_id = BTSTACK_CODEC_ID_LOOPBACK;
                    break;
                default:
                    break;
            }

            ascs_codec_configuration_request.codec_configuration.specific_codec_configuration.frame_duration_index =
                microphone_stream_config.frame_duration == BTSTACK_LC3_FRAME_DURATION_7500US ?
                LE_AUDIO_CODEC_FRAME_DURATION_INDEX_7500US : LE_AUDIO_CODEC_FRAME_DURATION_INDEX_10000US;
            ascs_codec_configuration_request.codec_configuration.specific_codec_configuration.codec_frame_blocks_per_sdu = 1;

            if (server->ascs_ase_roles[server->ascs_operation_ase_index] == LE_AUDIO_ROLE_SOURCE) {
                // Microphone config
                ascs_codec_configuration_request.codec_configuration.specific_codec_configuration.audio_channel_allocation_mask = 1;
                ascs_codec_configuration_request.codec_configuration.specific_codec_configuration.sampling_frequency_index = microphone_stream_config.sampling_frequency_index;
                ascs_codec_configuration_request.codec_configuration.specific_codec_configuration.octets_per_codec_frame = microphone_stream_config.octets_per_frame;
            } else {
                // Speaker config
                ascs_codec_configuration_request.codec_configuration.specific_codec_configuration.audio_channel_allocation_mask = server->ascs_ase_audio_locations_sink[server->ascs_operation_ase_index];
                ascs_codec_configuration_request.codec_configuration.specific_codec_configuration.sampling_frequency_index = speaker_stream_config.sampling_frequency_index;
                ascs_codec_configuration_request.codec_configuration.specific_codec_configuration.octets_per_codec_frame = speaker_stream_config.octets_per_frame;
            }

            printf("ASCS Client %u: CONFIGURE_CODEC - ase_id %u, audio channel allocation %#04"PRIx32"\n",
                   server->server_id, ase_id,
                   ascs_codec_configuration_request.codec_configuration.specific_codec_configuration.audio_channel_allocation_mask);

            status = audio_stream_control_service_client_streamendpoint_configure_codec(server->ascs_cid, ase_id, &ascs_codec_configuration_request);
            server->server_state = SERVER_ASCS_W4_CODEC_CONFIGURED;
            btstack_assert(status == ERROR_CODE_SUCCESS);
            break;
        case SERVER_ASCS_CODEC_CONFIGURED:
            if (app_state == APP_CIG_CREATED) {
                ase_id = server->ascs_ase_ids[server->ascs_operation_ase_index];
                uint8_t cis_id = server->ascs_ase_cis_ids[server->ascs_operation_ase_index];
                uint8_t role = server->ascs_ase_roles[server->ascs_operation_ase_index];
                status = audio_stream_control_service_client_qos_configuration_for_cig_params(&ascs_qos_configuration,
                                                                                              &cig_params, cis_id,
                                                                                              role,
                                                                                              speaker_stream_config.presentation_delay_ms);
                btstack_assert(status == ERROR_CODE_SUCCESS);

                printf("ASCS Client %u: CONFIGURE_QOS ase_id %u, cig_id %u / cis %u, interval %" PRIu32 ", framing %u, sdu_size %u, retrans %u, latency %u\n",
                       server->server_id, ase_id, cig_id, cis_id,
                       ascs_qos_configuration.sdu_interval, ascs_qos_configuration.framing,
                       ascs_qos_configuration.max_sdu, ascs_qos_configuration.retransmission_number,
                       ascs_qos_configuration.max_transport_latency_ms);

                server->server_state = SERVER_ASCS_W4_QOS_CONFIGURED;
                status = audio_stream_control_service_client_streamendpoint_configure_qos(server->ascs_cid, ase_id, &ascs_qos_configuration);
                btstack_assert(status == ERROR_CODE_SUCCESS);
            }
            break;
        case SERVER_ASCS_W2_ENABLE:
            server->server_state = SERVER_ASCS_W4_ENABLING;
            // for each ASE
            ase_id = server->ascs_ase_ids[server->ascs_operation_ase_index];
            // pick available audio context
            if (server->ascs_ase_roles[server->ascs_operation_ase_index] == LE_AUDIO_ROLE_SOURCE){
                audio_contexts_mask = server->cached.pacs_available_contexts_source;
            } else {
                audio_contexts_mask = server->cached.pacs_available_contexts_sink;
            }
            // - ignore unspecified context
            audio_contexts_mask &= ~LE_AUDIO_CONTEXT_MASK_UNSPECIFIED;
            // - select context with lowest bit (x-1 clears lowest set bit in x, so drop all others)
            ascs_metadata.streaming_audio_contexts_mask = audio_contexts_mask & ~(audio_contexts_mask - 1);
            // - fall back to unspecified if no other bits are set
            if (ascs_metadata.streaming_audio_contexts_mask == 0){
                ascs_metadata.streaming_audio_contexts_mask = LE_AUDIO_CONTEXT_MASK_UNSPECIFIED;
            }
            ascs_metadata.metadata_mask |= 1 << LE_AUDIO_METADATA_TYPE_STREAMING_AUDIO_CONTEXTS;
            printf("ASCS Client %u: ENABLE - ase_id %u, streaming audio context 0x%04x\n", server->server_id, ase_id, ascs_metadata.streaming_audio_contexts_mask);
            status = audio_stream_control_service_client_streamendpoint_enable(server->ascs_cid, ase_id, &ascs_metadata);
            btstack_assert(status == ERROR_CODE_SUCCESS);
            break;

        case SERVER_ASCS_W2_RECEIVER_READY:
            while (server->ascs_operation_ase_index < server->ascs_selected_ases_num){
                ase_id = server->ascs_ase_ids[server->ascs_operation_ase_index];
                if (server->ascs_ase_roles[server->ascs_operation_ase_index] == LE_AUDIO_ROLE_SOURCE){
                    server->server_state = SERVER_ASCS_W4_RECEIVER_READY_COMPLETE;
                    printf("ASCS Client %u: Send Receiver Ready for ASE ID %u\n", server->server_id, ase_id);
                    status = audio_stream_control_service_client_streamendpoint_receiver_start_ready(server->ascs_cid, ase_id);
                    btstack_assert(status == ERROR_CODE_SUCCESS);
                    break;
                } else {
                    server->ascs_operation_ase_index++;
                }
            }
            if (server->ascs_operation_ase_index >= server->ascs_selected_ases_num){
                // done
                server->server_state = SERVER_ASCS_W4_STREAMING;
            }
            break;
        case SERVER_DISCONNECT:
            server->server_state = SERVER_W4_DISCONNECTED;
            gap_disconnect(server->acl_con_handle);
            break;
        default:
            break;
    }
}

static void app_start_scanning(void){
    // (re)set scan parameters for known issue #20444 in SoftDevice Controller of v2.6 and older
    // https://developer.nordicsemi.com/nRF_Connect_SDK/doc/latest/nrf/releases_and_maturity/known_issues.html#softdevice-controller
    gap_set_scan_parameters(0,480, 48);
    gap_start_scan();
#ifdef ENABLE_BOX_DEMO
    demo_text_update("Scanning");
#endif
}

static void trigger_next_connect(void){
    // trigger next idle server
    btstack_assert(app_state == APP_CONNECT_TO_NEXT_MEMBER);
    uint8_t i;
    for (i=0;i<num_active_servers;i++){
        if (servers[i].server_state == SERVER_IDLE){
            printf("GAP Client %u: trigger connect\n", servers[i].server_id);
            servers[i].server_state = SERVER_READY;
            app_state = APP_W4_MEMBER_CONNECTED;
            break;
        }
    }
}

static void all_members_connected(void){
    // all connected
    app_state = APP_SET_CONNECTED;

    printf("[-] CSIS - all members connected\n");

    // sort members by BD ADDR
    if (num_active_servers == 2) {
        printf("Server [0] %s\n", bd_addr_to_str(servers[0].remote_addr));
        printf("Server [1] %s\n", bd_addr_to_str(servers[1].remote_addr));
        if (memcmp(servers[0].remote_addr, servers[1].remote_addr, 6) < 0) {
            server_t temp_server = servers[0];
            servers[0] = servers[1];
            servers[1] = temp_server;
            printf("SWAP\n");
        } else {
            printf("Already sorted, nothing to do\n");
        }
    }

    // next: connect to VCS
    servers_set_state(SERVER_VCS_W2_CONNECT);
}

static void set_discovery_complete(void) {
    // stop scanning and start connecting if needed
    gap_stop_scan();
    if (num_active_servers > 1){
        app_state = APP_CONNECT_TO_NEXT_MEMBER;
    } else {
        all_members_connected();
    }
    app_run();
}

static void set_discovery_timeout_handler(btstack_timer_source_t * ts){
    (void) ts;

    if (audio_config == NULL){
        // we could not find all members, continue
        printf("Set discovery incomplete, only %u out of %u members found, continue with subset\n", num_active_servers, num_servers);
        num_servers = num_active_servers;
        set_discovery_complete();
    } else {
        // we could not find all members, continue
        printf("Set discovery incomplete, only %u out of %u members found, abort\n", num_active_servers, num_servers);
        btstack_assert(false);
    }
}

static void setup_cig_params_main(uint8_t num_cis){
    // select cig id
    cig_id = 1;

    printf("CIG params -- num cis %u\n", num_cis);
#ifdef ENABLE_BOX_DEMO
    demo_text_update("Configure CIG");
#endif

    cig_params.cig_id =  cig_id;
    cig_params.num_cis = num_cis;
    cig_params.sdu_interval_c_to_p = speaker_stream_config.frame_duration == BTSTACK_LC3_FRAME_DURATION_7500US ? 7500 : 10000;
    cig_params.sdu_interval_p_to_c = speaker_stream_config.frame_duration == BTSTACK_LC3_FRAME_DURATION_7500US ? 7500 : 10000;
    cig_params.worst_case_sca = 0; // 251 ppm to 500 ppm
    cig_params.packing = 0;        // sequential
    cig_params.framing = 0;
    // set cig max transport latencies from config, will be combined with headset values
    cig_params.max_transport_latency_c_to_p = speaker_stream_config.max_transport_latency_ms;
    cig_params.max_transport_latency_p_to_c = microphone_stream_config.max_transport_latency_ms;
}

static void setup_cig_cis(uint8_t cis_id, uint8_t num_sink_channels, bool num_source_channels){
    cig_params.cis_params[cis_id].cis_id = cis_id;
    cig_params.cis_params[cis_id].max_sdu_c_to_p = speaker_stream_config.octets_per_frame * num_sink_channels;
    cig_params.cis_params[cis_id].max_sdu_p_to_c = microphone_stream_config.octets_per_frame * num_source_channels;
    cig_params.cis_params[cis_id].phy_c_to_p = LE_AUDIO_SERVER_PHY_MASK_2M;
    cig_params.cis_params[cis_id].phy_p_to_c = LE_AUDIO_SERVER_PHY_MASK_2M;
    cig_params.cis_params[cis_id].rtn_c_to_p = speaker_stream_config.retransmissions;
    cig_params.cis_params[cis_id].rtn_p_to_c = microphone_stream_config.retransmissions;

    printf("CIS #%u params -- sdu_c_to_p %u, sdu_p_to_c %u\n",
           cig_params.cis_params[cis_id].cis_id,
           cig_params.cis_params[cis_id].max_sdu_c_to_p,
           cig_params.cis_params[cis_id].max_sdu_p_to_c);
}

static void assign_ases_and_setup_cig_params(void){
    uint8_t i;
    uint8_t num_cis;

    // auto config for single server that supports stereo playback
    if (audio_config == NULL) {
        if ((num_servers == 1) && (count_set_bits_uint32(servers[0].cached.pacs_audio_locations_sink) > 1)) {
            // enable stereo mode
            const char * audio_config_name;
            if (servers[0].cached.pacs_max_audio_channels_sink > 1) {
                audio_config_name = "ac4";
            } else {
                audio_config_name = "ac6i";
            }
            set_audio_config(audio_config_name);
            printf("----\n");
            printf("Single server with two Audio Locations -> enable STEREO over %u CIS ==> %s\n", audio_config->cis_count, audio_config->name);
            printf("----\n");
            speaker_stream_config.channels = 2;
        }
    }

    // get number of CIS to use
    if (audio_config == NULL){
        num_cis = num_servers;
    } else {
        num_cis = audio_config->cis_count;
    }

    setup_cig_params_main(num_cis);

    for (i=0; i<num_cis;i++){
        // get server for this cis
        server_t * server;
        if (audio_config == NULL){
            // one cis per server
            server = &servers[i];
        } else {
            if (num_servers == 1){
                // all/both cis on first server
                server = &servers[0];
            } else {
                // one cis per server
                server = &servers[i];
            }
        }

        // get requirements
        uint8_t sink_channels   = 0;
        uint8_t source_channels = 0;

        if (audio_config == NULL){
            if (enable_speaker && (server->ascs_num_sink_ases_available > 0)) {
                sink_channels = 1;
            }
            if (enable_microphone && (server->server_id == 0) && (server->ascs_num_source_ases_available > 0)){
                source_channels = 1;
            }
        } else {
            sink_channels = audio_config->speaker_channels_per_cis[i];
            source_channels = audio_config->microphone_channels_per_cis[i];
        }

        // dump ASEs and assign ASE IDs for sink and source
        if (sink_channels > 0){
            if ((server->ascs_num_sink_ases_available - server->ascs_num_sink_ases_used) == 0){
                printf("Need SINK ASE, but none available\n");
                btstack_assert(false);
            }
            // find available sink audio locations
            uint32_t sink_channel_allocation = 0;
            for (uint8_t j=0;j<sink_channels;j++) {
                while ((server->ascs_sink_audio_location_index < 31) && (server->cached.pacs_audio_locations_sink & (1 << server->ascs_sink_audio_location_index)) == 0){
                    server->ascs_sink_audio_location_index++;
                }
                sink_channel_allocation |= 1 << server->ascs_sink_audio_location_index;
                server->ascs_sink_audio_location_index++;
            }
            if (server->ascs_sink_audio_location_index < 32) {
                uint8_t sink_ase_id = server->ascs_sink_ase_ids[server->ascs_num_sink_ases_used++];
                printf("ASCS Client %u: Use ASE ID %u as audio sink with audio locations %"PRIx32" on CIS ID #%u\n", server->server_id, sink_ase_id, sink_channel_allocation, i);
                server->ascs_have_sink_ase = true;
                uint8_t ase_index = server->ascs_selected_ases_num++;
                server->ascs_ase_ids[ase_index] = sink_ase_id;
                server->ascs_ase_roles[ase_index] = LE_AUDIO_ROLE_SINK;
                server->ascs_ase_cis_ids[ase_index] = i;
                server->ascs_ase_streaming[ase_index] = false;
                server->ascs_ase_audio_locations_sink[ase_index] = sink_channel_allocation;
                loopback_out_cis_id = i;
            } else {
                printf("ASCS Client %u: No sink audio locations available\n", server->server_id);
                btstack_assert(false);
            }
        }
        if ((source_channels > 0)){
            if ((server->ascs_num_source_ases_available - server->ascs_num_source_ases_used) == 0){
                printf("Need SOURCE ASE, but none available\n");
                btstack_assert(false);
            }
            uint8_t source_ase_id = server->ascs_source_ase_ids[server->ascs_num_source_ases_used++];
            printf("ASCS Client %u: Use ASE ID %u as audio source on CIS ID #%u\n", server->server_id, source_ase_id, i);
            server->ascs_have_source_ase = true;
            uint8_t ase_index = server->ascs_selected_ases_num++;
            server->ascs_ase_ids[ase_index] = source_ase_id;
            server->ascs_ase_roles[ase_index] = LE_AUDIO_ROLE_SOURCE;
            server->ascs_ase_cis_ids[ase_index] = i;
            server->ascs_ase_streaming[ase_index] = false;
            loopback_in_cis_id = i;
        }

        // configure this CIS
        setup_cig_cis(i, sink_channels, source_channels);
    }
}

static void app_run(void){
    // run main
    uint8_t i;
    switch (app_state){
        case APP_W4_COORDINATED_SET_INFO:
            if (servers[0].server_state == SERVER_CSIS_QUERY_COMPLETED) {
                servers[0].server_state = SERVER_W4_ALL_MEMBERS;
                if (audio_config == NULL) {
                    num_servers = servers[0].cached.coordinated_set_size;
                    speaker_stream_config.channels = num_servers;
                    printf("CAP client %u: set size %u - assume 1 channel per server\n", servers[0].server_id, num_servers);
                } else {
                    // use Audio Config, ignore CSIS results
                    num_servers = audio_config->dev_count;
                    // count speaker channels
                    speaker_stream_config.channels = 0;
                    for (i=0;i<AUDIO_CONFIX_MAX_CIS_COUNT;i++){
                        speaker_stream_config.channels += audio_config->speaker_channels_per_cis[i];
                    }
                    printf("CAP client %u: set size %u - total speaker channels %u\n", servers[0].server_id, num_servers, speaker_stream_config.channels);
                }

                if (num_servers > 1){
                    // need more servers
                    app_state = APP_W4_COORDINATED_SET_ADV;
                    coordinated_set_identification_service_client_find_members_init(&csis_client_event_handler, rsi_entries, NR_RSI_ENTRIES, servers[0].cached.sirk);
                    printf("CAP client %u: look for %u more Set Members, timeout %u seconds\n", servers[0].server_id, num_servers - 1, SET_DISCOVERY_TIMEOUT_MS / 1000);
                    btstack_run_loop_remove_timer(&set_discovery_timer);
                    btstack_run_loop_set_timer_handler(&set_discovery_timer, &set_discovery_timeout_handler);
                    btstack_run_loop_set_timer(&set_discovery_timer, SET_DISCOVERY_TIMEOUT_MS);
                    btstack_run_loop_add_timer(&set_discovery_timer);
                    // start scanning
                    app_start_scanning();
                } else {
                    all_members_connected();
                }
            }
            break;
        case APP_W4_MEMBER_CONNECTED:
            // check if CSIS client connected
            for (i=0;i<num_active_servers;i++){
                if (servers[i].server_state == SERVER_CSIS_QUERY_COMPLETED){
                    servers[i].server_state = SERVER_W4_ALL_MEMBERS;
                    // all connected?
                    if (servers_in_state(SERVER_W4_ALL_MEMBERS)){
                        all_members_connected();
                    } else {
                        // trigger next idle server
                        app_state = APP_CONNECT_TO_NEXT_MEMBER;
                        trigger_next_connect();
                    }
                }
            }
            break;
        case APP_SET_CONNECTED:
            if (servers_in_state(SERVER_ASCS_CONNECTED)){
                assign_ases_and_setup_cig_params();
                servers_set_state(SERVER_ASCS_W2_CONFIGURE_CODEC);
            }
            break;
        case APP_CONNECT_TO_NEXT_MEMBER:
            trigger_next_connect();
            break;
        default:
            break;
    }

    // run servers
    for (i=0; i < num_active_servers; i++){
        run_for_server(&servers[i]);
    }
}

static void rsi_match_handler(bd_addr_type_t addr_type, bd_addr_t addr){
    // add coordinated set member
    printf("[-] CSIS add device %s\n", bd_addr_to_str(addr));
    memset(&servers[num_active_servers], 0, sizeof(servers[0]));
    servers[num_active_servers].server_id = num_active_servers;
    servers[num_active_servers].server_state = SERVER_IDLE;
    servers[num_active_servers].remote_type = addr_type;
    memcpy(servers[num_active_servers].remote_addr, addr, 6);
    num_active_servers++;
    printf("[-] Num active server %u\n",num_active_servers);

    // all found?
    if (num_active_servers >= num_servers){
        btstack_run_loop_remove_timer(&set_discovery_timer);
        set_discovery_complete();
    }
}

static bool all_cis_established(void) {
    // check for complete
    uint8_t i;
    for (i=0; i < cig_params.num_cis; i++) {
        if (cis_established[i] == false){
            return false;
        }
    }
    return true;
}

static void try_transition_to_streaming() {
    // Already streaming?
    if (app_state == APP_STREAMING) {
        return;
    }

    // CIS Ready?
    if (all_cis_established() == false) {
        printf("Transition_to_streaming: not all cis established\n");
        return;
    }

    // detect streaming
    uint8_t i;
    printf("Transition_to_streaming: ASE overview\n");
    for (i=0;i<num_servers;i++) {
        // check if all streaming
        server_t *server = &servers[i];
        bool all_streaming = true;
        uint8_t j;
        for (j = 0; j < server->ascs_selected_ases_num; j++) {
            printf("- Server %u, ASE ID %u, streaming %u\n", i, server->ascs_ase_ids[j], server->ascs_ase_streaming[j]);
            if (server->ascs_ase_streaming[j] == false) {
                all_streaming = false;
            }
        }
        if (all_streaming == false) {
            break;
        }
        server->server_state = SERVER_ASCS_STREAMING;
    }

    // Server Ready?
    if (servers_in_state(SERVER_ASCS_STREAMING) == false){
        printf("Transition_to_streaming: not all server ready\n");
        for (i=0;i<num_servers;i++){
            server_t * server = &servers[i];
            printf("- Server %u: state %s\n", i, server_state_to_string[server->server_state]);
        }
        return;
    }

    printf("All CIS Established and IO Paths setup, start streaming\n");

    // update state
    media_control_service_server_set_media_state(generic_media_player.id, MCS_MEDIA_STATE_PLAYING);
    app_state = APP_STREAMING;

    // configure audio source
                switch( unicast_source ) {
                    case UNICAST_SOURCE_COUNTER:
        case UNICAST_SOURCE_LOOPBACK:
            printf("Loopback: init\n");
            loopback_init();
            // set timer for test modes
            btstack_run_loop_set_timer_handler(&loopback_disconnect_timer, loopback_disconnect_handler);
            btstack_run_loop_set_timer(&loopback_disconnect_timer, loopback_disconnect_time_ms);
            btstack_run_loop_add_timer(&loopback_disconnect_timer);
            printf("Disconnect after %" PRIu32 " s\n", loopback_disconnect_time_ms / 1000);
            break;
        default:
            configure_audio_stream();
            break;
    }

    printf("Streaming: request to send to CIG\n");
    hci_request_cis_can_send_now_events(cis_con_handles[0]);

    const char * song_title;
#ifdef ENABLE_BOX_DEMO
    demo_handle_playback_started();
    song_title = demo_playback_info_get()->title;
#else
    const btstack_audio_song_t * current_song =  btstack_audio_player_get_current_song(&audio_player);
    song_title = current_song->title;
#endif
    printf("MCS Server: set title %s\n", song_title);
    media_control_service_server_set_track_title(generic_media_player.id, song_title);
}

static void gateway_disconnect(void){
    app_state = APP_DISCONNECTING;
    if (cig_id != CIG_ID_INVALID){
        gap_cig_remove(cig_id);
    }
    servers_set_state(SERVER_DISCONNECT);
    app_run();
}

static void le_audio_unicast_source_handle_adv(bd_addr_type_t adv_addr_type, bd_addr_t adv_addr, const uint8_t * adv_data, uint16_t adv_size){
    switch (app_state) {
        case APP_W4_COORDINATED_SET_ADV:
            coordinated_set_identification_service_client_find_members_check_advertisement(adv_addr, adv_addr_type, adv_data, adv_size);
            return;
        case APP_W4_UNICAST_SINK_ADV:
            break;
        default:
            return;
    }

    ad_context_t context;
    bool match = false;
    uint8_t i;
    char remote_name[PEER_NAME_LEN];
    uint8_t rsi[6];
    memset(rsi, 0, sizeof(rsi));
    memset(remote_name, 0, sizeof(remote_name));
    for (ad_iterator_init(&context, adv_size, adv_data); ad_iterator_has_more(&context); ad_iterator_next(
            &context)) {
        uint8_t data_type = ad_iterator_get_data_type(&context);
        uint8_t data_len  = ad_iterator_get_data_len(&context);
        const uint8_t *data = ad_iterator_get_data(&context);
        switch (data_type) {
            case BLUETOOTH_DATA_TYPE_SHORTENED_LOCAL_NAME:
            case BLUETOOTH_DATA_TYPE_COMPLETE_LOCAL_NAME:
                data_len = btstack_min(sizeof(remote_name) - 1, data_len);
                memcpy(remote_name, data, data_len);
                remote_name[data_len] = 0;
                printf("%s - '%s'\n", remote_name, bd_addr_to_str(adv_addr));
                for (i=0;i<sizeof(known_headsets)/sizeof(const char *);i++){
                    int known_len = strlen(known_headsets[i]);
                    if (strncmp(known_headsets[i], remote_name, known_len) == 0){
                        log_info("Name matches '%s'", known_headsets[i]);
                        match = true;
                    }
                }
                break;
            case BLUETOOTH_DATA_TYPE_COMPLETE_LIST_OF_16_BIT_SERVICE_CLASS_UUIDS:
            case BLUETOOTH_DATA_TYPE_INCOMPLETE_LIST_OF_16_BIT_SERVICE_CLASS_UUIDS:
                for (i=0;(i+1) < data_len; i+=2){
                    if (little_endian_read_16(data, i) == ORG_BLUETOOTH_SERVICE_AUDIO_STREAM_CONTROL_SERVICE){
                        log_info("List of service UUIDs contains ASCS\n");
                        match = true;
                    }
                }
                break;
            case BLUETOOTH_DATA_TYPE_SERVICE_DATA_16_BIT_UUID:
                if (data_len > 2){
                    if (little_endian_read_16(data, 0) == ORG_BLUETOOTH_SERVICE_AUDIO_STREAM_CONTROL_SERVICE){
                        log_info("Service Data for ASCS\n");
                        match = true;
                    }
                }
                break;
            default:
                break;
        }
    }
    // done if not match expectation
    if (!match) return;

    // nRF5340 Resolving issue
    static int match_counter = 0;
    match_counter++;
    if (match_counter < 3) return;

    // if already in server list, skip
    for (i=0; i < num_active_servers; i++){
        if (servers[i].remote_type != adv_addr_type)                     continue;
        if (memcmp(servers[i].remote_addr, adv_addr, 6) != 0) continue;
        return;
    }

    printf("- Remote Unicast Sink found, addr %s, name: '%s'\n", bd_addr_to_str(adv_addr), remote_name);

    // use as first server
    memset(&servers[0], 0, sizeof(servers[0]));
    servers[0].server_state = SERVER_READY;
    servers[0].remote_type = adv_addr_type;
    servers[0].server_id = 0;
    memcpy(servers[0].remote_addr, adv_addr, 6);
    num_active_servers = 1;
    // stop scanning and start connecting
    app_state = APP_W4_COORDINATED_SET_INFO;
    gap_stop_scan();
    app_run();
}

static void create_cig(void){
    btstack_assert((num_active_servers > 0) || (num_active_servers <= MAX_NR_CIS));

    // ascs configured
    uint8_t status = gap_cig_create(&cig, &cig_params);
    btstack_assert(status == ERROR_CODE_SUCCESS);
}

// statistics
//#define PACKET_PREFIX_LEN 10
#define MAX_CHANNELS 2

// loopback support (8_1 uses 26 octets per frame)
#define LOOPBACK_PATTERN_LEN         16
#define PACKET_PREFIX_LEN            LOOPBACK_PATTERN_LEN
#define LOOPBACK_BUFFER_MS           40
#define SAMPLES_PER_CHANNEL_LOOPBACK (LOOPBACK_PATTERN_LEN * LOOPBACK_BUFFER_MS / 10)

static uint8_t loopback_storage[MAX_CHANNELS * 2 * SAMPLES_PER_CHANNEL_LOOPBACK];
static btstack_ring_buffer_t loopback_buffer;
static uint16_t loopback_packet_sequence_number = 0;

static void loopback_counter_store_samples(uint8_t *packet, uint16_t size) {
    uint16_t header = little_endian_read_16(packet, 0);
    uint8_t ts_flag = (header >> 14) & 1;
//    hci_con_handle_t con_handle = header & 0x0fff;

    uint16_t offset = 4;
    uint32_t time_stamp = 0;
    if (ts_flag){
        time_stamp = little_endian_read_32(packet, offset);
        offset += 4;
    }

    UNUSED(time_stamp);
    uint32_t receive_time_ms = btstack_run_loop_get_time_ms();
    UNUSED(receive_time_ms);
    uint16_t packet_sequence_number = little_endian_read_16(packet, offset);
    UNUSED( packet_sequence_number );
    offset += 4;

    uint32_t bytes_to_store = size-offset;
    if( bytes_to_store == 0 ) {
        return;
    }
    if (size < btstack_ring_buffer_bytes_free(&loopback_buffer)){
        printf("loopback store %u of %" PRIu32 " bytes\n", LOOPBACK_PATTERN_LEN, bytes_to_store);
        bytes_to_store = LOOPBACK_PATTERN_LEN;
        btstack_ring_buffer_write(&loopback_buffer, &packet[offset], bytes_to_store);
    } else {
        printf("loopback buffer overrun!\n");
    }
    hci_request_cis_can_send_now_events(loopback_out_cis_handle);
}

static int loopback_sink_count_send( hci_con_handle_t con_handle ) {
    uint32_t bytes_needed = LOOPBACK_PATTERN_LEN;
    if (btstack_ring_buffer_bytes_available(&loopback_buffer) < bytes_needed){
        return -1;
    }

    uint16_t iso_sdu_len = speaker_stream_config.octets_per_frame;

    hci_reserve_packet_buffer();
    uint8_t * buffer = hci_get_outgoing_packet_buffer();
    // complete SDU, no TimeStamp
    little_endian_store_16(buffer, 0, ((uint16_t) con_handle) | (2 << 12));
    // len
    little_endian_store_16(buffer, 2, 0 + 4 + iso_sdu_len);
    // TimeStamp if TS flag is set
    // packet seq nr
    little_endian_store_16(buffer, 4, loopback_packet_sequence_number++);
    // iso sdu len
    little_endian_store_16(buffer, 6, iso_sdu_len);
    uint16_t offset = 8;
    // copy encoded payload
    uint32_t bytes_read;
    btstack_ring_buffer_read(&loopback_buffer, &buffer[offset], bytes_needed, &bytes_read);
    printf("loopback read %u of %u bytes\n", LOOPBACK_PATTERN_LEN, iso_sdu_len);
    btstack_assert(bytes_read == bytes_needed);
    // re-generate test data from first byte
    memset( &buffer[offset], buffer[offset], iso_sdu_len);
    offset += iso_sdu_len;

    // send
    hci_send_iso_packet_buffer(offset);
    return 0;
}


static uint16_t last_packet_sequence[MAX_CHANNELS];
static uint32_t last_packet_time_ms[MAX_CHANNELS];
static uint8_t  last_packet_prefix[MAX_CHANNELS * PACKET_PREFIX_LEN];
static uint32_t counter_times[256];

static void loopback_init() {
    btstack_ring_buffer_init(&loopback_buffer, loopback_storage, sizeof(loopback_storage));
    loopback_packet_sequence_number = 0;
}

static void loopback_disconnect_handler(btstack_timer_source_t * ts){
    UNUSED(ts);
    gateway_disconnect();
}

static void loopback_source_count_send( hci_con_handle_t con_handle ) {
    hci_reserve_packet_buffer();

    uint8_t num_frames_per_stream = speaker_stream_config.channels / cig_params.num_cis;
    uint16_t frame_len = num_frames_per_stream * speaker_stream_config.octets_per_frame;

    //    printf("%s\n", __func__);
    uint8_t * buffer = hci_get_outgoing_packet_buffer();
    // complete SDU, no TimeStamp
    little_endian_store_16(buffer, 0, ((uint16_t) con_handle) | (2 << 12));
    // len
    little_endian_store_16(buffer, 2, 0 + 4 + frame_len);
    // TimeStamp if TS flag is set
    // packet seq nr
    little_endian_store_16(buffer, 4, loopback_packet_sequence_number);
    // iso sdu len
    little_endian_store_16(buffer, 6, frame_len);
    uint16_t offset = 8;
    // copy encoded payload
    memset( &buffer[offset], (uint8_t)loopback_packet_sequence_number, frame_len );
    offset += frame_len;
    counter_times[(uint8_t)loopback_packet_sequence_number] = btstack_run_loop_get_time_ms();
    loopback_packet_sequence_number += 1;
//    printf("iso_packet_size: %d\n", offset );
    // send
    hci_send_iso_packet_buffer(offset);
}


static void loopback_sink_count(uint8_t stream_index, uint8_t *packet, uint16_t size) {
    UNUSED(size);
//    printf("%s\n", __func__);
    // check for missing packet
    uint16_t header = little_endian_read_16(packet, 0);
    uint8_t ts_flag = (header >> 14) & 1;

    uint16_t offset = 4;
    uint32_t time_stamp = 0;
    if (ts_flag){
        time_stamp = little_endian_read_32(packet, offset);
        offset += 4;
    }
    UNUSED(time_stamp);
    uint32_t receive_time_ms = btstack_run_loop_get_time_ms();

    uint16_t packet_sequence_number = little_endian_read_16(packet, offset);
    offset += 4;

    if( offset == size ) {
        return;
    }
    static int last_packet_counter_value = -1;
    static bool statistics_init = false;
    static const float a = 0.01f;
    static float s;
    static int32_t s_min = INT32_MAX;
    static int32_t s_max = INT32_MIN;
    uint8_t packet_counter_value = packet[offset];
    int32_t time_delta;
    if( (size>offset) && (last_packet_counter_value != -1 )){
        int8_t packet_counter_delta = (int8_t)(packet_counter_value - last_packet_counter_value);
        if (packet_counter_delta < 10) {
            // printf("%02x\n", packet_counter_value );
            //  printf_hexdump(&packet[offset], PACKET_PREFIX_LEN );
            time_delta = btstack_time_delta(receive_time_ms, counter_times[packet_counter_value]);
            // printf("system latency: %" PRId32 "\n", time_delta);
            if (!statistics_init) {
                statistics_init = true;
                s = time_delta;
            } else {
                s = a * time_delta + (1.f - a) * s;
            }
            if (time_delta > s_max) {
                s_max = time_delta;
            }
            if (time_delta < s_min) {
                s_min = time_delta;
            }
            printf("average: %f +%f -%f min: %"PRId32" max: %"PRId32"\n", s, s_max - s, s - s_min, s_min, s_max);
        }
    }
    last_packet_counter_value = packet_counter_value;

    uint16_t last_seq_no = last_packet_sequence[stream_index];
    bool packet_missed = (last_seq_no != 0) && ((last_seq_no + 1) != packet_sequence_number);
    UNUSED(last_packet_time_ms);
    if (packet_missed){
#if 0
        // temporary disabled - code doesn't work for loopback with 2 bi-directional cis, e.g. AC 8(ii)

        // print last packet
        printf("\n");
        printf("%04x %10"PRIu32" %u ", last_seq_no, last_packet_time_ms[stream_index], stream_index);
        printf_hexdump(&last_packet_prefix[stream_index*PACKET_PREFIX_LEN], PACKET_PREFIX_LEN);
        last_seq_no++;

        printf(ANSI_COLOR_RED);
        while (last_seq_no < packet_sequence_number){
            printf("%04x            %u MISSING\n", last_seq_no, stream_index);
            last_seq_no++;
        }
        printf(ANSI_COLOR_RESET);

        // print current packet
        printf("%04x %10"PRIu32" %u ", packet_sequence_number, receive_time_ms, stream_index);
        printf_hexdump(&packet[offset], PACKET_PREFIX_LEN);
#endif
    }
    last_packet_sequence[stream_index] = packet_sequence_number;
    // cache current packet
    if( offset == size ) {
        memset( &last_packet_prefix[stream_index*PACKET_PREFIX_LEN], 0, PACKET_PREFIX_LEN );
    } else {
        memcpy(&last_packet_prefix[stream_index*PACKET_PREFIX_LEN], &packet[offset], PACKET_PREFIX_LEN);
    }
}

static void handle_iso_can_send_now_event(const uint8_t *packet, uint16_t size) {
    UNUSED(size);
    if (app_state == APP_STREAMING){
        hci_con_handle_t cis_con_handle = hci_event_cis_can_send_now_get_cis_con_handle(packet);
        for (uint8_t i=0;i<cig_params.num_cis;i++){
            if (cis_con_handle == cis_con_handles[i]){
                switch( unicast_source ) {
                    case UNICAST_SOURCE_COUNTER:
                        loopback_source_count_send(cis_con_handle);
                        cis_read_tx_time[i] = true;
                        break;
                    case UNICAST_SOURCE_LOOPBACK:
                        if( loopback_sink_count_send(cis_con_handle) == 0 ) {
                            cis_read_tx_time[i] = true;
                        }
                        break;
                    default:
                        // allow to send
                        le_audio_demo_util_source_send(&iso_gen, i, cis_con_handle);
                        cis_read_tx_time[i] = true;
                        break;
                }
            }
        }
        if (hci_event_cis_can_send_now_get_group_complete(packet)) {
            le_audio_demo_util_source_generate_iso_frame(&iso_gen);
#ifdef ENABLE_BOX_DEMO
            demo_handle_playback_audio(iso_gen.num_channels, iso_gen.num_samples_per_frame, iso_gen.pcm);
#endif
            hci_request_cis_can_send_now_events(cis_con_handle);
        }
    }
}

static void iso_packet_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    UNUSED(channel);

    switch (packet_type) {
        case HCI_EVENT_PACKET:
            btstack_assert(hci_event_packet_get_type(packet) == HCI_EVENT_CIS_CAN_SEND_NOW);
            handle_iso_can_send_now_event(packet, size);
            break;
        case HCI_ISO_DATA_PACKET:
            if (app_state == APP_STREAMING) {
                switch( unicast_source ) {
                    case UNICAST_SOURCE_COUNTER:
                        loopback_sink_count(0, packet, size);
                        break;
                    case UNICAST_SOURCE_LOOPBACK:
                        loopback_counter_store_samples( packet, size );
                        break;
                    default:
                        le_audio_demo_util_sink_receive(0, packet, size);
                        break;
                }
            }
	        break;
        default:
            break;
    }
}

static void hci_packet_handler (uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    UNUSED(channel);
    UNUSED(size);
    if (packet_type != HCI_EVENT_PACKET) return;

    hci_con_handle_t cis_con_handle;
    hci_con_handle_t acl_con_handle;
    uint8_t i;
    uint8_t status;
    bd_addr_t adv_addr;
    bd_addr_type_t adv_addr_type;
    uint8_t adv_size;
    const uint8_t *adv_data;
    bool at_least_one_disconnected;

    switch (packet[0]) {
        case BTSTACK_EVENT_STATE:
            switch(btstack_event_state_get_state(packet)) {
                case HCI_STATE_WORKING:
                    app_state = APP_IDLE;
#ifdef ENABLE_DEMO_MODE
                    // start unicast automatically, mod player
                    app_start_unicast();
#elif defined(ENABLE_BOX_DEMO)
                    // start unicast automatically, mod player
                    app_start_unicast();
#else
                    show_usage();
                    printf("Please select sample frequency and variation, then start scanning for headphones\n");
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
                status = return_params[0];
                if (status == ERROR_CODE_SUCCESS) {
                    hci_con_handle_t handle = little_endian_read_16(return_params, 1);
                    uint16_t packet_sequence_number = little_endian_read_16(return_params, 3);
                    // we sent READ ISO TX after sending a packet. We expect it to return the packet sequence number
                    // of the previously sent packet, so we'll use this number + 1 as the new outgoing sequence number
                    for (i=0;i<cig_params.num_cis;i++) {
                        if (handle == cis_con_handles[i]) {
                            log_info("our seq %u, tx seq %u", loopback_packet_sequence_number, packet_sequence_number);
                            loopback_packet_sequence_number = packet_sequence_number + 1;
                        }
                    }
                }
            }
            break;
        case GAP_EVENT_ADVERTISING_REPORT:
            adv_size = gap_event_advertising_report_get_data_length(packet);
            adv_data = gap_event_advertising_report_get_data(packet);
            gap_event_advertising_report_get_address(packet, adv_addr);
            adv_addr_type = gap_event_advertising_report_get_address_type(packet);
            le_audio_unicast_source_handle_adv(adv_addr_type, adv_addr, adv_data, adv_size);
            break;
        case GAP_EVENT_EXTENDED_ADVERTISING_REPORT:
            adv_size = gap_event_extended_advertising_report_get_data_length(packet);
            adv_data = gap_event_extended_advertising_report_get_data(packet);
            gap_event_extended_advertising_report_get_address(packet, adv_addr);
            adv_addr_type = gap_event_extended_advertising_report_get_address_type(packet) & 1;
            le_audio_unicast_source_handle_adv(adv_addr_type, adv_addr, adv_data, adv_size);
            break;
        case HCI_EVENT_DISCONNECTION_COMPLETE:
            // identify server / cis
            acl_con_handle = hci_event_disconnection_complete_get_connection_handle(packet);
            at_least_one_disconnected = false;
            for (i=0; i < num_active_servers; i++) {
                server_t *server = &servers[i];
                if (server->acl_con_handle == acl_con_handle) {
                    printf("GAP Client %u: Disconnected\n", server->server_id);
                    server->acl_con_handle = HCI_CON_HANDLE_INVALID;
                    server->server_state = SERVER_IDLE;
                    at_least_one_disconnected = true;
                }
            }
            //
            if (at_least_one_disconnected && servers_in_state(SERVER_IDLE)){

                if (enable_microphone && (unicast_source != UNICAST_SOURCE_COUNTER)) {
                    switch( unicast_source ) {
                        case UNICAST_SOURCE_COUNTER:
                        case UNICAST_SOURCE_LOOPBACK:
                            break;
                        default:
                            le_audio_demo_util_sink_close();
                            break;
                    }
                }

                // remove CIG if it was estalished
                if (cig_id != CIG_ID_INVALID){
                    printf("Remove CIG\n");
                    gap_cig_remove(cig_id);
                }

                printf("Headset(s) disconnected\n");
                app_state = APP_IDLE;

                btstack_run_loop_remove_timer(&loopback_disconnect_timer);
                switch( unicast_source ) {
                    case UNICAST_SOURCE_COUNTER:
                    case UNICAST_SOURCE_LOOPBACK:
                        // shut down
                        printf("EXIT\n");
                        btstack_run_loop_trigger_exit();
                        break;
                    default:
                        break;
                }
            }
            break;
        case HCI_EVENT_META_GAP:
            switch (hci_event_gap_meta_get_subevent_code(packet)) {
                case GAP_SUBEVENT_LE_CONNECTION_COMPLETE:
                    if (gap_subevent_le_connection_complete_get_status(packet) == ERROR_CODE_SUCCESS){
                        // find server
                        for (i=0; i < num_active_servers; i++){
                            server_t * server = &servers[i];
                            if (server->server_state == SERVER_W4_CONNECTED){
                                printf("GAP Client %u: Connected\n", server->server_id);
                                server->acl_con_handle = hci_subevent_le_connection_complete_get_connection_handle(packet);
                                server->server_state = SERVER_W4_ENCRYPTED;
                                sm_request_pairing(server->acl_con_handle);
                            }
                        }
                        break;
                    }
                    break;
                case GAP_SUBEVENT_CIG_CREATED:
                    status = gap_subevent_cig_created_get_status(packet);
                    printf("CIG Created 0x%02x\n", status);
                    if (status == ERROR_CODE_SUCCESS){
                        cig_id = gap_subevent_cig_created_get_cig_id(packet);
                        printf("CIS Connection Handles: \n");
                        for (i = 0; i < cig.num_cis; i++) {
                            cis_con_handle = gap_subevent_cig_created_get_cis_con_handles(packet, i);
                            cis_con_handles[i] = cis_con_handle;
                            printf("- CIS #%u, con handle 0x%04x \n", i, cis_con_handles[i]);
                        }
                    }
                    app_state = APP_CIG_CREATED;
                    break;
                case GAP_SUBEVENT_CIS_CREATED:
                    cis_con_handle = gap_subevent_cis_created_get_cis_con_handle(packet);
                    status = gap_subevent_cis_created_get_status(packet);
                    printf("GAP_SUBEVENT_CIS_CREATED: cis con handle 0x%04x, status 0x%02x\n", cis_con_handle, status);
                    if (status == ERROR_CODE_SUCCESS){
                        uint8_t cis_index = 0;
                        for (i=0; i < cig_params.num_cis; i++){
                            if (cis_con_handle == cis_con_handles[i]){
                                cis_index = i;
                                uint8_t cis_id = gap_subevent_cis_created_get_cis_id(packet);
                                cis_established[i] = true;
                                printf("CIS #%u, cis id %u with con handle 0x%04x established\n", cis_index, cis_id, cis_con_handle);
                                if (loopback_in_cis_id == cis_id){
                                    loopback_in_cis_handle = cis_con_handle;
                                }
                                if (loopback_out_cis_id == cis_id){
                                    loopback_out_cis_handle = cis_con_handle;
                                }
                            }
                        }
                        // cache cis info
                        iso_interval_1250us = gap_subevent_cis_created_get_iso_interval_1250us(packet);
                        flush_timeout       = gap_subevent_cis_created_get_flush_timeout_c_to_p(packet);

                        printf("CIS #%u info:\n", cis_index);
                        printf("  - CIG ID: %u\n", gap_subevent_cis_created_get_cig_id(packet));
                        printf("  - CIS ID: %u\n", gap_subevent_cis_created_get_cis_id(packet));
                        printf("  - Connection Handle: 0x%04x\n", cis_con_handle);
                        printf("  - ISO Interval: %u us\n", iso_interval_1250us * 1250);
                        printf("  - Number of subevents: %u\n", gap_subevent_cis_created_get_number_of_subevents(packet));
                        printf("  - Flush Timeout c to p: %u\n", gap_subevent_cis_created_get_flush_timeout_c_to_p(packet));
                        printf("  - Flush Timeout p to c: %u\n", gap_subevent_cis_created_get_flush_timeout_p_to_c(packet));
                        printf("  - Burst Number c to p: %u\n", gap_subevent_cis_created_get_burst_number_c_to_p(packet));
                        printf("  - Burst Number p to c: %u\n", gap_subevent_cis_created_get_burst_number_p_to_c(packet));
                        // all CIS established? then send Receiver Ready for all local source ases
                        if (all_cis_established()){
                            printf("All CIS Established, send Receiver Start Ready\n");
                            servers_set_state(SERVER_ASCS_W2_RECEIVER_READY);
                        }
                        // transition to streaming if ready
                        try_transition_to_streaming();
                    }
                    break;
                case GAP_SUBEVENT_BONDING_DELETED:
                    // clear cached data
                    gap_subevent_bonding_deleted_get_address(packet, adv_addr);
                    log_info("Clear stored data of remote %s, le device id %d", bd_addr_to_str(adv_addr),
                        gap_subevent_bonding_deleted_get_index(packet));
                    le_audio_unicast_gateway_handle_deleted_bonding(gap_subevent_bonding_deleted_get_index(packet));
                    break;
                default:
                    break;
            }
            break;
        default:
            break;
    }

#ifdef READ_TX_ISO_TIME
    for (i=0;i<cig_params.num_cis;i++) {
        if (cis_read_tx_time[i]) {
            if (hci_can_send_command_packet_now()) {
                cis_read_tx_time[i] = false;
                hci_send_cmd(&hci_le_read_iso_tx_sync, cis_con_handles[i]);
            }
        }
    }
#endif
    app_run();
}

static void sm_packet_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    UNUSED(channel);
    UNUSED(size);

    uint32_t passkey;
    bd_addr_type_t addr_type;
    bd_addr_t addr;
    server_t * server = NULL;

    if (packet_type != HCI_EVENT_PACKET) return;

    switch (hci_event_packet_get_type(packet)) {
        case SM_EVENT_JUST_WORKS_REQUEST:
            server = server_for_acl_con_handle(sm_event_just_works_request_get_handle(packet));
            printf("GAP Client %u: Just works requested - auto-accept\n", server->server_id);
            sm_just_works_confirm(server->acl_con_handle);
#ifdef ENABLE_BOX_DEMO
            demo_text_update("Pairing");
#endif
            break;
        case SM_EVENT_NUMERIC_COMPARISON_REQUEST:
            server = server_for_acl_con_handle(sm_event_numeric_comparison_request_get_handle(packet));
            printf("GAP Client %u: Confirming numeric comparison: %"PRIu32" - auto-accept\n", server->server_id, sm_event_numeric_comparison_request_get_passkey(packet));
            sm_numeric_comparison_confirm(server->acl_con_handle);
            break;
        case SM_EVENT_PASSKEY_DISPLAY_NUMBER:
            server = server_for_acl_con_handle(sm_event_passkey_display_number_get_handle(packet));
            passkey = sm_event_passkey_display_number_get_passkey(packet);
            printf("GAP Client %u: Display Passkey: %"PRIu32"\n", server->server_id, passkey);
            break;
        case SM_EVENT_PASSKEY_INPUT_NUMBER:
            server = server_for_acl_con_handle(sm_event_passkey_input_number_get_handle(packet));
            printf("GAP Client %u: Passkey Input requested\n", server->server_id);
            // MESSAGE("Sending fixed passkey %"PRIu32"\n", FIXED_PASSKEY);
            // sm_passkey_input(sm_event_passkey_input_number_get_handle(packet), FIXED_PASSKEY);
            break;
        case SM_EVENT_PAIRING_COMPLETE:
            server = server_for_acl_con_handle(sm_event_pairing_complete_get_handle(packet));
            btstack_assert(server != NULL);
            switch (sm_event_pairing_complete_get_status(packet)){
                case ERROR_CODE_SUCCESS:
                    printf("GAP Client %u: Pairing complete, success\n", server->server_id);
                    server->server_state = SERVER_ENCRYPTED;
                    break;
                case ERROR_CODE_CONNECTION_TIMEOUT:
                    printf("GAP Client %u: Pairing failed, timeout\n", server->server_id);
                    break;
                case ERROR_CODE_REMOTE_USER_TERMINATED_CONNECTION:
                    printf("GAP Client %u: Pairing failed, disconnected\n", server->server_id);
                    break;
                case ERROR_CODE_AUTHENTICATION_FAILURE:
                    printf("GAP Client %u: Pairing failed, reason = %u\n", server->server_id, sm_event_pairing_complete_get_reason(packet));
                    break;
                default:
                    break;
            }
            break;
        case SM_EVENT_REENCRYPTION_COMPLETE:
            server = server_for_acl_con_handle(sm_event_pairing_complete_get_handle(packet));
            btstack_assert(server != NULL);
            switch (sm_event_reencryption_complete_get_status(packet)){
                case ERROR_CODE_SUCCESS:
                    printf("GAP Client %u: Re-encryption complete, success\n", server->server_id);
                    server->server_state = SERVER_ENCRYPTED;
                    // re-encryption complete -> restore application cache
                    le_audio_unicast_gateway_restore_cache(server);
                    break;
                case ERROR_CODE_CONNECTION_TIMEOUT:
                    printf("GAP Client %u: Re-encryption failed, timeout\n", server->server_id);
                    break;
                case ERROR_CODE_REMOTE_USER_TERMINATED_CONNECTION:
                    printf("GAP Client %u: Re-encryption failed, disconnected\n", server->server_id);
                    break;
                case ERROR_CODE_PIN_OR_KEY_MISSING:
                    printf("GAP Client %u: Re-encryption failed, bonding information missing\n", server->server_id);
                    printf("GAP Client %u: Assuming remote lost bonding information\n", server->server_id);
                    printf("GAP Client %u: Deleting local bonding information and start new pairing...\n", server->server_id);
                    sm_event_reencryption_complete_get_address(packet, addr);
                    addr_type = sm_event_reencryption_started_get_addr_type(packet);
                    gap_delete_bonding(addr_type, addr);
                    sm_request_pairing(sm_event_reencryption_complete_get_handle(packet));
                    break;
                default:
                    break;
            }
            break;
        default:
            break;
    }

    app_run();
}

static void pacs_client_event_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    UNUSED(channel);
    UNUSED(size);

    if (packet_type != HCI_EVENT_PACKET) return;
    if (hci_event_packet_get_type(packet) != HCI_EVENT_LEAUDIO_META) return;

    server_t * server = NULL;
    hci_con_handle_t con_handle;
    uint8_t status;
    switch (hci_event_leaudio_meta_get_subevent_code(packet)){
        case LEAUDIO_SUBEVENT_PACS_CLIENT_CONNECTED:
            con_handle = leaudio_subevent_pacs_client_connected_get_con_handle(packet);
            server = server_for_acl_con_handle(con_handle);
            if (server != NULL){
                status = leaudio_subevent_pacs_client_connected_get_status(packet);
                if (status!= ERROR_CODE_SUCCESS) {
                    printf("PACS client %u: connection failed, con_handle 0x%04x, status 0x%02x\n", server->server_id,
                           con_handle, status);
                    return;
                }
                printf("PACS client %u: connected\n", server->server_id);

                // next: get audio contexts
                printf("PACS Client %u: Get Supported Audio Contexts\n", server->server_id);
                server->server_state = SERVER_PACS_W4_SUPPORTED_CONTEXTS;
                status = published_audio_capabilities_service_client_get_supported_audio_contexts(server->pacs_cid);
                UNUSED(status);
            }
            break;

        case LEAUDIO_SUBEVENT_PACS_CLIENT_DISCONNECTED:
            server = server_for_pacs_cid(leaudio_subevent_pacs_client_disconnected_get_cid(packet));
            if (server != NULL){
                server->pacs_cid = 0;
                printf("PACS Client %u: disconnected\n", server->server_id);
            }
            break;

        case LEAUDIO_SUBEVENT_PACS_CLIENT_OPERATION_DONE:
            server = server_for_pacs_cid((leaudio_subevent_pacs_client_operation_done_get_pacs_cid(packet)));
            if (server != NULL){
                status = leaudio_subevent_pacs_client_operation_done_get_status(packet);
                if (status == ERROR_CODE_SUCCESS){
                    printf("PACS Client %u: Operation successful\n", server->server_id);
                } else {
                    printf("PACS Client %u: Operation failed with status %u\n", server->server_id, status);
                }
            }
            switch (server->server_state){
                case SERVER_PACS_W4_SUPPORTED_CONTEXTS:
                    printf("PACS Client %u: Get Available Audio Contexts\n", server->server_id);
                    server->server_state = SERVER_PACS_W4_AVAILABLE_CONTEXTS;
                    status = published_audio_capabilities_service_client_get_available_audio_contexts(server->pacs_cid);
                    UNUSED(status);
                    break;
                case SERVER_PACS_W4_AVAILABLE_CONTEXTS:
                    printf("PACS Client %u: Get Sink Audio Locations\n", server->server_id);
                    server->server_state = SERVER_PACS_W4_AUDIO_LOCATIONS_SINK;
                    status = published_audio_capabilities_service_client_get_sink_audio_locations(server->pacs_cid);
                    UNUSED(status);
                    break;
                case SERVER_PACS_W4_AUDIO_LOCATIONS_SINK:
                    printf("PACS Client %u: Get Source Audio Locations\n", server->server_id);
                    server->server_state = SERVER_PACS_W4_AUDIO_LOCATIONS_SOURCE;
                    status = published_audio_capabilities_service_client_get_source_audio_locations(server->pacs_cid);
                    UNUSED(status);
                    break;
                case SERVER_PACS_W4_AUDIO_LOCATIONS_SOURCE:
                    printf("PACS Client %u: Get Sink PAC Record\n", server->server_id);
                    server->server_state = SERVER_PACS_W4_SINK_PACS;
                    status = published_audio_capabilities_service_client_get_sink_pac_records(server->pacs_cid);
                    UNUSED(status);
                    break;
                case SERVER_PACS_W4_SINK_PACS:
                    printf("PACS Client %u: Get Source PAC Record\n", server->server_id);
                    server->server_state = SERVER_PACS_W4_SOURCE_PACS;
                    status = published_audio_capabilities_service_client_get_source_pac_records(server->pacs_cid);
                    UNUSED(status);
                    break;
                case SERVER_PACS_W4_SOURCE_PACS:
                    // PACS (and CSIS) complete
                    le_audio_unicast_gateway_csis_and_pacs_completed(server);
                    server->server_state = SERVER_ASCS_W2_CONNECT;
                    break;
                default:
                    btstack_unreachable();
                    break;
            }

            break;

        case LEAUDIO_SUBEVENT_PACS_CLIENT_AUDIO_LOCATIONS:
            server = server_for_pacs_cid((leaudio_subevent_pacs_client_audio_locations_get_pacs_cid(packet)));
            if (server != 0){
                if (leaudio_subevent_pacs_client_audio_locations_get_le_audio_role(packet) == LE_AUDIO_ROLE_SINK){
                    server->cached.pacs_audio_locations_sink = leaudio_subevent_pacs_client_audio_locations_get_audio_locations_mask(packet);
                    printf("PACS Client %u: Audio Locations Sink- 0x%04" PRIx32 " \n", server->server_id, server->cached.pacs_audio_locations_sink);
                    server->sink_channel_allocation = 1 << server->server_id;
                } else {
                    server->cached.pacs_audio_locations_source = leaudio_subevent_pacs_client_audio_locations_get_audio_locations_mask(packet);
                    printf("PACS Client %u: Audio Locations Sink- 0x%04" PRIx32 " \n", server->server_id, server->cached.pacs_audio_locations_sink);
                }
            }
            break;

        case LEAUDIO_SUBEVENT_PACS_CLIENT_AVAILABLE_AUDIO_CONTEXTS:
            server = server_for_pacs_cid((leaudio_subevent_pacs_client_available_audio_contexts_get_pacs_cid(packet)));
            if (server != NULL){
                server->cached.pacs_available_contexts_sink = leaudio_subevent_pacs_client_available_audio_contexts_get_sink_mask(packet);
                server->cached.pacs_available_contexts_source = leaudio_subevent_pacs_client_available_audio_contexts_get_source_mask(packet);
                printf("PACS Client %u: Available Audio Contexts:\n", server->server_id);
                printf("      Sink   0x%02x\n", server->cached.pacs_available_contexts_sink );
                printf("      Source 0x%02x\n", server->cached.pacs_available_contexts_source );
            }
            break;

        case LEAUDIO_SUBEVENT_PACS_CLIENT_SUPPORTED_AUDIO_CONTEXTS:
            server = server_for_pacs_cid((leaudio_subevent_pacs_client_supported_audio_contexts_get_pacs_cid(packet)));
            if (server != NULL){
                printf("PACS Client %u: Supported Audio Contexts:\n", server->server_id);
                printf("      Sink   0x%02x\n", leaudio_subevent_pacs_client_supported_audio_contexts_get_sink_mask(packet));
                printf("      Source 0x%02x\n", leaudio_subevent_pacs_client_supported_audio_contexts_get_source_mask(packet));
            }
            break;

        case LEAUDIO_SUBEVENT_PACS_CLIENT_PACK_RECORD:
            server = server_for_pacs_cid((leaudio_subevent_pacs_client_operation_done_get_pacs_cid(packet)));
            if (server != NULL){
                printf("PACS Client %u: %s PAC Record\n", server->server_id,
                       leaudio_subevent_pacs_client_pack_record_get_le_audio_role(packet) == LE_AUDIO_ROLE_SINK ? "Sink" : "Source");
                printf("              codec %02x company_id %04x vendor codec id %04x\n",
                    leaudio_subevent_pacs_client_pack_record_get_coding_format(packet),
                    leaudio_subevent_pacs_client_pack_record_get_company_id(packet),
                    leaudio_subevent_pacs_client_pack_record_get_vendor_specific_codec_id(packet));
                printf("              supported_sampling_frequencies_mask 0x%04x\n", leaudio_subevent_pacs_client_pack_record_get_supported_sampling_frequencies_mask(packet));
                printf("              supported_frame_durations_mask      0x%04x\n", leaudio_subevent_pacs_client_pack_record_get_supported_frame_durations_mask(packet));
                printf("              supported_audio_channel_counts_mask 0x%04x\n", leaudio_subevent_pacs_client_pack_record_get_supported_audio_channel_counts_mask(packet));
                printf("              referred_audio_contexts_mask        0x%04x\n", leaudio_subevent_pacs_client_pack_record_get_preferred_audio_contexts_mask(packet));
                printf("              streaming_audio_contexts_mask       0x%04x\n", leaudio_subevent_pacs_client_pack_record_get_streaming_audio_contexts_mask(packet));
                printf("              supported_octets_per_frame_min_num  %4u\n", leaudio_subevent_pacs_client_pack_record_get_supported_octets_per_frame_min_num(packet));
                printf("              supported_octets_per_frame_max_num  %4u\n", leaudio_subevent_pacs_client_pack_record_get_supported_octets_per_frame_max_num(packet));
                printf("              supported_max_codec_frames_per_sdu  %4u\n", leaudio_subevent_pacs_client_pack_record_get_supported_max_codec_frames_per_sdu(packet));
                printf("              ccids_num                           %4u\n", leaudio_subevent_pacs_client_pack_record_get_ccids_num(packet));

                // track max number of audio channels of a Sink ASE
                if (leaudio_subevent_pacs_client_pack_record_get_le_audio_role(packet) == LE_AUDIO_ROLE_SINK){
                    uint32_t audio_channels_mask = leaudio_subevent_pacs_client_pack_record_get_supported_audio_channel_counts_mask(packet);
                    uint8_t  max_audio_channels = 0;
                    if ((audio_channels_mask  &LE_AUDIO_CODEC_AUDIO_CHANNEL_COUNT_MASK_1) != 0){
                        max_audio_channels = 1;
                    }
                    if ((audio_channels_mask  &LE_AUDIO_CODEC_AUDIO_CHANNEL_COUNT_MASK_2) != 0){
                        max_audio_channels = 2;
                    }
                    server->cached.pacs_max_audio_channels_sink = btstack_max(server->cached.pacs_max_audio_channels_sink, max_audio_channels);
                }
            }
            break;
        case LEAUDIO_SUBEVENT_PACS_CLIENT_PACK_RECORD_DONE:
            server = server_for_pacs_cid((leaudio_subevent_pacs_client_pack_record_done_get_pacs_cid(packet)));
            if (server != NULL){
                printf("PACS Client %u: %s PAC Records DONE\n", server->server_id,
                       leaudio_subevent_pacs_client_pack_record_get_le_audio_role(packet) == LE_AUDIO_ROLE_SINK ? "Sink" : "Source");
            }
            break;

        default:
            break;
    }

    app_run();
}

static void csis_client_event_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    UNUSED(channel);
    UNUSED(size);

    if (packet_type != HCI_EVENT_PACKET) return;
    if (hci_event_packet_get_type(packet) != HCI_EVENT_LEAUDIO_META) return;

    uint8_t status;
    server_t * server = NULL;

    switch (hci_event_leaudio_meta_get_subevent_code(packet)){
        case LEAUDIO_SUBEVENT_CSIS_CLIENT_CONNECTED:
            server = server_for_csis_cid(leaudio_subevent_csis_client_connected_get_csis_cid(packet));
            if (server != NULL){

                if (leaudio_subevent_csis_client_connected_get_status(packet) != ERROR_CODE_SUCCESS){
                    printf("CSIS client %u: connection failed, cid 0x%04x, con_handle 0x%04x, status 0x%02x\n",
                           server->server_id, server->csis_cid, server->acl_con_handle,
                           leaudio_subevent_csis_client_connected_get_status(packet));

                    if (audio_config == NULL){
                        printf("CSIS client %u: assume individual device\n", server->server_id);
                        server->cached.coordinated_set_size = 1;
                        num_servers = 1;
                        server->server_state = SERVER_CSIS_QUERY_COMPLETED;
                    } else {
                        printf("Connection failed, no fallback supported when Audio Config is specified\n");
                        btstack_assert(false);
                    }
                } else {
                    printf("CSIS client %u: connected, cid 0x%04x\n", server->server_id, server->csis_cid);

                    // get coordinated set size
                    coordinated_set_identification_service_client_read_coordinated_set_size(server->csis_cid);
                }
            }
            break;

        case LEAUDIO_SUBEVENT_CSIS_CLIENT_COORDINATED_SET_SIZE:
            server = server_for_csis_cid(leaudio_subevent_csis_client_coordinated_set_size_get_csis_cid(packet));
            status = leaudio_subevent_csis_client_coordinated_set_size_get_status(packet);
            if (status != ERROR_CODE_SUCCESS){
                printf("CSIS client %u: read coordinated set size failed, 0x%02x\n", server->server_id, status);

                if (audio_config == NULL){
                    printf("Read set size failed, no fallback supported when Audio Config is specified\n");
                    btstack_assert(false);
                }
            } else {
                uint8_t set_size = leaudio_subevent_csis_client_coordinated_set_size_get_coordinated_set_size(packet);
                server->cached.coordinated_set_size = set_size;
                printf("CSIS client %u: coordinated_set_size %u\n", server->server_id, set_size);
            }
            coordinated_set_identification_service_client_read_sirk(server->csis_cid);
            break;

        case LEAUDIO_SUBEVENT_CSIS_CLIENT_SIRK:
            server = server_for_csis_cid(leaudio_subevent_csis_client_sirk_get_csis_cid(packet));
            status = leaudio_subevent_csis_client_sirk_get_status(packet);
            if (status != ERROR_CODE_SUCCESS){
                printf("CSIS client %u: read SIRK failed, 0x%02x\n", server->server_id, status);
                printf("TODO: handle get sirk failed\n");
                btstack_assert(false);
                break;
            }
            leaudio_subevent_csis_client_sirk_get_sirk(packet, server->cached.sirk);
            printf("CSIS client %u: remote SIRK (%s) ", server->server_id,
                   (csis_sirk_type_t)leaudio_subevent_csis_client_sirk_get_sirk_type(packet) == CSIS_SIRK_TYPE_ENCRYPTED ? "ENCRYPTED" : "PLAIN_TEXT");
            printf_hexdump(server->cached.sirk, sizeof(server->cached.sirk));

            server->server_state = SERVER_CSIS_QUERY_COMPLETED;
            break;

        case LEAUDIO_SUBEVENT_CSIS_CLIENT_RSI_MATCH:
            if (leaudio_subevent_csis_client_rsi_match_get_match(packet) != 0){
                bd_addr_t addr;
                leaudio_subevent_csis_client_rsi_match_get_source_address(packet, addr);
                rsi_match_handler(leaudio_subevent_csis_client_rsi_match_get_source_address_type(packet), addr);
            }
            break;

        case LEAUDIO_SUBEVENT_CSIS_CLIENT_LOCK:
            server = server_for_csis_cid(leaudio_subevent_csis_client_lock_get_csis_cid(packet));
            status = leaudio_subevent_csis_client_lock_get_status(packet);
            if (status != ERROR_CODE_SUCCESS){
                printf("CSIS client %u: read LOCK failed, 0x%02x\n", server->server_id, status);
                break;
            }
            if (server != NULL){
                printf("CSIS client %u: remote LOCK %u\n", server->server_id, leaudio_subevent_csis_client_lock_get_lock(packet));

                // set locked
                printf("CSIS client %u: set client LOCK\n", server->server_id);
                coordinated_set_identification_service_client_write_member_lock(server->csis_cid, CSIS_MEMBER_LOCKED);
            }
            break;

        case LEAUDIO_SUBEVENT_CSIS_CLIENT_RANK:
            server = server_for_csis_cid(leaudio_subevent_csis_client_rank_get_csis_cid(packet));
            status = leaudio_subevent_csis_client_rank_get_status(packet);
            if (status != ERROR_CODE_SUCCESS){
                printf("CSIS client %u: read RANK failed, 0x%02x\n", status, server->server_id);
                break;
            }
            printf("CSIS client %u: remote member RANK %u\n", server->server_id, leaudio_subevent_csis_client_rank_get_rank(packet));
            break;

        case LEAUDIO_SUBEVENT_CSIS_CLIENT_LOCK_WRITE_COMPLETE:
            server = server_for_csis_cid(leaudio_subevent_csis_client_lock_write_complete_get_csis_cid(packet));
            status = leaudio_subevent_csis_client_lock_write_complete_get_status(packet);
            if (status != ERROR_CODE_SUCCESS){
                printf("CSIS client %u: write LOCK failed, 0x%02x\n", server->server_id, status);
            } else {
                if (server != NULL){
                    csis_member_lock_t csis_member_lock = (csis_member_lock_t) leaudio_subevent_csis_client_lock_write_complete_get_lock(packet);
                    printf("CSIS client %u: remote member %s\n", server->server_id, csis_member_lock == CSIS_MEMBER_UNLOCKED ? "UNLOCKED" : "LOCKED");
                }
            }
            break;

        case LEAUDIO_SUBEVENT_CSIS_CLIENT_DISCONNECTED:
            server = server_for_csis_cid(leaudio_subevent_csis_client_disconnected_get_csis_cid(packet));
            if (server != NULL){
                server->csis_cid = 0;
                printf("CSIS Client %u: disconnected\n", server->server_id);
            }
            break;

        default:
            break;
    }

    app_run();
}

static void vcs_client_event_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    UNUSED(channel);
    UNUSED(size);

    if (packet_type != HCI_EVENT_PACKET) return;
    if (hci_event_packet_get_type(packet) != HCI_EVENT_LEAUDIO_META) return;

    hci_con_handle_t con_handle;
    uint8_t status;
    uint8_t volume;
    uint8_t mute;
    server_t * server = NULL;
    uint8_t vcs_cid;

    switch (hci_event_leaudio_meta_get_subevent_code(packet)){
        case LEAUDIO_SUBEVENT_VCS_CLIENT_CONNECTED:
            con_handle = leaudio_subevent_vcs_client_connected_get_con_handle(packet);
            server = server_for_acl_con_handle(con_handle);
            if (server != NULL){
                status = leaudio_subevent_vcs_client_connected_get_status(packet);
                if (status != ERROR_CODE_SUCCESS) {
                    printf("VCS client %u: connection failed, con_handle 0x%04x, status 0x%02x\n", server->server_id, con_handle, status);
                    return;
                }
                printf("VCS client %u: connected\n", server->server_id);
            }
            server->vcs_cid = leaudio_subevent_vcs_client_connected_get_vcs_cid(packet);
            server->server_state = SERVER_PACS_W2_CONNECT;
            break;

        case LEAUDIO_SUBEVENT_VCS_CLIENT_DISCONNECTED:
            server = server_for_vcs_cid(leaudio_subevent_vcs_client_disconnected_get_vcs_cid(packet));
            if (server != NULL){
                printf("VCS client %u: disconnected\n", server->server_id);
            }
            break;

        case LEAUDIO_SUBEVENT_VCS_CLIENT_VOLUME_STATE:
            vcs_cid = leaudio_subevent_vcs_client_volume_state_get_vcs_cid(packet);
            server = server_for_vcs_cid(vcs_cid);
            if (server != NULL){
                volume = leaudio_subevent_vcs_client_volume_state_get_volume_setting(packet);
                mute = leaudio_subevent_vcs_client_volume_state_get_mute(packet);
                printf("VCS client %u: volume state %u, mute %u\n", server->server_id, volume, mute);
                // propagate volume change to other speakers
                for (int i=0;i<num_active_servers;i++) {
                    // skip server we just got the volume update from
                    if (vcs_cid != servers[i].vcs_cid) {
                        printf("VCS client %u: set absolute volume %u\n", server->server_id, volume);
                        volume_control_service_client_set_absolute_volume(servers[i].vcs_cid, volume);
                    }
                }
#ifdef ENABLE_BOX_DEMO
                demo_volume_update(volume);
#endif
            }
            break;
        default:
            break;
    }

    app_run();
}

static mcs_media_player_t * mcs_get_media_player_for_id(uint16_t media_player_id){
    mcs_media_player_t * media_player = NULL;
    if (media_player_id == generic_media_player.id){
        media_player = &generic_media_player;
    }
    return media_player;
}

static void mcs_seeking_speed_timer_start(uint16_t media_player_id){
    UNUSED(media_player_id);
    log_info("timer start");
}

static void mcs_seeking_speed_timer_stop(uint16_t media_player_id){
    UNUSED(media_player_id);
    log_info("timer stop");
}

static void mcs_server_trigger_notifications_for_opcode(mcs_media_player_t * media_player, media_control_point_opcode_t opcode){
    UNUSED(media_player);
    UNUSED(opcode);
    log_info("mcs_server_trigger_notifications_for_opcode %u", (uint8_t) opcode);
}

static void mcs_server_execute_track_operation(mcs_media_player_t * media_player,
                                               media_control_point_opcode_t opcode, uint8_t * packet, uint16_t packet_size) {
    UNUSED(media_player);
    UNUSED(opcode);
    UNUSED(packet);
    UNUSED(packet_size);
    log_info("mcs_server_execute_track_operation %u", (uint8_t) opcode);
}

static void mcs_server_packet_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    UNUSED(channel);
    UNUSED(size);

    if (packet_type != HCI_EVENT_PACKET) return;
    if (hci_event_packet_get_type(packet) != HCI_EVENT_LEAUDIO_META) return;

    uint8_t characteristic_id;
    media_control_point_opcode_t opcode;
    uint16_t media_player_id;
    mcs_media_player_t * media_player;
    mcs_media_state_t media_state;
    uint8_t status;

    switch (hci_event_leaudio_meta_get_subevent_code(packet)){
        case LEAUDIO_SUBEVENT_MCS_SERVER_VALUE_CHANGED:
            characteristic_id = leaudio_subevent_mcs_server_value_changed_get_characteristic_id(packet);
            printf("MCS Server App: changed value, characteristic_id %d\n", characteristic_id);
            break;

        case LEAUDIO_SUBEVENT_MCS_SERVER_MEDIA_CONTROL_POINT_NOTIFICATION_TASK:
            opcode = (media_control_point_opcode_t)leaudio_subevent_mcs_server_media_control_point_notification_task_get_opcode(packet);
            media_player_id = leaudio_subevent_mcs_server_media_control_point_notification_task_get_media_player_id(packet);
            media_player = mcs_get_media_player_for_id(media_player_id);

            if (media_player == NULL){
                return;
            }

#ifdef ENABLE_BOX_DEMO
            demo_media_control(opcode);
            break;
#endif

            media_state = media_control_service_server_get_media_state(media_player_id);
            printf("MCS Server %u: Control Notification, opcode %s, (current state %s)\n",
                   media_player_id,
                   mcs_server_media_control_opcode2str(opcode),
                   mcs_server_media_state2str(media_state));

            if (media_state == MCS_MEDIA_STATE_INACTIVE){
                switch (opcode){
                    case MEDIA_CONTROL_POINT_OPCODE_PLAY:
                    case MEDIA_CONTROL_POINT_OPCODE_PAUSE:
                        // the application should deal with this state below
                        break;
                    default:
                        media_control_service_server_respond_to_media_control_point_command(media_player_id, opcode,
                                                                                            MEDIA_CONTROL_POINT_ERROR_CODE_MEDIA_PLAYER_INACTIVE);
                        return;
                }
            }

            // accept command
            media_control_service_server_respond_to_media_control_point_command(media_player_id, opcode,
                                                                                MEDIA_CONTROL_POINT_ERROR_CODE_SUCCESS);

            switch (opcode){
                case MEDIA_CONTROL_POINT_OPCODE_FAST_REWIND:
                case MEDIA_CONTROL_POINT_OPCODE_FAST_FORWARD:
                    mcs_seeking_speed_timer_stop(media_player_id);

                    if (opcode == MEDIA_CONTROL_POINT_OPCODE_FAST_FORWARD){
                        media_player->seeking_forward = true;
                    } else {
                        media_player->seeking_forward = false;
                    }

                    status = media_control_service_server_set_seeking_speed(media_player_id, 64);
                    if (status != ERROR_CODE_SUCCESS){
                        return;
                    }

                    status = media_control_service_server_set_media_state(media_player_id, MCS_MEDIA_STATE_SEEKING);
                    if (status == ERROR_CODE_SUCCESS){
                        mcs_seeking_speed_timer_start(media_player_id);
                    }
                    return;

                case MEDIA_CONTROL_POINT_OPCODE_PLAY:
                    if (media_state == MCS_MEDIA_STATE_PLAYING){
                        // ignore command
                        return;
                    }
                    mcs_seeking_speed_timer_stop(media_player_id);
                    status = media_control_service_server_set_media_state(media_player_id, MCS_MEDIA_STATE_PLAYING);
                    if (status == ERROR_CODE_SUCCESS){
                        mcs_seeking_speed_timer_start(media_player_id);
                    }
#ifndef ENABLE_BOX_DEMO
                    btstack_audio_player_play(&audio_player);
#endif
                    return;

                case MEDIA_CONTROL_POINT_OPCODE_PAUSE:
                    if (media_state == MCS_MEDIA_STATE_PAUSED){
                        // ignore command
                        return;
                    }
                    status = media_control_service_server_set_media_state(media_player_id, MCS_MEDIA_STATE_PAUSED);
                    if (status == ERROR_CODE_SUCCESS){
                        mcs_seeking_speed_timer_stop(media_player_id);
                    }
                    mcs_server_trigger_notifications_for_opcode(media_player, opcode);
#ifndef ENABLE_BOX_DEMO
                    btstack_audio_player_stop(&audio_player);
#endif
                    return;

                case MEDIA_CONTROL_POINT_OPCODE_STOP:
                    status = media_control_service_server_set_media_state(media_player_id, MCS_MEDIA_STATE_PAUSED);
                    mcs_server_execute_track_operation(media_player, opcode, packet, size);
#ifndef ENABLE_BOX_DEMO
                    btstack_audio_player_stop(&audio_player);
#endif
                    return;

                case MEDIA_CONTROL_POINT_OPCODE_MOVE_RELATIVE:
                    mcs_server_execute_track_operation(media_player, opcode, packet, size);
                    break;

                case MEDIA_CONTROL_POINT_OPCODE_FIRST_TRACK:
                case MEDIA_CONTROL_POINT_OPCODE_PREVIOUS_TRACK:
                case MEDIA_CONTROL_POINT_OPCODE_PREVIOUS_SEGMENT:
                case MEDIA_CONTROL_POINT_OPCODE_FIRST_SEGMENT:
#ifndef ENABLE_BOX_DEMO
                    le_audio_unicast_gateway_previous_song();
#endif
                    mcs_server_execute_track_operation(media_player, opcode, packet, size);
                    return;

                case MEDIA_CONTROL_POINT_OPCODE_LAST_TRACK:
                case MEDIA_CONTROL_POINT_OPCODE_NEXT_TRACK:
                case MEDIA_CONTROL_POINT_OPCODE_GOTO_TRACK:
                case MEDIA_CONTROL_POINT_OPCODE_NEXT_SEGMENT:
                case MEDIA_CONTROL_POINT_OPCODE_LAST_SEGMENT:
                case MEDIA_CONTROL_POINT_OPCODE_GOTO_SEGMENT:
#ifndef ENABLE_BOX_DEMO
                    le_audio_unicast_gateway_next_song();
#endif
                    mcs_server_execute_track_operation(media_player, opcode, packet, size);
                    return;

                case MEDIA_CONTROL_POINT_OPCODE_PREVIOUS_GROUP:
                case MEDIA_CONTROL_POINT_OPCODE_NEXT_GROUP:
                case MEDIA_CONTROL_POINT_OPCODE_FIRST_GROUP:
                case MEDIA_CONTROL_POINT_OPCODE_LAST_GROUP:
                case MEDIA_CONTROL_POINT_OPCODE_GOTO_GROUP:
                    if (media_state == MCS_MEDIA_STATE_SEEKING){
                        status = media_control_service_server_set_media_state(media_player_id, MCS_MEDIA_STATE_PAUSED);
                        if (status == ERROR_CODE_SUCCESS){
                            mcs_seeking_speed_timer_stop(media_player_id);
                        }
                    }

                    mcs_server_execute_track_operation(media_player, opcode, packet, size);
                    return;

                default:
                    break;
            }

            break;

        default:
            break;
    }
}

static void ascs_client_event_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    UNUSED(channel);
    UNUSED(size);

    if (packet_type != HCI_EVENT_PACKET) return;
    if (hci_event_packet_get_type(packet) != HCI_EVENT_LEAUDIO_META) return;

    hci_con_handle_t con_handle;
    ascs_state_t ase_state;
    uint8_t response_code;
    uint8_t reason;
    uint8_t ase_id;
    uint8_t opcode;
    uint8_t i;
    uint8_t status;
    server_t * server = NULL;
    unsigned subevent_code = hci_event_leaudio_meta_get_subevent_code(packet);
    print_subevent( subevent_code );

    switch (hci_event_leaudio_meta_get_subevent_code(packet)){
        case LEAUDIO_SUBEVENT_ASCS_CLIENT_CONNECTED:
            con_handle = leaudio_subevent_ascs_client_connected_get_con_handle(packet);
            server = server_for_acl_con_handle(con_handle);
            if (server != NULL){
                btstack_assert(server->server_state == SERVER_ASCS_W4_CONNECTED);
                if (leaudio_subevent_ascs_client_connected_get_status(packet) != ERROR_CODE_SUCCESS){
                    // TODO send error response
                    printf("ASCS Client %u: connection failed, con_handle 0x%04x, status 0x%02x\n", server->server_id, con_handle,
                           leaudio_subevent_ascs_client_connected_get_status(packet));
                    return;
                }
                // store ASE info
                server->ascs_selected_ases_num = 0;
                server->ascs_operation_ase_index = 0;
                server->ascs_num_sink_ases_available = leaudio_subevent_ascs_client_connected_get_sink_ase_num(packet);
                server->ascs_num_source_ases_available = leaudio_subevent_ascs_client_connected_get_source_ase_num(packet);
                server->ascs_num_sink_ases_used = 0;
                server->ascs_num_source_ases_used = 0;
                printf("ASCS Client %u: connected, con_handle 0x%4x\n", server->server_id, con_handle);
                memcpy(server->ascs_sink_ase_ids, leaudio_subevent_ascs_client_connected_get_sink_ase_ids(packet), server->ascs_num_sink_ases_available);
                memcpy(server->ascs_source_ase_ids, leaudio_subevent_ascs_client_connected_get_source_ase_ids(packet), server->ascs_num_source_ases_available);
                printf("ASCS Client %u: Sink ASEs: ", server->server_id);
                printf_hexdump(server->ascs_sink_ase_ids, server->ascs_num_sink_ases_available);
                printf("ASCS Client %u: Source ASEs: ", server->server_id);
                printf_hexdump(server->ascs_source_ase_ids, server->ascs_num_source_ases_available);
                server->server_state = SERVER_ASCS_CONNECTED;
            }
            break;

        case LEAUDIO_SUBEVENT_ASCS_CLIENT_DISCONNECTED:
            server = server_for_ascs_cid(leaudio_subevent_ascs_client_disconnected_get_cid(packet));
            if (server != NULL) {
                printf("ASCS Client %u: disconnected\n", server->server_id);
            }
            break;

        case LEAUDIO_SUBEVENT_ASCS_CLIENT_CODEC_CONFIGURATION:
            server = server_for_ascs_cid(leaudio_subevent_ascs_client_codec_configuration_get_ascs_cid(packet));
            ase_id = leaudio_subevent_ascs_client_codec_configuration_get_ase_id(packet);
            if (server != NULL){
                // codec id:
                codec_configuration.codec_configuration.coding_format =  leaudio_subevent_ascs_client_codec_configuration_get_coding_format(packet);;
                codec_configuration.codec_configuration.company_id = leaudio_subevent_ascs_client_codec_configuration_get_company_id(packet);
                codec_configuration.codec_configuration.vendor_specific_codec_id = leaudio_subevent_ascs_client_codec_configuration_get_vendor_specific_codec_id(packet);

                codec_configuration.codec_configuration.specific_codec_configuration.codec_configuration_mask = leaudio_subevent_ascs_client_codec_configuration_get_specific_codec_configuration_mask(packet);
                codec_configuration.codec_configuration.specific_codec_configuration.sampling_frequency_index = leaudio_subevent_ascs_client_codec_configuration_get_sampling_frequency_index(packet);
                codec_configuration.codec_configuration.specific_codec_configuration.frame_duration_index = leaudio_subevent_ascs_client_codec_configuration_get_frame_duration_index(packet);
                codec_configuration.codec_configuration.specific_codec_configuration.audio_channel_allocation_mask = leaudio_subevent_ascs_client_codec_configuration_get_audio_channel_allocation_mask(packet);
                codec_configuration.codec_configuration.specific_codec_configuration.octets_per_codec_frame = leaudio_subevent_ascs_client_codec_configuration_get_octets_per_frame(packet);
                codec_configuration.codec_configuration.specific_codec_configuration.codec_frame_blocks_per_sdu = leaudio_subevent_ascs_client_codec_configuration_get_frame_blocks_per_sdu(packet);

#ifdef USE_HEADSET_QOS_CONFIGURATION
                // set CIG max transport latency
                uint16_t max_transport_latency_ms = leaudio_subevent_ascs_client_codec_configuration_get_max_transport_latency(packet);

                // CEVA does not support more than 2000 ms max transport latency
                max_transport_latency_ms = btstack_min(max_transport_latency_ms, 1000);

                if (server->ascs_ase_roles[server->ascs_operation_ase_index] == LE_AUDIO_ROLE_SINK) {
                    cig_params.max_transport_latency_c_to_p = max_transport_latency_ms;
                } else {
                    cig_params.max_transport_latency_p_to_c = max_transport_latency_ms;
                }
                // set retransmission number
                uint8_t preferred_retransmission_number = leaudio_subevent_ascs_client_codec_configuration_get_preferred_retransmission_number(packet);
                uint8_t cis_id = server->ascs_ase_cis_ids[server->ascs_operation_ase_index];
                if (server->ascs_ase_roles[server->ascs_operation_ase_index] == LE_AUDIO_ROLE_SINK) {
                    cig_params.cis_params[cis_id].rtn_c_to_p = preferred_retransmission_number;
                } else {
                    cig_params.cis_params[cis_id].rtn_p_to_c = preferred_retransmission_number;
                }
#endif

                printf("ASCS Client %u: CODEC CONFIGURATION - ase_id %d,\n", server->server_id, ase_id);
                printf("- framing %u\n", leaudio_subevent_ascs_client_codec_configuration_get_framing(packet));
                printf("- preferred_phy %u\n", leaudio_subevent_ascs_client_codec_configuration_get_preferred_phy(packet));
                printf("- preferred_retransmission_number %u\n", leaudio_subevent_ascs_client_codec_configuration_get_preferred_retransmission_number(packet));
                printf("- max_transport_latency_ms %u\n", leaudio_subevent_ascs_client_codec_configuration_get_max_transport_latency(packet));
                printf("- presentation_delay_min_us %"PRIu32"\n", leaudio_subevent_ascs_client_codec_configuration_get_presentation_delay_min(packet));
                printf("- presentation_delay_max_us %"PRIu32"\n", leaudio_subevent_ascs_client_codec_configuration_get_presentation_delay_max(packet));
                printf("- preferred_presentation_delay_min_us %"PRIu32"\n", leaudio_subevent_ascs_client_codec_configuration_get_preferred_presentation_delay_min(packet));
                printf("- preferred_presentation_delay_max_us %"PRIu32"\n", leaudio_subevent_ascs_client_codec_configuration_get_preferred_presentation_delay_max(packet));
            }
            break;

        case LEAUDIO_SUBEVENT_ASCS_CLIENT_QOS_CONFIGURATION:
            server = server_for_ascs_cid(leaudio_subevent_ascs_client_qos_configuration_get_ascs_cid(packet));
            ase_id = leaudio_subevent_ascs_client_qos_configuration_get_ase_id(packet);
            if (server != NULL){
                printf("ASCS Client %u: QOS CONFIGURATION - ase_id %u\n", server->server_id,
                    leaudio_subevent_ascs_client_qos_configuration_get_ase_id(packet));
            }
            break;

        case LEAUDIO_SUBEVENT_ASCS_CLIENT_METADATA:
            server = server_for_ascs_cid(leaudio_subevent_ascs_client_metadata_get_ascs_cid(packet));
            if (server != NULL){
                printf("ASCS Client %u: METADATA UPDATE - ase_id %u\n", server->server_id,
                       leaudio_subevent_ascs_client_metadata_get_ase_id(packet));
            }
            break;

        case LEAUDIO_SUBEVENT_ASCS_CLIENT_CONTROL_POINT_OPERATION_RESPONSE:
            server = server_for_ascs_cid(leaudio_subevent_ascs_client_control_point_operation_response_get_ascs_cid(packet));
            if (server != NULL){
                response_code = leaudio_subevent_ascs_client_control_point_operation_response_get_response_code(packet);
                reason        = leaudio_subevent_ascs_client_control_point_operation_response_get_reason(packet);
                opcode        = leaudio_subevent_ascs_client_control_point_operation_response_get_opcode(packet);
                printf("ASCS Client %u: Operation complete - ase_id %d, opcode %u, response [0x%02x, 0x%02x]\n",
                       server->server_id,
                       leaudio_subevent_ascs_client_control_point_operation_response_get_ase_id(packet),
                       opcode, response_code, reason);
                // trigger next Receiver Ready
                if (server->server_state == SERVER_ASCS_W4_RECEIVER_READY_COMPLETE){
                    server->ascs_operation_ase_index++;
                    printf("%d <-> %d\n", server->ascs_operation_ase_index, server->ascs_selected_ases_num );
                    if (server->ascs_operation_ase_index < server->ascs_selected_ases_num){
                        // next ASE
                        server->server_state = SERVER_ASCS_W2_RECEIVER_READY;
                    } else {
                        // done
                        server->ascs_operation_ase_index = 0;
                        server->server_state = SERVER_ASCS_W4_STREAMING;
                        printf("ASCS Client %u: Receiver Start Ready for all Source ASEs sent\n", server->server_id);

                        try_transition_to_streaming();
                    }
                }
            }
            break;

        case LEAUDIO_SUBEVENT_ASCS_CLIENT_STREAMENDPOINT_STATE:
            server = server_for_ascs_cid(leaudio_subevent_ascs_client_streamendpoint_state_get_ascs_cid(packet));
            if (server != NULL){
                ase_state  = leaudio_subevent_ascs_client_streamendpoint_state_get_state(packet);
                ase_id = leaudio_subevent_ascs_client_streamendpoint_state_get_ase_id(packet);
                printf("ASCS Client %u: ASE STATE (%s) - ase_id %d, role %s\n", server->server_id,
                       ascs_util_ase_state2str(ase_state), ase_id,
                       (audio_stream_control_service_client_get_ase_role(server->ascs_cid, ase_id) == LE_AUDIO_ROLE_SOURCE) ? "SOURCE" : "SINK" );
                switch (ase_state) {
                    case ASCS_STATE_CODEC_CONFIGURED:
                        // trigger next ASE Configuration
                        btstack_assert(ase_id == server->ascs_ase_ids[server->ascs_operation_ase_index]);
                        server->ascs_operation_ase_index++;
                        if (server->ascs_operation_ase_index < server->ascs_selected_ases_num){
                            // next ASE
                            server->server_state = SERVER_ASCS_W2_CONFIGURE_CODEC;
                        } else {
                            // done
                            server->ascs_operation_ase_index = 0;
                            server->server_state = SERVER_ASCS_CODEC_CONFIGURED;
                        }
                        // trigger cig creation if all are configured
                        if (servers_in_state(SERVER_ASCS_CODEC_CONFIGURED)){
                            create_cig();
                        }
                        break;
                    case ASCS_STATE_QOS_CONFIGURED:
                        if (app_state == APP_CIG_CREATED){
                            // trigger next ASE QoS Config
                            btstack_assert(ase_id == server->ascs_ase_ids[server->ascs_operation_ase_index]);
                            server->ascs_operation_ase_index++;
                            if (server->ascs_operation_ase_index < server->ascs_selected_ases_num){
                                // next ASE
                                server->server_state = SERVER_ASCS_CODEC_CONFIGURED;
                            } else {
                                // done
                                server->ascs_operation_ase_index = 0;
                                server->server_state = SERVER_ASCS_QOS_CONFIGURED;
                            }
                            // trigger ENABLE if all are qos configured
                            if (servers_in_state(SERVER_ASCS_QOS_CONFIGURED)){
                                servers_set_state(SERVER_ASCS_W2_ENABLE);
                            }
                        }
                        break;
                    case ASCS_STATE_ENABLING:
                        if (server->server_state == SERVER_ASCS_W4_ENABLING){
                            btstack_assert(ase_id == server->ascs_ase_ids[server->ascs_operation_ase_index]);
                            // trigger next ASE Enable
                            server->ascs_operation_ase_index++;
                            if (server->ascs_operation_ase_index < server->ascs_selected_ases_num){
                                // next ASE
                                server->server_state = SERVER_ASCS_W2_ENABLE;
                            } else {
                                // done
                                server->ascs_operation_ase_index = 0;
                                server->server_state = SERVER_ASCS_ENABLING;
                            }
                            if (servers_in_state(SERVER_ASCS_ENABLING)){
                                // all servers are in state enabling, create all cis
                                printf("Create all CIS\n");
                                for (i=0;i<cig_params.num_cis;i++){
                                    // all/both cis on first server
                                    uint8_t server_index = (num_servers == 1) ? 0 : i;
                                    acl_con_handles[i] = servers[server_index].acl_con_handle;
                                }
                                status = gap_cis_create(cig_id, cis_con_handles, acl_con_handles);
                                btstack_assert(status == ERROR_CODE_SUCCESS);
                            }
                        }
                        break;
                    case ASCS_STATE_STREAMING:
                        // find index
                        for (i=0;i<server->ascs_selected_ases_num;i++){
                            if (server->ascs_ase_ids[i] == ase_id){
                                server->ascs_ase_streaming[i] = true;
                            }
                        }

                        try_transition_to_streaming();
                        break;
                    default:
                        break;
                }
            }
            break;

        default:
            break;
    }

    app_run();
}

static void app_start_unicast(void) {
    num_active_servers = 0;
    cig_id = CIG_ID_INVALID;
    app_state = APP_W4_UNICAST_SINK_ADV;
    // start scanning
    printf("Start scanning...\n");
    app_start_scanning();
}

#ifndef ENABLE_BOX_DEMO
static void le_audio_unicast_gateway_update_title(void) {
    const btstack_audio_song_t * current_song =  btstack_audio_player_get_current_song(&audio_player);
    printf("Song: %s\n", current_song->title);
    media_control_service_server_set_track_title(generic_media_player.id, current_song->title);
}

static void le_audio_unicast_gateway_previous_song(void) {
    btstack_audio_player_previous_song(&audio_player);
    le_audio_unicast_gateway_update_title();
}

static void le_audio_unicast_gateway_next_song(void) {
    btstack_audio_player_next_song(&audio_player);
    le_audio_unicast_gateway_update_title();
}
#else
void le_audio_unicast_gateway_update_playback_info(void) {
    const char * song_title = demo_playback_info_get()->title;
    printf("Song: %s\n", song_title);
    media_control_service_server_set_track_title(generic_media_player.id, song_title);
}
#endif

#ifndef ENABLE_BOX_DEMO
static
#endif
void le_audio_unicast_gateway_volume_up(void) {
    for (int i=0;i<num_active_servers;i++) {
        volume_control_service_client_relative_volume_up(servers[i].vcs_cid);
    }
}

#ifndef ENABLE_BOX_DEMO
static
#endif
void le_audio_unicast_gateway_volume_down(void) {
    for (int i=0;i<num_active_servers;i++) {
        volume_control_service_client_relative_volume_down(servers[i].vcs_cid);
    }
}

#ifndef ENABLE_BOX_DEMO
static
#endif
void le_audio_unicast_gateway_play(void) {
    media_control_service_server_set_media_state(generic_media_player.id, MCS_MEDIA_STATE_PLAYING);
}

#ifndef ENABLE_BOX_DEMO
static
#endif
void le_audio_unicast_gateway_pause(void) {
    media_control_service_server_set_media_state(generic_media_player.id, MCS_MEDIA_STATE_PAUSED);
}

static void set_speaker_codec_menu() {
    int i = menu_sampling_frequency;
    int j = menu_variant;
    speaker_stream_config.codec_config_name = codec_configurations[i].variants[j].name;
    speaker_stream_config.sampling_frequency_hz = codec_configurations[i].samplingrate_hz;
    speaker_stream_config.sampling_frequency_index = codec_configurations[i].samplingrate_index;
    speaker_stream_config.frame_duration = codec_configurations[i].variants[j].frame_duration;
    speaker_stream_config.octets_per_frame = codec_configurations[i].variants[j].octets_per_frame;
}

#ifndef ENABLE_BOX_DEMO
static void show_usage(void){
    printf("\n--- LE Audio Unicast Source Test Console ---\n");
    print_config();
    printf("---\n");
    printf("f - next sampling frequency\n");
    printf("v - next codec variant\n");
    printf("x - next song\n");
    printf("s - start scanning for headphones\n");
    printf("m - enable microphone (if available)\n");
    printf("n - enable speaker(s)\n");
    printf("c - enable counter mode - send test data instead of lc3 frames\n");
    printf("q - disconnect\n");
    printf("k - play\n");
    printf("l - pause\n");
    printf("[ - volume down\n");
    printf("] - volume up\n");
    printf("---\n");
}

static void stdin_process(char c){
    switch (c){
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
            set_speaker_codec_menu();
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
            set_speaker_codec_menu();
            print_config();
            break;
        case 's':
            if (app_state != APP_IDLE){
                printf("Cannot start scanning - not in idle state\n");
                break;
            }
            app_start_unicast();
            break;
        case 'm':
            if (app_state != APP_IDLE){
                printf("Cannot configure microphone support - not in idle state\n");
                break;
            }
            enable_microphone = !enable_microphone;
            print_config();
            break;
        case 'n':
            if (app_state != APP_IDLE){
                printf("Cannot configure speaker support - not in idle state\n");
                break;
            }
            enable_speaker = !enable_speaker;
            print_config();
            break;
        case 'x':
            le_audio_unicast_gateway_next_song();
            break;
        case 'c':
            printf("Enable Counter Mode -> sending test data\n");
            unicast_source = UNICAST_SOURCE_COUNTER;
            print_config();
            break;
        case 'q':
            gateway_disconnect();
            break;
        case 'k':
            btstack_audio_player_play(&audio_player);
            le_audio_unicast_gateway_play();
            break;
        case 'l':
            btstack_audio_player_stop(&audio_player);
            le_audio_unicast_gateway_pause();
            break;
        case '[':
            le_audio_unicast_gateway_volume_down();
            break;
        case ']':
            le_audio_unicast_gateway_volume_up();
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

static const char short_options[] = "c:se:mo:t:vVhd:f:a:";

static const struct option long_options[] = {
    {"audio_config",            required_argument, NULL, 'a'},
    {"speaker_codec_config",    required_argument, NULL, 'c'},
    {"speaker_set_name",        required_argument, NULL, 'e'},
    {"microphone_codec_config", required_argument, NULL, 'd'},
    {"microphone_set_name",     required_argument, NULL, 'f'},
    {"speaker",                 no_argument,       NULL, 's'},
    {"microphone",              no_argument,       NULL, 'm'},
    {"mode",                    required_argument, NULL, 'o'},
    {"timeout",                 required_argument, NULL, 't'},
    {"vebose",                  no_argument,       NULL, 'v'},
    {"version",                 no_argument,       NULL, 'V'},
    {"help",                    no_argument,       NULL, 'h'},
    {NULL,                          no_argument,        NULL, '\0'}
};

static const char *help_options[] = {
    "audio configuration",
    "specify speaker codec configuration according to specification eg. \"48_1\"",
    "specify speaker QoS configuration according to specification eg. \"48_4_2\"",
    "specify microphone codec configuration according to specification eg. \"16_2\"",
    "specify microphone QoS configuration according to specification eg. \"16_2_1\"",
    "enable speaker",
    "enable microphone",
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

enum config_role_e {
    ROLE_SPEAKER,
    ROLE_MICROPHON,
};

static const char *config_role_to_string[] = {
    [ROLE_SPEAKER] = "Speaker",
    [ROLE_MICROPHON] = "Microphone",
};

static void set_codec_config( enum config_role_e role, const char *name ) {
    stream_config_t *stream_config = NULL;
    switch( role ) {
        case ROLE_SPEAKER:
            stream_config = &speaker_stream_config;
            break;
        case ROLE_MICROPHON:
            stream_config = &microphone_stream_config;
            break;
        default:
        break;
    }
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

                // set sdu interval: must be identical for both directions
                speaker_stream_config.frame_duration = stream_config->frame_duration;
                return;
            }
        }
    }
    printf("unknown codec config for %s: \"%s\"\n", config_role_to_string[role], name);
}

static void set_qos_config( enum config_role_e role, const char *set_name ) {
    stream_config_t *stream_config = NULL;
    switch( role ) {
        case ROLE_SPEAKER:
            stream_config = &speaker_stream_config;
            break;
        case ROLE_MICROPHON:
            stream_config = &microphone_stream_config;
            break;
        default:
        break;
    }
    for( uint8_t i=0; i<(uint8_t)(sizeof(qos_configs)/sizeof(qos_config_t)); ++i ) {
        if( !strcmp(qos_configs[i].set_name, set_name) ) {
            set_codec_config( role, qos_configs[i].codec_config );
            stream_config->set_name = qos_configs[i].set_name;
            stream_config->max_transport_latency_ms = qos_configs[i].max_transport_latency;
            stream_config->retransmissions = qos_configs[i].retransmissions;
            stream_config->presentation_delay_ms = qos_configs[i].presentation_delay;
            return;
        }
    }
    printf("unknown qos config for %s: \"%s\"\n", config_role_to_string[role], set_name);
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
} audio_source_t;

static const audio_source_t unicast_source_types[] = {
    { "player",    UNICAST_SOURCE_PLAYER    },
    { "counter",   UNICAST_SOURCE_COUNTER   },
    { "loopback",  UNICAST_SOURCE_LOOPBACK  },
};

#ifdef ENABLE_BOX_DEMO
#define btstack_main btstack_main_unicast_gateway
#endif

int btstack_main(int argc, char * const *argv);
int btstack_main(int argc, char * const *argv){
    // default config
    menu_sampling_frequency = 5;
    menu_variant = 3;
    enable_speaker = true;
    enable_microphone = false;
    set_speaker_codec_menu();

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
            set_codec_config( ROLE_SPEAKER, optarg );
            break;
        case 'd':
            set_codec_config( ROLE_MICROPHON, optarg );
            break;
        case 'e':
            set_qos_config( ROLE_SPEAKER, optarg );
            break;
        case 'f':
            set_qos_config( ROLE_MICROPHON, optarg );
            break;
        case 'm':
            enable_microphone = true;
            break;
        case 'o':
            for( uint8_t i=0; i<(uint8_t)(sizeof(unicast_source_types)/sizeof(audio_source_t)); ++i ) {
                if( !strcmp( unicast_source_types[i].name, optarg ) ) {
                    unicast_source = unicast_source_types[i].id;
                    break;
                }
            }
            break;
        case 't': {
            int value = atoi(optarg);
            if( value != 0 ) {
                loopback_disconnect_time_ms = value;
            } else {
                printf("invalid timeout value specified: %s\n", optarg);
            }
            break;
        }
        case 's':
            enable_speaker = true;
            break;
        case 'h':
        default:
            usage(argv[0]);
            exit(EXIT_FAILURE);
        }
    }
    print_config();

    gap_set_connection_parameters(0x90, 0x60, 0x1e, 0x1e, 4, 100, 0, 0);
    l2cap_init();

    le_device_db_init();
    sm_init();

    // setup GATT Client and GATT Service Client used by MCS Client
    gatt_client_init();
    gatt_service_client_init();

    // SM
    sm_set_authentication_requirements(SM_AUTHREQ_SECURE_CONNECTION | SM_AUTHREQ_BONDING);
    sm_set_io_capabilities(IO_CAPABILITY_KEYBOARD_DISPLAY);

    // GATT Server
    att_db_util_init();
    att_server_init(profile_data, NULL, NULL);

    // setup MCS
    media_control_service_server_init();
    media_control_service_server_register_generic_player(&generic_media_player.media_server,
                                                         &mcs_server_packet_handler, 0x1FFFFF,
                                                         &generic_media_player.id);
    // register for HCI events
    hci_event_callback_registration.callback = &hci_packet_handler;
    hci_add_event_handler(&hci_event_callback_registration);

    // register for ISO Packet
    hci_register_iso_packet_handler(&iso_packet_handler);

    // register for SM events
    sm_event_callback_registration.callback = &sm_packet_handler;
    sm_add_event_handler(&sm_event_callback_registration);

    // LE Audio Service Clients
    audio_input_control_service_client_init(); // required by vcs client
    audio_stream_control_service_client_init();
    coordinated_set_identification_service_client_init();
    published_audio_capabilities_service_client_init();
    volume_control_service_client_init();
    volume_offset_control_service_client_init(); // required by vcs client

    // setup audio processing
    le_audio_demo_util_source_init(&iso_gen);
#ifdef INPUT_DEVICE_NAME
    btstack_audio_portaudio_source_set_device(INPUT_DEVICE_NAME);
#endif

    // init servers
    uint8_t i;
    for (i=0;i<MAX_NUM_SERVERS;i++){
        servers[i].server_id = i;
    }

    // turn on!
    hci_power_control(HCI_POWER_ON);

#ifndef ENABLE_BOX_DEMO
    btstack_stdin_setup(stdin_process);
#endif

    return 0;
}
