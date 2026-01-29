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

#define BTSTACK_FILE__ "le_audio_unicast_headset.c"

/*
 * LE Audio Unicast Sink
 */

#include <btstack.h>

#include <stdio.h>
#include <inttypes.h>
#include <getopt.h>
#include "ad_parser.h"

#include "le_audio_demo_util_sink.h"
#include "le_audio_demo_util_source.h"

#include "le_audio_unicast_headset.h"

#ifdef ENABLE_BOX_DEMO
#include "demo_ui.h"
#endif

#ifdef HAVE_HAL_AUDIO_EXTERNAL_TRIGGER
#include <hal_audio.h>
#endif

#ifdef ENABLE_LC3_OFFLOAD_AIROC
#include <btstack_chipset_bcm.h>
#endif

#ifdef ENABLE_LC3_OFFLOAD_REALTEK
#include <btstack_chipset_realtek.h>
#endif

// Features
#define ENABLE_MCS_CLIENT
#define ENABLE_MICROPHONE
#define ENABLE_CSIS_SERVER

// GMAP Testing only
// #define ENABLE_LOOPBACK_MODE

// max config
#define MAX_CHANNELS 2
#define VOLUME_STEP 10


// prototypes
static void show_usage(void);
static void pacs_server_packet_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size);

// globals
static const char * channel_names[] =  { "Stereo", "Mono Front Left", "Mono Front Right", "Mono Front Center", "Mono Back Left", "Mono Back Right" };

// Advertisement
static le_extended_advertising_parameters_t extended_params = {
    .advertising_event_properties = 1,  // connectable
    .primary_advertising_interval_min = 160,    // 100 ms
    .primary_advertising_interval_max = 192,    // 120 ms
    .primary_advertising_channel_map = 7,
    .own_address_type = BD_ADDR_TYPE_LE_PUBLIC,
    .peer_address_type = 0,
    .peer_address =  { 0 },
    .advertising_filter_policy = 0,
    .advertising_tx_power = 10, // 10 dBm
    .primary_advertising_phy = 1, // LE 1M PHY
    .secondary_advertising_max_skip = 0,
    .secondary_advertising_phy = 1, // LE 1M PHY
    .advertising_sid = 0,
    .scan_request_notification_enable = 0,
};

#define APP_AD_FLAGS 0x06
static uint8_t adv_data[] = {
    // offset 0 - Flags general discoverable
    2, BLUETOOTH_DATA_TYPE_FLAGS, APP_AD_FLAGS,
#ifdef ENABLE_CSIS_SERVER
    // offset 3 - RSI
    7, BLUETOOTH_DATA_TYPE_RESOLVABLE_SET_IDENTIFIER, 0, 0, 0, 0, 0, 0,
#endif
    // Service Class List (ASCS)
    3, BLUETOOTH_DATA_TYPE_INCOMPLETE_LIST_OF_16_BIT_SERVICE_CLASS_UUIDS, ORG_BLUETOOTH_SERVICE_AUDIO_STREAM_CONTROL_SERVICE & 0xff, ORG_BLUETOOTH_SERVICE_AUDIO_STREAM_CONTROL_SERVICE >> 8,
    // Service Data (ASCS)
    9, BLUETOOTH_DATA_TYPE_SERVICE_DATA_16_BIT_UUID, ORG_BLUETOOTH_SERVICE_AUDIO_STREAM_CONTROL_SERVICE & 0xff, ORG_BLUETOOTH_SERVICE_AUDIO_STREAM_CONTROL_SERVICE >> 8,  0x00, 0xff, 0x0f, 0x03, 0x00, 0x00,
    // Service Data (CAP)
    4, BLUETOOTH_DATA_TYPE_SERVICE_DATA_16_BIT_UUID, ORG_BLUETOOTH_SERVICE_COMMON_AUDIO_SERVICE & 0xff, ORG_BLUETOOTH_SERVICE_COMMON_AUDIO_SERVICE >> 8,  0x00,
    // name
    8, BLUETOOTH_DATA_TYPE_COMPLETE_LOCAL_NAME, 'H', 'e', 'a', 'd', 's', 'e', 't'
};


static le_advertising_set_t le_advertising_set;
static uint8_t adv_handle = 0;

// CSIS Server - calculate RSI for advertisement
#ifdef ENABLE_CSIS_SERVER
#define CSIS_NUM_CLIENTS 1
static csis_server_connection_t csis_coordinators[CSIS_NUM_CLIENTS];
// TODO: random SIRK used for BTstack examples, each consumer device need a unique SIRK
static uint8_t sirk[] = {
        0x83, 0x8E, 0x68, 0x05, 0x53, 0xF1, 0x41, 0x5A,
        0xA2, 0x65, 0xBB, 0xAF, 0xC6, 0xEA, 0x03, 0xB8
};
static bool rsi_ready;
static uint8_t rsi[6];
#endif

// PACS Server - Start
static pacs_record_t sink_pac_records[] = {
    // sink_record_0
    {
        // codec ID
        {HCI_AUDIO_CODING_FORMAT_LC3, 0x0000, 0x0000},
        // capabilities
        {
            0x3E,
            LE_AUDIO_CODEC_SAMPLING_FREQUENCY_MASK_8000_HZ |
            LE_AUDIO_CODEC_SAMPLING_FREQUENCY_MASK_16000_HZ |
            LE_AUDIO_CODEC_SAMPLING_FREQUENCY_MASK_24000_HZ |
            LE_AUDIO_CODEC_SAMPLING_FREQUENCY_MASK_32000_HZ |
            LE_AUDIO_CODEC_SAMPLING_FREQUENCY_MASK_44100_HZ |
            LE_AUDIO_CODEC_SAMPLING_FREQUENCY_MASK_48000_HZ,
            LE_AUDIO_CODEC_FRAME_DURATION_MASK_7500US | LE_AUDIO_CODEC_FRAME_DURATION_MASK_10000US,
            LE_AUDIO_CODEC_AUDIO_CHANNEL_COUNT_MASK_2,
            26,
            155,
            1
        },
        // metadata length
        45,
        // metadata
        {
            .metadata_mask = (1 << LE_AUDIO_METADATA_TYPE_PREFERRED_AUDIO_CONTEXTS) | (1 << LE_AUDIO_METADATA_TYPE_STREAMING_AUDIO_CONTEXTS),
            // (1) preferred_audio_contexts_mask
            .preferred_audio_contexts_mask = LE_AUDIO_CONTEXT_MASK_UNSPECIFIED | LE_AUDIO_CONTEXT_MASK_CONVERSATIONAL | LE_AUDIO_CONTEXT_MASK_MEDIA,
            // (2) streaming_audio_contexts_mask
            .streaming_audio_contexts_mask = LE_AUDIO_CONTEXT_MASK_UNSPECIFIED | LE_AUDIO_CONTEXT_MASK_CONVERSATIONAL | LE_AUDIO_CONTEXT_MASK_MEDIA,
        }
    }
};

#ifdef ENABLE_MICROPHONE
static pacs_record_t source_pac_records[] = {
    {
        // codec ID
        {HCI_AUDIO_CODING_FORMAT_LC3, 0x0000, 0x0000},
        // capabilities
        {
            0x3E,
            LE_AUDIO_CODEC_SAMPLING_FREQUENCY_MASK_8000_HZ |
            LE_AUDIO_CODEC_SAMPLING_FREQUENCY_MASK_16000_HZ |
            LE_AUDIO_CODEC_SAMPLING_FREQUENCY_MASK_24000_HZ |
            LE_AUDIO_CODEC_SAMPLING_FREQUENCY_MASK_32000_HZ |
            LE_AUDIO_CODEC_SAMPLING_FREQUENCY_MASK_44100_HZ |
            LE_AUDIO_CODEC_SAMPLING_FREQUENCY_MASK_48000_HZ,
            LE_AUDIO_CODEC_FRAME_DURATION_MASK_7500US | LE_AUDIO_CODEC_FRAME_DURATION_MASK_10000US,
            LE_AUDIO_CODEC_AUDIO_CHANNEL_COUNT_MASK_1,
            26,
            155,
            1
        },
        // metadata length
        45,
        // metadata
        {
            .metadata_mask = (1 << LE_AUDIO_METADATA_TYPE_PREFERRED_AUDIO_CONTEXTS) | (1 << LE_AUDIO_METADATA_TYPE_STREAMING_AUDIO_CONTEXTS),
            // (1) preferred_audio_contexts_mask
            .preferred_audio_contexts_mask = LE_AUDIO_CONTEXT_MASK_UNSPECIFIED | LE_AUDIO_CONTEXT_MASK_CONVERSATIONAL | LE_AUDIO_CONTEXT_MASK_MEDIA,
            // (2) streaming_audio_contexts_mask
            .streaming_audio_contexts_mask = LE_AUDIO_CONTEXT_MASK_UNSPECIFIED | LE_AUDIO_CONTEXT_MASK_CONVERSATIONAL | LE_AUDIO_CONTEXT_MASK_MEDIA,
        }
    }
};
static le_audio_demo_source_type_e audio_source = AUDIO_SOURCE_SINE;
#endif

static pacs_streamendpoint_t sink_node;
#ifdef ENABLE_MICROPHONE
static pacs_streamendpoint_t source_node;
#endif
// PACS Server - End

static enum {
    APP_W4_WORKING,
    APP_STREAMING,
    APP_IDLE,
} app_state = APP_W4_WORKING;

static uint8_t app_config;

//
static btstack_packet_callback_registration_t hci_event_callback_registration;
static btstack_packet_callback_registration_t sm_event_callback_registration;
static void app_configure(uint8_t option);

// remote info
static hci_con_handle_t remote_handle;

// iso info
static uint8_t num_cis;
static uint8_t num_cis_requests;
static uint8_t cis_ids[MAX_CHANNELS];
static hci_con_handle_t cis_con_handles[MAX_CHANNELS];
static bool cis_read_tx_time[MAX_CHANNELS];
static bool cis_established[MAX_CHANNELS];
static uint16_t iso_interval_1250us;
static uint8_t  burst_number;
static uint8_t  flush_timeout;

// lc3 codec config
static uint16_t sampling_frequency_hz;
static btstack_lc3_frame_duration_t frame_duration;
static uint16_t sink_octets_per_frame;
static uint16_t source_octets_per_frame;
static uint8_t  sink_num_channels;
static uint8_t  source_num_channels;
static uint32_t sink_channel_allocation;

// analysis / counter mode
static uint16_t headset_mode = BTSTACK_CODEC_ID_NONE;
static char *headset_mode_name[] = {
    [BTSTACK_CODEC_ID_NONE] = "Default",
    [BTSTACK_CODEC_ID_COUNTER] = "Counter",
    [BTSTACK_CODEC_ID_LOOPBACK] = "Loopback",
};

// playback - volume in 0..255 to match VCS
static uint8_t  playback_volume = 255;
static bool     playback_active;

// ui / automation
static bool advertising_requested;

// loopback
#ifdef ENABLE_LOOPBACK_MODE
static void loopback_init();
#ifdef ENABLE_MICROPHONE
static void loopback_counter_store_samples(const uint8_t *packet, uint16_t size);
static void looback_single_packet_handler(btstack_timer_source_t * ts);
#endif
static int loopback_sink_count_send( hci_con_handle_t con_handle );
static uint8_t loopback_in_cis_id;
static uint8_t loopback_out_cis_id;
static hci_con_handle_t loopback_in_cis_handle;
static hci_con_handle_t loopback_out_cis_handle;
static uint16_t loopback_packet_sequence_number = 0;
static btstack_timer_source_t loopback_single_packet_timer;
#endif


// ASCS Server - storage for stream configuration: Codec, QoS, CIS

#define ASCS_NUM_CLIENTS 1
#define ASCS_NUM_STREAMENDPOINT_CHARACTERISTICS 4
#define ASCS_NUM_STREAMENDPOINTS (ASCS_NUM_STREAMENDPOINT_CHARACTERISTICS * ASCS_NUM_CLIENTS)

static ascs_streamendpoint_characteristic_t ascs_streamendpoint_characteristics[ASCS_NUM_STREAMENDPOINT_CHARACTERISTICS];
static ascs_server_connection_t     ascs_clients[ASCS_NUM_CLIENTS];
static ascs_server_streamendpoint_t ascs_streamendpoints[ASCS_NUM_STREAMENDPOINTS];

// ASCS application vars
static uint8_t ascs_server_ready_sink_ase_ids[ASCS_NUM_STREAMENDPOINTS];
static uint8_t ascs_server_num_ready_sink_ases;

// MCS Client Handler
#ifdef ENABLE_MCS_CLIENT
static uint16_t mcs_cid;
static mcs_client_connection_t mcs_client_connection;
static gatt_service_client_characteristic_t mcs_client_characteristics[MCS_CLIENT_MAX_CHARACTERISTICS_COUNT];
#endif

// Bluetooth Audio Timesync
#ifdef HAVE_HAL_AUDIO_EXTERNAL_TRIGGER
#define ISO_TIME_SYNC_PERIOD_MS 100
static btstack_timer_source_t iso_time_sync_timer;

#define HCI_OPCODE_HCI_BLUEKITCHEN_ISO_TIME_SYNC HCI_OPCODE (0x3f, 0x200)

static hci_cmd_t hci_iso_time_sync = {
    HCI_OPCODE_HCI_BLUEKITCHEN_ISO_TIME_SYNC, "1"
};
#endif

static bool ui_wait_for_configuration;

static struct config {
    uint8_t set_size;
    uint8_t channel_id;
} speaker_configurations[] = {
    { 1, 0 },
    { 1, 1 },
    { 2, 1 },
    { 2, 2 },
    { 3, 1 },
    { 3, 2 },
    { 3, 3 },
    { 4, 1 },
    { 4, 2 },
    { 4, 3 },
    { 4, 4 },
    { 5, 1 },
    { 5, 2 },
    { 5, 3 },
    { 5, 4 },
    { 5, 5 },
};
static const uint8_t configuration_count = sizeof(speaker_configurations) / sizeof(struct config);


#ifdef HAVE_HAL_AUDIO_EXTERNAL_TRIGGER
static bool iso_time_sync_trigger_requested;
static void iso_time_sync_send(void) {
    iso_time_sync_trigger_requested = false;
    uint8_t flags = 0;
    hci_send_cmd(&hci_iso_time_sync, flags);
}
static void iso_time_sync_handler(struct btstack_timer_source *ts){
    btstack_run_loop_set_timer(ts, ISO_TIME_SYNC_PERIOD_MS);
    btstack_run_loop_add_timer(ts);
    if (hci_can_send_command_packet_now()) {
        iso_time_sync_send();
    } else {
        iso_time_sync_trigger_requested = true;
    }
}
#endif

static void start_advertising(void) {

    static bool adv_initialized = false;

#ifdef ENABLE_CSIS_SERVER
    if (rsi_ready == false) {
        advertising_requested = true;
        return;
    }
#endif

    if (adv_initialized == false){
        adv_initialized = true;

#ifdef ENABLE_CSIS_SERVER
        uint8_t offset = 3 + 2;
        printf("RSI in advertisements at offset %u: ", offset);
        printf_hexdump(rsi, 6);
        reverse_48(rsi, &adv_data[offset]);
#endif

        bd_addr_t local_addr;
        gap_local_bd_addr(local_addr);
        bool local_address_invalid = btstack_is_null_bd_addr( local_addr );
        if (local_address_invalid) {
            extended_params.own_address_type = BD_ADDR_TYPE_LE_RANDOM;
        }
        gap_extended_advertising_setup(&le_advertising_set, &extended_params, &adv_handle);
        if (local_address_invalid) {
            // assume nRF5340 in which case main already set a random address
            uint8_t local_addr_type;
            gap_le_get_own_address(&local_addr_type, local_addr);
            gap_extended_advertising_set_random_address( adv_handle, local_addr );
        }
        gap_extended_advertising_set_adv_data(adv_handle, sizeof(adv_data), adv_data);
    }

    gap_extended_advertising_start(adv_handle, 0, 0);

    printf("Start Advertising, waiting for connection\n");
#ifdef ENABLE_BOX_DEMO
    demo_text_update("Waiting for connection...");
#endif
}

void setup_pacs(uint8_t audio_location_mask) {
    // PACS Server
    uint16_t audio_contexts = LE_AUDIO_CONTEXT_MASK_UNSPECIFIED | LE_AUDIO_CONTEXT_MASK_CONVERSATIONAL | LE_AUDIO_CONTEXT_MASK_MEDIA;
    // - sinks
    sink_node.records_num = 1;
    sink_node.records = &sink_pac_records[0];
    sink_node.audio_locations_mask = audio_location_mask;
    sink_node.available_audio_contexts_mask = audio_contexts;
    sink_node.supported_audio_contexts_mask = audio_contexts;
    uint8_t channel_count_mask = LE_AUDIO_CODEC_AUDIO_CHANNEL_COUNT_MASK_1;
    if (audio_location_mask == (LE_AUDIO_LOCATION_MASK_FRONT_LEFT | LE_AUDIO_LOCATION_MASK_FRONT_RIGHT)){
        channel_count_mask = LE_AUDIO_CODEC_AUDIO_CHANNEL_COUNT_MASK_2;
    }
    sink_pac_records[0].codec_capability.supported_audio_channel_counts_mask = channel_count_mask;
    // - sources
    pacs_streamendpoint_t * sources = NULL;
#ifdef ENABLE_MICROPHONE
    sources = &source_node;
    source_node.records_num = 1;
    source_node.records = &source_pac_records[0];
    source_node.audio_locations_mask = 1;
    source_node.available_audio_contexts_mask = audio_contexts;
    source_node.supported_audio_contexts_mask = audio_contexts;
#endif

    published_audio_capabilities_service_server_init(&sink_node, sources);

    published_audio_capabilities_service_server_register_packet_handler(&pacs_server_packet_handler);
}

static void update_playback_volume(void){
    const btstack_audio_sink_t * sink = btstack_audio_sink_get_instance();
    if (sink != NULL){
        sink->set_volume(playback_volume / 2);
    }
}

static void enter_streaming(void){
    // init sink
    if (sink_num_channels > 0) {
        switch( headset_mode ) {
            case BTSTACK_CODEC_ID_NONE:
                le_audio_demo_util_sink_configure_unicast(1, sink_num_channels, sampling_frequency_hz,
                                                          frame_duration, sink_octets_per_frame, iso_interval_1250us, flush_timeout);
                break;
            default:
                break;
        }
    }
    playback_active = true;

#ifdef ENABLE_BOX_DEMO
    demo_handle_playback_started();
#endif

#ifdef ENABLE_LOOPBACK_MODE
    // init loopback
    loopback_init();
#endif

#ifdef ENABLE_MICROPHONE
    if (source_num_channels > 0){
        // init source
        le_audio_demo_util_source_configure(1, source_num_channels, sampling_frequency_hz, frame_duration, source_octets_per_frame);
        switch( headset_mode ) {
            case BTSTACK_CODEC_ID_COUNTER:
            case BTSTACK_CODEC_ID_LOOPBACK:
                if (loopback_out_cis_handle == HCI_CON_HANDLE_INVALID){
                    printf("Loopback: don't start sending, no output CIS found!");
                } else {
                    hci_request_cis_can_send_now_events(loopback_out_cis_handle);
                }
                break;
            case BTSTACK_CODEC_ID_NONE:
            default:
                le_audio_demo_util_source_generate_iso_frame(audio_source);
                hci_request_cis_can_send_now_events(cis_con_handles[0]);
                break;
        }
    }
#endif
}

static void stop_streaming(void){
    if (sink_num_channels > 0) {
        le_audio_demo_util_sink_close();
    }
    playback_active = false;
}

static void list_configurations(void){
    printf("\n");
    printf("Please select speaker configuration:\n");
    uint8_t option;
    for (option = 0 ; option < configuration_count; option++) {
        printf("%c => %u speakers - %s\n", 'a' + option, speaker_configurations[option].set_size,
               channel_names[speaker_configurations[option].channel_id]);
    }
    printf("\n");
}

#ifdef ENABLE_MICROPHONE
static void handle_iso_can_send_now_event(const uint8_t *packet, uint16_t size) {
    UNUSED(size);
    if (app_state == APP_STREAMING){
        hci_con_handle_t cis_handle = hci_event_cis_can_send_now_get_cis_con_handle(packet);
        log_info("ISO can send now %04x", cis_handle);
        bool request_to_send = hci_event_cis_can_send_now_get_group_complete(packet) != 0;
        switch(headset_mode) {
#ifdef ENABLE_LOOPBACK_MODE
            case BTSTACK_CODEC_ID_LOOPBACK:
                loopback_sink_count_send( cis_handle );
                btstack_run_loop_set_timer_handler(&loopback_single_packet_timer, &looback_single_packet_handler);
                btstack_run_loop_set_timer(&loopback_single_packet_timer, 50);
                btstack_run_loop_add_timer(&loopback_single_packet_timer);
                request_to_send = false;
                break;
            case BTSTACK_CODEC_ID_COUNTER:
                loopback_sink_count_send( cis_handle );
                cis_read_tx_time[0] = true;
                break;
#endif
            default:
                le_audio_demo_util_source_send(0, cis_handle);
                le_audio_demo_util_source_generate_iso_frame(audio_source);
                break;
        }
        if (request_to_send) {
            hci_request_cis_can_send_now_events(cis_handle);
        }
    }
}
#endif

static void gap_packet_handler (uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    UNUSED(channel);
    UNUSED(size);

    bd_addr_t event_addr;
    hci_con_handle_t cis_handle;
    hci_con_handle_t acl_handle;
    bool complete;
    unsigned int i;

    if (packet_type != HCI_EVENT_PACKET) return;

    // Read TX ISO Time
    for (i=0;i<num_cis;i++) {
        if (cis_read_tx_time[i]) {
            if (hci_can_send_command_packet_now()) {
                cis_read_tx_time[i] = false;
                hci_send_cmd(&hci_le_read_iso_tx_sync, cis_con_handles[i]);
            }
        }
    }

    switch (packet[0]) {
        case BTSTACK_EVENT_STATE:
            switch(btstack_event_state_get_state(packet)) {
                case HCI_STATE_WORKING:
                    list_configurations();
#ifdef ENABLE_BOX_DEMO
                    switch(demo_get_speaker_mode()){
                        case DEMO_MODE_STEREO:
                            app_configure(0);
                            break;
                        case DEMO_MODE_LEFT:
                            app_configure(1);
                            break;
                        case DEMO_MODE_RIGHT:
                            app_configure(2);
                            break;
                        default:
                            btstack_unreachable();
                    }
#endif

#ifdef HAVE_HAL_AUDIO_EXTERNAL_TRIGGER
                    // init external timer capture setup
                    hal_audio_external_trigger_init();
                    // set one-shot timer
                    iso_time_sync_timer.process = &iso_time_sync_handler;
                    btstack_run_loop_set_timer(&iso_time_sync_timer, ISO_TIME_SYNC_PERIOD_MS);
                    btstack_run_loop_add_timer(&iso_time_sync_timer);
#endif
                    break;
                default:
                    break;
            }
            break;
        case HCI_EVENT_COMMAND_COMPLETE:
            switch (hci_event_command_complete_get_command_opcode(packet)) {
#ifdef ENABLE_LOOPBACK_MODE
                case HCI_OPCODE_HCI_LE_READ_ISO_TX_SYNC:
                    {
                        const uint8_t * return_params = hci_event_command_complete_get_return_parameters(packet);
                        cis_handle = little_endian_read_16(return_params, 1);
                        uint16_t packet_sequence_number = little_endian_read_16(return_params, 3);
                        // we sent READ ISO TX after sending a packet. We expect it to return the packet sequence number
                        // of the previously sent packet, so we'll use this number + 1 as the new outgoing sequence number
                        for (i=0;i<num_cis;i++) {
                            if (cis_handle == cis_con_handles[i]) {
                                log_info("our seq %u, tx seq %u", loopback_packet_sequence_number, packet_sequence_number);
                                loopback_packet_sequence_number = packet_sequence_number + 1;
                            }
                        }
                    }
                    break;
#endif
#ifdef HAVE_HAL_AUDIO_EXTERNAL_TRIGGER
                case HCI_OPCODE_HCI_BLUEKITCHEN_ISO_TIME_SYNC:
                    {
                        const uint8_t * return_params = hci_event_command_complete_get_return_parameters(packet);
                        uint32_t bluetooth_time_us = little_endian_read_32(return_params, 1);
                        uint32_t local_time_us = hal_audio_external_trigger_get_time_us();
                        le_audio_demo_util_sink_process_sync_event(bluetooth_time_us, local_time_us);
                    }
                    break;
#endif
                default:
                    break;
            }
            break;

        case SM_EVENT_JUST_WORKS_REQUEST:
            printf("Just Works requested\n");
            sm_just_works_confirm(sm_event_just_works_request_get_handle(packet));
#ifdef ENABLE_BOX_DEMO
            demo_text_update("Pairing");
#endif
            break;
        case HCI_EVENT_DISCONNECTION_COMPLETE:
            if (hci_event_disconnection_complete_get_connection_handle(packet) == remote_handle){
#ifdef ENABLE_MCS_CLIENT
                mcs_cid = 0;
#endif
                stop_streaming();
                switch(headset_mode) {
                    case BTSTACK_CODEC_ID_COUNTER:
                    case BTSTACK_CODEC_ID_LOOPBACK:
                        // shut down
                        printf("EXIT\n");
                        btstack_run_loop_trigger_exit();
                        break;
                    case BTSTACK_CODEC_ID_NONE:
                    default:
                        printf("Disconnected, back to advertising\n");
                        start_advertising();
                        break;
                }
            }
            break;
        case HCI_EVENT_LE_META:
            switch(hci_event_le_meta_get_subevent_code(packet)) {
                case HCI_SUBEVENT_LE_CIS_REQUEST: {
                    hci_con_handle_t cis_handle = hci_subevent_le_cis_request_get_cis_connection_handle(packet);
                    cis_con_handles[num_cis_requests++] = cis_handle;
#ifdef ENABLE_LC3_OFFLOAD_AIROC
                    static le_audio_offload_config_t le_audio_offload_config = {
                        .delay_us = 15000,
                        .data_path_id = 0xa0 | 0x1f,    // TDM1 - second TDM unit
                        .coding_format = HCI_AUDIO_CODING_FORMAT_LC3,
                        .company_id = 0,
                        .vendor_specific_codec_id = 0,
                    };
                    le_audio_offload_config.config_len = btstack_chipset_bcm_create_lc3_offloading_config(le_audio_offload_config.config_data,
                        sizeof(le_audio_offload_config.config_data),
                        sampling_frequency_hz, frame_duration, sink_octets_per_frame);
                    // set config
                    gap_cis_set_codec_configuration(cis_handle, 1, &le_audio_offload_config);
#endif
#ifdef ENABLE_LC3_OFFLOAD_REALTEK
                        static le_audio_offload_config_t le_audio_offload_config = {
                            .delay_us = 15000,
                            .data_path_id = 0x01,
                            .coding_format = HCI_AUDIO_CODING_FORMAT_LC3,
                            .company_id = 0,
                            .vendor_specific_codec_id = 0,
                        };
                        le_audio_offload_config.config_len = btstack_chipset_realtek_create_lc3_offloading_config(le_audio_offload_config.config_data,
                            sizeof(le_audio_offload_config.config_data),
                            sampling_frequency_hz, frame_duration, sink_channel_allocation, sink_octets_per_frame);
                        // set config
                        gap_cis_set_codec_configuration(cis_handle, 1, &le_audio_offload_config);
#endif
                        gap_cis_accept(cis_handle);
                    break;
                }
                default:
                    break;
            }
            break;

        case HCI_EVENT_META_GAP:
            switch (hci_event_gap_meta_get_subevent_code(packet)){
                case GAP_SUBEVENT_LE_CONNECTION_COMPLETE:
                    gap_subevent_le_connection_complete_get_peer_address(packet, event_addr);
                    remote_handle = gap_subevent_le_connection_complete_get_connection_handle(packet);
                    printf("Connected, remote %s, handle %04x\n", bd_addr_to_str(event_addr), remote_handle);
#ifdef ENABLE_BOX_DEMO
                    demo_text_update("Ready for audio");
#endif
                    break;
                case GAP_SUBEVENT_CIS_CREATED:
                    // only look for cis handle
                    cis_handle = gap_subevent_cis_created_get_cis_con_handle(packet);
                    acl_handle = gap_subevent_cis_created_get_acl_con_handle(packet);
                    for (i=0; i < num_cis; i++){
                        if (cis_handle == cis_con_handles[i]){
                            cis_established[i] = true;
                            // cache cis info
                            iso_interval_1250us = gap_subevent_cis_created_get_iso_interval_1250us(packet);
                            burst_number        = gap_subevent_cis_created_get_burst_number_c_to_p(packet);
                            flush_timeout       = gap_subevent_cis_created_get_flush_timeout_c_to_p(packet);
#ifdef ENABLE_LOOPBACK_MODE
                            // track cis handle for loopback
                            uint8_t cis_id = gap_subevent_cis_created_get_cis_id(packet);
                            if (loopback_in_cis_id == cis_id){
                                loopback_in_cis_handle = cis_handle;
                            }
                            if (loopback_out_cis_id == cis_id){
                                loopback_out_cis_handle = cis_handle;
                            }
#endif
                        }
                    }
                    // check for complete
                    complete = true;
                    for (i=0; i < num_cis; i++) {
                        complete &= cis_established[i];
                    }
                    if (complete) {
                        printf("All CIS Established\n");
                        printf("- ISO Interval:  %u\n", iso_interval_1250us * 1250);
                        printf("- Burst Number:  %u\n", burst_number);
                        printf("- Flush Timeout: %u\n", flush_timeout);
#ifdef ENABLE_LOOPBACK_MODE
                        switch (headset_mode) {
                            case BTSTACK_CODEC_ID_COUNTER:
                                printf("- Loopback In:  CIS ID %u with handle 0x%04x\n", loopback_in_cis_id,  loopback_in_cis_handle);
                                printf("- Loopback Out: CIS ID %u with handle 0x%04x\n", loopback_out_cis_id, loopback_out_cis_handle);
                                break;
                            default:
                                break;
                        }
#endif
                        for (i=0;i<ascs_server_num_ready_sink_ases;i++){
                            uint8_t ase_id = ascs_server_ready_sink_ase_ids[i];
                            printf("ASCS Server: Send Receiver Start Ready for ASE ID %u\n", ase_id);
                            audio_stream_control_service_server_streamendpoint_receiver_start_ready(acl_handle, ase_id);
                        }
                        ascs_server_num_ready_sink_ases = 0;
                        
                        // ready
                        app_state = APP_STREAMING;
                        enter_streaming();
                    }
                    break;
                default:
                    break;
            }
            break;
        default:
            break;
    }
#ifdef HAVE_HAL_AUDIO_EXTERNAL_TRIGGER
    if (iso_time_sync_trigger_requested && hci_can_send_command_packet_now()){
        iso_time_sync_send();
    }
#endif
}

// loopback support (8_1 uses 26 octets per frame)
#ifdef ENABLE_LOOPBACK_MODE

static void loopback_init() {
    loopback_packet_sequence_number = 0;
}

static void looback_single_packet_handler(btstack_timer_source_t * ts) {
    UNUSED(ts);
    hci_request_cis_can_send_now_events(loopback_out_cis_handle);
}

static void loopback_counter_store_samples(const uint8_t *packet, uint16_t size) {
    UNUSED(packet);
    UNUSED(size);
}

static int loopback_sink_count_send( hci_con_handle_t con_handle ) {
    uint16_t iso_sdu_len = source_num_channels * source_octets_per_frame;

    hci_reserve_packet_buffer();
    uint8_t * buffer = hci_get_outgoing_packet_buffer();
    // complete SDU, no TimeStamp
    little_endian_store_16(buffer, 0, ((uint16_t) con_handle) | (2 << 12));
    // len
    little_endian_store_16(buffer, 2, 0 + 4 + iso_sdu_len);
    // TimeStamp if TS flag is set
    // packet seq nr
    little_endian_store_16(buffer, 4, loopback_packet_sequence_number);
    // iso sdu len
    little_endian_store_16(buffer, 6, iso_sdu_len);
    uint16_t offset = 8;
    // copy encoded payload
    memset( &buffer[offset], (uint8_t)loopback_packet_sequence_number, iso_sdu_len );
    offset += iso_sdu_len;

    loopback_packet_sequence_number += 1;

    // send
    hci_send_iso_packet_buffer(offset);
    return 0;
}
#endif

static void iso_packet_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    UNUSED(channel);

    if (playback_active == false) return;

    uint16_t header;
    hci_con_handle_t con_handle;

    switch (packet_type) {
#ifdef ENABLE_MICROPHONE
        case HCI_EVENT_PACKET:
            handle_iso_can_send_now_event(packet, size);
            break;
#endif
        case HCI_ISO_DATA_PACKET:

            header = little_endian_read_16(packet, 0);
            con_handle = header & 0x0fff;

            // infer stream from con handle - only works for up to 2 channels
            uint8_t stream_index = (con_handle == cis_con_handles[0]) ? 0 : 1;

            switch(headset_mode) {
#ifdef ENABLE_LOOPBACK_MODE
                case BTSTACK_CODEC_ID_COUNTER:
#ifdef ENABLE_MICROPHONE
                    if (con_handle == loopback_in_cis_handle){
                        loopback_counter_store_samples(packet, size);
                    }
#else
                    le_audio_demo_util_sink_count(stream_index, packet, size);
#endif
                    break;
#endif
                default:
                    le_audio_demo_util_sink_receive(stream_index, packet, size);
                    break;
            }
            break;
        default:
            break;
    }
}

// PACS Server Handler
static void pacs_server_packet_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    UNUSED(channel);
    UNUSED(size);

    if (packet_type != HCI_EVENT_PACKET) return;
    if (hci_event_packet_get_type(packet) != HCI_EVENT_LEAUDIO_META) return;

    switch (hci_event_leaudio_meta_get_subevent_code(packet)){
        case LEAUDIO_SUBEVENT_PACS_SERVER_AUDIO_LOCATIONS:
            printf("PACS: audio location received\n");
            break;

        default:
            break;
    }
}

#ifdef ENABLE_CSIS_SERVER
// CSIS Server Handler
static void csis_packet_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size) {
    UNUSED(channel);
    UNUSED(size);

    if (packet_type != HCI_EVENT_PACKET) return;
    if (hci_event_packet_get_type(packet) != HCI_EVENT_LEAUDIO_META) return;

    switch (hci_event_leaudio_meta_get_subevent_code(packet)){
        case LEAUDIO_SUBEVENT_CSIS_SERVER_CONNECTED:
            printf("CSIS: LEAUDIO_SUBEVENT_CSIS_SERVER_CONNECTED\n");
            break;
        case LEAUDIO_SUBEVENT_CSIS_SERVER_MEMBER_LOCK:
            printf("CSIS: LEAUDIO_SUBEVENT_CSIS_SERVER_MEMBER_LOCK\n");
        break;
        case LEAUDIO_SUBEVENT_CSIS_SERVER_COORDINATED_SET_SIZE:
            printf("CSIS: LEAUDIO_SUBEVENT_CSIS_SERVER_COORDINATED_SET_SIZE\n");
            break;
        case LEAUDIO_SUBEVENT_CSIS_SERVER_RSI:
            printf("CSIS: LEAUDIO_SUBEVENT_CSIS_SERVER_RSI\n");
            leaudio_subevent_csis_server_rsi_get_rsi(packet, rsi);
            rsi_ready = true;
            if (advertising_requested) {
                advertising_requested = false;
                start_advertising();
            }
            break;
        default:
            break;
    }
}
#endif

// VCS Server Handler
static void vcs_server_packet_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    UNUSED(channel);
    UNUSED(size);

    if (packet_type != HCI_EVENT_PACKET) return;
    if (hci_event_packet_get_type(packet) != HCI_EVENT_LEAUDIO_META) return;

    switch (hci_event_leaudio_meta_get_subevent_code(packet)){
        case LEAUDIO_SUBEVENT_VCS_SERVER_VOLUME_STATE:
            playback_volume = leaudio_subevent_vcs_server_volume_state_get_volume_setting(packet);
            update_playback_volume();
            printf("VCS Server: set volume %3u\n", playback_volume);
            break;
        default:
            break;
    }
}

#ifdef ENABLE_MCS_CLIENT
static void mcs_client_packet_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    UNUSED(channel);
    UNUSED(size);

    if (packet_type != HCI_EVENT_PACKET) return;
    if (hci_event_packet_get_type(packet) != HCI_EVENT_LEAUDIO_META) return;

    char track_title[32];

    switch (hci_event_leaudio_meta_get_subevent_code(packet)){
        case LEAUDIO_SUBEVENT_MCS_CLIENT_CONNECTED:
            printf("MCS Client: connected, status 0x%02x, mcs id %u\n",
                   leaudio_subevent_mcs_client_connected_get_status(packet),
                   leaudio_subevent_mcs_client_connected_get_mcs_cid(packet));
            // get title right away
            media_control_service_client_get_track_title(leaudio_subevent_mcs_client_connected_get_mcs_cid(packet));
            break;
        case LEAUDIO_SUBEVENT_MCS_CLIENT_DISCONNECTED:
            printf("MCS Client: disconnected\n");
            mcs_cid = 0;
            break;
        case LEAUDIO_SUBEVENT_MCS_CLIENT_MEDIA_STATE:
            switch (leaudio_subevent_mcs_client_media_state_get_state(packet)) {
                case MCS_MEDIA_STATE_PLAYING:
                    printf("MCS Client: PLAYING\n");
#ifdef ENABLE_BOX_DEMO
                    demo_handle_playback_started();
#endif
                    break;
                case MCS_MEDIA_STATE_PAUSED:
                    printf("MCS Client: PAUSED\n");
#ifdef ENABLE_BOX_DEMO
                    demo_handle_playback_paused();
#endif
                    break;
                default:
                    printf("MCS Client: Unhandled Media State %0x\n", leaudio_subevent_mcs_client_media_state_get_state(packet));
                    break;
            }
            break;
        case LEAUDIO_SUBEVENT_MCS_CLIENT_TRACK_TITLE:
            btstack_strcpy(track_title, sizeof(track_title),  (const char *)leaudio_subevent_mcs_client_track_title_get_value(packet));
            printf("Track Title: %s\n", track_title);
#ifdef ENABLE_BOX_DEMO
            {
                demo_playback_info_t playback_info = { .title = track_title,};
                demo_handle_playback_info_update(&playback_info);
            }
#endif
            break;

        default:
            printf("MCS Client: ");
            printf_hexdump(packet, size);
            break;
    }
}

void mcs_client_connect(hci_con_handle_t con_handle){
    if (mcs_cid == 0) {
        printf("MCS Client: connect\n");
        media_control_service_client_connect_generic_player(con_handle, mcs_client_packet_handler,
            &mcs_client_connection, mcs_client_characteristics, MCS_CLIENT_MAX_CHARACTERISTICS_COUNT, &mcs_cid);
    }
}

void mcs_client_disconnect(hci_con_handle_t con_handle) {
    UNUSED(con_handle);

    if (mcs_cid != 0) {
        printf("MCS Client: disconnect\n");
        media_control_service_client_disconnect(mcs_cid);
        mcs_cid = 0;
    }
}
#endif

static void ascs_server_packet_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    UNUSED(channel);
    UNUSED(size);

    if (packet_type != HCI_EVENT_PACKET) return;
    if (hci_event_packet_get_type(packet) != HCI_EVENT_LEAUDIO_META) return;
    hci_con_handle_t con_handle;
    uint8_t status;

    ascs_server_codec_configuration_t server_codec_configuration;
    ascs_codec_configuration_request_t client_codec_configuration;

    ascs_qos_configuration_t   qos_configuration;
    uint8_t ase_id;
    uint8_t num_channels;
    uint32_t channel_allocation;
    uint8_t i;

    switch (hci_event_leaudio_meta_get_subevent_code(packet)){
        case LEAUDIO_SUBEVENT_ASCS_SERVER_CONNECTED:
            con_handle = leaudio_subevent_ascs_server_connected_get_con_handle(packet);
            status =     leaudio_subevent_ascs_server_connected_get_status(packet);
            printf("ASCS Server: connected, con_handle 0x%04x, status 0x%02x\n", con_handle, status);
#ifdef ENABLE_MCS_CLIENT
            if (speaker_configurations[app_config].channel_id < 2){
                mcs_client_connect(con_handle);
            } else {
                printf("MCS: Only left/stereo speaker connect to MCS Server -> don't connect\n");
            }
#endif
            ascs_server_num_ready_sink_ases = 0;
            num_cis = 0;
#ifdef ENABLE_LOOPBACK_MODE
            loopback_in_cis_id = 0xff;
            loopback_out_cis_id = 0xff;
            loopback_in_cis_handle = HCI_CON_HANDLE_INVALID;
            loopback_out_cis_handle = HCI_CON_HANDLE_INVALID;
#endif
            break;
        case LEAUDIO_SUBEVENT_ASCS_SERVER_DISCONNECTED:
            con_handle = leaudio_subevent_ascs_server_disconnected_get_con_handle(packet);
            printf("ASCS Server: disconnected, con_handle 0x%04xn\n", con_handle);
#ifdef ENABLE_MCS_CLIENT
            mcs_client_disconnect(con_handle);
#endif
            break;
        case LEAUDIO_SUBEVENT_ASCS_SERVER_CODEC_CONFIGURATION:
            ase_id = leaudio_subevent_ascs_server_codec_configuration_get_ase_id(packet);
            con_handle = leaudio_subevent_ascs_server_codec_configuration_get_con_handle(packet);

            // get codec config from client
            leaudio_subevent_ascs_server_codec_configuration_get_configuration((const uint8_t *) packet, size, &client_codec_configuration);

            // provide server codec config
            memcpy(&server_codec_configuration.codec_configuration, &client_codec_configuration.codec_configuration, sizeof(ascs_codec_configuration_t));
            server_codec_configuration.framing = server_codec_configuration.codec_configuration.specific_codec_configuration.sampling_frequency_index == LE_AUDIO_CODEC_SAMPLING_FREQUENCY_INDEX_44100_HZ ? 1 : 0;
            server_codec_configuration.preferred_phy = LE_AUDIO_SERVER_PHY_MASK_NO_PREFERENCE;
            server_codec_configuration.preferred_retransmission_number = 13;
            server_codec_configuration.max_transport_latency_ms = 0x0FA0;
            server_codec_configuration.presentation_delay_min_us = 0x0000;
            server_codec_configuration.presentation_delay_max_us = 0xFFAA;
            server_codec_configuration.preferred_presentation_delay_min_us = 0;
            server_codec_configuration.preferred_presentation_delay_max_us = 0;

            // use codec format & company id to indicate headset mode in vendor specific codec id
            if( (server_codec_configuration.codec_configuration.coding_format == HCI_AUDIO_CODING_FORMAT_VENDOR_SPECIFIC) &&
                (server_codec_configuration.codec_configuration.company_id == BLUETOOTH_COMPANY_ID_BLUEKITCHEN_GMBH)) {
                headset_mode = server_codec_configuration.codec_configuration.vendor_specific_codec_id;
            }

            // store current codec config
            sampling_frequency_hz = le_audio_get_sampling_frequency_hz(server_codec_configuration.codec_configuration.specific_codec_configuration.sampling_frequency_index);
            frame_duration = le_audio_util_get_btstack_lc3_frame_duration(server_codec_configuration.codec_configuration.specific_codec_configuration.frame_duration_index);

            printf("ASCS: CODEC_CONFIGURATION_RECEIVED ase_id %d, codec_configuration_mask %02x, con_handle 0x%04x, headset mode %s\n", ase_id,
                   server_codec_configuration.codec_configuration.specific_codec_configuration.codec_configuration_mask, con_handle, headset_mode_name[headset_mode]);

            num_channels = 1;
            channel_allocation = 1;
            if (server_codec_configuration.codec_configuration.specific_codec_configuration.codec_configuration_mask & (1 << LE_AUDIO_CODEC_CONFIGURATION_TYPE_AUDIO_CHANNEL_ALLOCATION)){
                channel_allocation = server_codec_configuration.codec_configuration.specific_codec_configuration.audio_channel_allocation_mask;
                if (channel_allocation == 3){
                    num_channels = 2;
                }
                printf("- channel allocation: 0x%02" PRIx32 " -> %u channels\n", server_codec_configuration.codec_configuration.specific_codec_configuration.audio_channel_allocation_mask, num_channels);
            }

            if (server_codec_configuration.codec_configuration.specific_codec_configuration.codec_configuration_mask & (1 << LE_AUDIO_CODEC_CONFIGURATION_TYPE_OCTETS_PER_CODEC_FRAME)){
                printf("- octets per codec frame: %3u\n", server_codec_configuration.codec_configuration.specific_codec_configuration.octets_per_codec_frame);
                // same codec configuration, but individual number of channels per ASE
                switch (audio_stream_control_service_server_get_role_for_ase_id(ase_id)){
                    case LE_AUDIO_ROLE_SINK:
                        sink_octets_per_frame   = server_codec_configuration.codec_configuration.specific_codec_configuration.octets_per_codec_frame;
                        sink_num_channels       = num_channels;
                        sink_channel_allocation = channel_allocation;
                        break;
                    case LE_AUDIO_ROLE_SOURCE:
                        source_octets_per_frame = server_codec_configuration.codec_configuration.specific_codec_configuration.octets_per_codec_frame;
                        source_num_channels = num_channels;
                        break;
                    default:
                        printf("Unexpected role: %d\n", audio_stream_control_service_server_get_role_for_ase_id(ase_id));
                        return;
                }
            }

            audio_stream_control_service_server_streamendpoint_configure_codec(con_handle, ase_id, &server_codec_configuration);

            // reset CIS requests
            num_cis_requests = 0;
            break;
        case LEAUDIO_SUBEVENT_ASCS_SERVER_QOS_CONFIGURATION:
            ase_id = leaudio_subevent_ascs_server_qos_configuration_get_ase_id(packet);
            con_handle = leaudio_subevent_ascs_server_qos_configuration_get_con_handle(packet);
            leaudio_subevent_ascs_server_qos_configuration_get_configuration((const uint8_t *) packet, size, &qos_configuration);

            printf("ASCS: QOS_CONFIGURATION_RECEIVED ase_id, CIS #%u %d\n", ase_id, qos_configuration.cis_id );

#ifdef ENABLE_LOOPBACK_MODE
            // select ASE for loopback
            if (ascs_server_get_role_for_cid(ase_id) == LE_AUDIO_ROLE_SINK){
                printf("Using CIS ID %u as loopback in\n", qos_configuration.cis_id);
                loopback_in_cis_id = qos_configuration.cis_id;
            } else {
                printf("Using CIS ID %u as loopback out\n", qos_configuration.cis_id);
                loopback_out_cis_id = qos_configuration.cis_id;
            }
#endif

            // Add CIS ID to list
            for (i=0;i<num_cis;i++){
                if (cis_ids[i] == qos_configuration.cis_id){
                    break;
                }
            }
            if (i == num_cis){
                cis_ids[num_cis++] = qos_configuration.cis_id;
                printf("Adding CID ID %u to list of expected CIS, num cis = %u\n", qos_configuration.cis_id, num_cis);
            }

            // forward presentation delay to playback engine
            le_audio_demo_util_sink_set_presentation_delay(qos_configuration.presentation_delay_us);

            audio_stream_control_service_server_streamendpoint_configure_qos(con_handle, ase_id, &qos_configuration);
            break;

        case LEAUDIO_SUBEVENT_ASCS_SERVER_ENABLE:
            ase_id = leaudio_subevent_ascs_server_disable_get_ase_id(packet);
            if (audio_stream_control_service_server_get_role_for_ase_id(ase_id) == LE_AUDIO_ROLE_SINK){
                printf("ASCS: adding ase_id %u to list of ASEs that will send Receiver Ready\n", ase_id);
                ascs_server_ready_sink_ase_ids[ascs_server_num_ready_sink_ases++] = ase_id;
            }
            break;

        case LEAUDIO_SUBEVENT_ASCS_SERVER_RELEASE:
            stop_streaming();
            // stop playback
            playback_active = false;
            break;

        default:
            break;
    }
}

static void app_configure(uint8_t option) {

    app_config = option;
    uint8_t set_size = speaker_configurations[app_config].set_size;
    uint8_t channel_id = speaker_configurations[app_config].channel_id;

    printf("Configuration: set size %u, channel %s\n", set_size, channel_names[channel_id]);

    const char * filenames[] = { "stereo", "front_left", "front_right", "front_center", "back_left", "back_right"};
    static char filename[128];

    btstack_snprintf_assert_complete(filename, sizeof(filename), "headset_%s.wav", filenames[channel_id]);
    printf("Store WAV in %s\n", filename);

    uint8_t set_rank;
    uint8_t audio_location_mask;
    switch (channel_id){
        case 0:
            audio_location_mask = LE_AUDIO_LOCATION_MASK_FRONT_LEFT | LE_AUDIO_LOCATION_MASK_FRONT_RIGHT;
            set_rank = 1;
            break;
        case 1:
            audio_location_mask = LE_AUDIO_LOCATION_MASK_FRONT_LEFT;
            set_rank = 1;
            break;
        case 2:
            audio_location_mask = LE_AUDIO_LOCATION_MASK_FRONT_RIGHT;
            set_rank = 2;
            break;
        case 3:
            audio_location_mask = LE_AUDIO_LOCATION_MASK_FRONT_CENTER;
            set_rank = 3;
            break;
        case 4:
            audio_location_mask = LE_AUDIO_LOCATION_MASK_BACK_LEFT;
            set_rank = 4;
            break;
        case 5:
            audio_location_mask = LE_AUDIO_LOCATION_MASK_BACK_RIGHT;
            set_rank = 5;
            break;
        default:
            btstack_unreachable();
            set_rank = 0;
            audio_location_mask = LE_AUDIO_LOCATION_MASK_NOT_ALLOWED;
            break;
    }
    setup_pacs(audio_location_mask);
    le_audio_demo_util_sink_init(filename);
    start_advertising();

#ifdef ENABLE_BOX_DEMO
    le_audio_demo_util_sink_set_visualizer(demo_handle_playback_audio);
#endif

#ifdef ENABLE_CSIS_SERVER
    coordinated_set_identification_service_server_set_size(set_size);
    coordinated_set_identification_service_server_set_rank(set_rank);
#endif
}

static void show_usage(void){
    printf("\n--- LE Audio Unicast Headset Console ---\n");
    uint8_t set_size = speaker_configurations[app_config].set_size;
    uint8_t channel_id = speaker_configurations[app_config].channel_id;
    printf("Configuration: set size %u, channel %s\n", set_size, channel_names[channel_id]);
#ifdef ENABLE_MCS_CLIENT
    if (mcs_cid != 0){
        printf(" [ - volume down\n");
        printf(" ] - volume up\n");
        printf(" k - play\n");
        printf(" K - stop (only works in paused mode)\n");
        printf(" L - pause\n");
        printf(" i - next track\n");
        printf(" I - previous track\n");
    }
#endif
    printf("---\n");
}

static void stdin_process(char c){

    printf("STDIN: %c\n", c);

    // handle config selection
    if (ui_wait_for_configuration){
        if (c >= 'a'){
            uint8_t option = c - 'a';
            if (option < configuration_count){
                ui_wait_for_configuration = false;
                app_configure(option);
            } else {
                list_configurations();
            }
        }
        return;
    }

    uint8_t status = ERROR_CODE_SUCCESS;
    switch (c){
        case '[':
            if (playback_volume > VOLUME_STEP){
                playback_volume -= VOLUME_STEP;
            } else {
                playback_volume = 0;
            }
            volume_control_service_server_set_volume_state(playback_volume, VCS_MUTE_OFF);
            update_playback_volume();
            break;
        case ']':
            if (playback_volume < (255 - VOLUME_STEP)){
                playback_volume += VOLUME_STEP;
            } else {
                playback_volume = 255;
            }
            volume_control_service_server_set_volume_state(playback_volume, VCS_MUTE_OFF);
            if (btstack_audio_sink_get_instance() != NULL){
                btstack_audio_sink_get_instance()->set_volume(playback_volume / 2);
            }
            update_playback_volume();
            break;
#ifdef ENABLE_MCS_CLIENT
        case 'k':
            status = media_control_service_client_command_play(mcs_cid);
            printf("MCS Client: play (0x%02x)\n", status);
            break;
        case 'K':
            status = media_control_service_client_command_stop(mcs_cid);
            printf("MCS Client: stop (0x%02x)\n", status);
            break;
        case 'L':
            status = media_control_service_client_command_pause(mcs_cid);
            printf("MCS Client: pause (0x%02x)\n", status);
            break;
        case 'i':
            status = media_control_service_client_command_next_track(mcs_cid);
            printf("MCS Client: next track (0x%02x)\n", status);
            break;
        case 'I':
            status = media_control_service_client_command_previous_track(mcs_cid);
            printf("MCS Client: previous track (0x%02x)\n", status);
            break;
#endif
        case '\n':
        case '\r':
            break;
        default:
            show_usage();
            break;
    }
}
static const char short_options[] = "hc:";

static const struct option long_options[] = {
    {"audio_config",            required_argument, NULL, 'c'},
    {"help",                    no_argument,       NULL, 'h'},
    {NULL,                      no_argument,       NULL, '\0'}
};

static const char *help_options[] = {
    "audio configuration",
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

#ifdef ENABLE_BOX_DEMO
#define btstack_main btstack_main_unicast_headset
void le_audio_unicast_headset_play(void) {
    media_control_service_client_command_play(mcs_cid);
}
void le_audio_unicast_headset_pause(void) {
    media_control_service_client_command_pause(mcs_cid);
}
void le_audio_unicast_headset_next_track(void) {
    media_control_service_client_command_next_track(mcs_cid);
}
void le_audio_unicast_headset_previous_track(void) {
    media_control_service_client_command_previous_track(mcs_cid);
}
#endif

int btstack_main(int argc, char * const argv[]);
int btstack_main(int argc, char * const argv[]){

    // setup l2cap
    l2cap_init();

    // LE Secure Connections, Just Works
    sm_init();
    sm_set_io_capabilities(IO_CAPABILITY_NO_INPUT_NO_OUTPUT);
    sm_set_authentication_requirements(SM_AUTHREQ_SECURE_CONNECTION | SM_AUTHREQ_BONDING);

    // setup ATT server
    att_server_init(profile_data, NULL, NULL);

    // GATT Client and GATT Service Client
    gatt_client_init();
    gatt_service_client_init();

    // register for HCI events
    hci_event_callback_registration.callback = &gap_packet_handler;
    hci_add_event_handler(&hci_event_callback_registration);

    // register for ISO Packet
    hci_register_iso_packet_handler(&iso_packet_handler);

    // register for SM events
    sm_event_callback_registration.callback = &gap_packet_handler;
    sm_add_event_handler(&sm_event_callback_registration);

    // ASCS Server
    audio_stream_control_service_server_init(
            ASCS_NUM_CLIENTS, ascs_clients, 
            ASCS_NUM_STREAMENDPOINT_CHARACTERISTICS, ascs_streamendpoint_characteristics,
            ASCS_NUM_STREAMENDPOINTS, ascs_streamendpoints);
    audio_stream_control_service_server_register_packet_handler(&ascs_server_packet_handler);

    // VCS Server
    volume_control_service_server_init(255, VCS_MUTE_OFF);
    volume_control_service_server_set_volume_change_step(VOLUME_STEP);
    volume_control_service_server_register_packet_handler(vcs_server_packet_handler);

#ifdef ENABLE_CSIS_SERVER
    // Coordinated Set Server
    coordinated_set_identification_service_server_init(CSIS_NUM_CLIENTS, csis_coordinators, 1, 1);
    coordinated_set_identification_service_server_register_packet_handler(&csis_packet_handler);
    coordinated_set_identification_service_server_set_sirk(CSIS_SIRK_TYPE_PUBLIC, sirk, false);
    coordinated_set_identification_service_server_generate_rsi();
#endif

#ifdef ENABLE_MCS_CLIENT
    // MCS Client
    media_control_service_client_init();
#endif

    // setup audio processing
#ifdef ENABLE_MICROPHONE
    le_audio_demo_util_source_init();
#endif

    // turn on!
    hci_power_control(HCI_POWER_ON);

    ui_wait_for_configuration = true;
    btstack_stdin_setup(stdin_process);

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
        case 'c':
            app_configure( atoi(optarg) );
            break;
        case 'h':
        default:
            usage(argv[0]);
            exit(EXIT_FAILURE);
        }
    }

    return 0;
}
