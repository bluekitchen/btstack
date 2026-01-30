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

/**
 * @title Audio Input Control Service Client
 * 
 */

#ifndef AUDIO_INPUT_CONTROL_SERVICE_CLIENT_H
#define AUDIO_INPUT_CONTROL_SERVICE_CLIENT_H

#include <stdint.h>
#include "btstack_defines.h"
#include "bluetooth.h"
#include "btstack_linked_list.h"
#include "ble/gatt_client.h"
#include "ble/gatt_service_client.h"
#include "le-audio/gatt-service/audio_input_control_service_util.h"

#if defined __cplusplus
extern "C" {
#endif


/** 
 * @text The Media Control Service Client 
 */
typedef enum {
    AUDIO_INPUT_CONTROL_SERVICE_CLIENT_STATE_IDLE = 0,
    AUDIO_INPUT_CONTROL_SERVICE_CLIENT_STATE_W4_CONNECTED,
    AUDIO_INPUT_CONTROL_SERVICE_CLIENT_STATE_W2_QUERY_CHANGE_COUNTER,
    AUDIO_INPUT_CONTROL_SERVICE_CLIENT_STATE_W4_CHANGE_COUNTER_RESULT,
    AUDIO_INPUT_CONTROL_SERVICE_CLIENT_STATE_CHANGE_COUNTER_READ_FAILED,
    AUDIO_INPUT_CONTROL_SERVICE_CLIENT_STATE_READY,
    AUDIO_INPUT_CONTROL_SERVICE_CLIENT_STATE_W2_READ_CHARACTERISTIC_VALUE,
    AUDIO_INPUT_CONTROL_SERVICE_CLIENT_STATE_W4_READ_CHARACTERISTIC_VALUE_RESULT,
    AUDIO_INPUT_CONTROL_SERVICE_CLIENT_STATE_W2_WRITE_CHARACTERISTIC_VALUE_WITHOUT_RESPONSE,
    AUDIO_INPUT_CONTROL_SERVICE_CLIENT_STATE_W2_WRITE_CHARACTERISTIC_VALUE,
    AUDIO_INPUT_CONTROL_SERVICE_CLIENT_STATE_W4_WRITE_CHARACTERISTIC_VALUE_RESULT
} audio_input_service_client_state_t;

typedef struct {
    btstack_linked_item_t item;

    gatt_service_client_connection_t basic_connection;
    btstack_packet_handler_t packet_handler;

    audio_input_service_client_state_t state;

    // Used for read characteristic queries
    uint8_t characteristic_index;

    // Used to store parameters for write characteristic
    union {
        uint8_t  data_bytes[4];
        const char * data_string;
    } data;
    uint8_t  change_counter;

    gatt_service_client_characteristic_t characteristics_storage[AICS_CHARACTERISTICS_MAX_COUNT];
    btstack_context_callback_registration_t gatt_query_can_send_now;
} aics_client_connection_t;

/* API_START */

    
/**
 * @brief Initialize Audio Input Control Service.
 */
void audio_input_control_service_client_init(void);

 /**
 * @brief Connect to a Audio Input Control Service instance of remote device. The client will automatically register for notifications.
 *   
 * Event LEAUDIO_SUBEVENT_AICS_CLIENT_CONNECTED is emitted with status ERROR_CODE_SUCCESS on success, otherwise:
 *  - GATT_CLIENT_IN_WRONG_STATE,
 *  - ERROR_CODE_UNSUPPORTED_FEATURE_OR_PARAMETER_VALUE if no audio input control service is found,
 *  - ERROR_CODE_PARAMETER_OUT_OF_MANDATORY_RANGE, if GATT read operation failed, otherwise ERROR_CODE_UNSPECIFIED_ERROR
 *
 * @param con_handle
 * @param packet_handler
 * @param service_start_handle
 * @param service_end_handle
 * @param service_index
 * @param connection
 * @return status ERROR_CODE_SUCCESS on success, otherwise ERROR_CODE_COMMAND_DISALLOWED if there is already a client associated with con_handle, or BTSTACK_MEMORY_ALLOC_FAILED
 */
uint8_t audio_input_control_service_client_connect(
    hci_con_handle_t con_handle,
    btstack_packet_handler_t packet_handler,
    uint16_t service_start_handle, 
    uint16_t service_end_handle, 
    uint8_t service_index, 
    aics_client_connection_t * connection);

/**
 * @brief Connect to a number of Audio Input Control Service instances of remote device.
 * The start_handle, end_handle, service_index fields in the connection_storage items must be initialized
 * @param con_handle
 * @param packet_handler
 * @param connections_storage
 * @param connections_num
 * @param inout_connections_index must be 0
 * @return
 */
uint8_t audio_input_control_service_client_connect_to_next_free_service(hci_con_handle_t con_handle, btstack_packet_handler_t packet_handler,
                                                                        aics_client_connection_t * connections_storage, uint8_t connections_num, uint8_t * inout_connections_index);
/**
 * Get audio input description. The result is emitted via the LEAUDIO_SUBEVENT_AICS_CLIENT_AUDIO_INPUT_DESCRIPTION event.
 * If the att_status field of this event is equal to ATT_ERROR_SUCCESS, the read is successful.
 *
 * @param connection
 * @return ERROR_CODE_SUCCESS if ok, otherwise:
 *       - ERROR_CODE_COMMAND_DISALLOWED if invalid connection handle, or if GATT client already registered callback,
 *       - ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER if connection handle unknown,
 *       - ERROR_CODE_MEMORY_CAPACITY_EXCEEDED if GATT client memory exceeded, or
 *       - ERROR_CODE_CONTROLLER_BUSY if last operation for this connection didn't yet complete.
 */
uint8_t audio_input_control_service_client_read_input_description(aics_client_connection_t * connection);

/**
 * Set audio input description. The result is emitted via the LEAUDIO_SUBEVENT_AICS_CLIENT_WRITE_DONE event.
 * If the att_status field of this event is equal to ATT_ERROR_SUCCESS, the read is successful.
 *
 * @param audio_input_description
 * @param connection
 * @return ERROR_CODE_SUCCESS if ok, otherwise:
 *       - ERROR_CODE_COMMAND_DISALLOWED if invalid connection handle, or if GATT client already registered callback,
 *       - ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER if connection handle unknown,
 *       - ERROR_CODE_MEMORY_CAPACITY_EXCEEDED if GATT client memory exceeded, or
 *       - ERROR_CODE_CONTROLLER_BUSY if last operation for this connection didn't yet complete.
 */
uint8_t audio_input_control_service_client_write_input_description(aics_client_connection_t * connection, const char * audio_input_description);

/**
 * Get audio input state (see aics_audio_input_state_t). The result is emitted via the LEAUDIO_SUBEVENT_AICS_CLIENT_AUDIO_INPUT_STATE event.
 * If the att_status field of this event is equal to ATT_ERROR_SUCCESS, the read is successful.
 *
 * @param connection
 * @return ERROR_CODE_SUCCESS if ok, otherwise:
 *       - ERROR_CODE_COMMAND_DISALLOWED if invalid connection handle, or if GATT client already registered callback,
 *       - ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER if connection handle unknown,
 *       - ERROR_CODE_MEMORY_CAPACITY_EXCEEDED if GATT client memory exceeded, or
 *       - ERROR_CODE_CONTROLLER_BUSY if last operation for this connection didn't yet complete.
 */
uint8_t audio_input_control_service_client_read_input_state(aics_client_connection_t * connection);

/**
 * Get gain setting properties (see aics_gain_settings_properties_t). The result is emitted via the LEAUDIO_SUBEVENT_AICS_CLIENT_GAIN_SETTINGS_PROPERTIES event.
 * If the att_status field of this event is equal to ATT_ERROR_SUCCESS, the read is successful.
 *
 * @param connection
 * @return ERROR_CODE_SUCCESS if ok, otherwise:
 *       - ERROR_CODE_COMMAND_DISALLOWED if invalid connection handle, or if GATT client already registered callback,
 *       - ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER if connection handle unknown,
 *       - ERROR_CODE_MEMORY_CAPACITY_EXCEEDED if GATT client memory exceeded, or
 *       - ERROR_CODE_CONTROLLER_BUSY if last operation for this connection didn't yet complete.
 */
uint8_t audio_input_control_service_client_read_gain_setting_properties(aics_client_connection_t * connection);

/**
 * Get audio input type (see aics_gain_settings_properties_t). The result is emitted via the LEAUDIO_SUBEVENT_AICS_CLIENT_AUDIO_INPUT_TYPE event.
 * If the att_status field of this event is equal to ATT_ERROR_SUCCESS, the read is successful.
 *
 * @param connection
 * @return ERROR_CODE_SUCCESS if ok, otherwise:
 *       - ERROR_CODE_COMMAND_DISALLOWED if invalid connection handle, or if GATT client already registered callback,
 *       - ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER if connection handle unknown,
 *       - ERROR_CODE_MEMORY_CAPACITY_EXCEEDED if GATT client memory exceeded, or
 *       - ERROR_CODE_CONTROLLER_BUSY if last operation for this connection didn't yet complete.
 */
uint8_t audio_input_control_service_client_read_input_type(aics_client_connection_t * connection);

/**
 * Get audio input status (see aics_audio_input_status_t). The result is emitted via the LEAUDIO_SUBEVENT_AICS_CLIENT_AUDIO_INPUT_STATUS event.
 * If the att_status field of this event is equal to ATT_ERROR_SUCCESS, the read is successful.
 *
 * @param connection
 * @return ERROR_CODE_SUCCESS if ok, otherwise:
 *       - ERROR_CODE_COMMAND_DISALLOWED if invalid connection handle, or if GATT client already registered callback,
 *       - ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER if connection handle unknown,
 *       - ERROR_CODE_MEMORY_CAPACITY_EXCEEDED if GATT client memory exceeded, or
 *       - ERROR_CODE_CONTROLLER_BUSY if last operation for this connection didn't yet complete.
 */
uint8_t audio_input_control_service_client_read_input_status(aics_client_connection_t * connection);

/**
 * Set gain setting. The LEAUDIO_SUBEVENT_AICS_CLIENT_WRITE_DONE event signals end of operation.
 *
 * @param connection
 * @return ERROR_CODE_SUCCESS if ok, otherwise:
 *       - ERROR_CODE_COMMAND_DISALLOWED if invalid connection handle, or if GATT client already registered callback,
 *       - ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER if connection handle unknown,
 *       - ERROR_CODE_MEMORY_CAPACITY_EXCEEDED if GATT client memory exceeded, or
 *       - ERROR_CODE_CONTROLLER_BUSY if last operation for this connection didn't yet complete.
 */
uint8_t audio_input_control_service_client_write_gain_setting(aics_client_connection_t * connection, int8_t gain_setting);

/**
 * Umute audio input. The LEAUDIO_SUBEVENT_AICS_CLIENT_WRITE_DONE event signals end of operation.
 *
 * @param connection
 * @return ERROR_CODE_SUCCESS if ok, otherwise:
 *       - ERROR_CODE_COMMAND_DISALLOWED if invalid connection handle, or if GATT client already registered callback,
 *       - ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER if connection handle unknown,
 *       - ERROR_CODE_MEMORY_CAPACITY_EXCEEDED if GATT client memory exceeded, or
 *       - ERROR_CODE_CONTROLLER_BUSY if last operation for this connection didn't yet complete.
 */
uint8_t audio_input_control_service_client_write_unmute(aics_client_connection_t * connection);

/**
 * Mute audio input. The LEAUDIO_SUBEVENT_AICS_CLIENT_WRITE_DONE event signals end of operation.
 *
 * @param connection
 * @return ERROR_CODE_SUCCESS if ok, otherwise:
 *       - ERROR_CODE_COMMAND_DISALLOWED if invalid connection handle, or if GATT client already registered callback,
 *       - ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER if connection handle unknown,
 *       - ERROR_CODE_MEMORY_CAPACITY_EXCEEDED if GATT client memory exceeded, or
 *       - ERROR_CODE_CONTROLLER_BUSY if last operation for this connection didn't yet complete.
 */
uint8_t audio_input_control_service_client_write_mute(aics_client_connection_t * connection);

/**
 * Set manual gain mode. The LEAUDIO_SUBEVENT_AICS_CLIENT_WRITE_DONE event signals end of operation.
 *
 * @param connection
 * @return ERROR_CODE_SUCCESS if ok, otherwise:
 *       - ERROR_CODE_COMMAND_DISALLOWED if invalid connection handle, or if GATT client already registered callback,
 *       - ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER if connection handle unknown,
 *       - ERROR_CODE_MEMORY_CAPACITY_EXCEEDED if GATT client memory exceeded, or
 *       - ERROR_CODE_CONTROLLER_BUSY if last operation for this connection didn't yet complete.
 */
uint8_t audio_input_control_service_client_write_manual_gain_mode(aics_client_connection_t * connection);

/**
 * Set automatic gain mode. The LEAUDIO_SUBEVENT_AICS_CLIENT_WRITE_DONE event signals end of operation.
 *
 * @param connection
 * @return ERROR_CODE_SUCCESS if ok, otherwise:
 *       - ERROR_CODE_COMMAND_DISALLOWED if invalid connection handle, or if GATT client already registered callback,
 *       - ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER if connection handle unknown,
 *       - ERROR_CODE_MEMORY_CAPACITY_EXCEEDED if GATT client memory exceeded, or
 *       - ERROR_CODE_CONTROLLER_BUSY if last operation for this connection didn't yet complete.
 */
uint8_t audio_input_control_service_client_write_automatic_gain_mode(aics_client_connection_t * connection);

/**
 * @brief Disconnect. The LEAUDIO_SUBEVENT_AICS_CLIENT_DISCONNECTED event signals end of operation.
 *
 * @param connection
 * @return ERROR_CODE_SUCCESS if ok, otherwise:
 *       - ERROR_CODE_COMMAND_DISALLOWED if invalid connection handle
 */
uint8_t audio_input_control_service_client_disconnect(aics_client_connection_t * connection);

/**
 * @brief De-initialize Audio Input Control Service. 
 */
void audio_input_control_service_client_deinit(void);

/* API_END */

#if defined __cplusplus
}
#endif

#endif
