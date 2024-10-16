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

#define BTSTACK_FILE__ "gaming_audio_service_client.c"

#ifdef ENABLE_TESTING_SUPPORT
#include <stdio.h>
#endif

#include <stdint.h>
#include <string.h>

#include "le-audio/gatt-service/gaming_audio_service_client.h"

#include "bluetooth_gatt.h"
#include "btstack_debug.h"
#include "btstack_event.h"
#include "hci_event_builder.h"

static gatt_service_client_t gmas_client;
static btstack_linked_list_t gmas_connections;

static void gmas_client_packet_handler_internal(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size);
static void gmas_client_handle_gatt_client_event(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size);
static void gmas_client_run_for_connection(void * context);

// list of uuids
static const uint16_t gmas_uuid16s[GAMING_AUDIO_SERVICE_NUM_CHARACTERISTICS] = {
    ORG_BLUETOOTH_CHARACTERISTIC_GMAP_ROLE,
    ORG_BLUETOOTH_CHARACTERISTIC_UGG_FEATURES,
    ORG_BLUETOOTH_CHARACTERISTIC_UGT_FEATURES,
    ORG_BLUETOOTH_CHARACTERISTIC_BGS_FEATURES,
    ORG_BLUETOOTH_CHARACTERISTIC_BGR_FEATURES
};

typedef enum {
    GMAS_CLIENT_CHARACTERISTIC_INDEX_GMAP_ROLE = 0,
    GMAS_CLIENT_CHARACTERISTIC_INDEX_UGG_FEATURES,
    GMAS_CLIENT_CHARACTERISTIC_INDEX_UGT_FEATURES,
    GMAS_CLIENT_CHARACTERISTIC_INDEX_BGS_FEATURES,
    GMAS_CLIENT_CHARACTERISTIC_INDEX_BGR_FEATURES,
    GMAS_CLIENT_CHARACTERISTIC_INDEX_RFU
} gmas_client_characteristic_index_t;

#ifdef ENABLE_TESTING_SUPPORT
static const char * gmas_characteristic_names[] = {
    "GMAP_ROLE",
    "UGG_FEATURES",
    "UGT_FEATURES",
    "BGS_FEATURES",
    "BGR_FEATURES",
    "RFU"
};
#endif

static gmas_client_connection_t * gmas_client_get_connection_for_cid(uint16_t connection_cid){
    btstack_linked_list_iterator_t it;
    btstack_linked_list_iterator_init(&it,  &gmas_connections);
    while (btstack_linked_list_iterator_has_next(&it)){
        gmas_client_connection_t * connection = (gmas_client_connection_t *)btstack_linked_list_iterator_next(&it);
        if (gatt_service_client_get_connection_id(&connection->basic_connection) == connection_cid) {
            return connection;
        }
    }
    return NULL;
}

static void gmas_client_emit_information_event(gmas_client_connection_t  * connection, uint8_t att_status){
    btstack_assert(connection != NULL);

    uint8_t event[11];
    hci_event_builder_context_t context;

    hci_event_builder_init(&context, event, sizeof(event), HCI_EVENT_GATTSERVICE_META, LEAUDIO_SUBEVENT_GMAS_CLIENT_PEER_INFO);
    hci_event_builder_add_con_handle(&context, connection->basic_connection.con_handle);
    hci_event_builder_add_08(&context, att_status);

    uint8_t i;
    for (i = 0; i < GAMING_AUDIO_SERVICE_NUM_CHARACTERISTICS; i++){
        hci_event_builder_add_08(&context, connection->data[i]);
    }
    (*connection->packet_handler)(HCI_EVENT_PACKET, 0, event, hci_event_builder_get_length(&context));
}

static void gmas_client_query_done(gmas_client_connection_t * connection, uint8_t status){
    gatt_service_client_disconnect(&connection->basic_connection);
    btstack_linked_list_remove(&gmas_connections, (btstack_linked_item_t*) connection);
    gmas_client_emit_information_event(connection, status);
}

static uint16_t gmas_client_value_handle_for_index(gmas_client_connection_t * connection){
    return connection->basic_connection.characteristics[connection->characteristic_index].value_handle;
}


static uint8_t gmas_client_request_send_gatt_query(gmas_client_connection_t * connection, gmas_client_characteristic_index_t characteristic_index){
    connection->characteristic_index = characteristic_index;
    connection->gatt_query_can_send_now.context = (void *)(uintptr_t) connection->basic_connection.cid;
    uint8_t status = gatt_client_request_to_send_gatt_query(&connection->gatt_query_can_send_now, connection->basic_connection.con_handle);
    if (status != ERROR_CODE_SUCCESS){
        connection->state = GAMING_AUDIO_SERVICE_CLIENT_STATE_READY;
    } 
    return status;
}

static uint8_t gmas_client_request_read_characteristic(gmas_client_connection_t * connection, gmas_client_characteristic_index_t characteristic_index){

    uint8_t status = gatt_service_client_can_query_characteristic(&connection->basic_connection,
                                                                  (uint8_t) characteristic_index);
    if (status != ERROR_CODE_SUCCESS){
        return status;
    }
    connection->state = GAMING_AUDIO_SERVICE_CLIENT_STATE_W2_READ_CHARACTERISTIC_VALUE;
    connection->characteristic_index = characteristic_index;

    return gmas_client_request_send_gatt_query(connection, characteristic_index);
}

static void gmas_client_packet_handler_internal(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    UNUSED(channel);
    UNUSED(size);

    if (packet_type != HCI_EVENT_PACKET) return;
    gmas_client_connection_t * connection;
    uint16_t connection_id;
    uint8_t status;

    switch(hci_event_packet_get_type(packet)){
        case HCI_EVENT_GATTSERVICE_META:
            switch (hci_event_gattservice_meta_get_subevent_code(packet)){
                case GATTSERVICE_SUBEVENT_CLIENT_CONNECTED:
                    connection_id = gattservice_subevent_client_connected_get_cid(packet);
                    connection = gmas_client_get_connection_for_cid(connection_id);
                    btstack_assert(connection != NULL);

                    status = gattservice_subevent_client_connected_get_status(packet);
                    if (status == ERROR_CODE_SUCCESS){
#ifdef ENABLE_TESTING_SUPPORT
                        gatt_service_client_dump_characteristic_value_handles(&connection->basic_connection,
                                                                              gmas_characteristic_names);
                        printf("GMAS Client: connected\n");
#endif

                    
                        memset(connection->data, 0, GAMING_AUDIO_SERVICE_NUM_CHARACTERISTICS);
                        status = gmas_client_request_read_characteristic(connection, GMAS_CLIENT_CHARACTERISTIC_INDEX_GMAP_ROLE);
                    }

                    if (status != ERROR_CODE_SUCCESS){
                        gmas_client_query_done(connection, status);
                        break;
                    }
                    break;

                case GATTSERVICE_SUBEVENT_CLIENT_DISCONNECTED:
                    connection_id = gattservice_subevent_client_disconnected_get_cid(packet);
                    connection = gmas_client_get_connection_for_cid(connection_id);
                    btstack_assert(connection != NULL);
                    btstack_linked_list_remove(&gmas_connections, (btstack_linked_item_t*) connection);
                    break;

                default:
                    break;
            }
            break;

        default:
            break;
    }
}

static uint8_t gmas_client_get_next_characteristic_index_to_query(gmas_client_connection_t * connection){
    bool feature_supported = false;
    uint8_t characteristic_index = connection->characteristic_index;

    while (!feature_supported && (characteristic_index < GMAS_CLIENT_CHARACTERISTIC_INDEX_RFU)){
        characteristic_index++;
        feature_supported = connection->data[GMAS_CLIENT_CHARACTERISTIC_INDEX_GMAP_ROLE] & ( 1 << (characteristic_index - 1));
    }

    return characteristic_index;
}

static void gmas_client_handle_gatt_client_event(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    UNUSED(packet_type); 
    UNUSED(channel);
    UNUSED(size);

    uint16_t connection_id;
    gmas_client_connection_t * connection;
    uint8_t status; 
    bool query_complete;

    switch(hci_event_packet_get_type(packet)){
        case GATT_EVENT_CHARACTERISTIC_VALUE_QUERY_RESULT:
            connection_id = (uint16_t)gatt_event_characteristic_value_query_result_get_connection_id(packet);
            connection = gmas_client_get_connection_for_cid(connection_id);
            btstack_assert(connection != NULL);

            switch (connection->state){
                case GAMING_AUDIO_SERVICE_CLIENT_STATE_W4_READ_CHARACTERISTIC_VALUE_RESULT:
                    if (gatt_event_characteristic_value_query_result_get_value_length(packet) == 1){
                        connection->data[connection->characteristic_index] = *gatt_event_characteristic_value_query_result_get_value(packet);
                    }
                    break;

                default:
                    btstack_assert(false);
                    break;
            }
            break;

        case GATT_EVENT_QUERY_COMPLETE:
            connection_id = (uint16_t)gatt_event_query_complete_get_connection_id(packet);
            connection = gmas_client_get_connection_for_cid(connection_id);
            btstack_assert(connection != NULL);
            query_complete = false;
            status = gatt_event_query_complete_get_att_status(packet);
            switch (connection->state){
                case GAMING_AUDIO_SERVICE_CLIENT_STATE_W4_READ_CHARACTERISTIC_VALUE_RESULT:
                    if (status != ATT_ERROR_SUCCESS){
                        query_complete = true;
                    } else {
                        connection->characteristic_index = gmas_client_get_next_characteristic_index_to_query(connection);

                        if (connection->characteristic_index == GMAS_CLIENT_CHARACTERISTIC_INDEX_RFU){
                            query_complete = true;
                        } else {
                            status = gmas_client_request_read_characteristic(connection, (gmas_client_characteristic_index_t)connection->characteristic_index);
                            query_complete = (status != ERROR_CODE_SUCCESS);
                        }    
                    }

                    if (query_complete) {
                        gmas_client_query_done(connection, status);
                    }
                    break;

                default:
                    btstack_unreachable();
                    break;
            }
            break;

        default:
            break;
    }
}

static void gmas_client_run_for_connection(void * context){
    uint16_t connection_id = (uint16_t)(uintptr_t)context;
    gmas_client_connection_t * connection = gmas_client_get_connection_for_cid(connection_id);

    btstack_assert(connection != NULL);
    
    switch (connection->state){
        case GAMING_AUDIO_SERVICE_CLIENT_STATE_W2_READ_CHARACTERISTIC_VALUE:
            connection->state = GAMING_AUDIO_SERVICE_CLIENT_STATE_W4_READ_CHARACTERISTIC_VALUE_RESULT;

            (void) gatt_client_read_value_of_characteristic_using_value_handle_with_context(
                &gmas_client_handle_gatt_client_event, connection->basic_connection.con_handle,
                gmas_client_value_handle_for_index(connection), gmas_client.service_id, connection->basic_connection.cid);
            break;

        default:
            break;
    }
}

void gaming_audio_service_client_init(void){
    gatt_service_client_register_client(&gmas_client, &gmas_client_packet_handler_internal, gmas_uuid16s, sizeof(gmas_uuid16s)/sizeof(uint16_t) );
}

uint8_t gaming_audio_service_client_query(
    hci_con_handle_t con_handle,
    btstack_packet_handler_t packet_handler,
    gmas_client_connection_t * connection){
    
    connection->gatt_query_can_send_now.callback = &gmas_client_run_for_connection;
    connection->state = GAMING_AUDIO_SERVICE_CLIENT_STATE_W4_CONNECTED;
    connection->packet_handler = packet_handler;

    uint8_t status = gatt_service_client_connect_primary_service_with_uuid16(con_handle,
                                                                             &gmas_client, &connection->basic_connection,
                                                                             ORG_BLUETOOTH_SERVICE_GAMING_AUDIO,
                                                                             0,
                                                                             connection->characteristics_storage, GAMING_AUDIO_SERVICE_NUM_CHARACTERISTICS);

    if (status == ERROR_CODE_SUCCESS){
        btstack_linked_list_add(&gmas_connections, (btstack_linked_item_t*) connection);
    }

    return status;
}

void gaming_audio_service_client_deinit(void){
    gatt_service_client_unregister_client(&gmas_client);
}

