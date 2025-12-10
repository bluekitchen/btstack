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

/**
 * @title Audio Stream Sontrol Service Server (ASCS)
 * 
 */

#ifndef AUDIO_STREAM_CONTROL_SERVICE_SERVER_H
#define AUDIO_STREAM_CONTROL_SERVICE_SERVER_H

#include <stdint.h>
#include "le-audio/le_audio.h"
#include "le-audio/gatt-service/audio_stream_control_service_util.h"

#if defined __cplusplus
extern "C" {
#endif

#ifndef MAX_SIZE_ASCS_SERVER_LONG_WRITE_BUFFER
#define MAX_SIZE_ASCS_SERVER_LONG_WRITE_BUFFER                        100
#endif
#ifndef MAX_NR_ASCS_SERVER_SINK_ENDPOINTS
#define MAX_NR_ASCS_SERVER_SINK_ENDPOINTS                               3
#endif
#ifndef MAX_NR_ASCS_SERVER_SOURCE_ENDPOINTS
#define MAX_NR_ASCS_SERVER_SOURCE_ENDPOINTS                             3
#endif

#define ASCS_SERVER_FIXED_CHARACTERISTICS_COUNT                         1
#define ASCS_SERVER_STREAMENDPOINTS_MAX_COUNT (MAX_NR_ASCS_SERVER_SINK_ENDPOINTS + MAX_NR_ASCS_SERVER_SOURCE_ENDPOINTS)
#define ASCS_SERVER_CHARACTERISTICS_MAX_COUNT (ASCS_SERVER_FIXED_CHARACTERISTICS_COUNT + ASCS_SERVER_STREAMENDPOINTS_MAX_COUNT)

#define ASCS_SERVER_INVALID_RESPONSES_MAX_COUNT                         3

//#define ASCS_AUTONOMOUS_OPERATION_CODEC_CONFIGURATION     0x0001
#define ASCS_AUTONOMOUS_OPERATION_QOS_CONFIGURATION       0x0002
#define ASCS_AUTONOMOUS_OPERATION_ENABLE                  0x0004
#define ASCS_AUTONOMOUS_OPERATION_METADATA                0x0008
#define ASCS_AUTONOMOUS_OPERATION_START_READY             0x0010
#define ASCS_AUTONOMOUS_OPERATION_STOP_READY              0x0020
#define ASCS_AUTONOMOUS_OPERATION_DISABLE                 0x0040
#define ASCS_AUTONOMOUS_OPERATION_RELEASE                 0x0080
#define ASCS_AUTONOMOUS_OPERATION_RELEASING               0x0100
#define ASCS_AUTONOMOUS_OPERATION_RELEASED                0x0200
#define ASCS_AUTONOMOUS_OPERATION_ALL                     0x03FF

/* API_START */

/**
 * @text The Audio Stream Sontrol Service Server exposes an interface fo Audio Stream Endpoints (ASEs). This enables clients
 * to discover, configure, establish and control the ASEs and their unicast Audio Streams.
 * 
 * To use with your application, add `#import <audio_stream_control_service.gatt>` to your .gatt file. 
 */

typedef enum {
    ASCS_SERVER_CONNECTION_STATE_READY = 0,
    ASCS_SERVER_CONNECTION_STATE_W4_APPLICATION_RESPONSE,
    ASCS_SERVER_CONNECTION_STATE_W4_CAN_SEND_NOW
} ascs_server_connection_state_t;

typedef struct {
    uint8_t  ase_id;
    le_audio_role_t role;

    uint16_t ase_characteristic_value_handle;
    uint16_t ase_characteristic_end_handle;
    uint16_t ase_characteristic_client_configuration_handle;
    uint16_t ase_characteristic_properties;
} ascs_streamendpoint_characteristic_t;

typedef struct {
    ascs_streamendpoint_characteristic_t * ase_characteristic;

    uint16_t ase_characteristic_client_configuration;

    ascs_state_t state;
    // Codec Configuration
    ascs_server_codec_configuration_t  codec_configuration;
    // QoS Configuration
    ascs_qos_configuration_t      qos_configuration;
    // Enable Metadata
    le_audio_metadata_t metadata;
    // CIS Handle
    hci_con_handle_t cis_handle;

    // ASE value changed indicates that server
    bool ase_characteristic_value_changed_w2_notify;

    ascs_control_point_operation_response_t response;

    gatt_client_notification_t notification_listener;
} ascs_server_streamendpoint_t;

typedef struct {
    hci_con_handle_t con_handle;
    ascs_server_streamendpoint_t * streamendpoints;

    ascs_server_connection_state_t state;

    uint8_t  long_write_buffer[MAX_SIZE_ASCS_SERVER_LONG_WRITE_BUFFER];
    uint16_t long_write_buffer_data_size;

    // High priority Control Point Operation responses - assumed that are handled serially
    // followed by lower priority characteristic value changes, handled asynchronously
    uint8_t scheduled_tasks;
    btstack_context_callback_registration_t scheduled_tasks_callback;  
    uint16_t ase_control_point_client_configuration;

    // store response for control point operation
    ascs_opcode_t response_opcode;
    uint8_t       response_ases_num;
    uint8_t       invalid_response_code; // reserved for ASCS_ERROR_CODE_INVALID_LENGTH and ASCS_ERROR_CODE_UNSUPPORTED_OPCODE
    uint8_t       invalid_ase_ids_num;
    uint8_t       invalid_ase_ids[ASCS_SERVER_INVALID_RESPONSES_MAX_COUNT];

    btstack_timer_source_t  released_timer;
} ascs_server_connection_t;

/**
 * @brief Extract metadata using mask delivered via METADATA event.
 * @param packet
 * @param packet_size
 * @param out_metadata
 */
void audio_stream_control_service_server_metadata_using_mask_from_metadata_event(const uint8_t * packet, uint16_t packet_size, le_audio_metadata_t * out_metadata);

/**
 * @brief Extract metadata using mask delivered via ENABLE event.
 * @param packet
 * @param packet_size
 * @param out_metadata
 */
void audio_stream_control_service_server_metadata_using_mask_from_enable_event(const uint8_t * packet, uint16_t packet_size, le_audio_metadata_t * out_metadata);

/**
  * @brief Init Audio Stream Control Service Server with ATT DB
  *
  * @param clients_num
  * @param clients
  * @param streamendpoint_characteristics_num
  * @param streamendpoint_characteristics
  * @param streamendpoints_num view on a characteristic holding state per client, must be equal to clients_num * streamendpoint_characteristics_num
  * @param streamendpoints
  */
void audio_stream_control_service_server_init(uint8_t clients_num, ascs_server_connection_t *clients,
                                              uint8_t streamendpoint_characteristics_num,
                                              ascs_streamendpoint_characteristic_t *streamendpoint_characteristics,
                                              uint8_t streamendpoints_num, ascs_server_streamendpoint_t *streamendpoints);

/**
 * @brief Register packet handler to receive events:
 * - LEAUDIO_SUBEVENT_ASCS_SERVER_CONNECTED
 * - LEAUDIO_SUBEVENT_ASCS_SERVER_DISCONNECTED
 * - LEAUDIO_SUBEVENT_ASCS_SERVER_CODEC_CONFIGURATION will be emitted for every configured ASE.
 * - LEAUDIO_SUBEVENT_ASCS_SERVER_QOS_CONFIGURATION will be emitted for every configured ASE.
 * - LEAUDIO_SUBEVENT_ASCS_SERVER_METADATA
 * - LEAUDIO_SUBEVENT_ASCS_SERVER_START_READY
 * - LEAUDIO_SUBEVENT_ASCS_SERVER_DISABLE
 * - LEAUDIO_SUBEVENT_ASCS_SERVER_STOP_READY
 * - LEAUDIO_SUBEVENT_ASCS_SERVER_RELEASE
 * - LEAUDIO_SUBEVENT_ASCS_SERVER_RELEASED
 * @param packet_handler
 */
void audio_stream_control_service_server_register_packet_handler(btstack_packet_handler_t packet_handler);


/**
 * Register callback to validate the codec configuration request.
 * @param callback  If NULL, codec configuration request will be automatically accepted
 */
void audio_stream_control_service_server_register_codec_configuration_request_callback(
        void (*callback)(hci_con_handle_t con_handle,
                         uint8_t ase_id, const ascs_client_codec_configuration_t * codec_config_request, uint8_t * out_response_code, uint8_t * out_reason));

/**
 * Register callback to validate the codec configuration request.
 * @param callback
 */
void audio_stream_control_service_server_register_qos_configuration_request_callback(
        void (*callback)(hci_con_handle_t con_handle,
                uint8_t ase_id, const ascs_qos_configuration_t * qos_config_request, uint8_t * out_response_code, uint8_t * out_reason));

/**
 * @brief Configure codec.
 * @param con_handle
 * @param ase_id
 * @param codec_configuration
 */
void audio_stream_control_service_server_streamendpoint_configure_codec(hci_con_handle_t con_handle, uint8_t ase_id, const ascs_server_codec_configuration_t *codec_configuration);

/**
 * @brief Configure QoS.
 * @param con_handle
 * @param ase_id
 * @param qos_configuration
 */
void audio_stream_control_service_server_streamendpoint_configure_qos(hci_con_handle_t con_handle, uint8_t ase_id, const ascs_qos_configuration_t *qos_configuration);

/**
 * @brief Enable streamendpoint.
 * @param con_handle
 * @param ase_id
 */
void audio_stream_control_service_server_streamendpoint_enable(hci_con_handle_t con_handle, uint8_t ase_id, const le_audio_metadata_t *metadata);

/**
 * @brief Start stream.
 * @param con_handle
 * @param ase_id
 */
void audio_stream_control_service_server_streamendpoint_receiver_start_ready(hci_con_handle_t con_handle, uint8_t ase_id);

/**
 * @brief Stop stream.
 * @param con_handle
 * @param ase_id
 */
void audio_stream_control_service_server_streamendpoint_receiver_stop_ready(hci_con_handle_t con_handle, uint8_t ase_id);

/**
 * @brief Release stream.
 * @param con_handle
 * @param ase_id
 */
void audio_stream_control_service_server_streamendpoint_release(hci_con_handle_t con_handle, uint8_t ase_id);

/**
 * @brief Release stream.
 * @param con_handle
 * @param ase_id
 * @param caching
 */
void audio_stream_control_service_server_streamendpoint_released(hci_con_handle_t con_handle, uint8_t ase_id, bool caching);

/**
 * @brief Disable streamendpoint.
 * @param con_handle
 * @param ase_id
 */
void audio_stream_control_service_server_streamendpoint_disable(hci_con_handle_t con_handle, uint8_t ase_id);

/**
 * @brief Update Metadata.
 * @param con_handle
 * @param ase_id
 * @param metadata_configuration
 */
void audio_stream_control_service_server_streamendpoint_metadata_update(hci_con_handle_t con_handle, uint8_t ase_id, const le_audio_metadata_t *metadata);

/**
 * @brief Release streamendpoint.
 * @param con_handle
 * @param ase_id
 */
void audio_stream_control_service_server_streamendpoint_release(hci_con_handle_t con_handle, uint8_t ase_id);

/**
 * @brief Report Accepted CIS request
 * @param acl_handle
 * @param cis_handle
 * @param cig_id
 * @param cis_id
 */
void audio_stream_control_service_server_streamendpoint_cis_accepted(hci_con_handle_t acl_handle, hci_con_handle_t cis_handle, uint8_t cig_id, uint8_t cis_id);

/**
 * @brief Report CIS loss for a streamendpoint
 * @param con_handle
 * @param ase_id
 */
void audio_stream_control_service_server_streamendpoint_cis_lost(hci_con_handle_t con_handle, uint8_t ase_id);

/**
 * @brief Get CIS Connection Handle for streamendpoint
 * @param con_handle
 * @param ase_id
 * @return cis handle or HCI_CON_HANDLE_INVALID
 */
hci_con_handle_t audio_stream_control_service_server_streamendpoint_cis_get_handle(hci_con_handle_t con_handle, uint8_t ase_id);

/**
 * @brief Set available audio context mask. Used to verify Enable or Metadata update that specify audio contexts
 * @param available_sink_audio_contexts_mask
 * @param available_source_audio_contexts_mask
 */
void audio_stream_control_service_server_set_available_audio_contexts(
        uint16_t available_sink_audio_contexts_mask,
        uint16_t available_source_audio_contexts_mask);

/**
 * Get streamendpoint role
 * @param ase_cid
 * @return LE_AUDIO_ROLE_INVALID if ase_cid not found, otherwise LE_AUDIO_ROLE_SINK or LE_AUDIO_ROLE_SOURCE
 */
le_audio_role_t audio_stream_control_service_server_get_role_for_ase_id(uint8_t ase_cid);

/**
 * Get ASCS Client codec configuration from LEAUDIO_SUBEVENT_ASCS_SERVER_CODEC_CONFIGURATION event
 * @param con_handle
 * @param ase_id
 * @param out_codec_configuration
 */
void leaudio_subevent_ascs_server_codec_configuration_get_configuration(const uint8_t * packet, uint16_t size, ascs_codec_configuration_request_t * out_codec_configuration);

/**
 * Get ASCS Client QoS configuration from LEAUDIO_SUBEVENT_ASCS_SERVER_QOS_CONFIGURATION event
 * @param packet
 * @param size
 * @param out_qos_configuration
 */
void leaudio_subevent_ascs_server_qos_configuration_get_configuration(const uint8_t * packet, uint16_t size, ascs_qos_configuration_t * out_qos_configuration);

/**
 * Set which operations will be answered automatically.
 * @note Default value is all (ASCS_AUTONOMOUS_OPERATION_ALL)
 * @param autonomous_operation_bitmap Default value is all (ASCS_AUTONOMOUS_OPERATION_ALL)
 */
void audio_stream_control_service_server_set_autonomous_operation_bitmap(uint16_t autonomous_operation_bitmap);

/**
 * @brief Deinit Audio Stream Control Service Server
 */
void audio_stream_control_service_server_deinit(void);


/* API_END */

#if defined __cplusplus
}
#endif

#endif

