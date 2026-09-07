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

#define BTSTACK_FILE__ "published_audio_capabilities_service_client.c"

#include "ble/att_db.h"
#include "ble/att_server.h"
#include "bluetooth_gatt.h"
#include "btstack_debug.h"
#include "btstack_event.h"

#include "le-audio/le_audio_util.h"
#include "le-audio/gatt-service/published_audio_capabilities_service_client.h"

#ifdef ENABLE_TESTING_SUPPORT
#include <stdio.h>
#endif

static gatt_service_client_t pacs_client;
static btstack_linked_list_t pacs_connections;

static void pacs_client_handle_gatt_client_event(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size);

#if MAX_NR_PACS_SOURCE_ENDPOINT_RECORDS > 10 || MAX_NR_PACS_SINK_ENDPOINT_RECORDS > 10
#error "MAX_NR_PACS_SOURCE_ENDPOINT_RECORDS and MAX_NR_PACS_SINK_ENDPOINT_RECORDS must be <= 5. Please extend code below for larger values"
#endif

// helper macros
#define REPEAT_1(m)  m(1)
#define REPEAT_2(m)  REPEAT_1(m) m(2)
#define REPEAT_3(m)  REPEAT_2(m) m(3)
#define REPEAT_4(m)  REPEAT_3(m) m(4)
#define REPEAT_5(m)  REPEAT_4(m) m(5)
#define REPEAT_6(m)  REPEAT_5(m) m(6)
#define REPEAT_7(m)  REPEAT_6(m) m(7)
#define REPEAT_8(m)  REPEAT_7(m) m(8)
#define REPEAT_9(m)  REPEAT_8(m) m(9)
#define REPEAT_10(m) REPEAT_9(m) m(10)

#define REPEAT(n, m) REPEAT_I(n, m)
#define REPEAT_I(n, m) REPEAT_##n(m)

// list of

// list of uuids
#define MAKE_SINK_PAC_UUID(n)   ORG_BLUETOOTH_CHARACTERISTIC_SINK_PAC,
#define MAKE_SOURCE_PAC_UUID(n) ORG_BLUETOOTH_CHARACTERISTIC_SOURCE_PAC,
static const uint16_t pacs_uuid16s[] = {
    ORG_BLUETOOTH_CHARACTERISTIC_SINK_AUDIO_LOCATIONS,
    ORG_BLUETOOTH_CHARACTERISTIC_SOURCE_AUDIO_LOCATIONS,
    ORG_BLUETOOTH_CHARACTERISTIC_AVAILABLE_AUDIO_CONTEXTS,
    ORG_BLUETOOTH_CHARACTERISTIC_SUPPORTED_AUDIO_CONTEXTS,
    REPEAT(MAX_NR_PACS_CLIENT_SINK_ENDPOINT_RECORDS, MAKE_SINK_PAC_UUID)
    REPEAT(MAX_NR_PACS_CLIENT_SOURCE_ENDPOINT_RECORDS, MAKE_SOURCE_PAC_UUID)
};

#define MAKE_SINK_PAC_INDEX(n)   PACS_CLIENT_CHARACTERISTIC_INDEX_SINK_PAC_##n,
#define MAKE_SOURCE_PAC_INDEX(n) PACS_CLIENT_CHARACTERISTIC_INDEX_SOURCE_PAC_##n,
typedef enum {
    PACS_CLIENT_CHARACTERISTIC_INDEX_SINK_AUDIO_LOCATIONS = 0,
    PACS_CLIENT_CHARACTERISTIC_INDEX_SOURCE_AUDIO_LOCATIONS,
    PACS_CLIENT_CHARACTERISTIC_INDEX_AVAILABLE_AUDIO_CONTEXTS,
    PACS_CLIENT_CHARACTERISTIC_INDEX_SUPPORTED_AUDIO_CONTEXTS,
    REPEAT(MAX_NR_PACS_CLIENT_SINK_ENDPOINT_RECORDS, MAKE_SINK_PAC_INDEX)
    REPEAT(MAX_NR_PACS_CLIENT_SOURCE_ENDPOINT_RECORDS, MAKE_SOURCE_PAC_INDEX)
    PACS_CLIENT_CHARACTERISTIC_INDEX_RFU
} pacs_client_characteristic_index_t;

#ifdef ENABLE_TESTING_SUPPORT
#define MAKE_SINK_PAC_STRING(n)   "SINK_PAC",
#define MAKE_SOURCE_PAC_STRING(n) "SOURCE_PAC",
static const char * pacs_characteristic_names[] = {
    "SINK_AUDIO_LOCATIONS",
    "SOURCE_AUDIO_LOCATIONS",
    "AVAILABLE_AUDIO_CONTEXTS",
    "SUPPORTED_AUDIO_CONTEXTS",
    REPEAT(MAX_NR_PACS_CLIENT_SINK_ENDPOINT_RECORDS, MAKE_SINK_PAC_STRING)
    REPEAT(MAX_NR_PACS_CLIENT_SOURCE_ENDPOINT_RECORDS, MAKE_SOURCE_PAC_STRING)
};
#endif

#define LE_AUDIO_CODEC_CAPABILITIES_EVENT_SIZE 10

// type(1) + field_length
static uint8_t le_audio_specific_codec_capability_type_payload_length[] = {
    0, // LE_AUDIO_CODEC_CAPABILITY_TYPE_UNDEFINED
    3, // LE_AUDIO_CODEC_CAPABILITY_TYPE_SAMPLING_FREQUENCY,
    2, // LE_AUDIO_CODEC_CAPABILITY_TYPE_FRAME_DURATION
    2, // LE_AUDIO_CODEC_CAPABILITY_TYPE_SUPPORTED_AUDIO_CHANNEL_COUNTS
    5, // LE_AUDIO_CODEC_CAPABILITY_TYPE_OCTETS_PER_CODEC_FRAME
    2, // LE_AUDIO_CODEC_CAPABILITY_TYPE_CODEC_FRAME_BLOCKS_PER_SDU
    0  // LE_AUDIO_CODEC_CAPABILITY_TYPE_RFU
};

static void pacs_client_finalize_connection(pacs_client_connection_t * connection){
    btstack_linked_list_remove(&pacs_connections, (btstack_linked_item_t*) connection);
}

static pacs_client_connection_t * pacs_client_get_connection_for_cid(uint16_t cid){
    btstack_linked_list_iterator_t it;
    btstack_linked_list_iterator_init(&it,  &pacs_connections);
    while (btstack_linked_list_iterator_has_next(&it)){
        pacs_client_connection_t * connection = (pacs_client_connection_t *)btstack_linked_list_iterator_next(&it);
        if (gatt_service_client_get_connection_id(&connection->basic_connection) == cid) {
            return connection;
        }
    }
    return NULL;
}

static void pacs_client_emit_connection_established(pacs_client_connection_t * connection, uint8_t status){
    btstack_assert(connection != NULL);
    uint8_t event[8];
    int pos = 0;
    event[pos++] = HCI_EVENT_LEAUDIO_META;
    event[pos++] = sizeof(event) - 2;
    event[pos++] = LEAUDIO_SUBEVENT_PACS_CLIENT_CONNECTED;
    little_endian_store_16(event, pos, connection->basic_connection.con_handle);
    pos += 2;
    little_endian_store_16(event, pos, connection->basic_connection.cid);
    pos += 2;
    event[pos++] = status;
    (*connection->packet_handler)(HCI_EVENT_PACKET, 0, event, pos);
}

static void pacs_client_connected(pacs_client_connection_t * connection, uint8_t status) {
    if (status == ERROR_CODE_SUCCESS){
        connection->state = PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_READY;
        pacs_client_emit_connection_established(connection, status);
    } else {
        connection->state = PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_IDLE;
        pacs_client_emit_connection_established(connection, status);
        pacs_client_finalize_connection(connection);
    }
}

static void pacs_client_emit_operation_done(pacs_client_connection_t * connection, uint8_t status){
    btstack_assert(connection != NULL);

    uint8_t event[6];
    uint16_t pos = 0;
    event[pos++] = HCI_EVENT_LEAUDIO_META;
    event[pos++] = sizeof(event) - 2;
    event[pos++] = LEAUDIO_SUBEVENT_PACS_CLIENT_OPERATION_DONE;
    little_endian_store_16(event, pos, connection->basic_connection.cid);
    pos += 2;
    event[pos++] = status;
    (*connection->packet_handler)(HCI_EVENT_PACKET, 0, event, sizeof(event));
}

static void pacs_client_emit_audio_locations(pacs_client_connection_t * connection, uint8_t status, le_audio_role_t role, const uint8_t * value, uint8_t value_len){
    btstack_assert(connection != NULL);

    uint8_t  event[11];
    memset(event, 0, sizeof(event));
    uint16_t pos = 0;
    event[pos++] = HCI_EVENT_LEAUDIO_META;
    event[pos++] = sizeof(event) - 2;
    event[pos++] = LEAUDIO_SUBEVENT_PACS_CLIENT_AUDIO_LOCATIONS;
    little_endian_store_16(event, pos, connection->basic_connection.cid);
    pos += 2;
    event[pos++] = status;
    event[pos++] = (uint8_t)role;
    memcpy(&event[pos], value, value_len);
    (*connection->packet_handler)(HCI_EVENT_PACKET, 0, event, sizeof(event));
}

static void pacs_client_handle_audio_locations(pacs_client_connection_t * connection, le_audio_role_t role, const uint8_t * value, uint8_t value_len){
    uint8_t status = ERROR_CODE_SUCCESS;
    uint8_t bytes_to_copy = value_len;
    
    if (bytes_to_copy != 4){
        bytes_to_copy = 0;
        status = ERROR_CODE_UNSUPPORTED_FEATURE_OR_PARAMETER_VALUE;
    } 
    pacs_client_emit_audio_locations(connection, status, role, value, bytes_to_copy);
}

static void pacs_client_emit_audio_contexts(pacs_client_connection_t * connection, uint8_t subevent, uint8_t status, const uint8_t * value, uint8_t value_len){
    btstack_assert(connection != NULL);

    uint8_t event[10];
    memset(event, 0, sizeof(event));
    uint16_t pos = 0;
    event[pos++] = HCI_EVENT_LEAUDIO_META;
    event[pos++] = sizeof(event) - 2;
    event[pos++] = subevent;
    little_endian_store_16(event, pos, connection->basic_connection.cid);
    pos += 2;
    event[pos++] = status;
    memcpy(&event[pos], value, value_len);
    (*connection->packet_handler)(HCI_EVENT_PACKET, 0, event, sizeof(event));
}

static void pacs_client_handle_audio_contexts(pacs_client_connection_t * connection, uint8_t subevent, const uint8_t * value, uint8_t value_len){
    uint8_t status = ERROR_CODE_SUCCESS;
    uint8_t bytes_to_copy = value_len;
    
    if (bytes_to_copy != 4){
        bytes_to_copy = 0;
        status = ERROR_CODE_UNSUPPORTED_FEATURE_OR_PARAMETER_VALUE;
    } 
    pacs_client_emit_audio_contexts(connection, subevent, status, value, bytes_to_copy);
}


static uint16_t le_audio_codec_capabilities_parse_tlv(const uint8_t * buffer, uint8_t buffer_size, pacs_codec_capability_t * codec_capability){

    // reset capabilities
    memset(codec_capability, 0, sizeof(pacs_codec_capability_t));

    // parse config to get sampling frequency and frame duration
    uint8_t pos = 0;

    uint16_t remaining_bytes = buffer_size;
    codec_capability->codec_capability_mask = 0;
    
    while (remaining_bytes > 1) {

        // check invariant
        btstack_assert(remaining_bytes == (buffer_size-pos));

        uint8_t item_length = buffer[pos++];
        remaining_bytes--;

        if ((item_length == 0u) || (item_length > remaining_bytes)){
            return (pos - 1);
        }
        uint8_t value_length = item_length - 1;

        le_audio_codec_capability_type_t codec_capability_type = (le_audio_codec_capability_type_t)buffer[pos++];
        remaining_bytes--;

        // skip over unknown types
        if ((codec_capability_type == LE_AUDIO_CODEC_CAPABILITY_TYPE_UNDEFINED) || (codec_capability_type >= LE_AUDIO_CODEC_CAPABILITY_TYPE_RFU)){
            pos += value_length;
            remaining_bytes -= value_length;
            continue;
        }

        // skip types with invalid length
        if (item_length != le_audio_specific_codec_capability_type_payload_length[(uint8_t)codec_capability_type]){
            pos += value_length;
            remaining_bytes -= value_length;
            continue;
        }

        codec_capability->codec_capability_mask |= (1 << codec_capability_type);
        switch (codec_capability_type){
            case LE_AUDIO_CODEC_CAPABILITY_TYPE_SAMPLING_FREQUENCY:
                codec_capability->sampling_frequency_mask = little_endian_read_16(buffer, pos);
                break;
            case LE_AUDIO_CODEC_CAPABILITY_TYPE_FRAME_DURATION:
                codec_capability->supported_frame_durations_mask = buffer[pos];
                break;
            case LE_AUDIO_CODEC_CAPABILITY_TYPE_SUPPORTED_AUDIO_CHANNEL_COUNTS:
                codec_capability->supported_audio_channel_counts_mask = buffer[pos];
                break;
            case LE_AUDIO_CODEC_CAPABILITY_TYPE_OCTETS_PER_CODEC_FRAME:
                codec_capability->octets_per_frame_min_num = little_endian_read_16(buffer, pos);
                codec_capability->octets_per_frame_max_num = little_endian_read_16(buffer, pos + 2);
                break;
            case LE_AUDIO_CODEC_CAPABILITY_TYPE_CODEC_FRAME_BLOCKS_PER_SDU:
                codec_capability->frame_blocks_per_sdu_max_num = buffer[pos];
                break;
            default:
                btstack_assert(false);
                break;
        }
        pos             += value_length;
        remaining_bytes -= value_length;
    }
    return pos;
}

static uint16_t le_audio_codec_capabilities_copy_to_event_buffer(pacs_codec_capability_t * codec_capability, uint8_t * event, uint16_t event_size){
    if (event_size < LE_AUDIO_CODEC_CAPABILITIES_EVENT_SIZE){
        return 0;
    }

    uint8_t pos = 0;
    event[pos++] = codec_capability->codec_capability_mask;
    
    little_endian_store_16(event, pos, codec_capability->sampling_frequency_mask);
    pos += 2;
    
    event[pos++] = codec_capability->supported_frame_durations_mask;
    event[pos++] = codec_capability->supported_audio_channel_counts_mask;
    little_endian_store_16(event, pos, codec_capability->octets_per_frame_min_num);
    pos += 2;
    little_endian_store_16(event, pos, codec_capability->octets_per_frame_max_num);
    pos += 2;
    event[pos++] = codec_capability->frame_blocks_per_sdu_max_num; 
    return pos;
}

static void pacs_client_emit_pac_done(pacs_client_connection_t * connection, le_audio_role_t role){
    btstack_assert(connection != NULL);

    uint8_t event[6];
    event[0] = HCI_EVENT_LEAUDIO_META;
    event[1] = 4;
    event[2] = LEAUDIO_SUBEVENT_PACS_CLIENT_PACK_RECORD_DONE;
    little_endian_store_16(event, 3, connection->basic_connection.cid);
    event[5] = (uint8_t)role;
    (*connection->packet_handler)(HCI_EVENT_PACKET, 0, event, sizeof(event));
}

static void pacs_client_emit_pac(pacs_client_connection_t * connection, le_audio_role_t role, const uint8_t * value, uint16_t value_len){
    btstack_assert(connection != NULL);

    if (value_len < 8){
        return;
    }

    uint8_t event[11 + LE_AUDIO_CODEC_CAPABILITIES_EVENT_SIZE + LE_AUDIO_METADATA_SERIALIZE_MAX_SIZE];
    uint16_t event_size = sizeof(event);

    event[0] = HCI_EVENT_LEAUDIO_META;
    event[1] = sizeof(event) - 2;
    event[2] = LEAUDIO_SUBEVENT_PACS_CLIENT_PACK_RECORD;
    little_endian_store_16(event, 3, connection->basic_connection.cid);
    event[5] = (uint8_t)role;

    uint16_t value_pos = 0;
    uint8_t  pac_records_num = value[value_pos++];
    
    uint16_t event_pos;
    uint8_t  i;

    for (i = 0; i < pac_records_num; i++){
        event_pos = 6;
        if ((value_len - value_pos) < 7){
            // TODO non existing capability or metadata length field 
            return;
        }

        // Codec ID
        memcpy(&event[event_pos], &value[value_pos], 5);
        event_pos += 5;
        value_pos += 5;

        // capability length
        uint8_t capability_len = value[value_pos++];
        if ((value_len - value_pos) < capability_len){
            return;
        }
        if (capability_len > 0){
            // capability
            pacs_codec_capability_t codec_capability;
            uint16_t parsed_bytes = le_audio_codec_capabilities_parse_tlv((uint8_t *)&value[value_pos], capability_len, &codec_capability);
            if (parsed_bytes != capability_len){
                return;
            }
            value_pos += parsed_bytes;

            // size: LE_AUDIO_CODEC_CAPABILITIES_EVENT_SIZE
            uint16_t stored_bytes = le_audio_codec_capabilities_copy_to_event_buffer(&codec_capability, &event[event_pos], event_size - event_pos);
            event_pos += stored_bytes;
        }
        
        if (value_len <= value_pos){
            // TODO non existing metadata length field 
            return;
        }

        // metadata length
        uint8_t metadata_length = value[value_pos];
        if ((value_len - value_pos) < (uint16_t)(1u + metadata_length)){
            return;
        }
        if (metadata_length > 0){
            // metadata
            le_audio_metadata_t metadata;
            uint16_t parsed_bytes = le_audio_util_metadata_parse((uint8_t *) &value[value_pos], (uint16_t)(1u + metadata_length), &metadata);
            if (parsed_bytes != (uint16_t)(1u + metadata_length)){
                return;
            }
            value_pos += parsed_bytes;

            // size: LE_AUDIO_METADATA_SERIALIZE_MAX_SIZE
            uint16_t stored_bytes = le_audio_util_metadata_serialize(&metadata, &event[event_pos], event_size - event_pos);
            btstack_assert(stored_bytes != 0);
            event_pos += stored_bytes;
        } else {
            value_pos++;
        }
        
        event[1] = event_pos - 2;
        (*connection->packet_handler)(HCI_EVENT_PACKET, 0, event, event_pos);
    }
}

static uint16_t pacs_client_value_handle_for_index(pacs_client_connection_t * connection){
    return connection->basic_connection.characteristics[connection->characteristic_index].value_handle;
}

static void pacs_client_run_for_connection(void * context){
    uint16_t connection_id = (uint16_t)(uintptr_t)context;
    pacs_client_connection_t * connection = pacs_client_get_connection_for_cid(connection_id);

    btstack_assert(connection != NULL);

    uint8_t status;
    uint8_t  value[18];

    switch (connection->state){
        case PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_W2_WRITE_SERVER:
            connection->state = PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_W4_SERVER_WRITE_RESPONSE;
            reverse_bytes(connection->value, value, connection->value_len);
            status = gatt_client_write_value_of_characteristic_with_context(
                    &pacs_client_handle_gatt_client_event, connection->basic_connection.con_handle,
                    pacs_client_value_handle_for_index(connection),
                    connection->value_len, &value[0], pacs_client.service_id, connection_id);
            UNUSED(status);
            break;

        case PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_W2_READ_SERVER:
            connection->state = PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_W4_SERVER_READ_RESPONSE;
            status = gatt_client_read_value_of_characteristic_using_value_handle_with_context(
                    &pacs_client_handle_gatt_client_event, connection->basic_connection.con_handle,
                    pacs_client_value_handle_for_index(connection), pacs_client.service_id, connection_id);
            UNUSED(status);
            break;

        case PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_W2_READ_SINK_PACS:
            connection->state = PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_W4_SINK_PACS_RESPONSE;
            status = gatt_client_read_value_of_characteristic_using_value_handle_with_context(
                    &pacs_client_handle_gatt_client_event, connection->basic_connection.con_handle,
                    pacs_client_value_handle_for_index(connection), pacs_client.service_id, connection_id);
            UNUSED(status);
            break;

        case PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_W2_READ_SOURCE_PACS:
            connection->state = PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_W4_SOURCE_PACS_RESPONSE;
            status = gatt_client_read_value_of_characteristic_using_value_handle_with_context(
                    &pacs_client_handle_gatt_client_event, connection->basic_connection.con_handle,
                    pacs_client_value_handle_for_index(connection), pacs_client.service_id, connection_id);
            UNUSED(status);
            break;

        default:
            break;
    }
}

static uint8_t pacs_client_request_send_gatt_query(pacs_client_connection_t * connection, pacs_client_characteristic_index_t characteristic_index){
    connection->characteristic_index = characteristic_index;
    connection->gatt_query_can_send_now.context = (void *)(uintptr_t) connection->basic_connection.cid;
    uint8_t status = gatt_client_request_to_send_gatt_query(&connection->gatt_query_can_send_now, connection->basic_connection.con_handle);
    if (status != ERROR_CODE_SUCCESS){
        connection->state = PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_READY;
    }
    return status;
}

static bool pacs_client_lookup_next_pac_record_index(pacs_client_connection_t * connection, uint16_t uuid16){
    // get next SINK or SOURCE characteristic
    uint8_t pacs_characteristic_index = connection->characteristic_index;
    if (pacs_characteristic_index < (PACS_CLIENT_CHARACTERISTICS_MAX_COUNT - 1)){
        pacs_characteristic_index++;
    } else {
        return false;
    }

    uint8_t i;
    for (i = pacs_characteristic_index; i < PACS_CLIENT_CHARACTERISTICS_MAX_COUNT; i++){
        gatt_service_client_characteristic_t * pacs_characteristic = &connection->characteristics_storage[i];

        if ((pacs_client.characteristics_desc16[i] == uuid16) && (pacs_characteristic->value_handle != 0)){
            connection->characteristic_index = i;
            return true;
        }
    }
    return false;
}


static void pacs_client_handle_gatt_client_event(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    UNUSED(packet_type); 
    UNUSED(channel);
    UNUSED(size);

    pacs_client_connection_t * connection = NULL;
    uint16_t connection_id;
    uint8_t status;

    switch(hci_event_packet_get_type(packet)){

        case GATT_EVENT_CHARACTERISTIC_VALUE_QUERY_RESULT:
            connection_id = (uint16_t)gatt_event_characteristic_value_query_result_get_connection_id(packet);
            connection = pacs_client_get_connection_for_cid(connection_id);
            btstack_assert(connection != NULL);
            switch (connection->state){
                case PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_W4_SERVER_READ_RESPONSE:
                    switch (connection->characteristic_index) {
                        case PACS_CLIENT_CHARACTERISTIC_INDEX_SINK_AUDIO_LOCATIONS:
                            pacs_client_handle_audio_locations(connection, LE_AUDIO_ROLE_SINK,
                                                               gatt_event_characteristic_value_query_result_get_value(packet),
                                                               gatt_event_characteristic_value_query_result_get_value_length(packet));
                            break;

                        case PACS_CLIENT_CHARACTERISTIC_INDEX_SOURCE_AUDIO_LOCATIONS:
                            pacs_client_handle_audio_locations(connection, LE_AUDIO_ROLE_SOURCE,
                                                               gatt_event_characteristic_value_query_result_get_value(packet),
                                                               gatt_event_characteristic_value_query_result_get_value_length(packet));
                            break;

                        case PACS_CLIENT_CHARACTERISTIC_INDEX_AVAILABLE_AUDIO_CONTEXTS:
                            pacs_client_handle_audio_contexts(connection, LEAUDIO_SUBEVENT_PACS_CLIENT_AVAILABLE_AUDIO_CONTEXTS,
                                                              gatt_event_characteristic_value_query_result_get_value(packet),
                                                              gatt_event_characteristic_value_query_result_get_value_length(packet));
                            break;

                        case PACS_CLIENT_CHARACTERISTIC_INDEX_SUPPORTED_AUDIO_CONTEXTS:
                            pacs_client_handle_audio_contexts(connection, LEAUDIO_SUBEVENT_PACS_CLIENT_SUPPORTED_AUDIO_CONTEXTS,
                                                              gatt_event_characteristic_value_query_result_get_value(packet),
                                                              gatt_event_characteristic_value_query_result_get_value_length(packet));
                            break;

                        default:
                            break;
                    }
                    break;
                case PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_W4_SINK_PACS_RESPONSE:
                    pacs_client_emit_pac(connection, LE_AUDIO_ROLE_SINK,
                                         gatt_event_characteristic_value_query_result_get_value(packet),
                                         gatt_event_characteristic_value_query_result_get_value_length(packet));
                    break;
                case PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_W4_SOURCE_PACS_RESPONSE:
                    pacs_client_emit_pac(connection, LE_AUDIO_ROLE_SOURCE,
                                         gatt_event_characteristic_value_query_result_get_value(packet),
                                         gatt_event_characteristic_value_query_result_get_value_length(packet));
                    break;
                default:
                    break;
            }

            break;

        case GATT_EVENT_QUERY_COMPLETE:
            connection_id = (uint16_t)gatt_event_query_complete_get_connection_id(packet);
            connection = pacs_client_get_connection_for_cid(connection_id);
            btstack_assert(connection != NULL);

            switch (connection->state){
                case PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_W4_SERVER_WRITE_RESPONSE:
                case PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_W4_SERVER_READ_RESPONSE:
                    connection->state = PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_READY;
                    pacs_client_emit_operation_done(connection, gatt_event_query_complete_get_att_status(packet));
                    break;
                case PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_W4_SINK_PACS_RESPONSE:
                    if (gatt_event_query_complete_get_att_status(packet) != ATT_ERROR_SUCCESS){
                        connection->state = PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_READY;
                        pacs_client_emit_operation_done(connection, gatt_event_query_complete_get_att_status(packet));
                        break;
                    }
                    if (pacs_client_lookup_next_pac_record_index(connection, ORG_BLUETOOTH_CHARACTERISTIC_SINK_PAC)) {
                        connection->state = PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_W2_READ_SINK_PACS;
                        connection->gatt_query_can_send_now.context = (void *) (uintptr_t) connection->basic_connection.cid;
                        status = gatt_client_request_to_send_gatt_query(&connection->gatt_query_can_send_now, connection->basic_connection.con_handle);
                        if (status != ERROR_CODE_SUCCESS) {
                            connection->state = PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_READY;
                            pacs_client_emit_pac_done(connection, LE_AUDIO_ROLE_SINK);
                            pacs_client_emit_operation_done(connection, gatt_event_query_complete_get_att_status(packet));
                            break;
                        }
                    }
                    connection->state = PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_READY;
                    pacs_client_emit_pac_done(connection, LE_AUDIO_ROLE_SINK);
                    pacs_client_emit_operation_done(connection, gatt_event_query_complete_get_att_status(packet));
                    break;
                case PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_W4_SOURCE_PACS_RESPONSE:
                    if (gatt_event_query_complete_get_att_status(packet) != ATT_ERROR_SUCCESS){
                        pacs_client_emit_operation_done(connection, gatt_event_query_complete_get_att_status(packet));
                        connection->state = PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_READY;
                        break;
                    }
                    if (pacs_client_lookup_next_pac_record_index(connection, ORG_BLUETOOTH_CHARACTERISTIC_SOURCE_PAC)) {
                        connection->state = PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_W2_READ_SOURCE_PACS;
                        connection->gatt_query_can_send_now.context = (void *) (uintptr_t) connection->basic_connection.cid;
                        status = gatt_client_request_to_send_gatt_query(&connection->gatt_query_can_send_now, connection->basic_connection.con_handle);
                        if (status != ERROR_CODE_SUCCESS) {
                            connection->state = PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_READY;
                            pacs_client_emit_pac_done(connection, LE_AUDIO_ROLE_SOURCE);
                            pacs_client_emit_operation_done(connection, gatt_event_query_complete_get_att_status(packet));
                            break;
                        }
                    }
                    connection->state = PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_READY;
                    pacs_client_emit_pac_done(connection, LE_AUDIO_ROLE_SOURCE);
                    pacs_client_emit_operation_done(connection, gatt_event_query_complete_get_att_status(packet));
                    break;
                default:
                    break;
            }
            break;

        default:
            btstack_assert(false);
            break;
    }
}

static void pacs_client_replace_subevent_id_and_emit(btstack_packet_handler_t callback, uint8_t * packet, uint16_t size, uint8_t subevent_id){
    btstack_assert(callback != NULL);
    // execute callback
    packet[2] = subevent_id;
    (*callback)(HCI_EVENT_PACKET, 0, packet, size);
}

static void pacs_client_emit_notify_event(pacs_client_connection_t * connection, uint16_t value_handle, const uint8_t * data, uint16_t data_size){
    uint8_t null_data[4];
    memset(null_data, 0, sizeof(null_data));

    uint16_t characteristic_index = gatt_service_client_characteristic_index_for_value_handle(
            &connection->basic_connection, value_handle);
    uint16_t characteristic_uuid16 = gatt_service_client_characteristic_uuid16_for_index(&pacs_client, characteristic_index);

    switch (characteristic_uuid16){
        case PACS_CLIENT_CHARACTERISTIC_INDEX_SINK_AUDIO_LOCATIONS:
            pacs_client_handle_audio_locations(connection, LE_AUDIO_ROLE_SINK, data, data_size);
            break;
        case PACS_CLIENT_CHARACTERISTIC_INDEX_SOURCE_AUDIO_LOCATIONS:
            pacs_client_handle_audio_locations(connection, LE_AUDIO_ROLE_SOURCE, data, data_size);
            break;
        case PACS_CLIENT_CHARACTERISTIC_INDEX_AVAILABLE_AUDIO_CONTEXTS:
            pacs_client_handle_audio_contexts(connection, LEAUDIO_SUBEVENT_PACS_CLIENT_AVAILABLE_AUDIO_CONTEXTS, data, data_size);
            break;
        case PACS_CLIENT_CHARACTERISTIC_INDEX_SUPPORTED_AUDIO_CONTEXTS:
            pacs_client_handle_audio_contexts(connection, LEAUDIO_SUBEVENT_PACS_CLIENT_SUPPORTED_AUDIO_CONTEXTS, data, data_size);
            break;
        default:
            break;
    }
}

static void pacs_client_packet_handler_internal(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    UNUSED(channel);
    UNUSED(size);

    if (packet_type != HCI_EVENT_PACKET) return;
    pacs_client_connection_t * connection;
    uint16_t connection_id;
    uint8_t status;
    uint16_t value_handle;

    switch(hci_event_packet_get_type(packet)){
        case HCI_EVENT_GATTSERVICE_META:
            switch (hci_event_gattservice_meta_get_subevent_code(packet)){
                case GATTSERVICE_SUBEVENT_CLIENT_CONNECTED:
                    connection_id = gattservice_subevent_client_connected_get_cid(packet);
                    connection = pacs_client_get_connection_for_cid(connection_id);
                    btstack_assert(connection != NULL);

                    status = gattservice_subevent_client_connected_get_status(packet);
                    pacs_client_connected(connection, status);

#ifdef ENABLE_TESTING_SUPPORT
                    gatt_service_client_dump_characteristic_value_handles(&connection->basic_connection,
                                                                          pacs_characteristic_names);
                    printf("PACS Client connection done, status %0x02x\n", status);
#endif
                    break;

                case GATTSERVICE_SUBEVENT_CLIENT_DISCONNECTED:
                    connection_id = gattservice_subevent_client_disconnected_get_cid(packet);
                    connection = pacs_client_get_connection_for_cid(connection_id);
                    btstack_assert(connection != NULL);
                    pacs_client_finalize_connection(connection);
                    pacs_client_replace_subevent_id_and_emit(connection->packet_handler, packet, size, LEAUDIO_SUBEVENT_PACS_CLIENT_DISCONNECTED);
                    break;

                default:
                    break;
            }
            break;

        case GATT_EVENT_NOTIFICATION:
            connection_id = gatt_event_notification_get_connection_id(packet);
            connection = pacs_client_get_connection_for_cid(connection_id);
            btstack_assert(connection != NULL);
            value_handle = gatt_event_notification_get_value_handle(packet);
            pacs_client_emit_notify_event(connection, value_handle, gatt_event_notification_get_value(packet),gatt_event_notification_get_value_length(packet));
            break;
        default:
            break;
    }
}

void published_audio_capabilities_service_client_init(void){
    gatt_service_client_register_client_with_uuid16s(&pacs_client, &pacs_client_packet_handler_internal, pacs_uuid16s,  sizeof(pacs_uuid16s)/sizeof(uint16_t) );
}

static void pacs_client_add_connection(pacs_client_connection_t * connection){
    btstack_linked_list_add(&pacs_connections, (btstack_linked_item_t*) connection);
}

uint8_t published_audio_capabilities_service_client_connect(hci_con_handle_t con_handle, btstack_packet_handler_t packet_handler,
                                                            pacs_client_connection_t * connection,
                                                            uint16_t * pacs_cid){
    btstack_assert(packet_handler != NULL);
    btstack_assert(connection != NULL);
    btstack_assert(pacs_cid != NULL);

    *pacs_cid = 0;

    connection->gatt_query_can_send_now.callback = &pacs_client_run_for_connection;
    connection->state = PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_W4_CONNECTION;
    connection->packet_handler = packet_handler;

    uint8_t status = gatt_service_client_connect_primary_service_with_uuid16(con_handle,
                                                                             &pacs_client,
                                                                             &connection->basic_connection,
                                                                             ORG_BLUETOOTH_SERVICE_PUBLISHED_AUDIO_CAPABILITIES_SERVICE,
                                                                             connection->characteristics_storage,
                                                                             PACS_CLIENT_CHARACTERISTICS_MAX_COUNT);

    if (status == ERROR_CODE_SUCCESS){
        pacs_client_add_connection(connection);
        *pacs_cid = connection->basic_connection.cid;
    }
    return status;
}

static uint8_t pacs_client_set_audio_locations_operation(
    uint16_t pacs_cid, uint32_t audio_locations_mask, 
    pacs_client_characteristic_index_t index){
    
    pacs_client_connection_t * connection = pacs_client_get_connection_for_cid(pacs_cid);
    if (connection == NULL){
        return ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER;
    }
    if (connection->state != PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_READY) {
        return GATT_CLIENT_IN_WRONG_STATE;
    }

    connection->state = PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_W2_WRITE_SERVER;
    connection->value_len = 4;
    big_endian_store_32(connection->value, 0, audio_locations_mask);
    pacs_client_request_send_gatt_query(connection, index);
    return ERROR_CODE_SUCCESS;
}

uint8_t published_audio_capabilities_service_client_set_sink_audio_locations(uint16_t pacs_cid, uint32_t audio_locations_mask){
    return pacs_client_set_audio_locations_operation(
        pacs_cid, audio_locations_mask, 
        PACS_CLIENT_CHARACTERISTIC_INDEX_SINK_AUDIO_LOCATIONS);
}

uint8_t published_audio_capabilities_service_client_set_source_audio_locations(uint16_t pacs_cid, uint32_t audio_locations_mask){
    return pacs_client_set_audio_locations_operation(
        pacs_cid, audio_locations_mask, 
        PACS_CLIENT_CHARACTERISTIC_INDEX_SOURCE_AUDIO_LOCATIONS);
}


static uint8_t pacs_client_get_operation(
    uint16_t pacs_cid, 
    pacs_client_characteristic_index_t index){
    
    pacs_client_connection_t * connection = pacs_client_get_connection_for_cid(pacs_cid);
    if (connection == NULL){
        return ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER;
    }
    if (connection->state != PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_READY) {
        return GATT_CLIENT_IN_WRONG_STATE;
    }

    if (index >= PACS_CLIENT_CHARACTERISTIC_INDEX_RFU){
        return ERROR_CODE_PARAMETER_OUT_OF_MANDATORY_RANGE;
    }

    if (connection->characteristics_storage[index].value_handle == 0){
        return ERROR_CODE_UNACCEPTABLE_CONNECTION_PARAMETERS;
    }

    connection->state = PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_W2_READ_SERVER;
    pacs_client_request_send_gatt_query(connection, index);
    return ERROR_CODE_SUCCESS;
}

uint8_t published_audio_capabilities_service_client_get_sink_audio_locations(uint16_t pacs_cid){
    return pacs_client_get_operation(pacs_cid, PACS_CLIENT_CHARACTERISTIC_INDEX_SINK_AUDIO_LOCATIONS);
}

uint8_t published_audio_capabilities_service_client_get_source_audio_locations(uint16_t pacs_cid){
    return pacs_client_get_operation(pacs_cid, PACS_CLIENT_CHARACTERISTIC_INDEX_SOURCE_AUDIO_LOCATIONS);
}

uint8_t published_audio_capabilities_service_client_get_available_audio_contexts(uint16_t pacs_cid){
    return pacs_client_get_operation(pacs_cid, PACS_CLIENT_CHARACTERISTIC_INDEX_AVAILABLE_AUDIO_CONTEXTS);
}

uint8_t published_audio_capabilities_service_client_get_supported_audio_contexts(uint16_t pacs_cid){
    return pacs_client_get_operation(pacs_cid, PACS_CLIENT_CHARACTERISTIC_INDEX_SUPPORTED_AUDIO_CONTEXTS);
}

uint8_t published_audio_capabilities_service_client_get_sink_pac_records(uint16_t pacs_cid){
    pacs_client_connection_t * connection = pacs_client_get_connection_for_cid(pacs_cid);
    if (connection == NULL){
        return ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER;
    }
    if (connection->state != PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_READY) {
        return GATT_CLIENT_IN_WRONG_STATE;
    }

    uint8_t status = ERROR_CODE_PARAMETER_OUT_OF_MANDATORY_RANGE;
    if (pacs_client_lookup_next_pac_record_index(connection, ORG_BLUETOOTH_CHARACTERISTIC_SINK_PAC)) {
        connection->state = PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_W2_READ_SINK_PACS;
        connection->gatt_query_can_send_now.context = (void *) (uintptr_t) connection->basic_connection.cid;
        status = gatt_client_request_to_send_gatt_query(&connection->gatt_query_can_send_now, connection->basic_connection.con_handle);
        if (status != ERROR_CODE_SUCCESS) {
            connection->state = PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_READY;
        }
    }
    return status;
}

uint8_t published_audio_capabilities_service_client_get_source_pac_records(uint16_t pacs_cid){
    pacs_client_connection_t * connection = pacs_client_get_connection_for_cid(pacs_cid);
    if (connection == NULL){
        return ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER;
    }
    if (connection->state != PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_READY) {
        return GATT_CLIENT_IN_WRONG_STATE;
    }

    uint8_t status = ERROR_CODE_PARAMETER_OUT_OF_MANDATORY_RANGE;
    if (pacs_client_lookup_next_pac_record_index(connection, ORG_BLUETOOTH_CHARACTERISTIC_SOURCE_PAC)) {
        connection->state = PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_W2_READ_SOURCE_PACS;
        connection->gatt_query_can_send_now.context = (void *) (uintptr_t) connection->basic_connection.cid;
        status = gatt_client_request_to_send_gatt_query(&connection->gatt_query_can_send_now, connection->basic_connection.con_handle);
        if (status != ERROR_CODE_SUCCESS) {
            connection->state = PUBLISHED_AUDIO_CAPABILITIES_SERVICE_CLIENT_STATE_READY;
        }
    }
    return status;
}

uint8_t published_audio_capabilities_service_client_disconnect(pacs_client_connection_t * connection){
    btstack_assert(connection != NULL);
    if (connection->basic_connection.con_handle == HCI_CON_HANDLE_INVALID){
        return ERROR_CODE_COMMAND_DISALLOWED;
    }
    return gatt_service_client_disconnect(&connection->basic_connection);
}

void published_audio_capabilities_service_client_deinit(void){
    gatt_service_client_unregister_client(&pacs_client);
}
