/*
 * Copyright (C) 2023 BlueKitchen GmbH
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

#define BTSTACK_FILE__ "audio_control_input_service_server.c"

#include "btstack_defines.h"
#include "btstack_event.h"
#include "ble/att_db.h"
#include "ble/att_server.h"
#include "bluetooth_gatt.h"
#include "btstack_debug.h"

#include "le-audio/gatt-service/audio_input_control_service_server.h"

#ifdef ENABLE_TESTING_SUPPORT
#include <stdio.h>
#endif

#define AICS_TASK_SEND_AUDIO_INPUT_STATE                  0x01
#define AICS_TASK_SEND_AUDIO_INPUT_STATUS                 0x02
#define AICS_TASK_SEND_AUDIO_INPUT_DESCRIPTION            0x04

static btstack_linked_list_t aics_services;
static uint16_t aics_service_id_counter = 0;

typedef enum {
    AICS_CHARACTERISTIC_INDEX_AUDIO_INPUT_STATE = 0     ,
    AICS_CHARACTERISTIC_INDEX_GAIN_SETTINGS_ATTRIBUTE   ,
    AICS_CHARACTERISTIC_INDEX_AUDIO_INPUT_TYPE          ,
    AICS_CHARACTERISTIC_INDEX_AUDIO_INPUT_STATUS        ,
    AICS_CHARACTERISTIC_INDEX_AUDIO_INPUT_CONTROL_POINT ,
    AICS_CHARACTERISTIC_INDEX_AUDIO_INPUT_DESCRIPTION   ,
    AICS_CHARACTERISTIC_INDEX_NUM
} aics_characteristic_index_t;

// list of uuids
static const uint16_t aics_uuid16s[AICS_CHARACTERISTICS_MAX_COUNT] = {
    ORG_BLUETOOTH_CHARACTERISTIC_AUDIO_INPUT_STATE         , 
    ORG_BLUETOOTH_CHARACTERISTIC_GAIN_SETTINGS_ATTRIBUTE   , 
    ORG_BLUETOOTH_CHARACTERISTIC_AUDIO_INPUT_TYPE          , 
    ORG_BLUETOOTH_CHARACTERISTIC_AUDIO_INPUT_STATUS        , 
    ORG_BLUETOOTH_CHARACTERISTIC_AUDIO_INPUT_CONTROL_POINT , 
    ORG_BLUETOOTH_CHARACTERISTIC_AUDIO_INPUT_DESCRIPTION   
};

#ifdef ENABLE_TESTING_SUPPORT
static const char * aics_uuid16_name[AICS_CHARACTERISTICS_MAX_COUNT] = {
    "AUDIO_INPUT_STATE" ,
    "GAIN_SETTINGS_ATTRIBUTE" ,
    "AUDIO_INPUT_TYPE" ,
    "AUDIO_INPUT_STATUS" ,
    "AUDIO_INPUT_CONTROL_POINT" ,
    "AUDIO_INPUT_DESCRIPTION"
};
#endif

static aics_server_connection_t * aics_server_connection_for_con_handle(aics_server_service_t * service, hci_con_handle_t con_handle){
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


static aics_server_connection_t * aics_server_add_connection_for_con_handle(aics_server_service_t * service, hci_con_handle_t con_handle){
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

static aics_server_service_t * aics_server_service_for_attribute_handle(uint16_t attribute_handle){
    btstack_linked_list_iterator_t it;
    btstack_linked_list_iterator_init(&it, &aics_services);
    while (btstack_linked_list_iterator_has_next(&it)){
        aics_server_service_t * item = (aics_server_service_t*) btstack_linked_list_iterator_next(&it);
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

static aics_server_service_t * aics_server_service_for_cid(uint16_t cid){
    btstack_linked_list_iterator_t it;
    btstack_linked_list_iterator_init(&it, &aics_services);
    while (btstack_linked_list_iterator_has_next(&it)){
        aics_server_service_t * service = (aics_server_service_t*) btstack_linked_list_iterator_next(&it);
        if (cid == service->service_id){
            return service;
        }
    }
    return NULL;
}

static uint16_t aics_server_read_callback(hci_con_handle_t con_handle, uint16_t attribute_handle, uint16_t offset, uint8_t * buffer, uint16_t buffer_size){
    aics_server_service_t * service = aics_server_service_for_attribute_handle(attribute_handle);
    if (service == NULL){
        return 0;
    }

    aics_server_connection_t * connection = aics_server_connection_for_con_handle(service, con_handle);
    if (connection == NULL){
        connection = aics_server_add_connection_for_con_handle(service, con_handle);
        if (connection == NULL){
            return 0;
        }
    }

    uint8_t index;
    for (index = 0; index < (uint8_t) AICS_CHARACTERISTIC_INDEX_NUM; index++) {
        if (attribute_handle == service->characteristics[index].client_configuration_handle){
            return att_read_callback_handle_little_endian_16(connection->configurations[index], offset, buffer, buffer_size);
        }

        if (attribute_handle != service->characteristics[index].value_handle) {
            continue;
        }

        uint8_t value[4];
        uint8_t pos = 0;

        switch ((aics_characteristic_index_t) index) {
            case AICS_CHARACTERISTIC_INDEX_AUDIO_INPUT_STATE:
                value[pos++] = (uint8_t)service->audio_input_state.gain_setting_db;
                value[pos++] = service->audio_input_state.mute_mode;
                value[pos++] = service->audio_input_state.gain_mode;
                value[pos++] = service->audio_input_state_change_counter;
                return att_read_callback_handle_blob(value, pos, offset, buffer, buffer_size);

            case AICS_CHARACTERISTIC_INDEX_GAIN_SETTINGS_ATTRIBUTE:
                value[pos++] = service->gain_settings_properties.gain_settings_units;
                value[pos++] = (uint8_t)service->gain_settings_properties.gain_settings_minimum;
                value[pos++] = (uint8_t)service->gain_settings_properties.gain_settings_maximum;
                return att_read_callback_handle_blob(value, pos, offset, buffer, buffer_size);

            case AICS_CHARACTERISTIC_INDEX_AUDIO_INPUT_TYPE:
                return att_read_callback_handle_byte((uint8_t)service->audio_input_type, offset, buffer, buffer_size);

            case AICS_CHARACTERISTIC_INDEX_AUDIO_INPUT_STATUS:
                return att_read_callback_handle_byte((uint8_t)service->audio_input_status, offset, buffer, buffer_size);

            case AICS_CHARACTERISTIC_INDEX_AUDIO_INPUT_DESCRIPTION:
                return att_read_callback_handle_blob((uint8_t *)service->audio_input_description, service->audio_input_description_len, offset, buffer, buffer_size);

            default:
                break;
        }
    }
    return 0;
}


static void aics_server_emit_mute_mode(aics_server_service_t * service, hci_con_handle_t con_handle){
    btstack_assert(service != NULL);
    btstack_assert(service->event_callback != NULL);
    
    uint8_t event[8];
    uint8_t pos = 0;
    event[pos++] = HCI_EVENT_LEAUDIO_META;
    event[pos++] = sizeof(event) - 2;
    event[pos++] = LEAUDIO_SUBEVENT_AICS_SERVER_MUTE_MODE;
    little_endian_store_16(event, pos, con_handle);
    pos += 2;
    little_endian_store_16(event, pos, service->service_id);
    pos += 2;
    event[pos++] = (uint8_t)service->audio_input_state.mute_mode;
    (*service->event_callback)(HCI_EVENT_PACKET, 0, event, sizeof(event));
}

static void aics_server_emit_gain_mode(aics_server_service_t * service, hci_con_handle_t con_handle){
    btstack_assert(service != NULL);
    btstack_assert(service->event_callback != NULL);
    
    uint8_t event[8];
    uint8_t pos = 0;
    event[pos++] = HCI_EVENT_LEAUDIO_META;
    event[pos++] = sizeof(event) - 2;
    event[pos++] = LEAUDIO_SUBEVENT_AICS_SERVER_GAIN_MODE;
    little_endian_store_16(event, pos, con_handle);
    pos += 2;
    little_endian_store_16(event, pos, service->service_id);
    pos += 2;
    event[pos++] = (uint8_t)service->audio_input_state.gain_mode;
    (*service->event_callback)(HCI_EVENT_PACKET, 0, event, sizeof(event));
}

static void aics_server_emit_gain(aics_server_service_t * service, hci_con_handle_t con_handle){
    btstack_assert(service != NULL);
    btstack_assert(service->event_callback != NULL);
    
    uint8_t event[8];
    uint8_t pos = 0;
    event[pos++] = HCI_EVENT_LEAUDIO_META;
    event[pos++] = sizeof(event) - 2;
    event[pos++] = LEAUDIO_SUBEVENT_AICS_SERVER_GAIN_CHANGED;
    little_endian_store_16(event, pos, con_handle);
    pos += 2;
    little_endian_store_16(event, pos, service->service_id);
    pos += 2;
    event[pos++] = (uint8_t)service->audio_input_state.gain_setting_db;
    (*service->event_callback)(HCI_EVENT_PACKET, 0, event, sizeof(event));
}

static void aics_server_emit_audio_input_description(aics_server_service_t * service, hci_con_handle_t con_handle){
    btstack_assert(service != NULL);
    btstack_assert(service->event_callback != NULL);
    
    uint8_t event[8 + MAX_SIZE_AICS_AUDIO_INPUT_DESCRIPTION];
    uint8_t pos = 0;
    event[pos++] = HCI_EVENT_LEAUDIO_META;
    event[pos++] = sizeof(event) - 2;
    event[pos++] = LEAUDIO_SUBEVENT_AICS_SERVER_AUDIO_INPUT_DESC_CHANGED;
    little_endian_store_16(event, pos, con_handle);
    pos += 2;
    little_endian_store_16(event, pos, service->service_id);
    pos += 2;
    event[pos++] = service->audio_input_description_len;
    memcpy(&event[pos], (uint8_t *)service->audio_input_description, service->audio_input_description_len + 1);
    pos += service->audio_input_description_len;
    event[pos++] = 0;
    (*service->event_callback)(HCI_EVENT_PACKET, 0, event, pos);
}

static bool aics_server_set_gain(aics_server_service_t * service, int8_t gain_db){
    if (gain_db < service->gain_settings_properties.gain_settings_minimum) return false;
    if (gain_db > service->gain_settings_properties.gain_settings_maximum) return false;

    service->audio_input_state.gain_setting_db = gain_db;
    return true;
}

static bool aics_server_set_gain_for_service(aics_server_service_t * service, int8_t gain_db){
    if (gain_db < service->gain_settings_properties.gain_settings_minimum){
        return false;
    }
    if (gain_db > service->gain_settings_properties.gain_settings_maximum){
        return false;
    }
    service->audio_input_state.gain_setting_db = gain_db;
    return true;
}

static void aics_server_update_change_counter_for_service(aics_server_service_t * service){
    service->audio_input_state_change_counter++;
}

static void aics_server_can_send_now(void * context){
    aics_server_connection_t * connection = (aics_server_connection_t *) context;
    if (connection == NULL){
        return;
    }
    if (connection->service == NULL){
        return;
    }
    aics_server_service_t * service = connection->service;
    uint16_t value_handle;

    if ((connection->scheduled_tasks & AICS_TASK_SEND_AUDIO_INPUT_STATE) != 0){
        connection->scheduled_tasks &= ~AICS_TASK_SEND_AUDIO_INPUT_STATE;
        value_handle = service->characteristics[AICS_CHARACTERISTIC_INDEX_AUDIO_INPUT_STATE].value_handle;

        uint8_t value[4];
        value[0] = (uint8_t)connection->service->audio_input_state.gain_setting_db;
        value[1] = connection->service->audio_input_state.mute_mode;
        value[2] = connection->service->audio_input_state.gain_mode;
        value[3] = connection->service->audio_input_state_change_counter;

        att_server_notify(connection->con_handle, value_handle, &value[0], sizeof(value));

    } else if ((connection->scheduled_tasks & AICS_TASK_SEND_AUDIO_INPUT_STATUS) != 0){
        connection->scheduled_tasks &= ~AICS_TASK_SEND_AUDIO_INPUT_STATUS;
        value_handle = service->characteristics[AICS_CHARACTERISTIC_INDEX_AUDIO_INPUT_STATUS].value_handle;

        uint8_t value = (uint8_t)service->audio_input_status;
        att_server_notify(connection->con_handle, value_handle, &value, 1);

    } else if ((connection->scheduled_tasks & AICS_TASK_SEND_AUDIO_INPUT_DESCRIPTION) != 0){
        connection->scheduled_tasks &= ~AICS_TASK_SEND_AUDIO_INPUT_DESCRIPTION;
        value_handle = service->characteristics[AICS_CHARACTERISTIC_INDEX_AUDIO_INPUT_DESCRIPTION].value_handle;
        att_server_notify(connection->con_handle, value_handle, (uint8_t *)connection->service->audio_input_description, service->audio_input_description_len);
    }

    btstack_linked_list_iterator_t it;
    btstack_linked_list_iterator_init(&it, &aics_services);
    while (btstack_linked_list_iterator_has_next(&it)){
        aics_server_service_t * registered_service = (aics_server_service_t*) btstack_linked_list_iterator_next(&it);
        uint16_t i;
        for (i = 0; i < registered_service->connections_max_num; i++){
            if (registered_service->connections[i].con_handle == HCI_CON_HANDLE_INVALID){
                continue;
            }
            if (registered_service->connections[i].scheduled_tasks != 0){
                att_server_register_can_send_now_callback(&connection->scheduled_tasks_callback, registered_service->connections[i].con_handle);
                return;
            }
        }
    }
}

static void aics_server_set_callback(aics_server_connection_t * connection, uint8_t task){
    if (connection->con_handle == HCI_CON_HANDLE_INVALID){
        connection->scheduled_tasks &= ~task;
        return;
    }

    uint8_t scheduled_tasks = connection->scheduled_tasks;
    connection->scheduled_tasks |= task;
    if (scheduled_tasks == 0){
        connection->scheduled_tasks_callback.callback = &aics_server_can_send_now;
        connection->scheduled_tasks_callback.context  = (void*) connection;
        att_server_register_can_send_now_callback(&connection->scheduled_tasks_callback, connection->con_handle);
    }
}

static uint16_t aics_server_get_task_for_characteristic_index(aics_characteristic_index_t index){
    switch (index){
        case AICS_CHARACTERISTIC_INDEX_AUDIO_INPUT_STATE:
            return AICS_TASK_SEND_AUDIO_INPUT_STATE;
        case AICS_CHARACTERISTIC_INDEX_AUDIO_INPUT_STATUS:
            return AICS_TASK_SEND_AUDIO_INPUT_STATUS;
        case AICS_CHARACTERISTIC_INDEX_AUDIO_INPUT_DESCRIPTION:
            return AICS_TASK_SEND_AUDIO_INPUT_DESCRIPTION;
        default:
            btstack_unreachable();
            return 0;
    }
}

static void aics_server_set_callback_for_service(aics_server_service_t * service, aics_characteristic_index_t index){
    uint8_t task = aics_server_get_task_for_characteristic_index(index);
    uint16_t i;
    for (i = 0; i < service->connections_max_num; i++){
        if (service->connections[i].configurations[index] > 0u){
            aics_server_set_callback(&service->connections[i], task);
        }
    }
}

static int aics_server_write_callback(hci_con_handle_t con_handle, uint16_t attribute_handle, uint16_t transaction_mode, uint16_t offset, uint8_t *buffer, uint16_t buffer_size){
    UNUSED(transaction_mode);
    UNUSED(offset);

    aics_server_service_t * service = aics_server_service_for_attribute_handle(attribute_handle);
    if (service == NULL){
        return 0;
    }

    aics_server_connection_t * connection = aics_server_connection_for_con_handle(service, con_handle);
    if (connection == NULL){
        connection = aics_server_add_connection_for_con_handle(service, con_handle);
        if (connection == NULL){
            return 0;
        }
    }

    uint8_t index;
    aics_opcode_t opcode;
    uint8_t change_counter;
    uint16_t client_configuration;

    for (index = 0; index < (uint8_t) AICS_CHARACTERISTIC_INDEX_NUM; index++) {
        if (attribute_handle == service->characteristics[index].client_configuration_handle) {
            if (gatt_server_get_client_configuration_value(buffer, buffer_size, &client_configuration)){
                connection->configurations[index] = client_configuration;
            }
            return 0;
        }
        if (attribute_handle != service->characteristics[index].value_handle) {
            continue;
        }

        switch ((aics_characteristic_index_t) index) {
            case AICS_CHARACTERISTIC_INDEX_AUDIO_INPUT_DESCRIPTION:
                if (buffer_size >= MAX_SIZE_AICS_AUDIO_INPUT_DESCRIPTION){
                    return ATT_ERROR_INVALID_ATTRIBUTE_VALUE_LENGTH;
                }
                // => buffer_size < MAX_SIZE_AICS_AUDIO_INPUT_DESCRIPTION
                service->audio_input_description_len = (uint8_t) buffer_size;
                memcpy(connection->service->audio_input_description, buffer, service->audio_input_description_len);
                connection->service->audio_input_description[service->audio_input_description_len] = '\0';
                aics_server_emit_audio_input_description(service, con_handle);
                aics_server_set_callback_for_service(service, AICS_CHARACTERISTIC_INDEX_AUDIO_INPUT_DESCRIPTION);
                return 0;

            case AICS_CHARACTERISTIC_INDEX_AUDIO_INPUT_CONTROL_POINT:
                if (buffer_size < 2) {
                    return ATT_ERROR_INVALID_ATTRIBUTE_VALUE_LENGTH;
                }
                opcode = (aics_opcode_t) buffer[0];
                change_counter = buffer[1];

                if (change_counter != service->audio_input_state_change_counter) {
                    return AICS_ERROR_CODE_INVALID_CHANGE_COUNTER;
                }

                // => buffer_size >= 2

                switch (opcode) {
                    case AICS_OPCODE_SET_GAIN_SETTING:
                        if (buffer_size != 3) {
                            return ATT_ERROR_INVALID_ATTRIBUTE_VALUE_LENGTH;
                        }

                        if (!aics_server_set_gain(service, (int8_t) buffer[2])) {
                            return AICS_ERROR_CODE_VALUE_OUT_OF_RANGE;
                        }

                        switch (connection->service->audio_input_state.gain_mode) {
                            case AICS_GAIN_MODE_MANUAL_ONLY:
                            case AICS_GAIN_MODE_MANUAL:
                                aics_server_emit_gain(service, con_handle);
                                break;
                            default:
                                break;
                        }
                        break;

                    case AICS_OPCODE_UMUTE:
                        if (buffer_size != 2) {
                            return ATT_ERROR_INVALID_ATTRIBUTE_VALUE_LENGTH;
                        }
                        switch (connection->service->audio_input_state.mute_mode) {
                            case AICS_MUTE_MODE_DISABLED:
                                aics_server_emit_mute_mode(service, con_handle);
                                return AICS_ERROR_CODE_MUTE_DISABLED;
                            case AICS_MUTE_MODE_MUTED:
                                connection->service->audio_input_state.mute_mode = AICS_MUTE_MODE_NOT_MUTED;
                                aics_server_emit_mute_mode(service, con_handle);
                                break;
                            default:
                                break;
                        }
                        break;

                    case AICS_OPCODE_MUTE:
                        if (buffer_size != 2) {
                            return ATT_ERROR_INVALID_ATTRIBUTE_VALUE_LENGTH;
                        }
                        switch (connection->service->audio_input_state.mute_mode) {
                            case AICS_MUTE_MODE_DISABLED:
                                aics_server_emit_mute_mode(service, con_handle);
                                return AICS_ERROR_CODE_MUTE_DISABLED;
                            case AICS_MUTE_MODE_NOT_MUTED:
                                connection->service->audio_input_state.mute_mode = AICS_MUTE_MODE_MUTED;
                                aics_server_emit_mute_mode(service, con_handle);
                                break;
                            default:
                                break;
                        }
                        break;

                    case AICS_OPCODE_SET_MANUAL_GAIN_MODE:
                        if (buffer_size != 2) {
                            return ATT_ERROR_INVALID_ATTRIBUTE_VALUE_LENGTH;
                        }
                        switch (connection->service->audio_input_state.gain_mode) {
                            case AICS_GAIN_MODE_AUTOMATIC:
                                connection->service->audio_input_state.gain_mode = AICS_GAIN_MODE_MANUAL;
                                aics_server_emit_gain_mode(service, con_handle);
                                break;
                            default:
                                return AICS_ERROR_CODE_GAIN_MODE_CHANGE_NOT_ALLOWED;
                        }
                        break;

                    case AICS_OPCODE_SET_AUTOMATIC_GAIN_MODE:
                        if (buffer_size != 2) {
                            return ATT_ERROR_INVALID_ATTRIBUTE_VALUE_LENGTH;
                        }
                        switch (connection->service->audio_input_state.gain_mode) {
                            case AICS_GAIN_MODE_MANUAL:
                                connection->service->audio_input_state.gain_mode = AICS_GAIN_MODE_AUTOMATIC;
                                aics_server_emit_gain_mode(service, con_handle);
                                break;
                            default:
                                return AICS_ERROR_CODE_GAIN_MODE_CHANGE_NOT_ALLOWED;
                        }
                        break;

                    default:
                        return AICS_ERROR_CODE_OPCODE_NOT_SUPPORTED;
                }

                aics_server_update_change_counter_for_service(service);
                aics_server_set_callback_for_service(service, AICS_CHARACTERISTIC_INDEX_AUDIO_INPUT_STATE);
                return 0;

            default:
                return 0;
        }
    }
    return 0;
}

static void aics_server_hci_event_packet_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    UNUSED(channel);
    UNUSED(packet);
    UNUSED(size);

    if (packet_type != HCI_EVENT_PACKET){
        return;
    }
    hci_con_handle_t con_handle;
    btstack_linked_list_iterator_t it;
    aics_server_connection_t * connection = NULL;

    switch (hci_event_packet_get_type(packet)) {
        case HCI_EVENT_DISCONNECTION_COMPLETE:
            if (size < 6u) break;
            con_handle = hci_event_disconnection_complete_get_connection_handle(packet);
            btstack_linked_list_iterator_init(&it, &aics_services);

            while (btstack_linked_list_iterator_has_next(&it) && (connection == NULL)){
                aics_server_service_t * service = (aics_server_service_t*) btstack_linked_list_iterator_next(&it);
                connection = aics_server_connection_for_con_handle(service, con_handle);
                if (connection != NULL) {
                    connection->con_handle = HCI_CON_HANDLE_INVALID;
                }
            }
            break;
        default:
            break;
    }
}

void audio_input_control_service_server_init(void){
}

void audio_input_control_service_server_register_service(
        aics_server_service_t * service, btstack_packet_handler_t packet_handler,
        uint16_t connections_num, aics_server_connection_t * connections, uint16_t * out_service_id){
    btstack_assert(packet_handler);
    btstack_assert(service != NULL);
    btstack_assert(connections != NULL);
    btstack_assert(connections_num > 0u);

    // get service handle range
    uint16_t end_handle   = 0xffff;
    uint16_t start_handle = 0;

    btstack_linked_list_iterator_t it;
    btstack_linked_list_iterator_init(&it, &aics_services);
    while (btstack_linked_list_iterator_has_next(&it)){
        aics_server_service_t * registered_service = (aics_server_service_t*) btstack_linked_list_iterator_next(&it);
        if (registered_service->service_handler.end_handle > start_handle){
            start_handle = registered_service->service_handler.end_handle + 1;
        }
    }

    bool service_found = gatt_server_get_handle_range_for_service_with_uuid16(ORG_BLUETOOTH_SERVICE_AUDIO_INPUT_CONTROL, &start_handle, &end_handle);
    btstack_assert(service_found != 0);
    UNUSED(service_found);

    // get next service id
    aics_service_id_counter = btstack_next_cid_ignoring_zero(aics_service_id_counter);
    service->service_id = aics_service_id_counter;
    if (out_service_id != NULL) {
        *out_service_id = aics_service_id_counter;
    }

    service->service_handler.start_handle = start_handle;
    service->service_handler.end_handle = end_handle;
    service->audio_input_state_change_counter = 0;
    service->event_callback = packet_handler;

    uint16_t i;
    for (i = 0; i < (uint8_t) AICS_CHARACTERISTICS_MAX_COUNT; i++){
        // get characteristic value handle and client configuration handle
        service->characteristics[i].value_handle = gatt_server_get_value_handle_for_characteristic_with_uuid16(start_handle, end_handle, aics_uuid16s[i]);
        service->characteristics[i].client_configuration_handle = gatt_server_get_client_configuration_handle_for_characteristic_with_uuid16(start_handle, end_handle, aics_uuid16s[i]);
    }

    log_info("AICS 0x%04X-0x%04X", service->service_handler.start_handle , service->service_handler.end_handle);

#ifdef ENABLE_TESTING_SUPPORT
    printf("AICS 0x%04X-0x%04X (%d-%d)\n", service->service_handler.start_handle , service->service_handler.end_handle, service->service_handler.start_handle , service->service_handler.end_handle);
    for (i = 0; i < (uint8_t) AICS_CHARACTERISTICS_MAX_COUNT; i++) {
        if (service->characteristics[i].value_handle != 0) {
            printf("    - (%d) 0x%04X  v-handle %s\n", service->characteristics[i].value_handle, service->characteristics[i].value_handle, aics_uuid16_name[i]);
        }
        if (service->characteristics[i].client_configuration_handle != 0) {
            printf("    - (%d) 0x%04X cc-handle %s\n", service->characteristics[i].client_configuration_handle, service->characteristics[i].client_configuration_handle, aics_uuid16_name[i]);
        }
    }
#endif

    memset(connections, 0, sizeof(aics_server_connection_t) * connections_num);
    for (i = 0; i < connections_num; i++){
        connections[i].con_handle = HCI_CON_HANDLE_INVALID;
        connections[i].scheduled_tasks = 0;
    }
    service->connections_max_num = connections_num;
    service->connections = connections;

    service->service_handler.start_handle = start_handle;
    service->service_handler.end_handle = end_handle;
    service->service_handler.read_callback  = &aics_server_read_callback;
    service->service_handler.write_callback = &aics_server_write_callback;
    service->service_handler.packet_handler = aics_server_hci_event_packet_handler;
    att_server_register_service_handler(&service->service_handler);

    btstack_linked_list_add_tail(&aics_services, (btstack_linked_item_t *) service);
}

uint8_t audio_input_control_service_server_set_audio_input_state(uint16_t aics_cid, const aics_audio_input_state_t *audio_input_state){
    btstack_assert(audio_input_state != NULL);
    aics_server_service_t * service = aics_server_service_for_cid(aics_cid);
    if (service == NULL){
        return ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER;
    }

    bool valid_range = aics_server_set_gain_for_service(service, audio_input_state->gain_setting_db);
    if (!valid_range){
        return ERROR_CODE_INVALID_HCI_COMMAND_PARAMETERS;
    }

    service->audio_input_state.mute_mode = audio_input_state->mute_mode;
    service->audio_input_state.gain_mode = audio_input_state->gain_mode;
    aics_server_update_change_counter_for_service(service);

    aics_server_set_callback_for_service(service, AICS_CHARACTERISTIC_INDEX_AUDIO_INPUT_STATE);
    return ERROR_CODE_SUCCESS;
}

uint8_t audio_input_control_service_server_set_audio_input_status(uint16_t aics_cid, aics_audio_input_status_t audio_input_status){
    aics_server_service_t * service = aics_server_service_for_cid(aics_cid);
    if (service == NULL){
        return ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER;
    }
    service->audio_input_status = audio_input_status;
    aics_server_set_callback_for_service(service, AICS_CHARACTERISTIC_INDEX_AUDIO_INPUT_STATUS);
    return ERROR_CODE_SUCCESS;
}

uint8_t audio_input_control_service_server_set_audio_input_description(uint16_t aics_cid, const char * audio_input_desc){
    aics_server_service_t * service = aics_server_service_for_cid(aics_cid);
    if (service == NULL){
        return ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER;
    }
    btstack_assert(audio_input_desc != NULL);
    btstack_strcpy(service->audio_input_description, MAX_SIZE_AICS_AUDIO_INPUT_DESCRIPTION, (char *)audio_input_desc);
    service->audio_input_description_len = (uint8_t) strlen(service->audio_input_description);
    aics_server_set_callback_for_service(service, AICS_CHARACTERISTIC_INDEX_AUDIO_INPUT_DESCRIPTION);
    return ERROR_CODE_SUCCESS;
}


void audio_input_control_service_server_deinit(void){
    // empty list
    aics_services = NULL;
}
