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

#define BTSTACK_FILE__ "audio_stream_control_service_server.c"
#include <inttypes.h>

#include "ble/att_db.h"
#include "ble/att_server.h"
#include "bluetooth_gatt.h"
#include "btstack_debug.h"
#include "btstack_event.h"

#include "le-audio/le_audio_util.h"
#include "le-audio/gatt-service/audio_stream_control_service_util.h"
#include "le-audio/gatt-service/audio_stream_control_service_server.h"

#ifdef ENABLE_TESTING_SUPPORT
#include <stdio.h>
#endif

#define ASCS_TASK_SEND_CODEC_CONFIGURATION_VALUE_CHANGED    0x01
#define ASCS_TASK_SEND_CONTROL_POINT_OPERATION_RESPONSE     0x02


static att_service_handler_t    audio_stream_control_service;
static  btstack_packet_handler_t ascs_server_event_callback;

void (*ascs_server_qos_config_callback)  (hci_con_handle_t con_handle, uint8_t ase_id, const ascs_qos_configuration_t * qos_config_request, uint8_t * out_response_code, uint8_t * out_reason);
void (*ascs_server_codec_config_callback)(hci_con_handle_t con_handle, uint8_t ase_id, const ascs_client_codec_configuration_t * codec_config_request, uint8_t * out_response_code, uint8_t * out_reason);

static ascs_streamendpoint_characteristic_t * ascs_streamendpoint_characteristics;
static uint8_t  ascs_streamendpoint_chr_num = 0;
static uint8_t ascs_streamendpoint_characteristics_id_counter = 0;

static ascs_server_connection_t * ascs_clients;
static uint8_t ascs_clients_num = 0;

// characteristic: ASE_CONTROL_POINT
static uint16_t ascs_ase_control_point_handle;
static uint16_t ascs_ase_control_point_client_configuration_handle;
// configuration of control point notifications is stored per client

// dynamic configuration of Available Audio Contexts
static uint16_t ascs_sink_available_audio_contexts_mask;
static uint16_t ascs_source_available_audio_contexts_mask;

static uint16_t ascs_autonomous_operation_bitmap;

#ifdef ENABLE_TESTING_SUPPORT
static void dump_streamendpoint(ascs_server_connection_t * client, ascs_server_streamendpoint_t * streamendpoint){
    printf("Streamendpoint (con_handle 0x%02x): \n", client->con_handle);
    printf("    - id              %d\n", streamendpoint->ase_characteristic->ase_id);
    printf("    - value handle 0x%02x\n", streamendpoint->ase_characteristic->ase_characteristic_value_handle);
    printf("    - ccc   handle 0x%02x\n", streamendpoint->ase_characteristic->ase_characteristic_client_configuration_handle);
    printf("    - config          %d\n", streamendpoint->ase_characteristic_client_configuration);
}
#endif

void audio_stream_control_service_server_metadata_using_mask_from_metadata_event(const uint8_t * packet, uint16_t packet_size, le_audio_metadata_t * out_metadata){
    UNUSED(packet_size);
    btstack_assert(out_metadata != NULL);
    if (packet_size == 0){
        return;
    }

    memset(out_metadata, 0, sizeof(le_audio_metadata_t));
    out_metadata->metadata_mask = leaudio_subevent_ascs_server_metadata_get_metadata_mask(packet);

    uint16_t metadata_type;
    for (metadata_type = (uint16_t)LE_AUDIO_METADATA_TYPE_PREFERRED_AUDIO_CONTEXTS; metadata_type < (uint16_t) LE_AUDIO_METADATA_TYPE_RFU; metadata_type++){
        if ((out_metadata->metadata_mask & (1 << metadata_type) ) != 0 ){

            switch ((le_audio_metadata_type_t)metadata_type){
                case LE_AUDIO_METADATA_TYPE_PREFERRED_AUDIO_CONTEXTS:
                    out_metadata->preferred_audio_contexts_mask = leaudio_subevent_ascs_server_metadata_get_preferred_audio_contexts_mask(packet);
                    break;

                case LE_AUDIO_METADATA_TYPE_STREAMING_AUDIO_CONTEXTS:
                    out_metadata->streaming_audio_contexts_mask = leaudio_subevent_ascs_server_metadata_get_streaming_audio_contexts_mask(packet);
                    break;

                case LE_AUDIO_METADATA_TYPE_PROGRAM_INFO:
                    out_metadata->program_info_length = leaudio_subevent_ascs_server_metadata_get_program_info_length(packet);
                    memcpy(out_metadata->program_info, leaudio_subevent_ascs_server_metadata_get_program_info(packet), out_metadata->program_info_length);
                    break;

                case LE_AUDIO_METADATA_TYPE_LANGUAGE:
                    out_metadata->language_code = leaudio_subevent_ascs_server_metadata_get_language_code(packet);
                    break;

                case LE_AUDIO_METADATA_TYPE_CCID_LIST:
                    out_metadata->ccids_num = leaudio_subevent_ascs_server_metadata_get_ccids_num(packet);
                    memcpy(out_metadata->ccids, leaudio_subevent_ascs_server_metadata_get_ccids(packet), out_metadata->ccids_num);
                    break;

                case LE_AUDIO_METADATA_TYPE_PARENTAL_RATING:
                    out_metadata->parental_rating = (le_audio_parental_rating_t)leaudio_subevent_ascs_server_metadata_get_parental_rating(packet);
                    break;

                case LE_AUDIO_METADATA_TYPE_PROGRAM_INFO_URI:
                    out_metadata->program_info_uri_length = leaudio_subevent_ascs_server_metadata_get_program_info_uri_length(packet);
                    memcpy(out_metadata->program_info_uri, leaudio_subevent_ascs_server_metadata_get_program_info_uri(packet), out_metadata->program_info_uri_length);
                    break;

                case LE_AUDIO_METADATA_TYPE_MAPPED_EXTENDED_METADATA_BIT_POSITION:
                    out_metadata->extended_metadata_type = leaudio_subevent_ascs_server_metadata_get_extended_metadata_type(packet);
                    out_metadata->extended_metadata_length = leaudio_subevent_ascs_server_metadata_get_extended_metadata_value_length(packet);
                    memcpy(out_metadata->extended_metadata, leaudio_subevent_ascs_server_metadata_get_extended_metadata_value(packet), out_metadata->extended_metadata_length);
                    break;

                case LE_AUDIO_METADATA_TYPE_MAPPED_VENDOR_SPECIFIC_METADATA_BIT_POSITION:
                    out_metadata->vendor_specific_company_id = leaudio_subevent_ascs_server_metadata_get_vendor_specific_metadata_type(packet);
                    out_metadata->vendor_specific_metadata_length = leaudio_subevent_ascs_server_metadata_get_vendor_specific_metadata_value_length(packet);
                    memcpy(out_metadata->vendor_specific_metadata, leaudio_subevent_ascs_server_metadata_get_vendor_specific_metadata_value(packet), out_metadata->vendor_specific_metadata_length);
                    break;

                default:
                    btstack_unreachable();
                    break;
            }
        }
    }
}

void audio_stream_control_service_server_metadata_using_mask_from_enable_event(const uint8_t * packet, uint16_t packet_size, le_audio_metadata_t * out_metadata){
    UNUSED(packet_size);
    btstack_assert(out_metadata != NULL);
    if (packet_size == 0){
        return;
    }

    memset(out_metadata, 0, sizeof(le_audio_metadata_t));
    out_metadata->metadata_mask = leaudio_subevent_ascs_server_metadata_get_metadata_mask(packet);

    uint16_t metadata_type;
    for (metadata_type = (uint16_t)LE_AUDIO_METADATA_TYPE_PREFERRED_AUDIO_CONTEXTS; metadata_type < (uint16_t) LE_AUDIO_METADATA_TYPE_RFU; metadata_type++){
        if ((out_metadata->metadata_mask & (1 << metadata_type) ) != 0 ){

            switch ((le_audio_metadata_type_t)metadata_type){
                case LE_AUDIO_METADATA_TYPE_PREFERRED_AUDIO_CONTEXTS:
                    out_metadata->preferred_audio_contexts_mask = leaudio_subevent_ascs_server_enable_get_preferred_audio_contexts_mask(packet);
                    break;

                case LE_AUDIO_METADATA_TYPE_STREAMING_AUDIO_CONTEXTS:
                    out_metadata->streaming_audio_contexts_mask = leaudio_subevent_ascs_server_enable_get_streaming_audio_contexts_mask(packet);
                    break;

                case LE_AUDIO_METADATA_TYPE_PROGRAM_INFO:
                    out_metadata->program_info_length = leaudio_subevent_ascs_server_enable_get_program_info_length(packet);
                    memcpy(out_metadata->program_info, leaudio_subevent_ascs_server_enable_get_program_info(packet), out_metadata->program_info_length);
                    break;

                case LE_AUDIO_METADATA_TYPE_LANGUAGE:
                    out_metadata->language_code = leaudio_subevent_ascs_server_enable_get_language_code(packet);
                    break;

                case LE_AUDIO_METADATA_TYPE_CCID_LIST:
                    out_metadata->ccids_num = leaudio_subevent_ascs_server_enable_get_ccids_num(packet);
                    memcpy(out_metadata->ccids, leaudio_subevent_ascs_server_enable_get_ccids(packet), out_metadata->ccids_num);
                    break;

                case LE_AUDIO_METADATA_TYPE_PARENTAL_RATING:
                    out_metadata->parental_rating = (le_audio_parental_rating_t)leaudio_subevent_ascs_server_enable_get_parental_rating(packet);
                    break;

                case LE_AUDIO_METADATA_TYPE_PROGRAM_INFO_URI:
                    out_metadata->program_info_uri_length = leaudio_subevent_ascs_server_enable_get_program_info_uri_length(packet);
                    memcpy(out_metadata->program_info_uri, leaudio_subevent_ascs_server_enable_get_program_info_uri(packet), out_metadata->program_info_uri_length);
                    break;

                case LE_AUDIO_METADATA_TYPE_MAPPED_EXTENDED_METADATA_BIT_POSITION:
                    out_metadata->extended_metadata_type = leaudio_subevent_ascs_server_enable_get_extended_metadata_type(packet);
                    out_metadata->extended_metadata_length = leaudio_subevent_ascs_server_enable_get_extended_metadata_value_length(packet);
                    memcpy(out_metadata->extended_metadata, leaudio_subevent_ascs_server_enable_get_extended_metadata_value(packet), out_metadata->extended_metadata_length);
                    break;

                case LE_AUDIO_METADATA_TYPE_MAPPED_VENDOR_SPECIFIC_METADATA_BIT_POSITION:
                    out_metadata->vendor_specific_company_id = leaudio_subevent_ascs_server_enable_get_vendor_specific_metadata_type(packet);
                    out_metadata->vendor_specific_metadata_length = leaudio_subevent_ascs_server_enable_get_vendor_specific_metadata_value_length(packet);
                    memcpy(out_metadata->vendor_specific_metadata, leaudio_subevent_ascs_server_enable_get_vendor_specific_metadata_value(packet), out_metadata->vendor_specific_metadata_length);
                    break;

                default:
                    btstack_unreachable();
                    break;
            }
        }
    }
}

static uint8_t ascs_server_get_next_streamendpoint_chr_id(void){
    uint8_t next_streamendpoint_id;
    if (ascs_streamendpoint_characteristics_id_counter == 0xff) {
        next_streamendpoint_id = 1;
    } else {
        next_streamendpoint_id = ascs_streamendpoint_characteristics_id_counter + 1;
    }
    ascs_streamendpoint_characteristics_id_counter = next_streamendpoint_id;
    return next_streamendpoint_id;
}

static ascs_server_connection_t * ascs_server_get_remote_client_for_con_handle(hci_con_handle_t con_handle){
    if (con_handle == HCI_CON_HANDLE_INVALID){
        return NULL;
    }
    uint8_t i;
    for (i = 0; i < ascs_clients_num; i++){
        if (ascs_clients[i].con_handle == con_handle){
            return &ascs_clients[i];
        }
    }
    return NULL;
}


static void ascs_server_reset_client_streamendpoints(ascs_server_connection_t * connection){
    uint8_t i;
    for (i = 0; i < ascs_streamendpoint_chr_num; i++){
        ascs_server_streamendpoint_t * streamendpoint = &connection->streamendpoints[i];
        streamendpoint->state = ASCS_STATE_IDLE;
        memset(&streamendpoint->codec_configuration, 0, sizeof(ascs_server_codec_configuration_t));
        memset(&streamendpoint->qos_configuration, 0, sizeof(ascs_qos_configuration_t));
        memset(&streamendpoint->metadata, 0, sizeof(le_audio_metadata_t));
        streamendpoint->ase_characteristic_value_changed_w2_notify = false;
        streamendpoint->cis_handle = HCI_CON_HANDLE_INVALID;
        memset(&streamendpoint->response, 0, sizeof(ascs_control_point_operation_response_t));
    }
}

static void ascs_server_control_point_response_init(ascs_server_connection_t * connection){
    connection->invalid_ase_ids_num = 0;
    connection->response_opcode   = ASCS_OPCODE_UNSUPPORTED;
    connection->response_ases_num = 0;
    connection->invalid_response_code = ASCS_ERROR_CODE_SUCCESS;

    memset(&connection->invalid_ase_ids, 0, ASCS_SERVER_INVALID_RESPONSES_MAX_COUNT);

    uint8_t i;
    for (i = 0; i < ascs_streamendpoint_chr_num; i++){
        memset(&connection->streamendpoints[i].response, 0, sizeof(ascs_control_point_operation_response_t));
    }
}

static void ascs_server_control_point_response_add_invalid_ase_id(ascs_server_connection_t * connection, uint8_t ase_id){
    if (connection->invalid_ase_ids_num < ASCS_SERVER_INVALID_RESPONSES_MAX_COUNT){
        connection->invalid_ase_ids[connection->invalid_ase_ids_num] = ase_id;
        connection->invalid_ase_ids_num++;
    }
}

static void ascs_server_control_point_response_unsupported_opcode(ascs_server_connection_t * connection){
    connection->response_ases_num = 0xFF;
    connection->invalid_response_code = ASCS_ERROR_CODE_UNSUPPORTED_OPCODE;
}

static void ascs_server_control_point_response_invalid_length(ascs_server_connection_t * connection){
    connection->response_ases_num = 0xFF;
    connection->invalid_response_code = ASCS_ERROR_CODE_INVALID_LENGTH;
}

static void ascs_server_update_control_point_operation_response(ascs_server_streamendpoint_t * streamendpoint, uint8_t response_code, uint8_t reason){
    streamendpoint->response.response_code = response_code;
    streamendpoint->response.reason = reason;
    streamendpoint->response.available = true;
}

static void ascs_server_reset_client(ascs_server_connection_t * connection){
    connection->scheduled_tasks = 0;
    connection->con_handle = HCI_CON_HANDLE_INVALID;
    connection->invalid_ase_ids_num = 0;
    connection->response_opcode   = ASCS_OPCODE_UNSUPPORTED;
    connection->response_ases_num = 0;
    connection->invalid_response_code = ASCS_ERROR_CODE_SUCCESS;

    memset(&connection->invalid_ase_ids, 0, ASCS_SERVER_INVALID_RESPONSES_MAX_COUNT);
    ascs_server_reset_client_streamendpoints(connection);
}

static ascs_server_connection_t * ascs_server_add_client(hci_con_handle_t con_handle){
    uint8_t i;
    
    for (i = 0; i < ascs_clients_num; i++){
        if (ascs_clients[i].con_handle == HCI_CON_HANDLE_INVALID){
            ascs_server_reset_client(&ascs_clients[i]);
            ascs_clients[i].con_handle = con_handle;
            log_info("added client 0x%02x, index %d", con_handle, i);
            return &ascs_clients[i];
        } 
    }
    return NULL;
}

static ascs_server_streamendpoint_t * ascs_server_get_streamendpoint_for_ase_id(ascs_server_connection_t * connection, uint8_t ase_id){
    uint8_t i;
    for (i = 0; i < ascs_streamendpoint_chr_num; i++){
        if (connection->streamendpoints[i].ase_characteristic->ase_id == ase_id){
            return &connection->streamendpoints[i];
        }
    }
    log_debug("No streamendpoint for ASE ID %u", ase_id);
    return NULL;
}

static bool ascs_server_streamendpoint_in_source_role(ascs_server_streamendpoint_t * streamendpoint){
    return streamendpoint->ase_characteristic->role == LE_AUDIO_ROLE_SOURCE;
}

static bool ascs_server_streamendpoint_can_transit_to_state(ascs_server_streamendpoint_t * streamendpoint, ascs_opcode_t opcode, ascs_state_t target_state){
    btstack_assert(streamendpoint != NULL);
    switch (streamendpoint->state){
        case ASCS_STATE_IDLE:
            switch (opcode) {
                case ASCS_OPCODE_CONFIG_CODEC:
                    return target_state == ASCS_STATE_CODEC_CONFIGURED;
                default:
                    break;
            }
            return false;

        case ASCS_STATE_CODEC_CONFIGURED:
            switch (opcode) {
                case ASCS_OPCODE_CONFIG_CODEC:
                    return target_state == ASCS_STATE_CODEC_CONFIGURED;
                case ASCS_OPCODE_CONFIG_QOS:
                    return target_state == ASCS_STATE_QOS_CONFIGURED;
                case ASCS_OPCODE_RELEASE:
                    return target_state == ASCS_STATE_RELEASING;
                default:
                    break;
            }
            return false;

        case ASCS_STATE_QOS_CONFIGURED:
            switch (opcode) {
                case ASCS_OPCODE_CONFIG_CODEC:
                    return target_state == ASCS_STATE_CODEC_CONFIGURED;
                case ASCS_OPCODE_CONFIG_QOS:
                    return target_state == ASCS_STATE_QOS_CONFIGURED;
                case ASCS_OPCODE_ENABLE:
                    return target_state == ASCS_STATE_ENABLING;
                case ASCS_OPCODE_RELEASE:
                    return target_state == ASCS_STATE_RELEASING;
                default:
                    break;
            }
            return false;

        case ASCS_STATE_ENABLING:
            switch (opcode) {
                case ASCS_OPCODE_UPDATE_METADATA:
                    return target_state == ASCS_STATE_ENABLING;
                case ASCS_OPCODE_RELEASE:
                    return target_state == ASCS_STATE_RELEASING;
                case ASCS_OPCODE_RECEIVER_START_READY:
                    return target_state == ASCS_STATE_STREAMING;
                case ASCS_OPCODE_DISABLE:
                    if (ascs_server_streamendpoint_in_source_role(streamendpoint)) {
                        return target_state == ASCS_STATE_DISABLING;
                    }
                    return target_state == ASCS_STATE_QOS_CONFIGURED;
                default:
                    break;
            }
            return false;

        case ASCS_STATE_STREAMING:
            switch (opcode) {
                case ASCS_OPCODE_UPDATE_METADATA:
                    return target_state == ASCS_STATE_STREAMING;
                case ASCS_OPCODE_RELEASE:
                    return target_state == ASCS_STATE_RELEASING;
                case ASCS_OPCODE_DISABLE:
                    if (ascs_server_streamendpoint_in_source_role(streamendpoint)) {
                        return target_state == ASCS_STATE_DISABLING;
                    }
                    return target_state == ASCS_STATE_QOS_CONFIGURED;
                default:
                    break;
            }
            return false;

        case ASCS_STATE_DISABLING:
            if (ascs_server_streamendpoint_in_source_role(streamendpoint)) {
                switch (opcode) {
                    case ASCS_OPCODE_RELEASE:
                        return target_state == ASCS_STATE_RELEASING;
                    case ASCS_OPCODE_RECEIVER_STOP_READY:
                        return target_state == ASCS_STATE_QOS_CONFIGURED;
                    default:
                        break;
                }
            }
            return false;

        case ASCS_STATE_RELEASING:
            switch (opcode) {
                case ASCS_OPCODE_RELEASED:
                    switch (target_state){
                        case ASCS_STATE_IDLE:
                            // TODO: requires caching == false
                            return true;
                        case ASCS_STATE_CODEC_CONFIGURED:
                            // TODO: requires caching == true
                            return true;
                        default:
                            break;
                    }
                    break;
                default:
                    break;
            }
            return false;

        default:
            btstack_unreachable();
            return false;
    }
}

static bool ascs_server_streamendpoint_cis_set(ascs_server_streamendpoint_t * streamendpoint){
    switch (streamendpoint->state){
        case ASCS_STATE_CODEC_CONFIGURED:
        case ASCS_STATE_QOS_CONFIGURED:
        case ASCS_STATE_ENABLING:
        case ASCS_STATE_STREAMING:
        case ASCS_STATE_DISABLING:
        case ASCS_STATE_RELEASING:
            return true;
        default:
            return false;
    }
}

static bool ascs_server_request_successfully_processed(ascs_server_streamendpoint_t * streamendpoint){
    if (streamendpoint == NULL){
        return false;
    }
    return streamendpoint->response.response_code == ASCS_ERROR_CODE_SUCCESS;
}

static void ascs_server_emit_disconnected(hci_con_handle_t con_handle){
    btstack_assert(ascs_server_event_callback != NULL);

    uint8_t event[5];
    uint16_t pos = 0;
    event[pos++] = HCI_EVENT_LEAUDIO_META;
    event[pos++] = sizeof(event) - 2;
    event[pos++] = LEAUDIO_SUBEVENT_ASCS_SERVER_DISCONNECTED;
    little_endian_store_16(event, pos, con_handle);
    pos += 2;
    (*ascs_server_event_callback)(HCI_EVENT_PACKET, 0, event, pos);
}

static void ascs_server_emit_connected(hci_con_handle_t con_handle, uint8_t status){
    btstack_assert(ascs_server_event_callback != NULL);

    uint8_t event[6];
    uint16_t pos = 0;
    event[pos++] = HCI_EVENT_LEAUDIO_META;
    event[pos++] = sizeof(event) - 2;
    event[pos++] = LEAUDIO_SUBEVENT_ASCS_SERVER_CONNECTED;
    little_endian_store_16(event, pos, con_handle);
    pos += 2;
    event[pos++] = status;
    (*ascs_server_event_callback)(HCI_EVENT_PACKET, 0, event, pos);
}

static void ascs_server_emit_client_request(hci_con_handle_t con_handle, uint8_t ase_id, uint8_t subevent_id){
    btstack_assert(ascs_server_event_callback != NULL);

    uint8_t event[6];
    uint8_t pos = 0;
    event[pos++] = HCI_EVENT_LEAUDIO_META;
    event[pos++] = sizeof(event) - 2;
    event[pos++] = subevent_id;
    little_endian_store_16(event, pos, con_handle);
    pos += 2;
    event[pos++] = ase_id;
    (*ascs_server_event_callback)(HCI_EVENT_PACKET, 0, event, pos);
}

static void ascs_server_emit_client_codec_configuration_request(hci_con_handle_t con_handle, uint8_t ase_id, ascs_client_codec_configuration_t * codec_configuration_request){
    btstack_assert(ascs_server_event_callback != NULL);
    
    uint8_t event[23];
    uint8_t pos = 0;
    event[pos++] = HCI_EVENT_LEAUDIO_META;
    event[pos++] = sizeof(event) - 2;
    event[pos++] = LEAUDIO_SUBEVENT_ASCS_SERVER_CODEC_CONFIGURATION;
    little_endian_store_16(event, pos, con_handle);
    pos += 2;
    event[pos++] = ase_id;
    event[pos++] = (uint8_t)codec_configuration_request->target_latency;
    event[pos++] = (uint8_t)codec_configuration_request->target_phy;
    event[pos++] = (uint8_t)codec_configuration_request->codec_configuration.coding_format;
    little_endian_store_16(event, pos, codec_configuration_request->codec_configuration.company_id);
    pos += 2;
    little_endian_store_16(event, pos, codec_configuration_request->codec_configuration.vendor_specific_codec_id);
    pos += 2;

    pos += ascs_util_specific_codec_configuration_serialize(&codec_configuration_request->codec_configuration.specific_codec_configuration,
                                                            &event[pos], sizeof(event) - pos);
    (*ascs_server_event_callback)(HCI_EVENT_PACKET, 0, event, pos);
}

static void ascs_server_emit_client_qos_configuration_request(btstack_packet_handler_t event_callback, uint16_t con_identifier, uint8_t ase_id, ascs_state_t state, ascs_qos_configuration_t * qos_configuration){
    btstack_assert(ascs_server_event_callback != NULL);
    ascs_util_emit_qos_configuration(event_callback, true, con_identifier, ase_id, state, qos_configuration);
}

static void ascs_server_emit_client_metadata_request(btstack_packet_handler_t event_callback, uint16_t con_identifier, uint8_t ase_id, ascs_state_t state, le_audio_metadata_t * metadata){
    btstack_assert(ascs_server_event_callback != NULL);
    ascs_util_emit_metadata(event_callback, true, con_identifier, ase_id, state, metadata);
}

static uint16_t ascs_server_codec_configuration_serialize(ascs_server_codec_configuration_t * codec_configuration, uint8_t * buffer, uint16_t buffer_size){
    btstack_assert(buffer_size > 22);
    uint16_t pos = 0;

    pos += ascs_util_codec_configuration_serialize(codec_configuration, buffer, buffer_size);
    pos += ascs_util_specific_codec_configuration_serialize_to_tlv(
            &codec_configuration->codec_configuration.specific_codec_configuration, &buffer[pos], buffer_size - pos);
    return pos;
}

static uint16_t ascs_server_ase_serialize(ascs_server_streamendpoint_t * streamendpoint, uint8_t * value, uint16_t value_size){
    UNUSED(value_size);
    uint16_t pos = 0;

    value[pos++] = streamendpoint->ase_characteristic->ase_id;
    value[pos++] = (uint8_t)streamendpoint->state;

    switch (streamendpoint->state){
        case ASCS_STATE_CODEC_CONFIGURED:
            pos += ascs_server_codec_configuration_serialize(&streamendpoint->codec_configuration, &value[pos], value_size - pos);
            break;

        case ASCS_STATE_QOS_CONFIGURED:
            pos += ascs_util_qos_configuration_serialize(&streamendpoint->qos_configuration, &value[pos], value_size - pos);
            break;

        case ASCS_STATE_ENABLING:
        case ASCS_STATE_STREAMING:
        case ASCS_STATE_DISABLING:
            value[pos++] = streamendpoint->qos_configuration.cig_id;
            value[pos++] = streamendpoint->qos_configuration.cis_id;
            pos += asce_util_metadata_serialize(&streamendpoint->metadata, &value[pos], value_size - pos);
            break;

        default:
            break;           
    }
    return pos;
}

static uint16_t ascs_server_read_callback(hci_con_handle_t con_handle, uint16_t attribute_handle, uint16_t offset, uint8_t * buffer, uint16_t buffer_size){
    ascs_server_connection_t * connection = ascs_server_get_remote_client_for_con_handle(con_handle);
    
    if (connection == NULL){
        connection = ascs_server_add_client(con_handle);
        
        if (connection == NULL){
            ascs_server_emit_connected(con_handle, ERROR_CODE_CONNECTION_LIMIT_EXCEEDED);
            log_info("There are already %d clients connected. No memory for new connection.", ascs_clients_num);
            return 0;
        } else {
            ascs_server_emit_connected(con_handle, ERROR_CODE_SUCCESS);
        }    
    }

    if (attribute_handle == ascs_ase_control_point_client_configuration_handle){
        return att_read_callback_handle_little_endian_16(connection->ase_control_point_client_configuration, offset, buffer, buffer_size);
    }

    uint8_t i;
    for (i = 0; i < ascs_streamendpoint_chr_num; i++){
        ascs_server_streamendpoint_t * streamendpoint = &connection->streamendpoints[i];
        btstack_assert(streamendpoint != NULL);

        if (attribute_handle == streamendpoint->ase_characteristic->ase_characteristic_value_handle){
            uint8_t value[25 + LE_AUDIO_MAX_CODEC_CONFIG_SIZE]; 
            uint8_t value_size = ascs_server_ase_serialize(streamendpoint, value, sizeof(value));
            return att_read_callback_handle_blob(value, value_size, offset, buffer, buffer_size);
        }

        if (attribute_handle == streamendpoint->ase_characteristic->ase_characteristic_client_configuration_handle){
            return att_read_callback_handle_little_endian_16(streamendpoint->ase_characteristic_client_configuration, offset, buffer, buffer_size);
        }
    }
    return 0;
}

static void ascs_server_can_send_now(void * context){
    ascs_server_connection_t * connection = (ascs_server_connection_t *) context;
    if (connection->con_handle == HCI_CON_HANDLE_INVALID){
        ascs_server_reset_client(connection);
        return;
    }
    
    if ((connection->scheduled_tasks & ASCS_TASK_SEND_CONTROL_POINT_OPERATION_RESPONSE) != 0){
        connection->scheduled_tasks &= ~ASCS_TASK_SEND_CONTROL_POINT_OPERATION_RESPONSE;
        // opcode(1) + Number_of_ASE(1) + 3 * ASCS_SERVER_STREAMENDPOINTS_MAX_COUNT -> 3 ==> (ASE_ID(1) + Response_Code(1) + Reason(1))
        uint8_t value[2+3*(ASCS_SERVER_STREAMENDPOINTS_MAX_COUNT + ASCS_SERVER_INVALID_RESPONSES_MAX_COUNT)];
        uint8_t pos = 0;

        value[pos++] = connection->response_opcode;
        if (connection->invalid_response_code != ASCS_ERROR_CODE_SUCCESS){
            // If the Response_Code value is 0x01 or 0x02, Number_of_ASEs shall be set to 0xFF
            value[pos++] = 0xFF;
            value[pos++] = 0;
            value[pos++] = connection->invalid_response_code;
            value[pos++] = 0;
        } else {
            uint8_t response_num = connection->invalid_ase_ids_num;
            // reserve place for num responses
            pos++;
            uint8_t i;
            for (i = 0; i < connection->invalid_ase_ids_num; i++){
                value[pos++] = connection->invalid_ase_ids[i];
                value[pos++] = ASCS_ERROR_CODE_INVALID_ASE_ID;
                value[pos++] = 0;
            }
            for (i = 0; i < ascs_streamendpoint_chr_num; i++){
                ascs_streamendpoint_characteristic_t * streamendpoint_chr = connection->streamendpoints[i].ase_characteristic;
                ascs_control_point_operation_response_t * response = &connection->streamendpoints[i].response;
                if (response->available){
                    response_num++;
                    value[pos++] = streamendpoint_chr->ase_id;
                    value[pos++] = response->response_code;
                    value[pos++] = response->reason;
                    response->available = false;
                }
            }
            value[1] = response_num;
        }
        att_server_notify(connection->con_handle, ascs_ase_control_point_handle, &value[0], pos);

    } else if ((connection->scheduled_tasks & ASCS_TASK_SEND_CODEC_CONFIGURATION_VALUE_CHANGED) != 0){
        connection->scheduled_tasks &= ~ASCS_TASK_SEND_CODEC_CONFIGURATION_VALUE_CHANGED;

        uint8_t i;
        for (i = 0; i < ascs_streamendpoint_chr_num; i++){
            ascs_server_streamendpoint_t * streamendpoint = &connection->streamendpoints[i];
            log_info("ascs_server_can_send_now - streamendpoint %u, notify %x", streamendpoint->ase_characteristic->ase_id, streamendpoint->ase_characteristic_value_changed_w2_notify);

            if (!streamendpoint->ase_characteristic_value_changed_w2_notify){
                continue;
            }

            streamendpoint->ase_characteristic_value_changed_w2_notify = false;

            uint8_t value[25 + LE_AUDIO_MAX_CODEC_CONFIG_SIZE];
            uint16_t value_size = ascs_server_ase_serialize(streamendpoint, value, sizeof(value));
            uint8_t status = att_server_notify(connection->con_handle, streamendpoint->ase_characteristic->ase_characteristic_value_handle, &value[0], value_size);
            btstack_assert(status == ERROR_CODE_SUCCESS);
            break;
        }

        // more?
        for (i = 0; i < ascs_streamendpoint_chr_num; i++) {
            ascs_server_streamendpoint_t *streamendpoint = &connection->streamendpoints[i];
            if (streamendpoint->ase_characteristic_value_changed_w2_notify) {
                log_info("ascs_server_can_send_now - streamendpoint %u, still needs notify %x", streamendpoint->ase_characteristic->ase_id, streamendpoint->ase_characteristic_value_changed_w2_notify);
                connection->scheduled_tasks |= ASCS_TASK_SEND_CODEC_CONFIGURATION_VALUE_CHANGED;
            }
        }
    }

    if (connection->scheduled_tasks != 0){
        connection->scheduled_tasks_callback.callback = &ascs_server_can_send_now;
        connection->scheduled_tasks_callback.context  = (void*) connection;
        att_server_register_can_send_now_callback(&connection->scheduled_tasks_callback, connection->con_handle);
    }
}

static void ascs_server_schedule_task(ascs_server_connection_t * connection, uint8_t task){
    if (connection->con_handle == HCI_CON_HANDLE_INVALID){
        log_debug("HCI_CON_HANDLE_INVALID");
        ascs_server_reset_client(connection);
        return;
    }

    if (task == ASCS_TASK_SEND_CONTROL_POINT_OPERATION_RESPONSE){
        // check if control point chr notification enabled
        log_debug("ASCS_TASK_SEND_CONTROL_POINT_OPERATION_RESPONSE");
        if (connection->ase_control_point_client_configuration == 0){
            log_debug("ase_control_point_client_configuration == 0");
            return;
        }
    } 

    uint16_t scheduled_tasks = connection->scheduled_tasks;
    connection->scheduled_tasks |= task;

    log_debug("scheduled tasks 0x%02x", connection->scheduled_tasks);

    if (scheduled_tasks == 0){
        connection->scheduled_tasks_callback.callback = &ascs_server_can_send_now;
        connection->scheduled_tasks_callback.context  = (void*) connection;
        att_server_register_can_send_now_callback(&connection->scheduled_tasks_callback, connection->con_handle);
    }
}

static bool ascs_server_control_point_operation_has_valid_length(ascs_opcode_t opcode, uint8_t ases_num, const uint8_t *buffer, uint16_t buffer_size){
    uint16_t pos = 0;
    
    uint8_t  i;
    switch (opcode){
        case ASCS_OPCODE_CONFIG_CODEC:
            for (i = 0; i < ases_num; i++){
                if ((buffer_size - pos) < 9){
                    return false;
                }
                // ase_id(1), latency(1), phy(1), codec_id(5)
                pos += 8; 
                uint8_t codec_config_len = buffer[pos++];
            
                if ((buffer_size - pos) < codec_config_len){
                    return false;
                }
                pos += codec_config_len; 
            }
            break;

        case ASCS_OPCODE_CONFIG_QOS:
            for (i = 0; i < ases_num; i++){
                if ((buffer_size - pos) < 16){
                    return 0;
                }
                // ase_id(1), cig_id(1), cis_id(1), sdu_interval(3), framing(1), phy(1), max_sdu(2), 
                // retransmission_number(1), max_transport_latency(2), presentation_delay(3)
                pos += 16; 
            }
            break;

        case ASCS_OPCODE_ENABLE:
        case ASCS_OPCODE_UPDATE_METADATA:
            for (i = 0; i < ases_num; i++){
                if ((buffer_size - pos) < 2){
                    return 0;
                }
                // ase_id(1)
                pos++;
                uint8_t metadata_length = buffer[pos++];
                if ((buffer_size - pos) < metadata_length){
                    return false;
                }
                pos += metadata_length; 
            }
            break;
        
        case ASCS_OPCODE_RECEIVER_START_READY:
        case ASCS_OPCODE_DISABLE:
        case ASCS_OPCODE_RECEIVER_STOP_READY:
        case ASCS_OPCODE_RELEASE:
            // ases_num * ase_id(1)
            pos += ases_num;
            break;
        
        default:
            // allows for ASCS_ERROR_CODE_UNSUPPORTED_OPCODE error
            return true;
    }
    
    return (pos == buffer_size);
}

static void ascs_server_control_point_operation_prepare_response_for_codec_configuration(ascs_server_streamendpoint_t * streamendpoint, ascs_client_codec_configuration_t codec_config){
    if (!ascs_server_streamendpoint_can_transit_to_state(streamendpoint, ASCS_OPCODE_CONFIG_CODEC, ASCS_STATE_CODEC_CONFIGURED)){
        ascs_server_update_control_point_operation_response(streamendpoint, ASCS_ERROR_CODE_INVALID_ASE_STATE_MACHINE_TRANSITION, 0);
        return;
    }

    if (codec_config.target_latency >= LE_AUDIO_CLIENT_TARGET_LATENCY_RFU){
		log_debug("Target Latency");
        ascs_server_update_control_point_operation_response(streamendpoint, ASCS_ERROR_CODE_INVALID_CONFIGURATION_PARAMETER_VALUE, ASCS_REJECT_REASON_MAX_TRANSPORT_LATENCY);
        return;
    }

    if (codec_config.target_phy >= LE_AUDIO_CLIENT_TARGET_PHY_RFU){
	 	log_debug("Target PHY");
        ascs_server_update_control_point_operation_response(streamendpoint, ASCS_ERROR_CODE_INVALID_CONFIGURATION_PARAMETER_VALUE, ASCS_REJECT_REASON_PHY);
        return;
    }

    if (codec_config.codec_configuration.coding_format >= HCI_AUDIO_CODING_FORMAT_RFU &&
        codec_config.codec_configuration.coding_format !=  HCI_AUDIO_CODING_FORMAT_VENDOR_SPECIFIC){
		log_debug("Coding Format");
        ascs_server_update_control_point_operation_response(streamendpoint, ASCS_ERROR_CODE_INVALID_CONFIGURATION_PARAMETER_VALUE, ASCS_REJECT_REASON_CODEC_ID);
        return;
    }

    switch (codec_config.codec_configuration.coding_format){
        case HCI_AUDIO_CODING_FORMAT_LC3:
            if (codec_config.codec_configuration.company_id != 0){
				log_debug("Company ID");
                ascs_server_update_control_point_operation_response(streamendpoint, ASCS_ERROR_CODE_INVALID_CONFIGURATION_PARAMETER_VALUE, ASCS_REJECT_REASON_CODEC_ID);
                return;
            }
            if (codec_config.codec_configuration.vendor_specific_codec_id != 0){
				log_debug("Vendor Specific Codec ID");
                ascs_server_update_control_point_operation_response(streamendpoint, ASCS_ERROR_CODE_INVALID_CONFIGURATION_PARAMETER_VALUE, ASCS_REJECT_REASON_CODEC_ID);
                return;
            }
            break;
        case HCI_AUDIO_CODING_FORMAT_VENDOR_SPECIFIC:
            // accept any vendor-specific codec
            break;
        default:
            ascs_server_update_control_point_operation_response(streamendpoint, ASCS_ERROR_CODE_REJECTED_CONFIGURATION_PARAMETER_VALUE, ASCS_REJECT_REASON_CODEC_SPECIFIC_CONFIGURATION);
            return;
    }

    uint8_t codec_config_type;
    uint8_t reject_reason = 0;
    ascs_specific_codec_configuration_t * specific_codec_config = &codec_config.codec_configuration.specific_codec_configuration;

    for (codec_config_type = (uint8_t)LE_AUDIO_CODEC_CONFIGURATION_TYPE_SAMPLING_FREQUENCY; (codec_config_type < (uint8_t) LE_AUDIO_CODEC_CONFIGURATION_TYPE_RFU) && (reject_reason==0); codec_config_type++){
        if ((specific_codec_config->codec_configuration_mask & (1 << codec_config_type) ) != 0 ){

            switch ((le_audio_codec_configuration_type_t)codec_config_type) {
                case LE_AUDIO_CODEC_CONFIGURATION_TYPE_SAMPLING_FREQUENCY:
                    if ((specific_codec_config->sampling_frequency_index == LE_AUDIO_CODEC_SAMPLING_FREQUENCY_INDEX_INVALID) ||
                        (specific_codec_config->sampling_frequency_index >= LE_AUDIO_CODEC_SAMPLING_FREQUENCY_INDEX_RFU)) {
                        log_debug("Sampling Frequency Index");
                        reject_reason = ASCS_REJECT_REASON_CODEC_SPECIFIC_CONFIGURATION;
                        break;
                    }
                    break;
                case LE_AUDIO_CODEC_CONFIGURATION_TYPE_FRAME_DURATION:
                    if (specific_codec_config->frame_duration_index >= LE_AUDIO_CODEC_FRAME_DURATION_INDEX_RFU){
                        log_debug("Frame Duration");
                        reject_reason = ASCS_REJECT_REASON_CODEC_SPECIFIC_CONFIGURATION;
                        break;
                    }
                    break;
                case LE_AUDIO_CODEC_CONFIGURATION_TYPE_AUDIO_CHANNEL_ALLOCATION:
                    if (specific_codec_config->audio_channel_allocation_mask >= LE_AUDIO_LOCATION_MASK_RFU){
                        log_debug("Channel Allocation");
                        reject_reason = ASCS_REJECT_REASON_CODEC_SPECIFIC_CONFIGURATION;
                        break;
                    }
                    break;
                default:
                    break;
            }
        }
    }

    if (reject_reason != 0){
        ascs_server_update_control_point_operation_response(streamendpoint, ASCS_ERROR_CODE_INVALID_CONFIGURATION_PARAMETER_VALUE, ASCS_REJECT_REASON_CODEC_SPECIFIC_CONFIGURATION);
    } else {
        ascs_server_update_control_point_operation_response(streamendpoint, ASCS_ERROR_CODE_SUCCESS, 0);
    }
}

static void ascs_control_point_operation_prepare_response_for_qos_configuration(ascs_server_streamendpoint_t * streamendpoint, ascs_server_connection_t * connection, ascs_qos_configuration_t qos_config){
    if (!ascs_server_streamendpoint_can_transit_to_state(streamendpoint, ASCS_OPCODE_CONFIG_QOS, ASCS_STATE_QOS_CONFIGURED)){
        ascs_server_update_control_point_operation_response(streamendpoint, ASCS_ERROR_CODE_INVALID_ASE_STATE_MACHINE_TRANSITION, 0);
        return;
    }

    // If a connection requests a Config QoS operation for an ASE that would result in more than one Sink ASE having
    // identical CIG_ID and CIS_ID parameter values for that connection,
    // or that would result in more than one Source ASE having identical CIG_ID and CIS_ID parameter values for that connection,
    // the server shall not accept the Config QoS operation for that ASE. 
    
    uint8_t i;
    for (i = 0; i < ascs_streamendpoint_chr_num; i++){
        if (streamendpoint->ase_characteristic->ase_id == connection->streamendpoints[i].ase_characteristic->ase_id){
            continue;
        }
        if (streamendpoint->ase_characteristic->role != connection->streamendpoints[i].ase_characteristic->role){
            continue;
        }

        if (ascs_server_streamendpoint_cis_set(streamendpoint)){
            if (qos_config.cig_id == connection->streamendpoints[i].qos_configuration.cig_id &&
                qos_config.cis_id == connection->streamendpoints[i].qos_configuration.cis_id){
                ascs_server_update_control_point_operation_response(streamendpoint, ASCS_ERROR_CODE_INVALID_CONFIGURATION_PARAMETER_VALUE, ASCS_REJECT_REASON_INVALID_ASE_CIS_MAPPING);
                return;
            } 
        }
    }

    if (qos_config.sdu_interval < 0x0000FF || qos_config.sdu_interval > 0x0FFFFF){
        ascs_server_update_control_point_operation_response(streamendpoint, ASCS_ERROR_CODE_INVALID_CONFIGURATION_PARAMETER_VALUE, ASCS_REJECT_REASON_SDU_INTERVAL);
        return;
    }

    if (qos_config.framing > 1){
        ascs_server_update_control_point_operation_response(streamendpoint, ASCS_ERROR_CODE_INVALID_CONFIGURATION_PARAMETER_VALUE, ASCS_REJECT_REASON_FRAMING);
        return;
    }

    if (qos_config.phy > LE_AUDIO_SERVER_PHY_MASK_CODED) {
        ascs_server_update_control_point_operation_response(streamendpoint, ASCS_ERROR_CODE_INVALID_CONFIGURATION_PARAMETER_VALUE, ASCS_REJECT_REASON_PHY);
        return;
    }

    if (qos_config.max_sdu > 0x0FFF){
        ascs_server_update_control_point_operation_response(streamendpoint, ASCS_ERROR_CODE_INVALID_CONFIGURATION_PARAMETER_VALUE, ASCS_REJECT_REASON_MAXIMUM_SDU_SIZE);
        return;
    }

    if (qos_config.max_transport_latency_ms > streamendpoint->codec_configuration.max_transport_latency_ms){
        ascs_server_update_control_point_operation_response(streamendpoint, ASCS_ERROR_CODE_INVALID_CONFIGURATION_PARAMETER_VALUE, ASCS_REJECT_REASON_MAX_TRANSPORT_LATENCY);
        return;
    }

    if ((qos_config.presentation_delay_us < streamendpoint->codec_configuration.presentation_delay_min_us) ||
        (qos_config.presentation_delay_us > streamendpoint->codec_configuration.presentation_delay_max_us)){
        ascs_server_update_control_point_operation_response(streamendpoint, ASCS_ERROR_CODE_INVALID_CONFIGURATION_PARAMETER_VALUE, ASCS_REJECT_REASON_PRESENTATION_DELAY);
        return;
    }
    ascs_server_update_control_point_operation_response(streamendpoint, ASCS_ERROR_CODE_SUCCESS, 0);
}

static void ascs_server_control_point_operation_prepare_response_for_target_state(ascs_server_streamendpoint_t * streamendpoint, ascs_opcode_t response_opcode, ascs_state_t target_state){
    if (target_state == ASCS_STATE_DISABLING && !ascs_server_streamendpoint_in_source_role(streamendpoint)) {
        target_state = ASCS_STATE_QOS_CONFIGURED;
    }

    if (!ascs_server_streamendpoint_can_transit_to_state(streamendpoint, response_opcode, target_state)){
        ascs_server_update_control_point_operation_response(streamendpoint, ASCS_ERROR_CODE_INVALID_ASE_STATE_MACHINE_TRANSITION, 0);
        return;
    }
    ascs_server_update_control_point_operation_response(streamendpoint, ASCS_ERROR_CODE_SUCCESS, 0);
}

static void ascs_server_control_point_operation_validate_metadata(ascs_server_streamendpoint_t *streamendpoint, const le_audio_metadata_t *metadata) {
    if ((metadata->metadata_mask & (1 << LE_AUDIO_METADATA_TYPE_RFU)) != 0){
        ascs_server_update_control_point_operation_response(streamendpoint, ASCS_ERROR_CODE_UNSUPPORTED_METADATA, metadata->unsupported_type);
        return;
    }

    uint16_t metadata_type;
    uint8_t  reject_code = 0;
    uint16_t available_audio_contexts;
    uint16_t non_available_audio_contexts;

    for (metadata_type = (uint16_t)LE_AUDIO_METADATA_TYPE_PREFERRED_AUDIO_CONTEXTS; metadata_type < (uint16_t) LE_AUDIO_METADATA_TYPE_RFU; metadata_type++){
        if ((metadata->metadata_mask & (1 << metadata_type) ) != 0 ){

            switch ((le_audio_metadata_type_t)metadata_type){
                case LE_AUDIO_METADATA_TYPE_PREFERRED_AUDIO_CONTEXTS:
                    if ( (metadata->preferred_audio_contexts_mask == LE_AUDIO_CONTEXT_MASK_PROHIBITED) ||
                         ((metadata->preferred_audio_contexts_mask &  LE_AUDIO_CONTEXT_MASK_RFU) != 0)){
                        reject_code = ASCS_ERROR_CODE_INVALID_METADATA;
                    }
                    break;
                case LE_AUDIO_METADATA_TYPE_STREAMING_AUDIO_CONTEXTS:
                    // first check for valid context
                    if ((metadata->streaming_audio_contexts_mask == LE_AUDIO_CONTEXT_MASK_PROHIBITED) ||
                        ((metadata->streaming_audio_contexts_mask &  LE_AUDIO_CONTEXT_MASK_RFU) != 0)){
                        reject_code = ASCS_ERROR_CODE_INVALID_METADATA;
                        break;
                    }
                    // then for availability
                    if (ascs_server_streamendpoint_in_source_role(streamendpoint)){
                        available_audio_contexts = ascs_source_available_audio_contexts_mask;
                    } else {
                        available_audio_contexts = ascs_sink_available_audio_contexts_mask;
                    }
                    non_available_audio_contexts = ~available_audio_contexts;
                    if ((metadata->streaming_audio_contexts_mask & non_available_audio_contexts) != 0){
                        reject_code = ASCS_ERROR_CODE_REJECTED_METADATA;
                    }
                    break;
                case LE_AUDIO_METADATA_TYPE_PARENTAL_RATING:
                    if (metadata->parental_rating >= LE_AUDIO_PARENTAL_RATING_RFU){
                        reject_code = ASCS_ERROR_CODE_INVALID_METADATA;
                    }
                    break;
                default:
                    break;
            }

            // abort on first metadata error
            if (reject_code != 0){
                ascs_server_update_control_point_operation_response(streamendpoint, reject_code, metadata_type);
                return;
            }
        }
    }
    ascs_server_update_control_point_operation_response(streamendpoint, ASCS_ERROR_CODE_SUCCESS, 0);
}

static void ascs_server_control_point_operation_prepare_response_for_enable(ascs_server_streamendpoint_t * streamendpoint, ascs_opcode_t response_opcode, le_audio_metadata_t * metadata) {
    // validate state transition
    ascs_server_control_point_operation_prepare_response_for_target_state(streamendpoint, response_opcode, ASCS_STATE_ENABLING);
    if (ascs_server_request_successfully_processed(streamendpoint) == false) {
        return;
    }

    // validate metadata
    ascs_server_control_point_operation_validate_metadata(streamendpoint, metadata);
}

static void ascs_server_control_point_operation_prepare_response_for_metadata_update(ascs_server_streamendpoint_t * streamendpoint, le_audio_metadata_t * metadata){
    // validate state
    switch (streamendpoint->state){
        case ASCS_STATE_ENABLING:
        case ASCS_STATE_STREAMING:
            break;
        default:
            ascs_server_update_control_point_operation_response(streamendpoint, ASCS_ERROR_CODE_INVALID_ASE_STATE_MACHINE_TRANSITION, 0);
            return;
    }

    // validate metadata
    ascs_server_control_point_operation_validate_metadata(streamendpoint, metadata);
}

static void ascs_server_control_point_operation_prepare_response_for_start_ready(ascs_server_streamendpoint_t * streamendpoint){
    if (streamendpoint->ase_characteristic->role == LE_AUDIO_ROLE_SINK){
        ascs_server_update_control_point_operation_response(streamendpoint, ASCS_ERROR_CODE_INVALID_ASE_DIRECTION, 0);
        return;
    }

    if (!ascs_server_streamendpoint_can_transit_to_state(streamendpoint, ASCS_OPCODE_RECEIVER_START_READY, ASCS_STATE_STREAMING)){
        ascs_server_update_control_point_operation_response(streamendpoint, ASCS_ERROR_CODE_INVALID_ASE_STATE_MACHINE_TRANSITION, 0);
        return;
    }
    ascs_server_update_control_point_operation_response(streamendpoint, ASCS_ERROR_CODE_SUCCESS, 0);
}

static void ascs_server_control_point_operation_prepare_response_for_stop_ready(ascs_server_streamendpoint_t * streamendpoint){
    if (streamendpoint->ase_characteristic->role == LE_AUDIO_ROLE_SINK){
        ascs_server_update_control_point_operation_response(streamendpoint, ASCS_ERROR_CODE_INVALID_ASE_DIRECTION, 0);
        return;
    }

    if (!ascs_server_streamendpoint_can_transit_to_state(streamendpoint, ASCS_OPCODE_RECEIVER_STOP_READY, ASCS_STATE_QOS_CONFIGURED)){
        ascs_server_update_control_point_operation_response(streamendpoint, ASCS_ERROR_CODE_INVALID_ASE_STATE_MACHINE_TRANSITION, 0);
        return;
    }
    ascs_server_update_control_point_operation_response(streamendpoint, ASCS_ERROR_CODE_SUCCESS, 0);
}

static void ascs_server_handle_control_point_write(ascs_server_connection_t *connection, const uint8_t *buffer, uint16_t buffer_size) {
    ascs_server_control_point_response_init(connection);

    if (buffer_size < 1){
        ascs_server_control_point_response_invalid_length(connection);
        ascs_server_schedule_task(connection, ASCS_TASK_SEND_CONTROL_POINT_OPERATION_RESPONSE);
        return;
    }

    hci_con_handle_t con_handle = connection->con_handle;
    uint8_t pos = 0;
    connection->response_opcode = (ascs_opcode_t)buffer[pos++];
    if ((connection->response_opcode <= ASCS_OPCODE_UNSUPPORTED) || (connection->response_opcode >= ASCS_OPCODE_RFU)){
        ascs_server_control_point_response_unsupported_opcode(connection);
        ascs_server_schedule_task(connection, ASCS_TASK_SEND_CONTROL_POINT_OPERATION_RESPONSE);
        return;
    }

    if (buffer_size < 2){
        ascs_server_control_point_response_invalid_length(connection);
        ascs_server_schedule_task(connection, ASCS_TASK_SEND_CONTROL_POINT_OPERATION_RESPONSE);
        return;
    }

    uint8_t response_ases_num = buffer[pos++];
    if ((response_ases_num == 0) || (response_ases_num > ascs_streamendpoint_chr_num)){
        ascs_server_control_point_response_invalid_length(connection);
        ascs_server_schedule_task(connection, ASCS_TASK_SEND_CONTROL_POINT_OPERATION_RESPONSE);
        return;
    }

    if (!ascs_server_control_point_operation_has_valid_length(connection->response_opcode, response_ases_num, &buffer[pos], buffer_size - pos)){
        ascs_server_control_point_response_invalid_length(connection);
        ascs_server_schedule_task(connection, ASCS_TASK_SEND_CONTROL_POINT_OPERATION_RESPONSE);
        return;
    }

    connection->response_ases_num = response_ases_num;
    // save offset for second buffer read:
    // - first read is used to form answer for control point operation - sent via notification
    // - second read is used to inform server on ASEs that changed values, which could in turn trigger
    // notification on value changed
    ascs_client_codec_configuration_t codec_config_request;
    ascs_qos_configuration_t          qos_config;
    le_audio_metadata_t               metadata_config;
    memset(&metadata_config, 0, sizeof(le_audio_metadata_t));

    uint16_t data_offset = pos;
    uint8_t ase_id;
    uint8_t  i;
    ascs_server_streamendpoint_t * streamendpoint;

    // 1. as first schedule opcode operation answer via notification,
    // 2. then inform server on these (connection) codec configuration recommendations via LEAUDIO_SUBEVENT_ASCS_CLIENT_CODEC_CONFIGURATION_RECEIVED event
    // 3. server should then call the API audio_stream_control_service_server_configure_codec to set the values
    // 4. and this should in return trigger notification of value change for each ASE changed separately.

    switch (connection->response_opcode){
        case ASCS_OPCODE_CONFIG_CODEC:
            for (i = 0; i < connection->response_ases_num; i++){
                ase_id = buffer[pos++];
                pos += ascs_util_codec_configuration_request_parse(&buffer[pos], buffer_size-pos, &codec_config_request);
                streamendpoint = ascs_server_get_streamendpoint_for_ase_id(connection, ase_id);
                if (streamendpoint == NULL){
                    ascs_server_control_point_response_add_invalid_ase_id(connection, ase_id);
                } else {
                    ascs_server_control_point_operation_prepare_response_for_codec_configuration(streamendpoint, codec_config_request);
                    if (ascs_server_request_successfully_processed(streamendpoint) && (ascs_server_codec_config_callback != NULL)) {
                        (*ascs_server_codec_config_callback)(connection->con_handle, ase_id, &codec_config_request, &streamendpoint->response.response_code, &streamendpoint->response.reason);
                    }
                }
            }
            ascs_server_schedule_task(connection, ASCS_TASK_SEND_CONTROL_POINT_OPERATION_RESPONSE);

            pos = data_offset;
            for (i = 0; i < connection->response_ases_num; i++){
                ase_id = buffer[pos++];
                pos += ascs_util_codec_configuration_request_parse(&buffer[pos], buffer_size-pos, &codec_config_request);
                streamendpoint = ascs_server_get_streamendpoint_for_ase_id(connection, ase_id);
                if (ascs_server_request_successfully_processed(streamendpoint)){
                    ascs_server_emit_client_codec_configuration_request(con_handle, ase_id, &codec_config_request);
                }
            }
            break;

        case ASCS_OPCODE_CONFIG_QOS:
            for (i = 0; i < connection->response_ases_num; i++){
                ase_id = buffer[pos++];
                pos += ascs_util_qos_configuration_parse(&buffer[pos], buffer_size - pos, &qos_config);
                streamendpoint = ascs_server_get_streamendpoint_for_ase_id(connection, ase_id);
                if (streamendpoint == NULL){
                    ascs_server_control_point_response_add_invalid_ase_id(connection, ase_id);
                } else {
                    ascs_control_point_operation_prepare_response_for_qos_configuration(streamendpoint, connection, qos_config);
                    if (ascs_server_request_successfully_processed(streamendpoint) && (ascs_server_qos_config_callback != NULL)) {
                        (*ascs_server_qos_config_callback)(connection->con_handle, ase_id, &qos_config, &streamendpoint->response.response_code, &streamendpoint->response.reason);
                    }
                }
            }

            ascs_server_schedule_task(connection, ASCS_TASK_SEND_CONTROL_POINT_OPERATION_RESPONSE);

            pos = data_offset;
            for (i = 0; i < connection->response_ases_num; i++){
                ase_id = buffer[pos++];
                pos += ascs_util_qos_configuration_parse(&buffer[pos], buffer_size - pos, &qos_config);
                streamendpoint = ascs_server_get_streamendpoint_for_ase_id(connection, ase_id);
                if (ascs_server_request_successfully_processed(streamendpoint)){
                    ascs_server_emit_client_qos_configuration_request(ascs_server_event_callback, con_handle, ase_id, streamendpoint->state, &qos_config);
                }
            }
            break;

        case ASCS_OPCODE_ENABLE:
            // The metadata values for an ASE can only be set or updated by the Initiator.
            // An Acceptor can update its Available_Audio_Contexts value at any point, but these do not appear in the ASE metadata.
            // Nor do they result in the termination of a current stream. Any change in the Available_Audio_Contexts is only used for subsequent connection attempts.
            for (i = 0; i < connection->response_ases_num; i++){
                ase_id = buffer[pos++];
                pos += le_audio_util_metadata_parse(&buffer[pos], buffer_size-pos, &metadata_config);
                streamendpoint = ascs_server_get_streamendpoint_for_ase_id(connection, ase_id);
                if (streamendpoint == NULL){
                    ascs_server_control_point_response_add_invalid_ase_id(connection, ase_id);
                } else {
                    ascs_server_control_point_operation_prepare_response_for_enable(streamendpoint, connection->response_opcode, &metadata_config);
                }
            }
            ascs_server_schedule_task(connection, ASCS_TASK_SEND_CONTROL_POINT_OPERATION_RESPONSE);

            pos = data_offset;
            for (i = 0; i < connection->response_ases_num; i++){
                ase_id = buffer[pos++];
                pos += le_audio_util_metadata_parse(&buffer[pos], buffer_size-pos, &metadata_config);
                streamendpoint = ascs_server_get_streamendpoint_for_ase_id(connection, ase_id);
                if (ascs_server_request_successfully_processed(streamendpoint)){
                    ascs_util_emit_client_enable_request(ascs_server_event_callback, con_handle, ase_id, streamendpoint->state, &metadata_config);
                    log_info("ASCS: ENABLE ase_id %d, role %u", ase_id, streamendpoint->ase_characteristic->role);
                    if ((ascs_autonomous_operation_bitmap & ASCS_AUTONOMOUS_OPERATION_ENABLE) != 0u){
                        audio_stream_control_service_server_streamendpoint_enable(con_handle, ase_id, &metadata_config);
                    }
                }
            }
            break;

        case ASCS_OPCODE_RECEIVER_START_READY:
            for (i = 0; i < connection->response_ases_num; i++){
                ase_id = buffer[pos++];
                streamendpoint = ascs_server_get_streamendpoint_for_ase_id(connection, ase_id);
                if (streamendpoint == NULL){
                    ascs_server_control_point_response_add_invalid_ase_id(connection, ase_id);
                } else {
                    ascs_server_control_point_operation_prepare_response_for_start_ready(streamendpoint);
                }
            }
            ascs_server_schedule_task(connection, ASCS_TASK_SEND_CONTROL_POINT_OPERATION_RESPONSE);

            pos = data_offset;
            for (i = 0; i < connection->response_ases_num; i++){
                ase_id = buffer[pos++];
                streamendpoint = ascs_server_get_streamendpoint_for_ase_id(connection, ase_id);
                if (ascs_server_request_successfully_processed(streamendpoint)){
                    ascs_server_emit_client_request(con_handle, ase_id, LEAUDIO_SUBEVENT_ASCS_SERVER_START_READY);
                    log_info("ASCS: START_READY ase_id %d, role %u", ase_id, streamendpoint->ase_characteristic->role);
                    if ((ascs_autonomous_operation_bitmap & ASCS_AUTONOMOUS_OPERATION_START_READY) != 0u){
                        audio_stream_control_service_server_streamendpoint_receiver_start_ready(con_handle, ase_id);
                    }
                }
            }
            break;

        case ASCS_OPCODE_DISABLE:
            for (i = 0; i < connection->response_ases_num; i++){
                ase_id = buffer[pos++];
                streamendpoint = ascs_server_get_streamendpoint_for_ase_id(connection, ase_id);
                if (streamendpoint == NULL){
                    ascs_server_control_point_response_add_invalid_ase_id(connection, ase_id);
                } else {
                    ascs_server_control_point_operation_prepare_response_for_target_state(streamendpoint, connection->response_opcode, ASCS_STATE_DISABLING);
                }
            }
            ascs_server_schedule_task(connection, ASCS_TASK_SEND_CONTROL_POINT_OPERATION_RESPONSE);

            pos = data_offset;
            for (i = 0; i < connection->response_ases_num; i++){
                ase_id = buffer[pos++];
                streamendpoint = ascs_server_get_streamendpoint_for_ase_id(connection, ase_id);
                if (ascs_server_request_successfully_processed(streamendpoint)){
                    ascs_server_emit_client_request(con_handle, ase_id, LEAUDIO_SUBEVENT_ASCS_SERVER_DISABLE);
                    log_info("ASCS: DISABLE ase_id %d, role %u", ase_id, streamendpoint->ase_characteristic->role);
                    if ((ascs_autonomous_operation_bitmap & ASCS_AUTONOMOUS_OPERATION_DISABLE) != 0u){
                        audio_stream_control_service_server_streamendpoint_disable(con_handle, ase_id);
                    }
                }
            }
            break;

        case ASCS_OPCODE_RECEIVER_STOP_READY:
            for (i = 0; i < connection->response_ases_num; i++){
                ase_id = buffer[pos++];
                streamendpoint = ascs_server_get_streamendpoint_for_ase_id(connection, ase_id);
                if (streamendpoint == NULL){
                    ascs_server_control_point_response_add_invalid_ase_id(connection, ase_id);
                } else {
                    ascs_server_control_point_operation_prepare_response_for_stop_ready(streamendpoint);
                }
            }
            ascs_server_schedule_task(connection, ASCS_TASK_SEND_CONTROL_POINT_OPERATION_RESPONSE);

            pos = data_offset;
            for (i = 0; i < connection->response_ases_num; i++){
                ase_id = buffer[pos++];
                streamendpoint = ascs_server_get_streamendpoint_for_ase_id(connection, ase_id);
                if (ascs_server_request_successfully_processed(streamendpoint)){
                    ascs_server_emit_client_request(con_handle, ase_id, LEAUDIO_SUBEVENT_ASCS_SERVER_STOP_READY);
                    log_info("ASCS: STOP_READY ase_id %d, role %u", ase_id, streamendpoint->ase_characteristic->role);
                    if ((ascs_autonomous_operation_bitmap & ASCS_AUTONOMOUS_OPERATION_STOP_READY) != 0u){
                        audio_stream_control_service_server_streamendpoint_receiver_stop_ready(con_handle, ase_id);
                    }
                }
            }
            break;

        case ASCS_OPCODE_UPDATE_METADATA:
            for (i = 0; i < connection->response_ases_num; i++){
                ase_id = buffer[pos++];
                pos += le_audio_util_metadata_parse(&buffer[pos], buffer_size-pos, &metadata_config);
                streamendpoint = ascs_server_get_streamendpoint_for_ase_id(connection, ase_id);
                if (streamendpoint == NULL){
                    ascs_server_control_point_response_add_invalid_ase_id(connection, ase_id);
                } else {
                    ascs_server_control_point_operation_prepare_response_for_metadata_update(streamendpoint, &metadata_config);
                }
            }
            ascs_server_schedule_task(connection, ASCS_TASK_SEND_CONTROL_POINT_OPERATION_RESPONSE);

            pos = data_offset;
            for (i = 0; i < connection->response_ases_num; i++){
                ase_id = buffer[pos++];
                pos += le_audio_util_metadata_parse(&buffer[pos], buffer_size-pos, &metadata_config);
                streamendpoint = ascs_server_get_streamendpoint_for_ase_id(connection, ase_id);
                if (ascs_server_request_successfully_processed(streamendpoint)){
                    ascs_server_emit_client_metadata_request(ascs_server_event_callback, con_handle, ase_id, streamendpoint->state, &metadata_config);
                    log_info("ASCS: METADATA ase_id %d, role %u", ase_id, streamendpoint->ase_characteristic->role);
                    if ((ascs_autonomous_operation_bitmap & ASCS_AUTONOMOUS_OPERATION_METADATA) != 0u){
                        audio_stream_control_service_server_streamendpoint_metadata_update(con_handle, ase_id, &metadata_config);
                    }
                }
            }
            break;

        case ASCS_OPCODE_RELEASE:
            for (i = 0; i < connection->response_ases_num; i++){
                ase_id = buffer[pos++];
                streamendpoint = ascs_server_get_streamendpoint_for_ase_id(connection, ase_id);
                if (streamendpoint == NULL){
                    ascs_server_control_point_response_add_invalid_ase_id(connection, ase_id);
                } else {
                    ascs_server_control_point_operation_prepare_response_for_target_state(streamendpoint, connection->response_opcode, ASCS_STATE_RELEASING);
                }
            }
            ascs_server_schedule_task(connection, ASCS_TASK_SEND_CONTROL_POINT_OPERATION_RESPONSE);

            pos = data_offset;
            for (i = 0; i < connection->response_ases_num; i++){
                ase_id = buffer[pos++];
                streamendpoint = ascs_server_get_streamendpoint_for_ase_id(connection, ase_id);
                if (ascs_server_request_successfully_processed(streamendpoint)){
                    ascs_server_emit_client_request(con_handle, ase_id, LEAUDIO_SUBEVENT_ASCS_SERVER_RELEASE);
                    log_info("ASCS: RELEASE ase_id %d, role %u", ase_id, streamendpoint->ase_characteristic->role);
                    if ((ascs_autonomous_operation_bitmap & ASCS_AUTONOMOUS_OPERATION_RELEASE) != 0u){
                        audio_stream_control_service_server_streamendpoint_release(con_handle, ase_id);
                    }
                }
            }
            break;

        case ASCS_OPCODE_RELEASED:
            for (i = 0; i < connection->response_ases_num; i++){
                ase_id = buffer[pos++];
                streamendpoint = ascs_server_get_streamendpoint_for_ase_id(connection, ase_id);
                if (streamendpoint == NULL){
                    ascs_server_control_point_response_add_invalid_ase_id(connection, ase_id);
                } else {
                    ascs_server_control_point_operation_prepare_response_for_target_state(streamendpoint, connection->response_opcode, ASCS_STATE_IDLE);
                }
            }
            ascs_server_schedule_task(connection, ASCS_TASK_SEND_CONTROL_POINT_OPERATION_RESPONSE);

            pos = data_offset;
            for (i = 0; i < connection->response_ases_num; i++){
                ase_id = buffer[pos++];
                streamendpoint = ascs_server_get_streamendpoint_for_ase_id(connection, ase_id);
                if (ascs_server_request_successfully_processed(streamendpoint)){
                    ascs_server_emit_client_request(con_handle, ase_id, LEAUDIO_SUBEVENT_ASCS_SERVER_RELEASED);
                    log_info("ASCS: RELEASED ase_id %d, role %u", ase_id, streamendpoint->ase_characteristic->role);
                    if ((ascs_autonomous_operation_bitmap & ASCS_AUTONOMOUS_OPERATION_RELEASED) != 0u){
                        audio_stream_control_service_server_streamendpoint_released(con_handle, ase_id, true);
                    }
                }
            }
            break;

        default:
            btstack_unreachable();
            return;
    }
}

static int ascs_server_write_callback(hci_con_handle_t con_handle, uint16_t attribute_handle, uint16_t transaction_mode, uint16_t offset, uint8_t *buffer, uint16_t buffer_size){
    UNUSED(offset);

    ascs_server_connection_t * connection = ascs_server_get_remote_client_for_con_handle(con_handle);
    if (attribute_handle == ascs_ase_control_point_handle){
        uint32_t new_length;
        if (connection != NULL){
            switch (transaction_mode){
                case ATT_TRANSACTION_MODE_NONE:
                    ascs_server_handle_control_point_write(connection, buffer, buffer_size);
                    break;
                case ATT_TRANSACTION_MODE_ACTIVE:
                    // store in buffer
                    new_length = (uint32_t) offset + buffer_size;
                    if (new_length <= MAX_SIZE_ASCS_SERVER_LONG_WRITE_BUFFER){
                        log_info("write long, offset %u, len %u -> new len %" PRIu32 "", offset, buffer_size, new_length);
                        memcpy(&connection->long_write_buffer[offset], buffer, buffer_size);
                        connection->long_write_buffer_data_size = new_length;
                    } else {
                        return ATT_ERROR_INVALID_ATTRIBUTE_VALUE_LENGTH;
                    }
                    break;
                default:
                    break;
            }
        }
        return 0;
    }

    switch (transaction_mode){
        case ATT_TRANSACTION_MODE_EXECUTE:
            // execute control point operation
            if (connection != NULL){
                uint16_t len = connection->long_write_buffer_data_size;
                log_info("execute new len %u", len);
                connection->long_write_buffer_data_size = 0;
                ascs_server_handle_control_point_write(connection, connection->long_write_buffer, len);
                return 0;
            }
            break;
        case ATT_TRANSACTION_MODE_CANCEL:
            // reset buffer on cancel
            if (connection != NULL) {
                connection->long_write_buffer_data_size = 0;
            }
            return 0;
        case ATT_TRANSACTION_MODE_NONE:
            break;
        default:
            // only handle regular write request/write without response for other characteristics
            return 0;
    }

    if (connection == NULL){
        connection = ascs_server_add_client(con_handle);
        
        if (connection == NULL){
            ascs_server_emit_connected(con_handle, ERROR_CODE_CONNECTION_LIMIT_EXCEEDED);
            log_info("There are already %d clients connected. No memory for new connection.", ascs_clients_num);
            return 0;
        } else {
            connection->con_handle = con_handle;
            ascs_server_emit_connected(con_handle, ERROR_CODE_SUCCESS);
        }    
    }

    if (attribute_handle == ascs_ase_control_point_client_configuration_handle){
        uint16_t client_configuration;
        if (gatt_server_get_client_configuration_value(buffer, buffer_size, &client_configuration)){
            connection->ase_control_point_client_configuration = client_configuration;
        }
        return 0;
    }

    uint8_t i;
    for (i = 0; i < ascs_streamendpoint_chr_num; i++){
        ascs_server_streamendpoint_t * streamendpoint = &connection->streamendpoints[i];

        if (attribute_handle == streamendpoint->ase_characteristic->ase_characteristic_client_configuration_handle){
            uint16_t client_configuration;
            if (gatt_server_get_client_configuration_value(buffer, buffer_size, &client_configuration)){
                streamendpoint->ase_characteristic_client_configuration = client_configuration;

#ifdef ENABLE_TESTING_SUPPORT
                printf("%s notification [index %d, con handle 0x%02X, ccc 0x%02x]\n",
                    streamendpoint->ase_characteristic_client_configuration == 0 ? "Unregistered" : "Registered",
                       i, connection->con_handle, streamendpoint->ase_characteristic->ase_characteristic_client_configuration_handle);
                dump_streamendpoint(connection, streamendpoint);
#endif
            }
            return 0;
        }
    }

    return 0;
}

static void ascs_server_packet_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    UNUSED(channel);
    UNUSED(size);
    
    if (packet_type != HCI_EVENT_PACKET){
        return;
    }

    hci_con_handle_t con_handle;
    ascs_server_connection_t * client_connection;

    switch (hci_event_packet_get_type(packet)) {
        case HCI_EVENT_DISCONNECTION_COMPLETE:
            if (size < 6u) break;
            con_handle = hci_event_disconnection_complete_get_connection_handle(packet);
            client_connection = ascs_server_get_remote_client_for_con_handle(con_handle);
            if (client_connection != NULL){
                ascs_server_reset_client(client_connection);
                ascs_server_emit_disconnected(con_handle);
            }
            break;
        default:
            break;
    }
}

static void ascs_server_streamendpoint_init(
        uint8_t streamendpoint_characteristics_num, ascs_streamendpoint_characteristic_t * streamendpoint_characteristics,
        uint16_t start_handle, uint16_t end_handle, le_audio_role_t role){

    uint16_t chr_uuid16 = ORG_BLUETOOTH_CHARACTERISTIC_SINK_ASE;
    if (role == LE_AUDIO_ROLE_SOURCE){
        chr_uuid16 = ORG_BLUETOOTH_CHARACTERISTIC_SOURCE_ASE;
    }

    // search streamendpoints
    while ( (start_handle < end_handle) && (ascs_streamendpoint_chr_num < streamendpoint_characteristics_num)) {
        uint16_t chr_value_handle = gatt_server_get_value_handle_for_characteristic_with_uuid16(start_handle, end_handle, chr_uuid16);
        uint16_t chr_client_configuration_handle = gatt_server_get_client_configuration_handle_for_characteristic_with_uuid16(start_handle, end_handle, chr_uuid16);
        
        if (chr_value_handle == 0){
            break;
        }

        btstack_assert(ascs_streamendpoint_chr_num < ASCS_SERVER_STREAMENDPOINTS_MAX_COUNT);
        ascs_streamendpoint_characteristics[ascs_streamendpoint_chr_num] = streamendpoint_characteristics[ascs_streamendpoint_chr_num];

        ascs_streamendpoint_characteristic_t * streamendpoint_chr = &ascs_streamendpoint_characteristics[ascs_streamendpoint_chr_num];
        memset(streamendpoint_chr, 0, sizeof(ascs_streamendpoint_characteristic_t));

        streamendpoint_chr->role = role;
        streamendpoint_chr->ase_id = ascs_server_get_next_streamendpoint_chr_id();

        streamendpoint_chr->ase_characteristic_value_handle = chr_value_handle;
        streamendpoint_chr->ase_characteristic_client_configuration_handle = chr_client_configuration_handle;
        
        start_handle = chr_client_configuration_handle + 1;
        ascs_streamendpoint_chr_num++;
    }
}

void audio_stream_control_service_server_init(uint8_t clients_num, ascs_server_connection_t *clients,
                                              uint8_t streamendpoint_characteristics_num,
                                              ascs_streamendpoint_characteristic_t *streamendpoint_characteristics,
                                              uint8_t streamendpoints_num, ascs_server_streamendpoint_t *streamendpoints) {

    btstack_assert(streamendpoint_characteristics_num != 0);
    btstack_assert(streamendpoint_characteristics_num <= ASCS_SERVER_STREAMENDPOINTS_MAX_COUNT);
    btstack_assert(streamendpoints_num >= streamendpoint_characteristics_num * clients_num);
    btstack_assert(clients_num != 0);
    btstack_assert(clients != NULL);
    btstack_assert(streamendpoint_characteristics != NULL);
    btstack_assert(streamendpoints != NULL);

    // set globals
    ascs_sink_available_audio_contexts_mask   = LE_AUDIO_CONTEXT_MASK_ANY;
    ascs_source_available_audio_contexts_mask = LE_AUDIO_CONTEXT_MASK_ANY;
    ascs_autonomous_operation_bitmap = ASCS_AUTONOMOUS_OPERATION_ALL;

    // get service handle range
    uint16_t start_handle = 0;
    uint16_t end_handle   = 0xffff;
    bool service_found = gatt_server_get_handle_range_for_service_with_uuid16(ORG_BLUETOOTH_SERVICE_AUDIO_STREAM_CONTROL_SERVICE, &start_handle, &end_handle);
    btstack_assert(service_found);
    UNUSED(service_found);

    ascs_streamendpoint_chr_num = 0;
    ascs_streamendpoint_characteristics_id_counter = 0;
    ascs_streamendpoint_characteristics = streamendpoint_characteristics;

    // lookup sinks then sources
    ascs_server_streamendpoint_init(streamendpoint_characteristics_num, streamendpoint_characteristics, start_handle, end_handle, LE_AUDIO_ROLE_SINK);
    ascs_server_streamendpoint_init(streamendpoint_characteristics_num, streamendpoint_characteristics, start_handle, end_handle, LE_AUDIO_ROLE_SOURCE);

    ascs_ase_control_point_handle = gatt_server_get_value_handle_for_characteristic_with_uuid16(start_handle, end_handle, ORG_BLUETOOTH_CHARACTERISTIC_ASE_CONTROL_POINT);
    ascs_ase_control_point_client_configuration_handle = gatt_server_get_client_configuration_handle_for_characteristic_with_uuid16(start_handle, end_handle, ORG_BLUETOOTH_CHARACTERISTIC_ASE_CONTROL_POINT);

    log_info("ASCS 0x%04X-0x%04X", start_handle, end_handle);

    uint8_t i;
#ifdef ENABLE_TESTING_SUPPORT
    printf("ASCS 0x%04X-0x%04X (%d-%d)\n", start_handle, end_handle, start_handle, end_handle);
    printf("    - (%d) 0x%04X  v-handle ASE_CONTROL_POINT\n", ascs_ase_control_point_handle, ascs_ase_control_point_handle);
    printf("    - (%d) 0x%04X cc-handle ASE_CONTROL_POINT\n", ascs_ase_control_point_client_configuration_handle, ascs_ase_control_point_client_configuration_handle);

    for (i = 0; i < ascs_streamendpoint_chr_num; i++){
        ascs_streamendpoint_characteristic_t * streamendpoint_chr = &ascs_streamendpoint_characteristics[i];
        printf("    - (%d) 0x%04X  v-handle %s_streamendpoint_%d\n", streamendpoint_chr->ase_characteristic_value_handle, streamendpoint_chr->ase_characteristic_value_handle,
                                                            (streamendpoint_chr->role == LE_AUDIO_ROLE_SOURCE)? "SRC":"SNK", streamendpoint_chr->ase_id);
        printf("    - (%d) 0x%04X cc-handle %s_streamendpoint_CCD_%d \n", streamendpoint_chr->ase_characteristic_client_configuration_handle, streamendpoint_chr->ase_characteristic_client_configuration_handle,
                                                            (streamendpoint_chr->role == LE_AUDIO_ROLE_SOURCE)? "SRC":"SNK", streamendpoint_chr->ase_id);
    }
#endif

    ascs_clients_num = clients_num;
    ascs_clients = clients;
    memset(ascs_clients, 0, sizeof(ascs_server_connection_t) * ascs_clients_num);
    for (i = 0; i < ascs_clients_num; i++){
        ascs_clients[i].streamendpoints = &streamendpoints[i * streamendpoint_characteristics_num];
        uint8_t j;
        for (j = 0; j < ascs_streamendpoint_chr_num; j++){
            ascs_clients[i].streamendpoints[j].ase_characteristic = &ascs_streamendpoint_characteristics[j];
        }
        ascs_server_reset_client(&ascs_clients[i]);
    }

#ifdef ENABLE_TESTING_SUPPORT
    // dump clients and streamendpoints
    for (i = 0; i < ascs_clients_num; i++){
        printf("Client-%d: ", i);
        uint8_t j;
        for (j = 0; j < ascs_streamendpoint_chr_num; j++){
            ascs_streamendpoint_characteristic_t * streamendpoint_chr = ascs_clients[i].streamendpoints[j].ase_characteristic;
            printf("%s-%d, ", (streamendpoint_chr->role == LE_AUDIO_ROLE_SOURCE)? "SRC":"SNK", streamendpoint_chr->ase_id);
        }
        printf("\n");
    }
#endif

    // register service with ATT Server
    audio_stream_control_service.start_handle   = start_handle;
    audio_stream_control_service.end_handle     = end_handle;
    audio_stream_control_service.read_callback  = &ascs_server_read_callback;
    audio_stream_control_service.write_callback = &ascs_server_write_callback;
    audio_stream_control_service.packet_handler = ascs_server_packet_handler;
    att_server_register_service_handler(&audio_stream_control_service);
}

void audio_stream_control_service_server_register_packet_handler(btstack_packet_handler_t packet_handler){
    btstack_assert(packet_handler != NULL);
    ascs_server_event_callback = packet_handler;
}

le_audio_role_t audio_stream_control_service_server_get_role_for_ase_id(uint8_t ase_id){
    uint8_t i;
    for (i = 0; i < ascs_streamendpoint_chr_num; i++){
        if (ascs_streamendpoint_characteristics[i].ase_id == ase_id){
            return ascs_streamendpoint_characteristics[i].role;
        }
    }
    return LE_AUDIO_ROLE_INVALID;
}

void audio_stream_control_service_server_register_qos_configuration_request_callback(
                                                                                     void (*audio_stream_control_service_server_respond_qos_config_request)(
                                                                                             hci_con_handle_t con_handle, uint8_t ase_id, const ascs_qos_configuration_t * qos_config,
                                                                                             uint8_t * out_response_code, uint8_t * out_reason)) {
    ascs_server_qos_config_callback = audio_stream_control_service_server_respond_qos_config_request;
}

void audio_stream_control_service_server_register_codec_configuration_request_callback(
                                                                                  void (*audio_stream_control_service_server_respond_codec_config_request)(
                                                                                          hci_con_handle_t con_handle, uint8_t ase_id, const ascs_client_codec_configuration_t * codec_config,
                                                                                          uint8_t * out_response_code, uint8_t * out_reason)) {
    ascs_server_codec_config_callback = audio_stream_control_service_server_respond_codec_config_request;
}

static void ascs_server_streamendpoint_schedule_value_changed_task(ascs_server_connection_t * client, ascs_server_streamendpoint_t * streamendpoint){
    btstack_assert(streamendpoint != NULL);
    // skip if already scheduled
    if (streamendpoint->ase_characteristic_value_changed_w2_notify == true){
        log_debug("streamendpoint already w2 notify");
        return;
    }

    if (streamendpoint->ase_characteristic_client_configuration != 0){
        log_debug("streamendpoint ase_characteristic_client_configuration %u", streamendpoint->ase_characteristic_client_configuration);
        streamendpoint->ase_characteristic_value_changed_w2_notify = true;
        ascs_server_schedule_task(client, ASCS_TASK_SEND_CODEC_CONFIGURATION_VALUE_CHANGED);
    }
}

static bool ascs_server_streamendpoint_transit_to_state(hci_con_handle_t con_handle, uint8_t ase_id, ascs_opcode_t opcode, ascs_state_t target_state, ascs_server_connection_t ** out_client, ascs_server_streamendpoint_t ** out_streamendpoint){
    ascs_server_connection_t * client = ascs_server_get_remote_client_for_con_handle(con_handle);
    if (client == NULL){
        log_info("no client found for con_handle 0x%02x", con_handle);
        return false;
    }
    ascs_server_streamendpoint_t * streamendpoint = ascs_server_get_streamendpoint_for_ase_id(client, ase_id);
    if (streamendpoint == NULL){
        log_info("no streamendpoint found %d for con_handle 0x%02x", ase_id, con_handle);
        return false;
    }
    if (!ascs_server_streamendpoint_can_transit_to_state(streamendpoint, opcode, target_state)){
        log_info("streamendpoint %d for con_handle 0x%02x in wrong state %d for opcode %u", ase_id, con_handle, streamendpoint->state, opcode);
        return false;
    }
    log_info("transition ASE ID %d / con_handle 0x%02x from state %u to state %u - opcode %u", ase_id, con_handle, streamendpoint->state, target_state, opcode);
    btstack_assert(streamendpoint != NULL);
    streamendpoint->state = target_state;
    *out_client = client;
    *out_streamendpoint = streamendpoint;
    return true;
}

void audio_stream_control_service_server_streamendpoint_configure_codec(hci_con_handle_t con_handle, uint8_t ase_id, const ascs_server_codec_configuration_t *codec_configuration){
    btstack_assert(codec_configuration != NULL);
    ascs_server_connection_t  * client;
    ascs_server_streamendpoint_t * streamendpoint;
    if (!ascs_server_streamendpoint_transit_to_state(con_handle, ase_id, ASCS_OPCODE_CONFIG_CODEC, ASCS_STATE_CODEC_CONFIGURED, &client, &streamendpoint)){
        return;
    }

    memcpy(&streamendpoint->codec_configuration, codec_configuration, sizeof(ascs_server_codec_configuration_t));
    ascs_server_streamendpoint_schedule_value_changed_task(client, streamendpoint);
}

void audio_stream_control_service_server_streamendpoint_configure_qos(hci_con_handle_t con_handle, uint8_t ase_id, const ascs_qos_configuration_t *qos_configuration){
    btstack_assert(qos_configuration != NULL);
    ascs_server_connection_t  * client;
    ascs_server_streamendpoint_t * streamendpoint;

    if (!ascs_server_streamendpoint_transit_to_state(con_handle, ase_id, ASCS_OPCODE_CONFIG_QOS, ASCS_STATE_QOS_CONFIGURED, &client, &streamendpoint)){
        return;
    }
    memcpy(&streamendpoint->qos_configuration, qos_configuration, sizeof(ascs_qos_configuration_t));
    ascs_server_streamendpoint_schedule_value_changed_task(client, streamendpoint);
}

void audio_stream_control_service_server_streamendpoint_enable(hci_con_handle_t con_handle, uint8_t ase_id, const le_audio_metadata_t *metadata){
    btstack_assert(metadata != NULL);
    ascs_server_connection_t  * client;
    ascs_server_streamendpoint_t * streamendpoint;

    if (!ascs_server_streamendpoint_transit_to_state(con_handle, ase_id, ASCS_OPCODE_ENABLE, ASCS_STATE_ENABLING, &client, &streamendpoint)){
        return;
    }

    memcpy(&streamendpoint->metadata, metadata, sizeof(le_audio_metadata_t));
    ascs_server_streamendpoint_schedule_value_changed_task(client, streamendpoint);
}

void audio_stream_control_service_server_streamendpoint_receiver_start_ready(hci_con_handle_t con_handle, uint8_t ase_id){
    ascs_server_connection_t  * client;
    ascs_server_streamendpoint_t * streamendpoint;

    if (!ascs_server_streamendpoint_transit_to_state(con_handle, ase_id, ASCS_OPCODE_RECEIVER_START_READY, ASCS_STATE_STREAMING, &client, &streamendpoint)){
        return;
    }
    ascs_server_streamendpoint_schedule_value_changed_task(client, streamendpoint);
}


void audio_stream_control_service_server_streamendpoint_disable(hci_con_handle_t con_handle, uint8_t ase_id){
    ascs_server_connection_t * client = ascs_server_get_remote_client_for_con_handle(con_handle);
    if (client == NULL){
        return;
    }
    ascs_server_streamendpoint_t * streamendpoint = ascs_server_get_streamendpoint_for_ase_id(client, ase_id);
    if (streamendpoint == NULL){
        return;
    }

    ascs_state_t target_state;
    if (ascs_server_streamendpoint_in_source_role((streamendpoint))){
        target_state = ASCS_STATE_DISABLING;
    } else {
        target_state = ASCS_STATE_QOS_CONFIGURED;
    }

    if (!ascs_server_streamendpoint_can_transit_to_state(streamendpoint, ASCS_OPCODE_DISABLE, target_state)){
        return;
    }

    streamendpoint->state = target_state;
    ascs_server_streamendpoint_schedule_value_changed_task(client, streamendpoint);
}

void audio_stream_control_service_server_streamendpoint_receiver_stop_ready(hci_con_handle_t con_handle, uint8_t ase_id){
    ascs_server_connection_t  * client;
    ascs_server_streamendpoint_t * streamendpoint;

    if (!ascs_server_streamendpoint_transit_to_state(con_handle, ase_id, ASCS_OPCODE_RECEIVER_STOP_READY, ASCS_STATE_QOS_CONFIGURED, &client, &streamendpoint)){
        return;
    }
    ascs_server_streamendpoint_schedule_value_changed_task(client, streamendpoint);
}


// ANCS Server Handler
static void ascs_server_released_timer_handler(btstack_timer_source_t * ts){
    hci_con_handle_t con_handle= (uint16_t)(uintptr_t) btstack_run_loop_get_timer_context(ts);
    ascs_server_connection_t * client = ascs_server_get_remote_client_for_con_handle(con_handle);

    if (client == NULL){
        return;
    }
    uint8_t i;
    for (i = 0; i < ascs_streamendpoint_chr_num; i++){
        ascs_server_streamendpoint_t * streamendpoint = &client->streamendpoints[i];
        if (streamendpoint == NULL){
            continue;
        }
        if (streamendpoint->state == ASCS_STATE_RELEASING){
            audio_stream_control_service_server_streamendpoint_released(client->con_handle, streamendpoint->ase_characteristic->ase_id, true);
        }
    }
}

void audio_stream_control_service_server_streamendpoint_release(hci_con_handle_t con_handle, uint8_t ase_id){
    ascs_server_connection_t  * client;
    ascs_server_streamendpoint_t * streamendpoint;

    if (!ascs_server_streamendpoint_transit_to_state(con_handle, ase_id, ASCS_OPCODE_RELEASE, ASCS_STATE_RELEASING, &client, &streamendpoint)){
        return;
    }
    ascs_server_streamendpoint_schedule_value_changed_task(client, streamendpoint);

    if ((ascs_autonomous_operation_bitmap & ASCS_AUTONOMOUS_OPERATION_RELEASING) != 0u) {
        // Trigger released op
        btstack_run_loop_remove_timer(&client->released_timer);
        btstack_run_loop_set_timer_handler(&client->released_timer, &ascs_server_released_timer_handler);
        btstack_run_loop_set_timer_context(&client->released_timer, (void *) (uintptr_t) con_handle);
        btstack_run_loop_set_timer(&client->released_timer, 100);
        btstack_run_loop_add_timer(&client->released_timer);
    }
}

void audio_stream_control_service_server_streamendpoint_released(hci_con_handle_t con_handle, uint8_t ase_id, bool caching){
    ascs_server_connection_t  * client;
    ascs_server_streamendpoint_t * streamendpoint;

    ascs_state_t target_state = caching ? ASCS_STATE_CODEC_CONFIGURED : ASCS_STATE_IDLE;

    if (!ascs_server_streamendpoint_transit_to_state(con_handle, ase_id, ASCS_OPCODE_RELEASED, target_state, &client, &streamendpoint)){
        return;
    }
    ascs_server_streamendpoint_schedule_value_changed_task(client, streamendpoint);
    // TODO reset values
}

void audio_stream_control_service_server_streamendpoint_metadata_update(hci_con_handle_t con_handle, uint8_t ase_id, const le_audio_metadata_t *metadata){
    btstack_assert(metadata != NULL);
    ascs_server_connection_t * client = ascs_server_get_remote_client_for_con_handle(con_handle);
    if (client == NULL){
        return;
    }
    ascs_server_streamendpoint_t * streamendpoint = ascs_server_get_streamendpoint_for_ase_id(client, ase_id);
    if (streamendpoint == NULL){
        return;
    }
    log_debug("streamendpoint state: %u", streamendpoint->state);
    switch (streamendpoint->state){
        case ASCS_STATE_ENABLING:
        case ASCS_STATE_STREAMING:
            memcpy(&streamendpoint->metadata, metadata, sizeof(le_audio_metadata_t));
            ascs_server_streamendpoint_schedule_value_changed_task(client, streamendpoint);
            break;
        default:
            break;
    }
}

void audio_stream_control_service_server_streamendpoint_cis_accepted(hci_con_handle_t acl_handle, hci_con_handle_t cis_handle, uint8_t cig_id, uint8_t cis_id){
    ascs_server_connection_t * client_connection = ascs_server_get_remote_client_for_con_handle(acl_handle);
    if (client_connection != NULL){
        uint8_t i;
        for (i=0;i<ASCS_SERVER_STREAMENDPOINTS_MAX_COUNT;i++){
            ascs_server_streamendpoint_t * streamendpoint = &client_connection->streamendpoints[i];
            switch (streamendpoint->state){
                case ASCS_STATE_QOS_CONFIGURED:
                case ASCS_STATE_ENABLING:
                    if ((streamendpoint->qos_configuration.cig_id == cig_id) && (streamendpoint->qos_configuration.cis_id == cis_id)){
                        // assign cis handle
                        streamendpoint->cis_handle = cis_handle;
                        log_info("ASE #%u <-> CIS Handle 0x%04x", streamendpoint->ase_characteristic->ase_id, cis_handle);
                    }
                    break;
                default:
                    break;
            }
        }
    }

}

void audio_stream_control_service_server_streamendpoint_cis_lost(hci_con_handle_t con_handle, uint8_t ase_id){
    ascs_server_connection_t * client = ascs_server_get_remote_client_for_con_handle(con_handle);
    if (client == NULL){
        return;
    }
    ascs_server_streamendpoint_t * streamendpoint = ascs_server_get_streamendpoint_for_ase_id(client, ase_id);
    if (streamendpoint == NULL){
        return;
    }

    // If the server detects link loss of a CIS for an ASE in the Streaming state or the Disabling state,
    // the server shall immediately transition that ASE to the QoS Configured state.
    // Link loss of a CIS for an ASE in any state other than Streaming or Disabling shall not cause a
    // transition of the ASE state machine.

    switch (streamendpoint->state){
        case ASCS_STATE_STREAMING:
        case ASCS_STATE_DISABLING:
            streamendpoint->state = ASCS_STATE_QOS_CONFIGURED;
            ascs_server_streamendpoint_schedule_value_changed_task(client, streamendpoint);
            break;
        default:
            break;
    }
}

hci_con_handle_t audio_stream_control_service_server_streamendpoint_cis_get_handle(hci_con_handle_t con_handle, uint8_t ase_id){
    ascs_server_connection_t * client = ascs_server_get_remote_client_for_con_handle(con_handle);
    if (client == NULL){
        return HCI_CON_HANDLE_INVALID;
    }
    ascs_server_streamendpoint_t * streamendpoint = ascs_server_get_streamendpoint_for_ase_id(client, ase_id);
    if (streamendpoint == NULL){
        return HCI_CON_HANDLE_INVALID;
    }
    return streamendpoint->cis_handle;
}

void audio_stream_control_service_server_set_available_audio_contexts(
        uint16_t available_sink_audio_contexts_bitmap,
        uint16_t available_source_audio_contexts_bitmap){

    btstack_assert((available_sink_audio_contexts_bitmap   & LE_AUDIO_CONTEXT_MASK_RFU) == 0);
    btstack_assert((available_source_audio_contexts_bitmap & LE_AUDIO_CONTEXT_MASK_RFU) == 0);

    ascs_sink_available_audio_contexts_mask = available_sink_audio_contexts_bitmap;
    ascs_source_available_audio_contexts_mask = available_source_audio_contexts_bitmap;
}

void leaudio_subevent_ascs_server_qos_configuration_get_configuration(const uint8_t * packet, uint16_t size, ascs_qos_configuration_t * out_qos_configuration){
    UNUSED(size);
    btstack_assert(out_qos_configuration != NULL);
    out_qos_configuration->cig_id = leaudio_subevent_ascs_server_qos_configuration_get_cig_id(packet);
    out_qos_configuration->cis_id = leaudio_subevent_ascs_server_qos_configuration_get_cis_id(packet);
    out_qos_configuration->sdu_interval = leaudio_subevent_ascs_server_qos_configuration_get_sdu_interval(packet);
    out_qos_configuration->framing = leaudio_subevent_ascs_server_qos_configuration_get_framing(packet);
    out_qos_configuration->phy = leaudio_subevent_ascs_server_qos_configuration_get_phy(packet);
    out_qos_configuration->max_sdu = leaudio_subevent_ascs_server_qos_configuration_get_max_sdu(packet);
    out_qos_configuration->retransmission_number = leaudio_subevent_ascs_server_qos_configuration_get_retransmission_number(packet);
    out_qos_configuration->max_transport_latency_ms = leaudio_subevent_ascs_server_qos_configuration_get_max_transport_latency(packet);
    out_qos_configuration->presentation_delay_us = leaudio_subevent_ascs_server_qos_configuration_get_presentation_delay_us(packet);
}

void leaudio_subevent_ascs_server_codec_configuration_get_configuration(const uint8_t * packet, uint16_t size, ascs_codec_configuration_request_t * out_codec_configuration){
    UNUSED(size);
    btstack_assert(out_codec_configuration != NULL);

    out_codec_configuration->target_latency = leaudio_subevent_ascs_server_codec_configuration_get_target_latency(packet);
    out_codec_configuration->target_phy = leaudio_subevent_ascs_server_codec_configuration_get_target_phy(packet);

    out_codec_configuration->codec_configuration.coding_format =  leaudio_subevent_ascs_server_codec_configuration_get_coding_format(packet);
    out_codec_configuration->codec_configuration.company_id = leaudio_subevent_ascs_server_codec_configuration_get_company_id(packet);
    out_codec_configuration->codec_configuration.vendor_specific_codec_id = leaudio_subevent_ascs_server_codec_configuration_get_vendor_specific_codec_id(packet);

    out_codec_configuration->codec_configuration.specific_codec_configuration.codec_configuration_mask = leaudio_subevent_ascs_server_codec_configuration_get_specific_codec_configuration_mask(packet);
    out_codec_configuration->codec_configuration.specific_codec_configuration.sampling_frequency_index = leaudio_subevent_ascs_server_codec_configuration_get_sampling_frequency_index(packet);
    out_codec_configuration->codec_configuration.specific_codec_configuration.frame_duration_index = leaudio_subevent_ascs_server_codec_configuration_get_frame_duration_index(packet);
    out_codec_configuration->codec_configuration.specific_codec_configuration.audio_channel_allocation_mask = leaudio_subevent_ascs_server_codec_configuration_get_audio_channel_allocation_mask(packet);
    out_codec_configuration->codec_configuration.specific_codec_configuration.octets_per_codec_frame = leaudio_subevent_ascs_server_codec_configuration_get_octets_per_frame(packet);
    out_codec_configuration->codec_configuration.specific_codec_configuration.codec_frame_blocks_per_sdu = leaudio_subevent_ascs_server_codec_configuration_get_frame_blocks_per_sdu(packet);
}

void audio_stream_control_service_server_set_autonomous_operation_bitmap(uint16_t autonomous_operation_bitmap){
    ascs_autonomous_operation_bitmap = autonomous_operation_bitmap;
}

void audio_stream_control_service_server_deinit(void){
    ascs_autonomous_operation_bitmap = ASCS_AUTONOMOUS_OPERATION_ALL;
    ascs_server_event_callback = NULL;
}
