/*
 * Copyright (C) 2024 BlueKitchen GmbH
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

#define BTSTACK_FILE__ "audio_stream_control_service_client.c"

#include "ble/att_db.h"
#include "ble/att_server.h"
#include "bluetooth_gatt.h"
#include "btstack_debug.h"
#include "btstack_defines.h"
#include "btstack_event.h"
#include "btstack_util.h"

#include "le-audio/le_audio_util.h"
#include "le-audio/gatt-service/audio_stream_control_service_util.h"
#include "le-audio/gatt-service/audio_stream_control_service_client.h"
#include "ble/gatt_service_client.h"

#ifdef ENABLE_TESTING_SUPPORT
#include <stdio.h>
#endif

#define ASCS_CLIENT_MAX_VALUE_BUFFER_SIZE  100

static gatt_service_client_t    ascs_client;
static btstack_linked_list_t    ascs_client_connections;

typedef enum {
    ASCS_CLIENT_CHARACTERISTIC_INDEX_ASE_CONTROL_POINT = 0,
    ASCS_CLIENT_CHARACTERISTIC_INDEX_1,
    ASCS_CLIENT_CHARACTERISTIC_INDEX_2,
    ASCS_CLIENT_CHARACTERISTIC_INDEX_3,
    ASCS_CLIENT_CHARACTERISTIC_INDEX_4,
    ASCS_CLIENT_CHARACTERISTIC_INDEX_5,
    ASCS_CLIENT_CHARACTERISTIC_INDEX_6,
    ASCS_CLIENT_CHARACTERISTIC_INDEX_RFU
} ascs_client_characteristic_index_t;

static const uint16_t ascs_uuid16s[] = {
    ORG_BLUETOOTH_CHARACTERISTIC_ASE_CONTROL_POINT,
    ORG_BLUETOOTH_CHARACTERISTIC_SINK_ASE,
    ORG_BLUETOOTH_CHARACTERISTIC_SINK_ASE,
    ORG_BLUETOOTH_CHARACTERISTIC_SINK_ASE,
    ORG_BLUETOOTH_CHARACTERISTIC_SOURCE_ASE,
    ORG_BLUETOOTH_CHARACTERISTIC_SOURCE_ASE,
    ORG_BLUETOOTH_CHARACTERISTIC_SOURCE_ASE,
};

#ifdef ENABLE_TESTING_SUPPORT
static const char * ascs_characteristic_names[] = {
    "ASE_CONTROL_POINT",
    "SINK_ASE_1",
    "SINK_ASE_2",
    "SINK_ASE_3",
    "SOURCE_ASE_1",
    "SOURCE_ASE_2",
    "SOURCE_ASE_3",
};
#endif

static void ascs_client_handle_gatt_client_event(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size);
static void ascs_client_run_for_connection(void * context);

static uint8_t  ascs_client_value_buffer[ASCS_CLIENT_MAX_VALUE_BUFFER_SIZE];
static bool     ascs_client_value_buffer_used = false;
static uint16_t ascs_client_value_buffer_len;

static uint16_t ascs_client_get_value_buffer_size(ascs_client_connection_t * connection){
    return btstack_min(gatt_service_client_get_mtu(&connection->basic_connection), ASCS_CLIENT_MAX_VALUE_BUFFER_SIZE);
}

static ascs_client_connection_t * ascs_client_get_connection_for_cid(uint16_t cid){
    btstack_linked_list_iterator_t it;    
    btstack_linked_list_iterator_init(&it, (btstack_linked_list_t *) &ascs_client_connections);
    while (btstack_linked_list_iterator_has_next(&it)){
        ascs_client_connection_t * connection = (ascs_client_connection_t *)btstack_linked_list_iterator_next(&it);
        if (gatt_service_client_get_connection_id(&connection->basic_connection) == cid) {
            return connection;
        }
    }
    return NULL;
}

static ascs_streamendpoint_t * ascs_client_get_streamendpoint_for_characteristic_index(ascs_client_connection_t * connection, ascs_client_characteristic_index_t characteristic_index){
    if (characteristic_index == ASCS_CLIENT_CHARACTERISTIC_INDEX_ASE_CONTROL_POINT){
        return NULL;
    }
    if (characteristic_index >= ASCS_CLIENT_CHARACTERISTIC_INDEX_RFU){
        return NULL;
    }
    return &connection->ascs_streamendpoints[(uint8_t)characteristic_index - 1];
}

static ascs_streamendpoint_t * ascs_client_get_streamendpoint_for_value_handle(ascs_client_connection_t * connection, uint16_t value_handle){
    uint16_t characteristic_index = gatt_service_client_characteristic_index_for_value_handle(&connection->basic_connection, value_handle);
    return ascs_client_get_streamendpoint_for_characteristic_index(connection, (ascs_client_characteristic_index_t)characteristic_index);
}

static ascs_streamendpoint_t * ascs_client_get_streamendpoint_for_ase_id(ascs_client_connection_t * connection, uint8_t ase_id){
    uint8_t i;
    for (i = 0; i < ASCS_STREAMENDPOINT_MAX_NUM; i++){
        ascs_streamendpoint_t * streamendpoint = &connection->ascs_streamendpoints[i];

        if (streamendpoint->ase_id == ase_id){
            return streamendpoint;
        }
    }
    return NULL;
}

static uint8_t ascs_client_get_streamendpoint_index_for_ase_id(ascs_client_connection_t * connection, uint8_t ase_id){
    uint8_t i;
    for (i = 0; i < ASCS_STREAMENDPOINT_MAX_NUM; i++){
        ascs_streamendpoint_t * streamendpoint = &connection->ascs_streamendpoints[i];

        if (streamendpoint->ase_id == ase_id){
            return i;
        }
    }
    return 0;
}

static void ascs_client_streamendpoint_reset(ascs_streamendpoint_t * streamendpoint){
    streamendpoint->ase_characteristic_value_changed_w2_notify = false;
    streamendpoint->ase_characteristic_client_configuration = 0;
    streamendpoint->cis_handle = HCI_CON_HANDLE_INVALID;

    memset(&streamendpoint->codec_configuration, 0, sizeof(ascs_server_codec_configuration_t));
    memset(&streamendpoint->qos_configuration, 0, sizeof(ascs_qos_configuration_t));
    memset(&streamendpoint->metadata, 0, sizeof(le_audio_metadata_t));
    streamendpoint->ase_id = 0;
    streamendpoint->state = ASCS_STATE_IDLE;
}

static void ascs_client_finalize_connection(ascs_client_connection_t * connection){
    uint8_t i;
    for (i = 0; i < ASCS_STREAMENDPOINT_MAX_NUM; i++) {
        ascs_client_streamendpoint_reset(&connection->ascs_streamendpoints[i]);
    }
    btstack_linked_list_remove(&ascs_client_connections, (btstack_linked_item_t*) connection);
}

static void ascs_client_emit_streamendpoint_state(ascs_client_connection_t * connection, uint8_t ase_id, ascs_state_t state){
    btstack_assert(connection != NULL);
    uint8_t event[7];
    
    uint8_t pos = 0;
    event[pos++] = HCI_EVENT_LEAUDIO_META;
    event[pos++] = sizeof(event) - 2;
    event[pos++] = LEAUDIO_SUBEVENT_ASCS_CLIENT_STREAMENDPOINT_STATE;
    little_endian_store_16(event, pos, connection->basic_connection.cid);
    pos += 2;
    event[pos++] = ase_id;
    event[pos++] = (uint8_t)state;

    (*connection->packet_handler)(HCI_EVENT_PACKET, 0, event, pos);
}

static void ascs_client_emit_ase(ascs_client_connection_t * connection, ascs_streamendpoint_t * streamendpoint){
    uint8_t ase_id = streamendpoint->ase_id;
    
    switch (streamendpoint->state){
        case ASCS_STATE_CODEC_CONFIGURED:
            ascs_util_emit_codec_configuration(connection->packet_handler, false, connection->basic_connection.cid, ase_id, streamendpoint->state, &streamendpoint->codec_configuration);
            break;
        
        case ASCS_STATE_QOS_CONFIGURED:
            ascs_util_emit_qos_configuration(connection->packet_handler, false, connection->basic_connection.cid, ase_id, streamendpoint->state, &streamendpoint->qos_configuration);
            break;
        
        case ASCS_STATE_ENABLING:
        case ASCS_STATE_STREAMING:
        case ASCS_STATE_DISABLING:
            ascs_util_emit_metadata(connection->packet_handler, false, connection->basic_connection.cid, ase_id, streamendpoint->state, &streamendpoint->metadata);
            break;
        
        default:
            break;           
    }
    ascs_client_emit_streamendpoint_state(connection, ase_id, streamendpoint->state);
}

static le_audio_role_t ascs_client_get_streamendpoint_role(uint8_t streamendpoint_index){
    uint16_t characteristic_index = streamendpoint_index + 1;
    uint16_t uuid = gatt_service_client_characteristic_uuid16_for_index(&ascs_client, characteristic_index);
    switch (uuid) {
        case ORG_BLUETOOTH_CHARACTERISTIC_SINK_ASE:
            return LE_AUDIO_ROLE_SINK;
        case ORG_BLUETOOTH_CHARACTERISTIC_SOURCE_ASE:
             return LE_AUDIO_ROLE_SOURCE;
        default:
             return LE_AUDIO_ROLE_INVALID;
    }
}

static void ascs_client_emit_connection_established(ascs_client_connection_t * connection, uint8_t status){
    uint8_t event[9 + 2 + ASCS_STREAMENDPOINTS_MAX_NUM];
    uint16_t pos = 0;
    event[pos++] = HCI_EVENT_LEAUDIO_META;
    event[pos++] = sizeof(event) - 2;
    event[pos++] = LEAUDIO_SUBEVENT_ASCS_CLIENT_CONNECTED;
    little_endian_store_16(event, pos, connection->basic_connection.con_handle);
    pos += 2;
    little_endian_store_16(event, pos, connection->basic_connection.cid);
    pos += 2;
    event[pos++] = status;
    
    uint8_t ase_num_index = pos;
    event[pos++] = 0;

    uint8_t i;
    for (i = 0; i < ASCS_STREAMENDPOINT_MAX_NUM; i++){
        if (ascs_client_get_streamendpoint_role(i) == LE_AUDIO_ROLE_SINK){
            event[ase_num_index] += 1;
            event[pos++] = connection->ascs_streamendpoints[i].ase_id;
        }
    }

    ase_num_index = pos;
    event[pos++] = 0;

    for (i = 0; i < ASCS_STREAMENDPOINT_MAX_NUM; i++){
        if (ascs_client_get_streamendpoint_role(i) == LE_AUDIO_ROLE_SOURCE){
            event[ase_num_index] += 1;
            event[pos++] = connection->ascs_streamendpoints[i].ase_id;
        }
    }

    (*connection->packet_handler)(HCI_EVENT_PACKET, 0, event, sizeof(event));
}

static void ascs_client_emit_control_point_operation_response(ascs_client_connection_t * connection, uint8_t opcode, uint8_t ase_id, uint8_t response_code, uint8_t reason){
    uint8_t event[9];
    uint16_t pos = 0;
    event[pos++] = HCI_EVENT_LEAUDIO_META;
    event[pos++] = sizeof(event) - 2;
    event[pos++] = LEAUDIO_SUBEVENT_ASCS_CLIENT_CONTROL_POINT_OPERATION_RESPONSE;
    little_endian_store_16(event, pos, connection->basic_connection.cid);
    pos += 2;
    event[pos++] = opcode;

    event[pos++] = ase_id;
    event[pos++] = response_code;
    event[pos++] = reason;

    (*connection->packet_handler)(HCI_EVENT_PACKET, 0, event, sizeof(event));
}

static uint16_t ascs_client_parse_ase(const uint8_t * value, uint16_t value_size, ascs_streamendpoint_t * streamendpoint){
    uint16_t pos = 0;

    if (value_size < 2){
        return 0;
    }

    streamendpoint->ase_id = value[pos++];
    streamendpoint->state = (ascs_state_t)value[pos++];

    if (value_size < pos){
        return pos;
    }
    uint8_t cig_id;
    uint8_t cis_id;

    switch (streamendpoint->state){
        case ASCS_STATE_CODEC_CONFIGURED:
            pos += ascs_util_codec_configuration_parse(&value[pos], value_size - pos, &streamendpoint->codec_configuration);
            break;
        
        case ASCS_STATE_QOS_CONFIGURED:
            pos += ascs_util_qos_configuration_parse(&value[pos], value_size - pos, &streamendpoint->qos_configuration);
            break;
        
        case ASCS_STATE_ENABLING:
        case ASCS_STATE_STREAMING:
        case ASCS_STATE_DISABLING:
            if ((value_size - pos) < 3){
                return 0;
            }
            cig_id = value[pos++];
            cis_id = value[pos++];
            
            if ( (cig_id != streamendpoint->qos_configuration.cig_id) ||
                 (cis_id != streamendpoint->qos_configuration.cis_id) ){
                return 0;
            }

            pos += le_audio_util_metadata_parse((uint8_t *)&value[pos], value_size - pos, &streamendpoint->metadata);
            break;
        
        default:
            break;           
    }
    return pos;
}

static void ascs_client_emit_gatt_server_control_point_notification(ascs_client_connection_t * connection, const uint8_t * value, uint16_t value_length){
    if (value_length < 5){
        return;
    }
    uint8_t  pos = 0;
    uint8_t opcode  = value[pos++];
    uint8_t ase_num = value[pos++]; // should be 1, as we send only single ASE operation
    btstack_assert(ase_num == 1);

    uint8_t ase_id = value[pos++];
    uint8_t response_code = value[pos++];
    uint8_t reason = value[pos];
    ascs_client_emit_control_point_operation_response(connection, opcode, ase_id, response_code, reason);
}

static void ascs_client_emit_gatt_server_streamendpoint_notification(ascs_client_connection_t * connection, ascs_streamendpoint_t * streamendpoint, const uint8_t * value, uint16_t value_length){
    uint16_t bytes_read = ascs_client_parse_ase(value, value_length, streamendpoint);
    if (bytes_read == value_length){
        ascs_client_emit_ase(connection, streamendpoint);
    }
}

static uint16_t asce_client_codec_configuration_request_serialize(
        const ascs_client_codec_configuration_t *codec_configuration, uint8_t * value, uint16_t value_size){
    btstack_assert(value_size > 6);

    uint16_t pos = 0;

    value[pos++] = (uint8_t)codec_configuration->target_latency;
    value[pos++] = (uint8_t)codec_configuration->target_phy;
    
    value[pos++] = (uint8_t)codec_configuration->codec_configuration.coding_format;
    little_endian_store_16(value, pos, codec_configuration->codec_configuration.company_id);
    pos += 2;
    little_endian_store_16(value, pos, codec_configuration->codec_configuration.vendor_specific_codec_id);
    pos += 2;

    pos += ascs_util_specific_codec_configuration_serialize_to_tlv(
            &codec_configuration->codec_configuration.specific_codec_configuration, &value[pos], value_size - pos);

    return pos;
}

static uint16_t ascs_client_serialize_ase(ascs_client_connection_t * connection, uint8_t * value, uint16_t value_size){
    UNUSED(value_size);
    uint16_t pos = 0;

    value[pos++] = connection->command_opcode;
    value[pos++] = 1;
    value[pos++] = connection->ascs_streamendpoints[connection->streamendpoints_index].ase_id;

    switch (connection->command_opcode){
        case ASCS_OPCODE_CONFIG_CODEC:
            pos += asce_client_codec_configuration_request_serialize(connection->codec_configuration, &value[pos], value_size - pos);
            break;
        case ASCS_OPCODE_CONFIG_QOS:
            pos += ascs_util_qos_configuration_serialize(connection->qos_configuration, &value[pos], value_size - pos);
            break;
        case ASCS_OPCODE_ENABLE:
        case ASCS_OPCODE_UPDATE_METADATA:
            pos += asce_util_metadata_serialize(connection->metadata, &value[pos], value_size - pos);
            break;
        default:
            break;           
    }
    return pos;
}

static void ascs_client_run_for_connection(void * context){
    uint16_t connection_id = (uint16_t)(uintptr_t)context;
    ascs_client_connection_t * connection = ascs_client_get_connection_for_cid(connection_id);
    btstack_assert(connection != NULL);

    switch (connection->state){
        case AUDIO_STREAM_CONTROL_SERVICE_CLIENT_STATE_W2_ASE_ID_READ:
            connection->state = AUDIO_STREAM_CONTROL_SERVICE_CLIENT_STATE_W4_ASE_ID_READ;

            (void) gatt_client_read_value_of_characteristic_using_value_handle_with_context(
                    &ascs_client_handle_gatt_client_event,
                connection->basic_connection.con_handle,
                connection->characteristics_storage[connection->characteristic_index].value_handle,
                ascs_client.service_id, connection_id);
            break;

        case AUDIO_STREAM_CONTROL_SERVICE_CLIENT_STATE_W2_ASE_READ:
            connection->state = AUDIO_STREAM_CONTROL_SERVICE_CLIENT_STATE_W4_ASE_READ;

            (void) gatt_client_read_value_of_characteristic_using_value_handle_with_context(
                    &ascs_client_handle_gatt_client_event,
                    connection->basic_connection.con_handle,
                    connection->characteristics_storage[connection->characteristic_index].value_handle,
                    ascs_client.service_id, connection_id);
            break;

        case AUDIO_STREAM_CONTROL_SERVICE_CLIENT_STATE_W2_ASE_WRITE_WITHOUT_RESPONSE:{
            connection->state = AUDIO_STREAM_CONTROL_SERVICE_CLIENT_STATE_READY;
            (void) gatt_client_write_value_of_characteristic_without_response(connection->basic_connection.con_handle,
                                                                              connection->characteristics_storage[(uint8_t)ASCS_CLIENT_CHARACTERISTIC_INDEX_ASE_CONTROL_POINT].value_handle,
                                                                              ascs_client_value_buffer_len,
                                                                              ascs_client_value_buffer);
            ascs_client_value_buffer_used = false;
            break;
        }

        default:
            break;
    }
}

static uint8_t ascs_client_request_send_gatt_query(ascs_client_connection_t * connection, ascs_client_characteristic_index_t characteristic_index){
    connection->characteristic_index = characteristic_index;
    connection->gatt_query_can_send_now.context = (void *)(uintptr_t) connection->basic_connection.cid;
    connection->gatt_query_can_send_now.callback = ascs_client_run_for_connection;

    uint8_t status = gatt_client_request_to_send_gatt_query(&connection->gatt_query_can_send_now, connection->basic_connection.con_handle);

    if (status != ERROR_CODE_SUCCESS){
        connection->state = AUDIO_STREAM_CONTROL_SERVICE_CLIENT_STATE_READY;
    }
    return status;
}

static bool ascs_client_handle_query_complete(ascs_client_connection_t * connection, uint8_t status){
    UNUSED(status);
    switch (connection->state){
        case AUDIO_STREAM_CONTROL_SERVICE_CLIENT_STATE_W4_ASE_ID_READ:
            if (connection->characteristic_index < (ASCS_MAX_NUM_CHARACTERISTICS - 1)){
                    int i;
                    for (i = connection->characteristic_index + 1; i < (ASCS_MAX_NUM_CHARACTERISTICS - 1); i++){
                        if (connection->characteristics_storage[i].value_handle == 0){
                            continue;
                        }
                        connection->characteristic_index = i;
                        connection->streamendpoints_index = i - 1;
                        connection->state = AUDIO_STREAM_CONTROL_SERVICE_CLIENT_STATE_W2_ASE_ID_READ;
                        ascs_client_request_send_gatt_query(connection, connection->characteristic_index);
                        return true;
                    }
            }
            connection->state = AUDIO_STREAM_CONTROL_SERVICE_CLIENT_STATE_READY;
            ascs_client_emit_connection_established(connection, ERROR_CODE_SUCCESS);
            break;

        case AUDIO_STREAM_CONTROL_SERVICE_CLIENT_STATE_W4_ASE_READ:
            connection->state = AUDIO_STREAM_CONTROL_SERVICE_CLIENT_STATE_READY;
            break;

        default:
            break;

    }
    return false;
}

static uint8_t ascs_client_request_write_without_response(ascs_client_connection_t * connection, ascs_client_characteristic_index_t characteristic_index){
    if (ascs_client_value_buffer_used){
        return ERROR_CODE_CONTROLLER_BUSY;
    }

    ascs_client_value_buffer_len  = ascs_client_serialize_ase(connection, ascs_client_value_buffer, ascs_client_get_value_buffer_size(connection));
    ascs_client_value_buffer_used = true;

    connection->characteristic_index = characteristic_index;
    connection->gatt_query_can_send_now.context = (void *)(uintptr_t) connection->basic_connection.cid;
    connection->gatt_query_can_send_now.callback = ascs_client_run_for_connection;

    uint8_t status = gatt_client_request_to_write_without_response(&connection->gatt_query_can_send_now, connection->basic_connection.con_handle);

    if (status != ERROR_CODE_SUCCESS){
        connection->state = AUDIO_STREAM_CONTROL_SERVICE_CLIENT_STATE_READY;
    }
    return status;
}

static void ascs_client_handle_gatt_client_event(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    UNUSED(packet_type); 
    UNUSED(channel);
    UNUSED(size);

    ascs_client_connection_t * connection = NULL;
    ascs_streamendpoint_t * streamendpoint;

    uint16_t bytes_read;
    uint16_t connection_id;

    switch(hci_event_packet_get_type(packet)){
        case GATT_EVENT_CHARACTERISTIC_VALUE_QUERY_RESULT:
            connection_id = (uint16_t)gatt_event_characteristic_value_query_result_get_connection_id(packet);
            connection = ascs_client_get_connection_for_cid(connection_id);
            btstack_assert(connection != NULL);                

            if (gatt_event_characteristic_value_query_result_get_value_length(packet) == 0 ){
                break;
            }

            streamendpoint = ascs_client_get_streamendpoint_for_value_handle(connection, gatt_event_characteristic_value_query_result_get_value_handle(packet));
            if (streamendpoint == NULL){
                return;
            }

            bytes_read = ascs_client_parse_ase(gatt_event_characteristic_value_query_result_get_value(packet), 
                gatt_event_characteristic_value_query_result_get_value_length(packet), streamendpoint);
            
            if (connection->state == AUDIO_STREAM_CONTROL_SERVICE_CLIENT_STATE_W4_ASE_ID_READ){
                break;
            }

            if (bytes_read == gatt_event_characteristic_value_query_result_get_value_length(packet)){
                ascs_client_emit_ase(connection, streamendpoint);
            }
            break;

        case GATT_EVENT_QUERY_COMPLETE:
            connection_id = (uint16_t)gatt_event_query_complete_get_connection_id(packet);
            connection = ascs_client_get_connection_for_cid(connection_id);
            btstack_assert(connection != NULL);
            ascs_client_handle_query_complete(connection, gatt_event_query_complete_get_att_status(packet));
            break;

        default:
            break;
    }
}

uint8_t audio_stream_control_service_client_connect( hci_con_handle_t con_handle, btstack_packet_handler_t packet_handler,
                                                     ascs_client_connection_t * connection,
                                                     uint16_t * ascs_cid){

    btstack_assert(packet_handler != NULL);
    btstack_assert(connection != NULL);

    *ascs_cid = 0;
    connection->packet_handler = packet_handler;
    connection->gatt_query_can_send_now.callback = &ascs_client_run_for_connection;
    connection->state = AUDIO_STREAM_CONTROL_SERVICE_CLIENT_STATE_STATE_W4_CONNECTION;
    uint8_t i;
    for (i = 0; i < ASCS_STREAMENDPOINT_MAX_NUM; i++) {
        ascs_client_streamendpoint_reset(&connection->ascs_streamendpoints[i]);
    }

    uint8_t status = gatt_service_client_connect_primary_service_with_uuid16(con_handle,
                                                                             &ascs_client,
                                                                             &connection->basic_connection,
                                                                             ORG_BLUETOOTH_SERVICE_AUDIO_STREAM_CONTROL_SERVICE,
                                                                             connection->characteristics_storage,
                                                                             ASCS_MAX_NUM_CHARACTERISTICS);

    if (status == ERROR_CODE_SUCCESS){
        btstack_linked_list_add(&ascs_client_connections, (btstack_linked_item_t*) connection);
        *ascs_cid = connection->basic_connection.cid;
    }
    return status;
}

static uint8_t ascs_client_connection_for_parameters_ready(uint16_t ascs_cid, bool write_requested, ascs_client_connection_t ** out_connection){
    UNUSED(write_requested);

    // find connection
    ascs_client_connection_t * connection = ascs_client_get_connection_for_cid(ascs_cid);
    // set out variable
    *out_connection = connection;

    if (connection == NULL){
        return ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER;
    }
    if (connection->state != AUDIO_STREAM_CONTROL_SERVICE_CLIENT_STATE_READY){
        return ERROR_CODE_COMMAND_DISALLOWED;
    }

    return ERROR_CODE_SUCCESS;
}

uint8_t audio_stream_control_service_client_read_streamendpoint(uint16_t ascs_cid, uint8_t ase_id){
    ascs_client_connection_t * connection = NULL;
    uint8_t status = ascs_client_connection_for_parameters_ready(ascs_cid, false, &connection);
    if (status != ERROR_CODE_SUCCESS){
        return status;
    }
    
    ascs_streamendpoint_t * streamendpoint = ascs_client_get_streamendpoint_for_ase_id(connection, ase_id);
    if (streamendpoint == NULL){
        return ERROR_CODE_PARAMETER_OUT_OF_MANDATORY_RANGE;
    }
    
    connection->state = AUDIO_STREAM_CONTROL_SERVICE_CLIENT_STATE_W2_ASE_READ;
    connection->streamendpoints_index = ascs_client_get_streamendpoint_index_for_ase_id(connection, ase_id);
    connection->characteristic_index = 1 + connection->streamendpoints_index;
    ascs_client_request_send_gatt_query(connection, ASCS_CLIENT_CHARACTERISTIC_INDEX_ASE_CONTROL_POINT);
    return ERROR_CODE_SUCCESS;
}

uint8_t audio_stream_control_service_client_streamendpoint_configure_codec(uint16_t ascs_cid, uint8_t ase_id, const ascs_client_codec_configuration_t *codec_configuration){
    ascs_client_connection_t * connection = NULL;
    uint8_t status = ascs_client_connection_for_parameters_ready(ascs_cid, true, &connection);
    if (status != ERROR_CODE_SUCCESS){
        return status;
    }
    ascs_streamendpoint_t * streamendpoint = ascs_client_get_streamendpoint_for_ase_id(connection, ase_id);
    if (streamendpoint == NULL){
        return ERROR_CODE_PARAMETER_OUT_OF_MANDATORY_RANGE;
    }
    
    if (codec_configuration == NULL){
        return ERROR_CODE_PARAMETER_OUT_OF_MANDATORY_RANGE;
    }

    connection->state = AUDIO_STREAM_CONTROL_SERVICE_CLIENT_STATE_W2_ASE_WRITE_WITHOUT_RESPONSE;
    connection->streamendpoints_index = ascs_client_get_streamendpoint_index_for_ase_id(connection, ase_id);
    connection->characteristic_index = 1 + connection->streamendpoints_index;
    connection->command_opcode = ASCS_OPCODE_CONFIG_CODEC;
    connection->codec_configuration = codec_configuration;
    return ascs_client_request_write_without_response(connection, ASCS_CLIENT_CHARACTERISTIC_INDEX_ASE_CONTROL_POINT);
}

/**
 * @brief Configure QoS.
 * @param con_handle
 * @param ase_id
 * @param qos_configuration
 */
uint8_t audio_stream_control_service_client_streamendpoint_configure_qos(uint16_t ascs_cid, uint8_t ase_id, const ascs_qos_configuration_t *qos_configuration){
    ascs_client_connection_t * connection = NULL;
    uint8_t status = ascs_client_connection_for_parameters_ready(ascs_cid, true, &connection);
    if (status != ERROR_CODE_SUCCESS){
        return status;
    }
    ascs_streamendpoint_t * streamendpoint = ascs_client_get_streamendpoint_for_ase_id(connection, ase_id);
    if (streamendpoint == NULL){
        return ERROR_CODE_PARAMETER_OUT_OF_MANDATORY_RANGE;
    }
    
    if (qos_configuration == NULL){
        return ERROR_CODE_PARAMETER_OUT_OF_MANDATORY_RANGE;
    }

    connection->state = AUDIO_STREAM_CONTROL_SERVICE_CLIENT_STATE_W2_ASE_WRITE_WITHOUT_RESPONSE;
    connection->streamendpoints_index = ascs_client_get_streamendpoint_index_for_ase_id(connection, ase_id);
    connection->characteristic_index = 1 + connection->streamendpoints_index;
    connection->command_opcode = ASCS_OPCODE_CONFIG_QOS;
    connection->qos_configuration = qos_configuration;
    ascs_client_request_write_without_response(connection, ASCS_CLIENT_CHARACTERISTIC_INDEX_ASE_CONTROL_POINT);
    return ERROR_CODE_SUCCESS;
}

/**
 * @brief Update Metadata.
 * @param con_handle
 * @param ase_id
 * @param metadata_configuration
 */
uint8_t audio_stream_control_service_client_streamendpoint_metadata_update(uint16_t ascs_cid, uint8_t ase_id, const le_audio_metadata_t *metadata){
    ascs_client_connection_t * connection = NULL;
    uint8_t status = ascs_client_connection_for_parameters_ready(ascs_cid, true, &connection);
    if (status != ERROR_CODE_SUCCESS){
        return status;
    }
    ascs_streamendpoint_t * streamendpoint = ascs_client_get_streamendpoint_for_ase_id(connection, ase_id);
    if (streamendpoint == NULL){
        return ERROR_CODE_PARAMETER_OUT_OF_MANDATORY_RANGE;
    }
    
    if (metadata == NULL){
        return ERROR_CODE_PARAMETER_OUT_OF_MANDATORY_RANGE;
    }

    connection->state = AUDIO_STREAM_CONTROL_SERVICE_CLIENT_STATE_W2_ASE_WRITE_WITHOUT_RESPONSE;
    connection->streamendpoints_index = ascs_client_get_streamendpoint_index_for_ase_id(connection, ase_id);
    connection->characteristic_index = 1 + connection->streamendpoints_index;
    connection->command_opcode = ASCS_OPCODE_UPDATE_METADATA;
    connection->metadata = metadata;

    ascs_client_request_write_without_response(connection, ASCS_CLIENT_CHARACTERISTIC_INDEX_ASE_CONTROL_POINT);
    return ERROR_CODE_SUCCESS;
}

/**
 * @brief Enable streamendpoint.
 * @param con_handle
 * @param ase_id
 */
uint8_t audio_stream_control_service_client_streamendpoint_enable(uint16_t ascs_cid, uint8_t ase_id, const le_audio_metadata_t *metadata){
    ascs_client_connection_t * connection = NULL;
    uint8_t status = ascs_client_connection_for_parameters_ready(ascs_cid, true, &connection);
    if (status != ERROR_CODE_SUCCESS){
        return status;
    }
    ascs_streamendpoint_t * streamendpoint = ascs_client_get_streamendpoint_for_ase_id(connection, ase_id);
    if (streamendpoint == NULL){
        return ERROR_CODE_PARAMETER_OUT_OF_MANDATORY_RANGE;
    }
    
    connection->state = AUDIO_STREAM_CONTROL_SERVICE_CLIENT_STATE_W2_ASE_WRITE_WITHOUT_RESPONSE;
    connection->streamendpoints_index = ascs_client_get_streamendpoint_index_for_ase_id(connection, ase_id);
    connection->characteristic_index = 1 + connection->streamendpoints_index;
    connection->command_opcode = ASCS_OPCODE_ENABLE;
    connection->metadata = metadata;

    ascs_client_request_write_without_response(connection, ASCS_CLIENT_CHARACTERISTIC_INDEX_ASE_CONTROL_POINT);
    return ERROR_CODE_SUCCESS;
}

/**
 * @brief Start stream.
 * @param con_handle
 * @param ase_id
 */
uint8_t audio_stream_control_service_client_streamendpoint_receiver_start_ready(uint16_t ascs_cid, uint8_t ase_id){
    ascs_client_connection_t * connection = NULL;
    uint8_t status = ascs_client_connection_for_parameters_ready(ascs_cid, true, &connection);
    if (status != ERROR_CODE_SUCCESS){
        return status;
    }
    ascs_streamendpoint_t * streamendpoint = ascs_client_get_streamendpoint_for_ase_id(connection, ase_id);
    if (streamendpoint == NULL){
        return ERROR_CODE_PARAMETER_OUT_OF_MANDATORY_RANGE;
    }
    
    connection->state = AUDIO_STREAM_CONTROL_SERVICE_CLIENT_STATE_W2_ASE_WRITE_WITHOUT_RESPONSE;
    connection->streamendpoints_index = ascs_client_get_streamendpoint_index_for_ase_id(connection, ase_id);
    connection->characteristic_index = 1 + connection->streamendpoints_index;
    connection->command_opcode = ASCS_OPCODE_RECEIVER_START_READY;

    ascs_client_request_write_without_response(connection, ASCS_CLIENT_CHARACTERISTIC_INDEX_ASE_CONTROL_POINT);
    return ERROR_CODE_SUCCESS;
}

/**
 * @brief Stop stream.
 * @param con_handle
 * @param ase_id
 */
uint8_t audio_stream_control_service_client_streamendpoint_receiver_stop_ready(uint16_t ascs_cid, uint8_t ase_id){
    ascs_client_connection_t * connection = NULL;
    uint8_t status = ascs_client_connection_for_parameters_ready(ascs_cid, true, &connection);
    if (status != ERROR_CODE_SUCCESS){
        return status;
    }
    ascs_streamendpoint_t * streamendpoint = ascs_client_get_streamendpoint_for_ase_id(connection, ase_id);
    if (streamendpoint == NULL){
        return ERROR_CODE_PARAMETER_OUT_OF_MANDATORY_RANGE;
    }
    
    connection->state = AUDIO_STREAM_CONTROL_SERVICE_CLIENT_STATE_W2_ASE_WRITE_WITHOUT_RESPONSE;
    connection->streamendpoints_index = ascs_client_get_streamendpoint_index_for_ase_id(connection, ase_id);
    connection->characteristic_index = 1 + connection->streamendpoints_index;
    connection->command_opcode = ASCS_OPCODE_RECEIVER_STOP_READY;

    ascs_client_request_write_without_response(connection, ASCS_CLIENT_CHARACTERISTIC_INDEX_ASE_CONTROL_POINT);
    return ERROR_CODE_SUCCESS;
}

/**
 * @brief Release stream.
 * @param con_handle
 * @param ase_id
 * @param caching
 */
uint8_t audio_stream_control_service_client_streamendpoint_release(uint16_t ascs_cid, uint8_t ase_id, bool caching){
    UNUSED(caching);

    ascs_client_connection_t * connection = NULL;
    uint8_t status = ascs_client_connection_for_parameters_ready(ascs_cid, true, &connection);
    if (status != ERROR_CODE_SUCCESS){
        return status;
    }
    ascs_streamendpoint_t * streamendpoint = ascs_client_get_streamendpoint_for_ase_id(connection, ase_id);
    if (streamendpoint == NULL){
        return ERROR_CODE_PARAMETER_OUT_OF_MANDATORY_RANGE;
    }
    
    connection->state = AUDIO_STREAM_CONTROL_SERVICE_CLIENT_STATE_W2_ASE_WRITE_WITHOUT_RESPONSE;
    connection->streamendpoints_index = ascs_client_get_streamendpoint_index_for_ase_id(connection, ase_id);
    connection->characteristic_index = 1 + connection->streamendpoints_index;
    connection->command_opcode = ASCS_OPCODE_RELEASE;

    ascs_client_request_write_without_response(connection, ASCS_CLIENT_CHARACTERISTIC_INDEX_ASE_CONTROL_POINT);
    return ERROR_CODE_SUCCESS;
}

/**
 * @brief Disable streamendpoint.
 * @param con_handle
 * @param ase_id
 */
uint8_t audio_stream_control_service_client_streamendpoint_disable(uint16_t ascs_cid, uint8_t ase_id){
    ascs_client_connection_t * connection = NULL;
    uint8_t status = ascs_client_connection_for_parameters_ready(ascs_cid, true, &connection);
    if (status != ERROR_CODE_SUCCESS){
        return status;
    }
    ascs_streamendpoint_t * streamendpoint = ascs_client_get_streamendpoint_for_ase_id(connection, ase_id);
    if (streamendpoint == NULL){
        return ERROR_CODE_PARAMETER_OUT_OF_MANDATORY_RANGE;
    }
    
    connection->state = AUDIO_STREAM_CONTROL_SERVICE_CLIENT_STATE_W2_ASE_WRITE_WITHOUT_RESPONSE;
    connection->streamendpoints_index = ascs_client_get_streamendpoint_index_for_ase_id(connection, ase_id);
    connection->characteristic_index = 1 + connection->streamendpoints_index;
    connection->command_opcode = ASCS_OPCODE_DISABLE;
    ascs_client_request_write_without_response(connection, ASCS_CLIENT_CHARACTERISTIC_INDEX_ASE_CONTROL_POINT);
    return ERROR_CODE_SUCCESS;
}

/**
 * @brief Release streamendpoint.
 * @param con_handle
 * @param ase_id
 */
uint8_t audio_stream_control_service_client_streamendpoint_released(uint16_t ascs_cid, uint8_t ase_id){
    ascs_client_connection_t * connection = NULL;
    uint8_t status = ascs_client_connection_for_parameters_ready(ascs_cid, true, &connection);
    if (status != ERROR_CODE_SUCCESS){
        return status;
    }
    ascs_streamendpoint_t * streamendpoint = ascs_client_get_streamendpoint_for_ase_id(connection, ase_id);
    if (streamendpoint == NULL){
        return ERROR_CODE_PARAMETER_OUT_OF_MANDATORY_RANGE;
    }
    
    connection->state = AUDIO_STREAM_CONTROL_SERVICE_CLIENT_STATE_W2_ASE_WRITE_WITHOUT_RESPONSE;
    connection->streamendpoints_index = ascs_client_get_streamendpoint_index_for_ase_id(connection, ase_id);
    connection->characteristic_index = 1 + connection->streamendpoints_index;
    connection->command_opcode = ASCS_OPCODE_RELEASED;
    ascs_client_request_write_without_response(connection, ASCS_CLIENT_CHARACTERISTIC_INDEX_ASE_CONTROL_POINT);
    return ERROR_CODE_SUCCESS;
}

static void ascs_client_replace_subevent_id_and_emit(btstack_packet_handler_t callback, uint8_t * packet, uint16_t size, uint8_t subevent_id){
    btstack_assert(callback != NULL);
    // execute callback
    packet[2] = subevent_id;
    (*callback)(HCI_EVENT_PACKET, 0, packet, size);
}

static void ascs_client_packet_handler_internal(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    UNUSED(channel);
    UNUSED(size);

    if (packet_type != HCI_EVENT_PACKET) return;
    ascs_client_connection_t * connection;
    uint16_t connection_id;
    uint8_t status;
    uint16_t value_handle;
    uint16_t value_length;
    const uint8_t  * value;

    switch(hci_event_packet_get_type(packet)){
        case HCI_EVENT_GATTSERVICE_META:
            switch (hci_event_gattservice_meta_get_subevent_code(packet)){
                case GATTSERVICE_SUBEVENT_CLIENT_CONNECTED:
                    connection_id = gattservice_subevent_client_connected_get_cid(packet);
                    connection = ascs_client_get_connection_for_cid(connection_id);
                    btstack_assert(connection != NULL);

                    status = gattservice_subevent_client_connected_get_status(packet);

                    if (status == ERROR_CODE_SUCCESS){
                        connection->streamendpoints_index = 0;
                        connection->characteristic_index = 1 + connection->streamendpoints_index;

#ifdef ENABLE_TESTING_SUPPORT
                        gatt_service_client_dump_characteristic_value_handles(&connection->basic_connection,
                                                                              ascs_characteristic_names);
#endif

                        if (connection->characteristic_index < (ASCS_MAX_NUM_CHARACTERISTICS - 1)){
                            int i;
                            for (i = connection->characteristic_index + 1; i < (ASCS_MAX_NUM_CHARACTERISTICS - 1); i++){
                                if (connection->characteristics_storage[i].value_handle == 0){
                                    continue;
                                }
                                connection->characteristic_index = i;
                                connection->streamendpoints_index = i - 1;
                                connection->state = AUDIO_STREAM_CONTROL_SERVICE_CLIENT_STATE_W2_ASE_ID_READ;
                                ascs_client_request_send_gatt_query(connection, connection->characteristic_index);
                                return;
                            }
                        }

                        connection->state = AUDIO_STREAM_CONTROL_SERVICE_CLIENT_STATE_READY;
                        ascs_client_emit_connection_established(connection, ERROR_CODE_SUCCESS);

                    } else {
                        connection->state = AUDIO_STREAM_CONTROL_SERVICE_CLIENT_STATE_IDLE;
                        ascs_client_emit_connection_established(connection, status);
                        ascs_client_finalize_connection(connection);
                    }
                    break;

                case GATTSERVICE_SUBEVENT_CLIENT_DISCONNECTED:
                    connection_id = gattservice_subevent_client_disconnected_get_cid(packet);
                    connection = ascs_client_get_connection_for_cid(connection_id);
                    btstack_assert(connection != NULL);
                    ascs_client_finalize_connection(connection);
                    ascs_client_replace_subevent_id_and_emit(connection->packet_handler, packet, size, LEAUDIO_SUBEVENT_ASCS_CLIENT_DISCONNECTED);
                    break;

                default:
                    break;
            }
            break;
        case GATT_EVENT_NOTIFICATION:
            connection_id = gatt_event_notification_get_connection_id(packet);
            connection = ascs_client_get_connection_for_cid(connection_id);
            btstack_assert(connection != NULL);
            value_handle =  gatt_event_notification_get_value_handle(packet);
            value_length =  gatt_event_notification_get_value_length(packet);
            value        =  gatt_event_notification_get_value(packet);

            uint16_t  index = gatt_service_client_characteristic_index_for_value_handle(&connection->basic_connection, value_handle);
            if (index == ASCS_CLIENT_CHARACTERISTIC_INDEX_ASE_CONTROL_POINT){
                ascs_client_emit_gatt_server_control_point_notification(connection, value, value_length);
            } else {
                ascs_streamendpoint_t * streamendpoint = ascs_client_get_streamendpoint_for_value_handle(connection, value_handle);
                if (streamendpoint == NULL){
                    return;
                }
                ascs_client_emit_gatt_server_streamendpoint_notification(connection, streamendpoint, value, value_length);
            }
            break;

        default:
            break;
    }
}

void audio_stream_control_service_client_init(void){
    ascs_client_value_buffer_used = false;
    gatt_service_client_register_client_with_uuid16s(&ascs_client, &ascs_client_packet_handler_internal, ascs_uuid16s,  sizeof(ascs_uuid16s)/sizeof(uint16_t) );
}


uint8_t audio_stream_control_service_client_get_ase_id(uint16_t ascs_cid, uint8_t ase_index){
    ascs_client_connection_t * connection = ascs_client_get_connection_for_cid(ascs_cid);
    if (connection == NULL){
        return ASCS_ASE_ID_INVALID;
    }

    if (ase_index >= ASCS_SOURCE_ENDPOINT_MAX_NUM){
        return ASCS_ASE_ID_INVALID;
    }
    return connection->ascs_streamendpoints[ase_index].ase_id;
}

void audio_stream_control_service_client_deinit(void){
    ascs_client_value_buffer_used = false;

    btstack_linked_list_iterator_t it;    
    btstack_linked_list_iterator_init(&it, (btstack_linked_list_t *) &ascs_client_connections);
    while (btstack_linked_list_iterator_has_next(&it)){
        ascs_client_connection_t * connection = (ascs_client_connection_t *)btstack_linked_list_iterator_next(&it);
        uint8_t i;
        for (i = 0; i < ASCS_SOURCE_ENDPOINT_MAX_NUM; i++){
            gatt_client_stop_listening_for_characteristic_value_updates(&connection->ascs_streamendpoints[i].notification_listener);
        }
        btstack_linked_list_remove(&ascs_client_connections, (btstack_linked_item_t *)connection);
    }
}

uint8_t audio_stream_control_service_client_qos_configuration_for_cig_params(ascs_qos_configuration_t * qos_config, const le_audio_cig_params_t * cig_params,
                                                                             uint8_t cid_id, le_audio_role_t role, uint32_t presentation_delay_us){

    // lookup CIS index by CIS ID
    uint8_t i;
    for (i=0;i<cig_params->num_cis;i++){
        if (cig_params->cis_params[i].cis_id == cid_id) {
            break;
        }
    }
    if (i == cig_params->num_cis){
        return ERROR_CODE_INVALID_HCI_COMMAND_PARAMETERS;
    }

    qos_config->cig_id = cig_params->cig_id;
    qos_config->cis_id = cid_id;
    qos_config->framing = cig_params->framing;
    if (role == LE_AUDIO_ROLE_SOURCE){
        qos_config->sdu_interval                = cig_params->sdu_interval_p_to_c;
        qos_config->max_transport_latency_ms    = cig_params->max_transport_latency_p_to_c;
        qos_config->max_sdu                     = cig_params->cis_params[i].max_sdu_p_to_c;
        qos_config->phy                         = cig_params->cis_params[i].phy_p_to_c;
        qos_config->retransmission_number       = cig_params->cis_params[i].rtn_p_to_c;
    } else {
        qos_config->sdu_interval                = cig_params->sdu_interval_c_to_p;
        qos_config->max_transport_latency_ms    = cig_params->max_transport_latency_c_to_p;
        qos_config->max_sdu                     = cig_params->cis_params[i].max_sdu_c_to_p;
        qos_config->phy                         = cig_params->cis_params[i].phy_c_to_p;
        qos_config->retransmission_number       = cig_params->cis_params[i].rtn_c_to_p;
    }
    qos_config->presentation_delay_us = presentation_delay_us;
    return ERROR_CODE_SUCCESS;
}

le_audio_role_t audio_stream_control_service_client_get_ase_role(uint16_t ascs_cid, uint8_t ase_id){
    ascs_client_connection_t * connection = ascs_client_get_connection_for_cid(ascs_cid);
    if (connection == NULL){
        return LE_AUDIO_ROLE_INVALID;
    }
    uint8_t i;
    for (i = 0; i < ASCS_STREAMENDPOINT_MAX_NUM; i++){
        ascs_streamendpoint_t * streamendpoint = &connection->ascs_streamendpoints[i];
        if (streamendpoint->ase_id == ase_id){
            return ascs_client_get_streamendpoint_role(i);
        }
    }
    return LE_AUDIO_ROLE_INVALID;
}