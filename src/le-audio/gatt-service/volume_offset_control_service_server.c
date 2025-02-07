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

#define BTSTACK_FILE__ "volume_offset_control_service_server.c"

#include "btstack_defines.h"
#include "btstack_event.h"
#include "ble/att_db.h"
#include "ble/att_server.h"
#include "btstack_util.h"
#include "bluetooth_gatt.h"
#include "btstack_debug.h"

#include "le-audio/gatt-service/volume_offset_control_service_server.h"

#ifdef ENABLE_TESTING_SUPPORT
#include <stdio.h>
#endif

#define VOCS_TASK_SEND_VOLUME_OFFSET                        0x01
#define VOCS_TASK_SEND_AUDIO_LOCATION                       0x02
#define VOCS_TASK_SEND_AUDIO_OUTPUT_DESCRIPTION             0x04

static btstack_linked_list_t vocs_services;
static uint16_t vocs_service_id_counter = 0;


typedef enum {
    VOCS_CHARACTERISTIC_INDEX_OFFSET_STATE = 0,
    VOCS_CHARACTERISTIC_INDEX_AUDIO_LOCATION,
    VOCS_CHARACTERISTIC_INDEX_VOLUME_OFFSET_CONTROL_POINT,
    VOCS_CHARACTERISTIC_INDEX_AUDIO_OUTPUT_DESCRIPTION,
    VOCS_CHARACTERISTIC_INDEX_NUM
} vocs_characteristic_index_t;

// list of uuids
static const uint16_t vocs_uuid16s[VOLUME_OFFSET_CONTROL_SERVICE_NUM_CHARACTERISTICS] = {
    ORG_BLUETOOTH_CHARACTERISTIC_OFFSET_STATE,
    ORG_BLUETOOTH_CHARACTERISTIC_AUDIO_LOCATION,
    ORG_BLUETOOTH_CHARACTERISTIC_VOLUME_OFFSET_CONTROL_POINT,
    ORG_BLUETOOTH_CHARACTERISTIC_AUDIO_OUTPUT_DESCRIPTION
};

#ifdef ENABLE_TESTING_SUPPORT
static const char * vocs_uuid16_name[VOLUME_OFFSET_CONTROL_SERVICE_NUM_CHARACTERISTICS] = {
    "OFFSET_STATE",
    "AUDIO_LOCATION",
    "VOLUME_OFFSET_CONTROL_POINT",
    "AUDIO_OUTPUT_DESCRIPTION"
};
#endif

static vocs_server_connection_t * vocs_server_connection_for_con_handle(vocs_server_service_t * service, hci_con_handle_t con_handle){
    if (service == NULL){
        return NULL;
    }

    uint16_t i;
    for (i = 0; i < service->connections_max_num; i++){
        if (service->connections[i].con_handle == con_handle){
            return &service->connections[i];
        }
    }
    return NULL;
}


static vocs_server_connection_t * vocs_server_add_connection_for_con_handle(vocs_server_service_t * service, hci_con_handle_t con_handle){
    if (service == NULL){
        return NULL;
    }

    uint16_t i;
    for (i = 0; i < service->connections_max_num; i++){
        if (service->connections[i].con_handle == HCI_CON_HANDLE_INVALID){
            service->connections[i].con_handle = con_handle;
            service->connections[i].service = service;
            return &service->connections[i];
        }
    }
    return NULL;
}


static vocs_server_service_t * vocs_server_service_for_attribute_handle(uint16_t attribute_handle){
    btstack_linked_list_iterator_t it;
    btstack_linked_list_iterator_init(&it, &vocs_services);
    while (btstack_linked_list_iterator_has_next(&it)){
        vocs_server_service_t * item = (vocs_server_service_t*) btstack_linked_list_iterator_next(&it);
        if (attribute_handle < item->service_handler.start_handle){
            continue;
        }
        if (attribute_handle > item->service_handler.end_handle) {
            continue;
        }
        return item;
    }
    return NULL;
}

static vocs_server_service_t * vocs_server_service_for_cid(uint16_t cid){
    btstack_linked_list_iterator_t it;
    btstack_linked_list_iterator_init(&it, &vocs_services);
    while (btstack_linked_list_iterator_has_next(&it)){
        vocs_server_service_t * service = (vocs_server_service_t*) btstack_linked_list_iterator_next(&it);
        if (cid == service->service_id){
            return service;
        }
    }
    return NULL;
}

static uint16_t vocs_server_read_callback(hci_con_handle_t con_handle, uint16_t attribute_handle, uint16_t offset, uint8_t * buffer, uint16_t buffer_size){
    vocs_server_service_t * service = vocs_server_service_for_attribute_handle(attribute_handle);
    if (service == NULL){
        return 0;
    }

    vocs_server_connection_t * connection = vocs_server_connection_for_con_handle(service, con_handle);
    if (connection == NULL){
        connection = vocs_server_add_connection_for_con_handle(service, con_handle);
        if (connection == NULL){
            return 0;
        }
    }

    uint8_t index;
    uint8_t value[3];

    for (index = 0; index < (uint8_t) VOCS_CHARACTERISTIC_INDEX_NUM; index++) {
        if (attribute_handle == service->characteristics[index].client_configuration_handle){
            return att_read_callback_handle_little_endian_16(connection->configurations[index], offset, buffer, buffer_size);
        }

        if (attribute_handle != service->characteristics[index].value_handle){
            continue;
        }

        switch ((vocs_characteristic_index_t) index){
            case VOCS_CHARACTERISTIC_INDEX_OFFSET_STATE:
                little_endian_store_16(value, 0, service->volume_offset);
                value[2] = service->volume_offset_state_change_counter;
                return att_read_callback_handle_blob(value, sizeof(value), offset, buffer, buffer_size);

            case VOCS_CHARACTERISTIC_INDEX_AUDIO_LOCATION:
                return att_read_callback_handle_little_endian_32(service->audio_location, offset, buffer, buffer_size);

            case VOCS_CHARACTERISTIC_INDEX_AUDIO_OUTPUT_DESCRIPTION:
                return att_read_callback_handle_blob((uint8_t *)service->audio_output_description, (uint16_t) strlen(service->audio_output_description), offset, buffer, buffer_size);

            default:
                break;
        }
    }
    return 0;
}

static void vocs_server_update_change_counter_for_service(vocs_server_service_t * service){
    service->volume_offset_state_change_counter++;
}

static void vocs_server_can_send_now(void * context){
    vocs_server_connection_t * connection = (vocs_server_connection_t *) context;
    if (connection == NULL){
        return;
    }
    if (connection->service == NULL){
        return;
    }
    vocs_server_service_t * service = connection->service;
    
    if ((connection->scheduled_tasks & VOCS_TASK_SEND_VOLUME_OFFSET) != 0){
        connection->scheduled_tasks &= ~VOCS_TASK_SEND_VOLUME_OFFSET;
        
        uint16_t value_handle = service->characteristics[VOCS_CHARACTERISTIC_INDEX_OFFSET_STATE].value_handle;
        uint8_t  value[3];
        little_endian_store_16(value, 0, (uint16_t)service->volume_offset);
        value[2] = service->volume_offset_state_change_counter;
        att_server_notify(connection->con_handle, value_handle, &value[0], sizeof(value));

    } else if ((connection->scheduled_tasks & VOCS_TASK_SEND_AUDIO_LOCATION) != 0) {
        connection->scheduled_tasks &= ~VOCS_TASK_SEND_AUDIO_LOCATION;
        
        uint16_t value_handle = service->characteristics[VOCS_CHARACTERISTIC_INDEX_AUDIO_LOCATION].value_handle;
        uint8_t  value[4];
        little_endian_store_32(value, 0, service->audio_location);
        att_server_notify(connection->con_handle, value_handle, &value[0], sizeof(value));

    } else if ((connection->scheduled_tasks & VOCS_TASK_SEND_AUDIO_OUTPUT_DESCRIPTION) != 0) {
        connection->scheduled_tasks &= ~VOCS_TASK_SEND_AUDIO_OUTPUT_DESCRIPTION;
        
        uint16_t value_handle = service->characteristics[VOCS_CHARACTERISTIC_INDEX_AUDIO_OUTPUT_DESCRIPTION].value_handle;
        att_server_notify(connection->con_handle, value_handle, (uint8_t *)service->audio_output_description, service->audio_output_description_len);
    }

    btstack_linked_list_iterator_t it;
    btstack_linked_list_iterator_init(&it, &vocs_services);
    while (btstack_linked_list_iterator_has_next(&it)){
        vocs_server_service_t * registered_service = (vocs_server_service_t*) btstack_linked_list_iterator_next(&it);
        uint16_t i;
        for (i = 0; i < registered_service->connections_max_num; i++){
            if (registered_service->connections[i].con_handle == HCI_CON_HANDLE_INVALID){
                continue;
            }
            if (registered_service->connections[i].scheduled_tasks != 0){
                att_server_register_can_send_now_callback(&connection->scheduled_tasks_callback, connection->con_handle);
                return;
            }
        }
    }
}

static uint16_t vocs_server_get_task_for_characteristic_index(vocs_characteristic_index_t index){
    switch (index){

        case VOCS_CHARACTERISTIC_INDEX_OFFSET_STATE:
            return VOCS_TASK_SEND_VOLUME_OFFSET;
        case VOCS_CHARACTERISTIC_INDEX_AUDIO_LOCATION:
            return VOCS_TASK_SEND_AUDIO_LOCATION;
        case VOCS_CHARACTERISTIC_INDEX_AUDIO_OUTPUT_DESCRIPTION:
            return VOCS_TASK_SEND_AUDIO_OUTPUT_DESCRIPTION;
        default:
            btstack_unreachable();
            return 0;
    }
}

static void vocs_server_set_callback(vocs_server_connection_t * connection, uint8_t task){
    if (connection->con_handle == HCI_CON_HANDLE_INVALID){
        connection->scheduled_tasks &= ~task;
        return;
    }

    uint8_t scheduled_tasks = connection->scheduled_tasks;
    connection->scheduled_tasks |= task;
    if (scheduled_tasks == 0){
        connection->scheduled_tasks_callback.callback = &vocs_server_can_send_now;
        connection->scheduled_tasks_callback.context  = (void*) connection;
        att_server_register_can_send_now_callback(&connection->scheduled_tasks_callback, connection->con_handle);
    }
}

static void vocs_server_set_callback_for_service(vocs_server_service_t * service, vocs_characteristic_index_t index){
    uint8_t task = vocs_server_get_task_for_characteristic_index(index);
    uint16_t i;
    for (i = 0; i < service->connections_max_num; i++){
        if (service->connections[i].configurations[index] > 0u){
            vocs_server_set_callback(&service->connections[i], task);
        }
    }
}

static bool vocs_server_set_volume_offset(vocs_server_service_t * service, int16_t volume_offset){
    if (volume_offset < -255) return false;
    if (volume_offset > 255) return false;

    service->volume_offset = volume_offset;
    return true;
}

static bool vocs_server_set_audio_location(vocs_server_service_t * service, uint32_t audio_location){
    if (audio_location == LE_AUDIO_LOCATION_MASK_NOT_ALLOWED) return false;
    if ( (audio_location & LE_AUDIO_LOCATION_MASK_RFU) != 0) return false;

    service->audio_location = audio_location;
    return true;
}

static void vocs_server_emit_volume_offset(vocs_server_service_t * service, hci_con_handle_t con_handle){
    btstack_assert(service != NULL);
    btstack_assert(service->event_callback != NULL);
    
    uint8_t event[9];
    uint8_t pos = 0;
    event[pos++] = HCI_EVENT_LEAUDIO_META;
    event[pos++] = sizeof(event) - 2;
    event[pos++] = LEAUDIO_SUBEVENT_VOCS_SERVER_VOLUME_OFFSET;
    little_endian_store_16(event, pos, con_handle);
    pos += 2;
    little_endian_store_16(event, pos, service->service_id);
    pos += 2;
    little_endian_store_16(event, pos, service->volume_offset);
    pos += 2;
    (*service->event_callback)(HCI_EVENT_PACKET, 0, event, sizeof(event));
}

static void vocs_server_emit_audio_location(vocs_server_service_t * service, hci_con_handle_t con_handle){
    btstack_assert(service != NULL);
    btstack_assert(service->event_callback != NULL);
    
    uint8_t event[11];
    uint8_t pos = 0;
    event[pos++] = HCI_EVENT_LEAUDIO_META;
    event[pos++] = sizeof(event) - 2;
    event[pos++] = LEAUDIO_SUBEVENT_VOCS_SERVER_AUDIO_LOCATION;
    little_endian_store_16(event, pos, con_handle);
    pos += 2;
    little_endian_store_16(event, pos, service->service_id);
    pos += 2;
    little_endian_store_32(event, pos, service->audio_location);
    pos += 4;
    (*service->event_callback)(HCI_EVENT_PACKET, 0, event, sizeof(event));
}

static void vocs_server_emit_audio_output_description(vocs_server_service_t * service, hci_con_handle_t con_handle){
    btstack_assert(service != NULL);
    btstack_assert(service->event_callback != NULL);
    
    uint8_t event[8 + VOCS_MAX_AUDIO_OUTPUT_DESCRIPTION_LENGTH];
    uint8_t pos = 0;
    event[pos++] = HCI_EVENT_LEAUDIO_META;
    event[pos++] = sizeof(event) - 2;
    event[pos++] = LEAUDIO_SUBEVENT_VOCS_SERVER_AUDIO_OUTPUT_DESCRIPTION;
    little_endian_store_16(event, pos, con_handle);
    pos += 2;
    little_endian_store_16(event, pos, service->service_id);
    pos += 2;
    event[pos++] = (uint8_t)service->audio_output_description_len;
    memcpy(&event[pos], (uint8_t *)service->audio_output_description, service->audio_output_description_len + 1);
    pos += service->audio_output_description_len;
    event[pos++] = 0;
    (*service->event_callback)(HCI_EVENT_PACKET, 0, event, pos);
}


static int vocs_server_write_callback(hci_con_handle_t con_handle, uint16_t attribute_handle, uint16_t transaction_mode, uint16_t offset, uint8_t *buffer, uint16_t buffer_size){
    UNUSED(transaction_mode);
    UNUSED(offset);
    
    vocs_server_service_t * service = vocs_server_service_for_attribute_handle(attribute_handle);
    if (service == NULL){
        return 0;
    }

    vocs_server_connection_t * connection = vocs_server_connection_for_con_handle(service, con_handle);
    if (connection == NULL){
        connection = vocs_server_add_connection_for_con_handle(service, con_handle);
        if (connection == NULL){
            return 0;
        }
    }
    uint8_t index;
    for (index = 0; index < (uint8_t) VOCS_CHARACTERISTIC_INDEX_NUM; index++) {
        if (attribute_handle == service->characteristics[index].client_configuration_handle){
            connection->configurations[index] = little_endian_read_16(buffer, 0);
            return 0;
        }

        if (attribute_handle != service->characteristics[index].value_handle){
            continue;
        }

        switch ((vocs_characteristic_index_t) index){
            case VOCS_CHARACTERISTIC_INDEX_AUDIO_LOCATION:
                if (buffer_size != 4){
                    return VOCS_ERROR_CODE_OPCODE_NOT_SUPPORTED;
                }
                uint32_t audio_location = little_endian_read_32(buffer, 0);
                if (vocs_server_set_audio_location(service, audio_location)){
                    vocs_server_emit_audio_location(service, con_handle);
                    vocs_server_set_callback_for_service(service, VOCS_CHARACTERISTIC_INDEX_AUDIO_LOCATION);
                }
                break;

            case VOCS_CHARACTERISTIC_INDEX_AUDIO_OUTPUT_DESCRIPTION:
                btstack_strcpy(service->audio_output_description, service->audio_output_description_len, (char *)buffer);
                service->audio_output_description_len = (uint8_t) strlen(service->audio_output_description);
                vocs_server_emit_audio_output_description(service, con_handle);
                vocs_server_set_callback_for_service(service, VOCS_CHARACTERISTIC_INDEX_AUDIO_OUTPUT_DESCRIPTION);
                break;

            case VOCS_CHARACTERISTIC_INDEX_VOLUME_OFFSET_CONTROL_POINT: {
                if (buffer_size == 0) {
                    return VOCS_ERROR_CODE_OPCODE_NOT_SUPPORTED;
                }
                vocs_opcode_t opcode = (vocs_opcode_t) buffer[0];

                if (buffer_size == 1) {
                    return VOCS_ERROR_CODE_INVALID_CHANGE_COUNTER;
                }
                uint8_t change_counter = buffer[1];

                if (change_counter != service->volume_offset_state_change_counter) {
                    return VOCS_ERROR_CODE_INVALID_CHANGE_COUNTER;
                }

                int16_t volume_offset = (int16_t) little_endian_read_16(buffer, 2);
                switch (opcode) {
                    case VOCS_OPCODE_SET_VOLUME_OFFSET:
                        if (buffer_size != 4) {
                            return VOCS_ERROR_CODE_VALUE_OUT_OF_RANGE;
                        }

                        if (!vocs_server_set_volume_offset(service, volume_offset)) {
                            return VOCS_ERROR_CODE_VALUE_OUT_OF_RANGE;
                        }
                        vocs_server_emit_volume_offset(service, con_handle);
                        break;

                    default:
                        return VOCS_ERROR_CODE_OPCODE_NOT_SUPPORTED;
                }

                vocs_server_update_change_counter_for_service(service);
                vocs_server_set_callback_for_service(service, VOCS_TASK_SEND_VOLUME_OFFSET);
                break;
            }

            default:
                break;
        }
    }

    return 0;
}

static void vocs_server_hci_event_packet_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    UNUSED(channel);
    UNUSED(packet);
    UNUSED(size);

    if (packet_type != HCI_EVENT_PACKET){
        return;
    }
    hci_con_handle_t con_handle;
    btstack_linked_list_iterator_t it;
    vocs_server_connection_t * connection = NULL;

    switch (hci_event_packet_get_type(packet)) {
        case HCI_EVENT_DISCONNECTION_COMPLETE:
            con_handle = hci_event_disconnection_complete_get_connection_handle(packet);
            btstack_linked_list_iterator_init(&it, &vocs_services);

            while (btstack_linked_list_iterator_has_next(&it) && (connection == NULL)){
                vocs_server_service_t * service = (vocs_server_service_t*) btstack_linked_list_iterator_next(&it);
                connection = vocs_server_connection_for_con_handle(service, con_handle);
                if (connection != NULL) {
                    connection->con_handle = HCI_CON_HANDLE_INVALID;
                }
            }
            break;
        default:
            break;
    }
}


void volume_offset_control_service_server_init(void){
}

void volume_offset_control_service_server_register_service(
        vocs_server_service_t * service, btstack_packet_handler_t packet_handler,
        uint16_t connections_num, vocs_server_connection_t * connections, uint16_t * out_service_id){
    btstack_assert(packet_handler);
    btstack_assert(service != NULL);
    btstack_assert(connections != NULL);
    btstack_assert(connections_num > 0u);

    // get service handle range
    uint16_t end_handle   = 0xffff;
    uint16_t start_handle = 0;

    btstack_linked_list_iterator_t it;
    btstack_linked_list_iterator_init(&it, &vocs_services);
    while (btstack_linked_list_iterator_has_next(&it)){
        vocs_server_service_t * registered_service = (vocs_server_service_t*) btstack_linked_list_iterator_next(&it);
        if (registered_service->service_handler.end_handle > start_handle){
            start_handle = registered_service->service_handler.end_handle + 1;
        }
    }

    bool service_found = gatt_server_get_handle_range_for_service_with_uuid16(ORG_BLUETOOTH_SERVICE_VOLUME_OFFSET_CONTROL, &start_handle, &end_handle);
    btstack_assert(service_found != 0);
    UNUSED(service_found);

    // get next service id
    vocs_service_id_counter = btstack_next_cid_ignoring_zero(vocs_service_id_counter);
    service->service_id = vocs_service_id_counter;
    if (out_service_id != NULL) {
        *out_service_id = vocs_service_id_counter;
    }

    service->service_handler.start_handle = start_handle;
    service->service_handler.end_handle = end_handle;
    service->volume_offset_state_change_counter = 0;
    service->event_callback = packet_handler;

    uint16_t i;
    for (i = 0; i < (uint8_t) VOLUME_OFFSET_CONTROL_SERVICE_NUM_CHARACTERISTICS; i++){
        // get characteristic value handle and client configuration handle
        service->characteristics[i].value_handle = gatt_server_get_value_handle_for_characteristic_with_uuid16(start_handle, end_handle, vocs_uuid16s[i]);
        service->characteristics[i].client_configuration_handle = gatt_server_get_client_configuration_handle_for_characteristic_with_uuid16(start_handle, end_handle, vocs_uuid16s[i]);
    }

    log_info("VOCS 0x%04X-0x%04X", service->service_handler.start_handle , service->service_handler.end_handle);

#ifdef ENABLE_TESTING_SUPPORT
    printf("VOCS 0x%04X-0x%04X (%d-%d)\n", service->service_handler.start_handle , service->service_handler.end_handle, service->service_handler.start_handle , service->service_handler.end_handle);
    for (i = 0; i < (uint8_t) VOLUME_OFFSET_CONTROL_SERVICE_NUM_CHARACTERISTICS; i++) {
        if (service->characteristics[i].value_handle != 0) {
            printf("    - (%d) 0x%04X  v-handle %s\n", service->characteristics[i].value_handle, service->characteristics[i].value_handle, vocs_uuid16_name[i]);
        }
        if (service->characteristics[i].client_configuration_handle != 0) {
            printf("    - (%d) 0x%04X cc-handle %s\n", service->characteristics[i].client_configuration_handle, service->characteristics[i].client_configuration_handle, vocs_uuid16_name[i]);
        }
    }
#endif

    memset(connections, 0, sizeof(vocs_server_connection_t) * connections_num);
    for (i = 0; i < connections_num; i++){
        connections[i].con_handle = HCI_CON_HANDLE_INVALID;
        connections[i].scheduled_tasks = 0;
    }
    service->connections_max_num = connections_num;
    service->connections = connections;

    service->service_handler.start_handle = start_handle;
    service->service_handler.end_handle = end_handle;
    service->service_handler.read_callback  = &vocs_server_read_callback;
    service->service_handler.write_callback = &vocs_server_write_callback;
    service->service_handler.packet_handler = vocs_server_hci_event_packet_handler;
    att_server_register_service_handler(&service->service_handler);

    btstack_linked_list_add_tail(&vocs_services, (btstack_linked_item_t *) service);
}

uint8_t volume_offset_control_service_server_set_volume_offset(uint16_t vocs_cid, int16_t volume_offset){
    vocs_server_service_t * service = vocs_server_service_for_cid(vocs_cid);
    if (service == NULL){
        return ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER;
    }
    service->volume_offset = volume_offset;
    vocs_server_update_change_counter_for_service(service);
    vocs_server_set_callback_for_service(service, VOCS_CHARACTERISTIC_INDEX_OFFSET_STATE);
    return ERROR_CODE_SUCCESS;
}

uint8_t volume_offset_control_service_server_set_audio_location(uint16_t vocs_cid, uint32_t audio_location){
    vocs_server_service_t * service = vocs_server_service_for_cid(vocs_cid);
    if (service == NULL){
        return ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER;
    }
    service->audio_location = audio_location;
    vocs_server_set_callback_for_service(service, VOCS_CHARACTERISTIC_INDEX_AUDIO_LOCATION);
    return ERROR_CODE_SUCCESS;
}

uint8_t volume_offset_control_service_server_set_audio_output_description(uint16_t vocs_cid, const char * audio_output_desc){
    vocs_server_service_t * service = vocs_server_service_for_cid(vocs_cid);
    if (service == NULL){
        return ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER;
    }
    btstack_strcpy(service->audio_output_description, service->audio_output_description_len, (char *)audio_output_desc);
    service->audio_output_description_len = (uint8_t) strlen(service->audio_output_description);
    vocs_server_set_callback_for_service(service, VOCS_CHARACTERISTIC_INDEX_AUDIO_OUTPUT_DESCRIPTION);
    return ERROR_CODE_SUCCESS;
}
