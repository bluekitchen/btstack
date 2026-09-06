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

#define BTSTACK_FILE__ "coordinated_set_identification_service_client.c"

#include "ble/att_db.h"
#include "ble/att_server.h"
#include "ble/sm.h"
#include "bluetooth_gatt.h"
#include "btstack_debug.h"
#include "btstack_defines.h"
#include "btstack_event.h"
#include "btstack_util.h"
#include "btstack_crypto.h"

#include "le-audio/le_audio_util.h"
#include "le-audio/gatt-service/coordinated_set_identification_service_client.h"
#include "ad_parser.h"
#include "bluetooth_data_types.h"
#include "ble/gatt_service_client.h"

#ifdef ENABLE_TESTING_SUPPORT
#include <stdio.h>
#endif

typedef enum {
    CSIS_CHARACTERISTIC_INDEX_SIRK = 0,
    CSIS_CHARACTERISTIC_INDEX_SIZE, 
    CSIS_CHARACTERISTIC_INDEX_LOCK, 
    CSIS_CHARACTERISTIC_INDEX_RANK,
    CSIS_CHARACTERISTIC_INDEX_RFU                   
} csis_client_characteristic_index_t;

static const uint16_t csis_uuid16s[] = {
    ORG_BLUETOOTH_CHARACTERISTIC_SET_IDENTITY_RESOLVING_KEY_CHARACTERISTIC,
    ORG_BLUETOOTH_CHARACTERISTIC_SIZE_CHARACTERISTIC,
    ORG_BLUETOOTH_CHARACTERISTIC_LOCK_CHARACTERISTIC,
    ORG_BLUETOOTH_CHARACTERISTIC_RANK_CHARACTERISTIC,
};

// SIRK Calculation
static btstack_crypto_aes128_cmac_t aes128_cmac_request;
static uint8_t  s1[16];
static uint8_t   T[16];
static uint8_t  k1[16];
static const uint8_t s1_string[] = { 'S', 'I', 'R', 'K', 'e', 'n', 'c'};
static uint8_t key_ltk[16];
static bool csis_client_sirk_decryption_ongoing;


// CSIS Client
static gatt_service_client_t    csis_client;
static btstack_linked_list_t    csis_client_connections;
static btstack_packet_handler_t csis_client_event_callback;

// RSI Calculation
static bool csis_client_rsi_calculation_ongoing;
static btstack_crypto_aes128_t aes128_request;
static uint8_t csis_hash[16];
// - Single check
static uint8_t csis_sirk[16];   // single check
static uint8_t csis_rsi[6];     // single check
// - Find members
static uint16_t csis_client_find_member_epoch;
static uint8_t const * csis_client_find_member_sirk;
static uint8_t csis_client_find_member_num_entries;
static csis_client_rsi_entry_t * csis_client_find_member_entries;
static uint8_t csis_client_find_member_candidates;
static uint8_t csis_client_find_member_next_read;
static uint8_t csis_client_find_member_next_write;
static uint8_t csis_client_find_member_prand_prime[16];

static void csis_client_find_member_next_check(void);

// prototypes
static void csis_client_trigger_next_sirk_calculation(void);
static void csis_client_handle_gatt_client_event(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size);
static void csis_client_run_for_connection(void * context);

static csis_client_connection_t * csis_client_get_connection_for_cid(uint16_t cid){
    btstack_linked_list_iterator_t it;    
    btstack_linked_list_iterator_init(&it, (btstack_linked_list_t *) &csis_client_connections);
    while (btstack_linked_list_iterator_has_next(&it)){
        csis_client_connection_t * connection = (csis_client_connection_t *)btstack_linked_list_iterator_next(&it);
        if (gatt_service_client_get_connection_id(&connection->basic_connection) == cid) {
            return connection;
        }
    }
    return NULL;
}

static void csis_client_finalize_connection(csis_client_connection_t * connection){
    btstack_linked_list_remove(&csis_client_connections, (btstack_linked_item_t*) connection);
}

static uint8_t csis_client_request_to_send_gatt_query(csis_client_connection_t * connection, csis_client_characteristic_index_t characteristic_index) {
    connection->characteristic_index = characteristic_index;
    connection->gatt_query_can_send_now.context = (void *)(uintptr_t) connection->basic_connection.cid;
    connection->gatt_query_can_send_now.callback = &csis_client_run_for_connection;

    uint8_t status = gatt_client_request_to_send_gatt_query(&connection->gatt_query_can_send_now, connection->basic_connection.con_handle);

    if (status != ERROR_CODE_SUCCESS){
        connection->state = COORDINATED_SET_IDENTIFICATION_SERVICE_CLIENT_STATE_READY;
    }
    return status;
}

static void csis_client_emit_connection_established(csis_client_connection_t * connection, uint8_t status){
    btstack_assert(connection != NULL);

    uint8_t event[8];
    uint16_t pos = 0;
    event[pos++] = HCI_EVENT_LEAUDIO_META;
    event[pos++] = sizeof(event) - 2;
    event[pos++] = LEAUDIO_SUBEVENT_CSIS_CLIENT_CONNECTED;
    little_endian_store_16(event, pos, connection->basic_connection.con_handle);
    pos += 2;
    little_endian_store_16(event, pos, connection->basic_connection.cid);
    pos += 2;
    event[pos++] = status;
    (*connection->packet_handler)(HCI_EVENT_PACKET, 0, event, sizeof(event));
}

static void csis_client_emit_write_lock_complete(csis_client_connection_t * connection, uint8_t status){
    btstack_assert(connection != NULL);

    uint8_t event[7];
    uint16_t pos = 0;
    event[pos++] = HCI_EVENT_LEAUDIO_META;
    event[pos++] = sizeof(event) - 2;
    event[pos++] = LEAUDIO_SUBEVENT_CSIS_CLIENT_LOCK_WRITE_COMPLETE;
    little_endian_store_16(event, pos, connection->basic_connection.cid);
    pos += 2;
    event[pos++] = status;
    event[pos++] = connection->coordinator_lock;
    (*connection->packet_handler)(HCI_EVENT_PACKET, 0, event, sizeof(event));
}

static void csis_client_emit_read_remote_lock(csis_client_connection_t * connection, uint8_t status, uint8_t data){
    btstack_assert(connection != NULL);

    uint8_t event[7];
    uint16_t pos = 0;
    event[pos++] = HCI_EVENT_LEAUDIO_META;
    event[pos++] = sizeof(event) - 2;
    event[pos++] = LEAUDIO_SUBEVENT_CSIS_CLIENT_LOCK;
    little_endian_store_16(event, pos, connection->basic_connection.cid);
    pos += 2;
    event[pos++] = status;
    event[pos++] = data;
    (*connection->packet_handler)(HCI_EVENT_PACKET, 0, event, sizeof(event));
}

static void csis_client_emit_read_remote_coordinated_set_size(csis_client_connection_t * connection, uint8_t status, uint8_t data){
    btstack_assert(connection != NULL);

    uint8_t event[7];
    uint16_t pos = 0;
    event[pos++] = HCI_EVENT_LEAUDIO_META;
    event[pos++] = sizeof(event) - 2;
    event[pos++] = LEAUDIO_SUBEVENT_CSIS_CLIENT_COORDINATED_SET_SIZE;
    little_endian_store_16(event, pos, connection->basic_connection.cid);
    pos += 2;
    event[pos++] = status;
    event[pos++] = data;
    (*connection->packet_handler)(HCI_EVENT_PACKET, 0, event, sizeof(event));
}

static void csis_client_emit_read_remote_rank(csis_client_connection_t * connection, uint8_t status, uint8_t data){
    btstack_assert(connection != NULL);

    uint8_t event[7];
    uint16_t pos = 0;
    event[pos++] = HCI_EVENT_LEAUDIO_META;
    event[pos++] = sizeof(event) - 2;
    event[pos++] = LEAUDIO_SUBEVENT_CSIS_CLIENT_RANK;
    little_endian_store_16(event, pos, connection->basic_connection.cid);
    pos += 2;
    event[pos++] = status;
    event[pos++] = data;
    (*connection->packet_handler)(HCI_EVENT_PACKET, 0, event, sizeof(event));
}

static void csis_client_emit_read_remote_sirk(csis_client_connection_t * connection, uint8_t status, csis_sirk_type_t remote_sirk_type, const uint8_t * sirk){
    btstack_assert(connection != NULL);
    btstack_assert(sirk != NULL);

    uint8_t event[23];
    memset(event, 0, sizeof(event));

    uint16_t pos = 0;
    event[pos++] = HCI_EVENT_LEAUDIO_META;
    event[pos++] = sizeof(event) - 2;
    event[pos++] = LEAUDIO_SUBEVENT_CSIS_CLIENT_SIRK;
    little_endian_store_16(event, pos, connection->basic_connection.cid);
    pos += 2;
    event[pos++] = status;
    event[pos++] = (uint8_t)remote_sirk_type;
    reverse_128(sirk, &event[pos]);
    (*connection->packet_handler)(HCI_EVENT_PACKET, 0, event, sizeof(event));
}

static void csis_client_handle_k1(void * context){
    // decryption complete
    csis_client_sirk_decryption_ongoing = false;
    uint16_t csis_cid = (uint16_t)(uintptr_t)context;
    csis_client_connection_t * connection = csis_client_get_connection_for_cid(csis_cid);
    if (connection != NULL) {
        uint8_t decrypted_sirk[16];
        uint8_t i;
        for (i = 0; i < sizeof(k1); i++) {
            decrypted_sirk[i] = k1[i] ^ connection->remote_sirk[i];
        }
        memcpy(connection->remote_sirk, decrypted_sirk, sizeof(decrypted_sirk));
        connection->remote_sirk_state = CSIS_SIRK_CALCULATION_STATE_READY;
        csis_client_emit_read_remote_sirk(connection, ATT_ERROR_SUCCESS, CSIS_SIRK_TYPE_ENCRYPTED,
                                          connection->remote_sirk);
    }
    csis_client_trigger_next_sirk_calculation();
}

static void csis_client_handle_T(void * context){
    static const uint8_t csis_string[] = { 'c', 's', 'i', 's'};
    btstack_crypto_aes128_cmac_message(&aes128_cmac_request, T, sizeof(csis_string), csis_string,
                                       k1, csis_client_handle_k1, context);
}

static void csis_client_handle_s1(void * context){
    uint16_t csis_cid = (uint16_t)(uintptr_t)context;
    csis_client_connection_t * connection = csis_client_get_connection_for_cid(csis_cid);
    if (connection == NULL){
        csis_client_sirk_decryption_ongoing = false;
    } else {
        // get connection LTK for decryption
        sm_get_ltk(connection->basic_connection.con_handle, key_ltk);
        btstack_crypto_aes128_cmac_message(&aes128_cmac_request, s1, sizeof(key_ltk), key_ltk, T,
                                           csis_client_handle_T, (void *)(uintptr_t) connection->basic_connection.cid);
    }
}

static void csis_client_trigger_next_sirk_calculation(void){
    if (csis_client_sirk_decryption_ongoing){
        return;
    }
    btstack_linked_list_iterator_t it;
    btstack_linked_list_iterator_init(&it, (btstack_linked_list_t *) &csis_client_connections);
    while (btstack_linked_list_iterator_has_next(&it)){
        csis_client_connection_t * connection = (csis_client_connection_t *)btstack_linked_list_iterator_next(&it);
        if (connection->remote_sirk_state == CSIS_SIRK_CALCULATION_W2_START){
            connection->remote_sirk_state = CSIS_SIRK_CALCULATION_ACTIVE;
            // start calculation
            csis_client_sirk_decryption_ongoing = true;
            btstack_crypto_aes128_cmac_zero(&aes128_cmac_request, sizeof(s1_string), s1_string,
                                            s1, &csis_client_handle_s1, (void *)(uintptr_t) connection->basic_connection.cid);
            break;
        }
    }
}

static void csis_client_handle_value_query_result(csis_client_connection_t * connection, csis_client_characteristic_index_t index, uint8_t status, const uint8_t * data, uint16_t data_size){
    connection->read_value_status = status;
    connection->read_value_data = 0;
    switch (index){
        case CSIS_CHARACTERISTIC_INDEX_SIRK:
            if (status == ATT_ERROR_SUCCESS){
                if (data_size == 17){
                    // store sirk type in read_value_data field
                    connection->read_value_data = data[0];
                    reverse_128((uint8_t *)&data[1], connection->remote_sirk);
                } else {
                    connection->read_value_status = ATT_ERROR_VALUE_NOT_ALLOWED;
                }
            }
            break;
        case CSIS_CHARACTERISTIC_INDEX_SIZE:
        case CSIS_CHARACTERISTIC_INDEX_LOCK:
        case CSIS_CHARACTERISTIC_INDEX_RANK:
            if (status == ERROR_CODE_SUCCESS){
                if (data_size == 1) {
                    connection->read_value_data = data[0];
                } else {
                    connection->read_value_status = ATT_ERROR_VALUE_NOT_ALLOWED;
                }
            }
            break;
        default:
            break;
    }
}

static void csis_client_report_value_query_result(csis_client_connection_t *connection, uint8_t index) {
    switch (index){
        case CSIS_CHARACTERISTIC_INDEX_SIZE:
            csis_client_emit_read_remote_coordinated_set_size(connection, connection->read_value_status,  connection->read_value_data);
            break;
        case CSIS_CHARACTERISTIC_INDEX_LOCK:
            csis_client_emit_read_remote_lock(connection, connection->read_value_status,  connection->read_value_data);
            break;
        case CSIS_CHARACTERISTIC_INDEX_RANK:
            csis_client_emit_read_remote_rank(connection, connection->read_value_status,  connection->read_value_data);
            break;
        case CSIS_CHARACTERISTIC_INDEX_SIRK:
            switch ((csis_sirk_type_t)connection->read_value_data){
                case CSIS_SIRK_TYPE_ENCRYPTED:
                    connection->remote_sirk_state = CSIS_SIRK_CALCULATION_W2_START;
                    csis_client_trigger_next_sirk_calculation();
                    break;
                case CSIS_SIRK_TYPE_PUBLIC:
                    csis_client_emit_read_remote_sirk(connection, ATT_ERROR_SUCCESS, connection->read_value_data, connection->remote_sirk);
                    break;
                default:
                    connection->read_value_data = CSIS_SIRK_TYPE_PROHIBITED;
                    connection->read_value_status = ATT_ERROR_VALUE_NOT_ALLOWED;
                    csis_client_emit_read_remote_sirk(connection, ATT_ERROR_SUCCESS, connection->read_value_data, connection->remote_sirk);
                    break;
            }
            break;
        default:
            break;
    }
}

static void csis_client_run_for_connection(void * context) {
    uint16_t connection_id = (uint16_t)(uintptr_t)context;
    csis_client_connection_t * connection = csis_client_get_connection_for_cid(connection_id);
    btstack_assert(connection != NULL);

    uint8_t value[1];

    switch (connection->state){
        case COORDINATED_SET_IDENTIFICATION_SERVICE_CLIENT_STATE_W2_READ_CHARACTERISTIC_VALUE:
            connection->state = COORDINATED_SET_IDENTIFICATION_SERVICE_CLIENT_STATE_W4_CHARACTERISTIC_VALUE_READ;

            (void) gatt_client_read_value_of_characteristic_using_value_handle_with_context(
                &csis_client_handle_gatt_client_event, 
                connection->basic_connection.con_handle,
                connection->characteristics_storage[connection->characteristic_index].value_handle,
                csis_client.service_id, connection_id);
            break;

        case COORDINATED_SET_IDENTIFICATION_SERVICE_CLIENT_STATE_W2_WRITE_CHARACTERISTIC_VALUE:
            connection->state = COORDINATED_SET_IDENTIFICATION_SERVICE_CLIENT_STATE_W4_CHARACTERISTIC_VALUE_WRITTEN;
            value[0] = (uint8_t)connection->coordinator_lock;

            (void)gatt_client_write_value_of_characteristic_with_context(
                &csis_client_handle_gatt_client_event,
                connection->basic_connection.con_handle,
                connection->characteristics_storage[connection->characteristic_index].value_handle,
                1, value, csis_client.service_id, connection_id);
            break;

        default:
            break;
    }
}

static void csis_client_handle_query_complete(csis_client_connection_t * connection, uint8_t status){
    switch (connection->state){

        case COORDINATED_SET_IDENTIFICATION_SERVICE_CLIENT_STATE_W4_CHARACTERISTIC_VALUE_WRITTEN:
            connection->state = COORDINATED_SET_IDENTIFICATION_SERVICE_CLIENT_STATE_READY;
            csis_client_emit_write_lock_complete(connection, status);
            break;

        case COORDINATED_SET_IDENTIFICATION_SERVICE_CLIENT_STATE_W4_CHARACTERISTIC_VALUE_READ:
            connection->state = COORDINATED_SET_IDENTIFICATION_SERVICE_CLIENT_STATE_READY;
            if (status != ERROR_CODE_SUCCESS){
                // simulate failed query result
                csis_client_handle_value_query_result(connection, connection->characteristic_index, status, NULL, 0);
            }
            csis_client_report_value_query_result(connection, connection->characteristic_index);
            break;

        default:    
            break;

    }
}

static void csis_client_handle_gatt_client_event(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    UNUSED(packet_type); 
    UNUSED(channel);
    UNUSED(size);

    csis_client_connection_t * connection = NULL;
    uint16_t connection_id;

    switch(hci_event_packet_get_type(packet)){
        case GATT_EVENT_CHARACTERISTIC_VALUE_QUERY_RESULT:
            connection_id = (uint16_t)gatt_event_characteristic_value_query_result_get_connection_id(packet);
            connection = csis_client_get_connection_for_cid(connection_id);
            btstack_assert(connection != NULL);

            csis_client_handle_value_query_result(connection, connection->characteristic_index, ATT_ERROR_SUCCESS,
                                                  gatt_event_characteristic_value_query_result_get_value(packet),
                                                  gatt_event_characteristic_value_query_result_get_value_length(packet));
            break;

        case GATT_EVENT_QUERY_COMPLETE:
            connection_id = (uint16_t)gatt_event_query_complete_get_connection_id(packet);
            connection = csis_client_get_connection_for_cid(connection_id);
            btstack_assert(connection != NULL);
            csis_client_handle_query_complete(connection, gatt_event_query_complete_get_att_status(packet));
            break;

        default:
            break;
    }
}       

static void csis_client_replace_subevent_id_and_emit(btstack_packet_handler_t callback, uint8_t * packet, uint16_t size, uint8_t subevent_id){
    btstack_assert(callback != NULL);
    // execute callback
    packet[2] = subevent_id;
    (*callback)(HCI_EVENT_PACKET, 0, packet, size);
}

static void csis_client_packet_handler_internal(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    UNUSED(channel);
    UNUSED(size);

    if (packet_type != HCI_EVENT_PACKET) return;
    csis_client_connection_t * connection;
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
                    connection = csis_client_get_connection_for_cid(connection_id);
                    btstack_assert(connection != NULL);

                    status = gattservice_subevent_client_connected_get_status(packet);

                    if (status == ERROR_CODE_SUCCESS){
                        connection->state = COORDINATED_SET_IDENTIFICATION_SERVICE_CLIENT_STATE_READY;
                        csis_client_emit_connection_established(connection, status);
                    } else {
                        connection->state = COORDINATED_SET_IDENTIFICATION_SERVICE_CLIENT_STATE_IDLE;
                        csis_client_emit_connection_established(connection, status);
                        csis_client_finalize_connection(connection);
                    }
                    break;

                case GATTSERVICE_SUBEVENT_CLIENT_DISCONNECTED:
                    connection_id = gattservice_subevent_client_disconnected_get_cid(packet);
                    connection = csis_client_get_connection_for_cid(connection_id);
                    btstack_assert(connection != NULL);
                    csis_client_finalize_connection(connection);
                    csis_client_replace_subevent_id_and_emit(connection->packet_handler, packet, size, LEAUDIO_SUBEVENT_CSIS_CLIENT_DISCONNECTED);
                    break;

                default:
                    break;
            }
            break;
        case GATT_EVENT_NOTIFICATION:
            connection_id = gatt_event_notification_get_connection_id(packet);
            connection = csis_client_get_connection_for_cid(connection_id);
            btstack_assert(connection != NULL);
            value_handle =  gatt_event_notification_get_value_handle(packet);
            value_length =  gatt_event_notification_get_value_length(packet);
            value        =  gatt_event_notification_get_value(packet);

            uint16_t  index = gatt_service_client_characteristic_index_for_value_handle(&connection->basic_connection, value_handle);
            // get index for value_handle
            csis_client_handle_value_query_result(connection, index, ATT_ERROR_SUCCESS, value, value_length);
            csis_client_report_value_query_result(connection, index);
            break;

        default:
            break;
    }
}

void coordinated_set_identification_service_client_init(void){
    csis_client_rsi_calculation_ongoing = false;
    csis_client_sirk_decryption_ongoing = false;
    gatt_service_client_register_client_with_uuid16s(&csis_client, &csis_client_packet_handler_internal, csis_uuid16s, sizeof(csis_uuid16s)/sizeof(uint16_t));
}

uint8_t coordinated_set_identification_service_client_connect(
        hci_con_handle_t con_handle, btstack_packet_handler_t packet_handler,
        csis_client_connection_t * connection,
        uint16_t * csis_cid){

    btstack_assert(packet_handler != NULL);
    btstack_assert(connection != NULL);
    btstack_assert(csis_cid != NULL);

    *csis_cid = 0;
    connection->packet_handler = packet_handler;
    connection->gatt_query_can_send_now.callback = &csis_client_run_for_connection;
    connection->state = COORDINATED_SET_IDENTIFICATION_SERVICE_CLIENT_STATE_W4_CONNECTION;

    uint8_t status = gatt_service_client_connect_primary_service_with_uuid16(con_handle,
                                                                             &csis_client,
                                                                             &connection->basic_connection,
                                                                             ORG_BLUETOOTH_SERVICE_COORDINATED_SET_IDENTIFICATION_SERVICE,
                                                                             connection->characteristics_storage,
                                                                             CSIS_CHARACTERISTICS_MAX_COUNT);

    if (status == ERROR_CODE_SUCCESS){
        btstack_linked_list_add(&csis_client_connections, (btstack_linked_item_t*) connection);
        *csis_cid = connection->basic_connection.cid;
    }
    return status;
}

static uint8_t csis_client_read_characteristics_value(uint16_t csis_cid, csis_client_characteristic_index_t index){
    csis_client_connection_t * connection = csis_client_get_connection_for_cid(csis_cid);
    if (connection == NULL){
        return ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER;
    }
    if (connection->state != COORDINATED_SET_IDENTIFICATION_SERVICE_CLIENT_STATE_READY){
        return ERROR_CODE_COMMAND_DISALLOWED;
    }

    if (connection->characteristics_storage[index].value_handle == 0){
        return ERROR_CODE_UNSUPPORTED_FEATURE_OR_PARAMETER_VALUE;
    }

    connection->state = COORDINATED_SET_IDENTIFICATION_SERVICE_CLIENT_STATE_W2_READ_CHARACTERISTIC_VALUE;
    return csis_client_request_to_send_gatt_query(connection, index);
}

uint8_t coordinated_set_identification_service_client_read_sirk(uint16_t csis_cid){
    return csis_client_read_characteristics_value(csis_cid, CSIS_CHARACTERISTIC_INDEX_SIRK);
}

uint8_t coordinated_set_identification_service_client_read_coordinated_set_size(uint16_t csis_cid){
    return csis_client_read_characteristics_value(csis_cid, CSIS_CHARACTERISTIC_INDEX_SIZE);
}

uint8_t coordinated_set_identification_service_client_read_member_rank(uint16_t csis_cid){
    return csis_client_read_characteristics_value(csis_cid, CSIS_CHARACTERISTIC_INDEX_RANK);
}

uint8_t coordinated_set_identification_service_client_read_member_lock(uint16_t csis_cid){
    return csis_client_read_characteristics_value(csis_cid, CSIS_CHARACTERISTIC_INDEX_LOCK);
}

uint8_t coordinated_set_identification_service_client_write_member_lock(uint16_t csis_cid, csis_member_lock_t lock){
    csis_client_connection_t * connection = csis_client_get_connection_for_cid(csis_cid);
    if (connection == NULL){
        return ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER;
    }
    if (connection->state != COORDINATED_SET_IDENTIFICATION_SERVICE_CLIENT_STATE_READY){
        return ERROR_CODE_COMMAND_DISALLOWED;
    }
    if (connection->characteristics_storage[CSIS_CHARACTERISTIC_INDEX_LOCK].value_handle == 0){
        return ERROR_CODE_UNSUPPORTED_FEATURE_OR_PARAMETER_VALUE;
    }

    connection->state = COORDINATED_SET_IDENTIFICATION_SERVICE_CLIENT_STATE_W2_WRITE_CHARACTERISTIC_VALUE;
    connection->coordinator_lock = lock;
    return csis_client_request_to_send_gatt_query(connection, CSIS_CHARACTERISTIC_INDEX_LOCK);
}

static void csis_client_handle_csis_hash(void * arg){
    UNUSED(arg);
    btstack_assert(csis_client_event_callback != NULL);

    bool is_match = memcmp(&csis_rsi[3], &csis_hash[13], 3) == 0;
    csis_client_rsi_calculation_ongoing = false;

    uint8_t event[11];
    uint16_t pos = 0;
    event[pos++] = HCI_EVENT_LEAUDIO_META;
    event[pos++] = sizeof(event) - 2;
    event[pos++] = LEAUDIO_SUBEVENT_CSIS_CLIENT_RSI_MATCH;
    memset(&event[pos], 0, 7);
    pos += 7;
    event[pos++] = is_match ? 1u : 0u;
    
    (*csis_client_event_callback)(HCI_EVENT_PACKET, 0, event, sizeof(event));
}

uint8_t coordinated_set_identification_service_client_find_members_check_rsi(const uint8_t *rsi, const uint8_t *sirk) {
    btstack_assert(rsi != NULL);
    btstack_assert(sirk != NULL);

    if (csis_client_rsi_calculation_ongoing){
        return ERROR_CODE_COMMAND_DISALLOWED;
    }
    csis_client_rsi_calculation_ongoing = true;

    memcpy(csis_sirk, sirk, sizeof(csis_sirk));
    memcpy(csis_rsi,   rsi, sizeof(csis_rsi));
    
    uint8_t prand_prime[16];
    memset(prand_prime, 0, 16);
    memcpy(&prand_prime[13], &rsi[0], 3);

    btstack_crypto_aes128_encrypt(&aes128_request, csis_sirk, prand_prime, csis_hash, &csis_client_handle_csis_hash, NULL);
    return ERROR_CODE_SUCCESS;
}

bool coordinated_set_identification_service_client_get_adv_rsi(uint8_t const * const adv_data, uint8_t adv_len, uint8_t * const rsi){
    btstack_assert(adv_data != NULL);
    btstack_assert(rsi != NULL);
    ad_context_t context;
    for (ad_iterator_init(&context, adv_len, adv_data); ad_iterator_has_more(&context); ad_iterator_next(&context)) {
        uint8_t data_type = ad_iterator_get_data_type(&context);
        uint8_t data_len  = ad_iterator_get_data_len(&context);
        const uint8_t *data = ad_iterator_get_data(&context);
        switch (data_type) {
            case BLUETOOTH_DATA_TYPE_RESOLVABLE_SET_IDENTIFIER:
                if (data_len == 6){
                    reverse_48(data, rsi);
                    return true;
                }
                break;
            default:
                break;
        }
    }
    return false;
}

static void csis_client_find_member_handle_csis_hash(void * arg){
    // check epoch to avoid use after (implicit) free
    uint16_t epoch = (uint16_t)(uintptr_t) arg;
    if (epoch != csis_client_find_member_epoch){
        return;
    }

    bool is_match = memcmp(&csis_client_find_member_entries[csis_client_find_member_next_read].rsi[3], &csis_hash[13], 3) == 0;
    log_info("is match %u", (int) is_match);

    uint8_t event[11];
    uint16_t pos = 0;
    event[pos++] = HCI_EVENT_LEAUDIO_META;
    event[pos++] = sizeof(event) - 2;
    event[pos++] = LEAUDIO_SUBEVENT_CSIS_CLIENT_RSI_MATCH;
    event[pos++] = csis_client_find_member_entries[csis_client_find_member_next_read].addr_type;
    reverse_bd_addr(csis_client_find_member_entries[csis_client_find_member_next_read].addr, &event[pos]);
    pos += 6;
    event[pos++] = is_match ? 1u : 0u;
    (*csis_client_event_callback)(HCI_EVENT_PACKET, 0, event, sizeof(event));

    csis_client_rsi_calculation_ongoing = false;

    csis_client_find_member_candidates--;
    csis_client_find_member_next_read = (csis_client_find_member_next_read + 1) % csis_client_find_member_num_entries;

    csis_client_find_member_next_check();
}

static void csis_client_find_member_next_check(void){
    // find next candidate
    if ((csis_client_rsi_calculation_ongoing == false) && (csis_client_find_member_candidates > 0)){
        csis_client_rsi_calculation_ongoing = true;

        log_info("check %u of %u", csis_client_find_member_next_read, csis_client_find_member_candidates);

        memset(csis_client_find_member_prand_prime, 0, 16);
        memcpy(&csis_client_find_member_prand_prime[13], csis_client_find_member_entries[csis_client_find_member_next_read].rsi, 3);

        btstack_crypto_aes128_encrypt(&aes128_request, csis_client_find_member_sirk, csis_client_find_member_prand_prime, csis_hash,
                                      &csis_client_find_member_handle_csis_hash, (void *)(uintptr_t) csis_client_find_member_epoch);
    }
}

static void coordinated_set_identification_service_client_add_entry(bd_addr_t addr, bd_addr_type_t addr_type, uint8_t const * const rsi){
    csis_client_find_member_candidates++;
    csis_client_find_member_entries[csis_client_find_member_next_write].addr_type = addr_type;
    memcpy(csis_client_find_member_entries[csis_client_find_member_next_write].addr, addr, 6);
    memcpy(csis_client_find_member_entries[csis_client_find_member_next_write].rsi, rsi, 6);
    csis_client_find_member_next_write = (csis_client_find_member_next_write + 1) % csis_client_find_member_num_entries;

    csis_client_find_member_next_check();
}

uint8_t coordinated_set_identification_service_client_find_members_init(btstack_packet_handler_t packet_handler,
                                                                        csis_client_rsi_entry_t * entries,
                                                                        uint8_t num_entries,
                                                                        uint8_t const * const sirk){
    btstack_assert(packet_handler != NULL);
    btstack_assert(entries != NULL);
    btstack_assert(num_entries != 0u);
    btstack_assert(sirk != NULL);
    csis_client_event_callback = packet_handler;

    csis_client_find_member_epoch++;
    csis_client_find_member_candidates = 0;
    csis_client_find_member_entries = entries;
    csis_client_find_member_num_entries = num_entries;
    csis_client_find_member_sirk = sirk;
    csis_client_find_member_next_read = 0;
    csis_client_find_member_next_write = 0;
    // clear addr type
    uint8_t i;
    for (i=0;i<csis_client_find_member_num_entries;i++){
        csis_client_find_member_entries[i].addr_type = BD_ADDR_TYPE_UNKNOWN;
    }

    return ERROR_CODE_SUCCESS;
}

uint8_t coordinated_set_identification_service_client_find_members_check_advertisement(bd_addr_t addr, bd_addr_type_t addr_type, uint8_t const *const adv_data, uint8_t adv_len) {
    btstack_assert(adv_data != NULL);
    if (csis_client_find_member_candidates < csis_client_find_member_num_entries){
        uint8_t rsi[6];
        if (coordinated_set_identification_service_client_get_adv_rsi(adv_data, adv_len, rsi)){
            // if already in rsi list, skip
            uint8_t i;
            for (i=0; i < csis_client_find_member_num_entries; i++){
                if (csis_client_find_member_entries[i].addr_type != addr_type) continue;
                if (memcmp(csis_client_find_member_entries[i].addr, addr, 6) != 0) continue;
                return ERROR_CODE_SUCCESS;
            }
            coordinated_set_identification_service_client_add_entry(addr, addr_type, rsi);
        }
    }
    return ERROR_CODE_SUCCESS;
}

uint8_t coordinated_set_identification_service_client_find_members_check_hci_event(uint8_t const *const packet, uint16_t size) {
    btstack_assert(packet != NULL);
    if (size == 0u){
        return ERROR_CODE_INVALID_HCI_COMMAND_PARAMETERS;
    }

    bd_addr_t adv_addr;
    bd_addr_type_t adv_addr_type;
    uint8_t adv_size;
    const uint8_t *adv_data;
    switch (packet[0]) {
        case GAP_EVENT_ADVERTISING_REPORT:
            if (size < 12u){
                return ERROR_CODE_INVALID_HCI_COMMAND_PARAMETERS;
            }
            adv_size = gap_event_advertising_report_get_data_length(packet);
            if (adv_size > (size - 12u)){
                return ERROR_CODE_INVALID_HCI_COMMAND_PARAMETERS;
            }
            adv_data = gap_event_advertising_report_get_data(packet);
            gap_event_advertising_report_get_address(packet, adv_addr);
            adv_addr_type = (bd_addr_type_t) gap_event_advertising_report_get_address_type(packet);
            break;
        case GAP_EVENT_EXTENDED_ADVERTISING_REPORT:
            if (size < 26u){
                return ERROR_CODE_INVALID_HCI_COMMAND_PARAMETERS;
            }
            adv_size = gap_event_extended_advertising_report_get_data_length(packet);
            if (adv_size > (size - 26u)){
                return ERROR_CODE_INVALID_HCI_COMMAND_PARAMETERS;
            }
            adv_data = gap_event_extended_advertising_report_get_data(packet);
            gap_event_extended_advertising_report_get_address(packet, adv_addr);
            adv_addr_type = (bd_addr_type_t) (gap_event_extended_advertising_report_get_address_type(packet) & 1);
            break;
        default:
            return ERROR_CODE_SUCCESS;
    }
    return coordinated_set_identification_service_client_find_members_check_advertisement(adv_addr, adv_addr_type, adv_data, adv_size);
}

void coordinated_set_identification_service_client_deinit(void){
    csis_client_event_callback = NULL;
    csis_client_connections = NULL;
}
