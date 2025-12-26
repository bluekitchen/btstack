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
 * @title Coordinated Set Identification Service Client
 * 
 */

#ifndef COORDINATED_SET_IDENTIFICATION_SERVICE_CLIENT_H
#define COORDINATED_SET_IDENTIFICATION_SERVICE_CLIENT_H

#include <stdint.h>
#include "le-audio/le_audio.h"
#include "ble/gatt_client.h"
#include "ble/gatt_service_client.h"
#include "le-audio/gatt-service/coordinated_set_identification_service_util.h"

#if defined __cplusplus
extern "C" {
#endif

#define CSIS_CHARACTERISTICS_MAX_COUNT 4

typedef enum {
    COORDINATED_SET_IDENTIFICATION_SERVICE_CLIENT_STATE_IDLE = 0,

    COORDINATED_SET_IDENTIFICATION_SERVICE_CLIENT_STATE_W4_CONNECTION,
    COORDINATED_SET_IDENTIFICATION_SERVICE_CLIENT_STATE_W2_QUERY_SERVICE,
    COORDINATED_SET_IDENTIFICATION_SERVICE_CLIENT_STATE_W4_SERVICE_RESULT,
    COORDINATED_SET_IDENTIFICATION_SERVICE_CLIENT_STATE_W2_QUERY_CHARACTERISTICS,
    COORDINATED_SET_IDENTIFICATION_SERVICE_CLIENT_STATE_W4_CHARACTERISTIC_RESULT,

    COORDINATED_SET_IDENTIFICATION_SERVICE_CLIENT_STATE_W2_QUERY_CHARACTERISTIC_DESCRIPTORS,
    COORDINATED_SET_IDENTIFICATION_SERVICE_CLIENT_STATE_W4_CHARACTERISTIC_DESCRIPTORS_RESULT,

    COORDINATED_SET_IDENTIFICATION_SERVICE_CLIENT_STATE_W2_REGISTER_NOTIFICATION,
    COORDINATED_SET_IDENTIFICATION_SERVICE_CLIENT_STATE_W4_NOTIFICATION_REGISTERED,
    
    COORDINATED_SET_IDENTIFICATION_SERVICE_CLIENT_STATE_READY,

    COORDINATED_SET_IDENTIFICATION_SERVICE_CLIENT_STATE_W2_READ_CHARACTERISTIC_CONFIGURATION,
    COORDINATED_SET_IDENTIFICATION_SERVICE_CLIENT_STATE_W4_CHARACTERISTIC_CONFIGURATION_RESULT,

    COORDINATED_SET_IDENTIFICATION_SERVICE_CLIENT_STATE_W2_READ_CHARACTERISTIC_VALUE,
    COORDINATED_SET_IDENTIFICATION_SERVICE_CLIENT_STATE_W4_CHARACTERISTIC_VALUE_READ,

    COORDINATED_SET_IDENTIFICATION_SERVICE_CLIENT_STATE_W2_WRITE_CHARACTERISTIC_VALUE,
    COORDINATED_SET_IDENTIFICATION_SERVICE_CLIENT_STATE_W4_CHARACTERISTIC_VALUE_WRITTEN
    
} coordinated_set_identification_service_client_state_t;

typedef struct {
    uint16_t value_handle;
    uint16_t client_configuration_handle; 
    uint16_t properties;
    uint16_t uuid16; 
    uint16_t end_handle;
    gatt_client_notification_t notification_listener;
} csis_client_characteristic_t;

typedef struct {
    btstack_linked_item_t item;
    gatt_service_client_connection_t basic_connection;
    btstack_packet_handler_t packet_handler;
    coordinated_set_identification_service_client_state_t  state;

    gatt_service_client_characteristic_t    characteristics_storage[CSIS_CHARACTERISTICS_MAX_COUNT];
    btstack_context_callback_registration_t gatt_query_can_send_now;

    hci_con_handle_t  con_handle;
    uint16_t          cid;
    uint16_t          mtu;
    
    // service
    uint16_t start_handle;
    uint16_t end_handle;
    
    csis_client_characteristic_t characteristics[CSIS_CHARACTERISTICS_MAX_COUNT];

    // used for memory capacity checking
    uint8_t  service_instances_num;
    uint8_t  characteristic_index;

    // remote sirk
    csis_sirk_calculation_state_t  remote_sirk_state;
    uint8_t remote_sirk[16];

    // cache remote values
    uint8_t read_value_status;
    uint8_t read_value_data;

    csis_member_lock_t coordinator_lock;

    // gatt client queries
    btstack_context_callback_registration_t can_send_query_registration;

} csis_client_connection_t;

typedef struct {
    bd_addr_t addr;
    bd_addr_type_t addr_type;
    uint8_t rsi[6];
} csis_client_rsi_entry_t;

/* API_START */

/**
 * @brief Init Coordinated Set Identification Service (CSIS) Client and register packet handler to receive events:
 * - LEAUDIO_SUBEVENT_CSIS_CLIENT_CONNECTED
 * - LEAUDIO_SUBEVENT_CSIS_CLIENT_DISCONNECTED
 * - LEAUDIO_SUBEVENT_CSIS_CLIENT_LOCK_WRITE_COMPLETE
 * - LEAUDIO_SUBEVENT_CSIS_CLIENT_REMOTE_LOCK
 * - LEAUDIO_SUBEVENT_CSIS_CLIENT_COORDINATED_SET_SIZE
 * - LEAUDIO_SUBEVENT_CSIS_CLIENT_RANK
 *
 * - LEAUDIO_SUBEVENT_CSIS_CLIENT_SIRK
 * - LEAUDIO_SUBEVENT_CSIS_CLIENT_RSI_MATCH
 *              
 * @param packet_handler
 */
void coordinated_set_identification_service_client_init(void);

/**
 * @brief Connect to remote CSIS Server. 
 * @param  con_handle
 * @param  packet_handler
 * @param  connection
 * @param  ascs_cid
 * @return ERROR_CODE_SUCCESS if the HCI connection with the given con_handle is found, otherwise
 *                ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER
 */
uint8_t coordinated_set_identification_service_client_connect(
        hci_con_handle_t con_handle, btstack_packet_handler_t packet_handler,
        csis_client_connection_t * connection,
        uint16_t * csis_cid);

/**
 * @brief Read SIRK from remote CSIS server. The SIRK value is reported via the LEAUDIO_SUBEVENT_CSIS_CLIENT_SIRK event.
 * @param  ascs_cid
 * @return ERROR_CODE_SUCCESS if successful, otherwise
 *                - ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER if the HCI connection with the given con_handle is found
 *                - ERROR_CODE_COMMAND_DISALLOWED if the client is not connected
 *                - ERROR_CODE_UNSUPPORTED_FEATURE_OR_PARAMETER_VALUE if no appropriate characteristic is found on the remote server
 */
uint8_t coordinated_set_identification_service_client_read_sirk(uint16_t ascs_cid);

/**
 * @brief Read lock from remote CSIS server. The value is reported via the LEAUDIO_SUBEVENT_CSIS_CLIENT_REMOTE_LOCK event.
 * @param  ascs_cid
 * @return ERROR_CODE_SUCCESS if successful, otherwise
 *                - ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER if the HCI connection with the given con_handle is found
 *                - ERROR_CODE_COMMAND_DISALLOWED if the client is not connected
 *                - ERROR_CODE_UNSUPPORTED_FEATURE_OR_PARAMETER_VALUE if no appropriate characteristic is found on the remote server
 */
uint8_t coordinated_set_identification_service_client_read_member_lock(uint16_t ascs_cid);

/**
 * @brief Write lock on remote CSIS server. The status of write is reported via the LEAUDIO_SUBEVENT_CSIS_WRITE_LOCK_COMPLETE event. 
 * @param  ascs_cid
 * @return ERROR_CODE_SUCCESS if successful, otherwise
 *                - ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER if the HCI connection with the given con_handle is found
 *                - ERROR_CODE_COMMAND_DISALLOWED if the client is not connected
 *                - ERROR_CODE_UNSUPPORTED_FEATURE_OR_PARAMETER_VALUE if no appropriate characteristic is found on the remote server
 */
uint8_t coordinated_set_identification_service_client_write_member_lock(uint16_t ascs_cid, csis_member_lock_t lock);

/**
 * @brief Read coordinated set size from remote CSIS server. The value is reported via the LEAUDIO_SUBEVENT_CSIS_CLIENT_COORDINATED_SET_SIZE event.
 * @param  ascs_cid
 * @return ERROR_CODE_SUCCESS if succesful, otherwise
 *                - ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER if the HCI connection with the given con_handle is found
 *                - ERROR_CODE_COMMAND_DISALLOWED if the client is not connected
 *                - ERROR_CODE_UNSUPPORTED_FEATURE_OR_PARAMETER_VALUE if no appropriate characteristic is found on the remote server
 */
uint8_t coordinated_set_identification_service_client_read_coordinated_set_size(uint16_t ascs_cid);

/**
 * @brief Read coordinator rank from remote CSIS server. The value is reported via the LEAUDIO_SUBEVENT_CSIS_CLIENT_RANK event.
 * @param  ascs_cid
 * @return ERROR_CODE_SUCCESS if successful, otherwise
 *                - ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER if the HCI connection with the given con_handle is found
 *                - ERROR_CODE_COMMAND_DISALLOWED if the client is not connected
 *                - ERROR_CODE_UNSUPPORTED_FEATURE_OR_PARAMETER_VALUE if no appropriate characteristic is found on the remote server
 */
uint8_t coordinated_set_identification_service_client_read_member_rank(uint16_t ascs_cid);

/**
 * @brief Get RSI from advertisement data
 * @param adv_data
 * @param adv_len
 * @param rsi
 * @return true if RSI was founnd
 */
bool coordinated_set_identification_service_client_get_adv_rsi(uint8_t const * const adv_data, uint8_t adv_len, uint8_t * const rsi);

/**
 * @brief Check if the RSI matches the given SIRK value. The result is reported via the LEAUDIO_SUBEVENT_CSIS_CLIENT_RSI_MATCH event. 
 * @param packet_handler
 * @param  rsi
 * @param sirk
 * @return ERROR_CODE_SUCCESS if successful, otherwise
 *                - ERROR_CODE_COMMAND_DISALLOWED if there is an ongoing RSI calculation
 */
uint8_t coordinated_set_identification_service_client_check_rsi(btstack_packet_handler_t packet_handler, const uint8_t * rsi, const uint8_t * sirk);


/**
 * @brief Find coordinated set members by SIRK. Prepare engine.
 * @param packet_handler
 * @param rsi_entries storage for buffering RSI from advertisements
 * @param num_entries number of entries
 * @param sirk
 * @return status
 */
uint8_t coordinated_set_identification_service_client_find_members(btstack_packet_handler_t packet_handler,
                                                                   csis_client_rsi_entry_t * entries,
                                                                  uint8_t num_entries,
                                                                  uint8_t const * const sirk);

/**
 * @brief Check if RSI in advertisement matches the given SIRK value. The result is reported via the LEAUDIO_SUBEVENT_CSIS_CLIENT_RSI_MATCH event.
 * @param packet_handler
 * @param addr      for LEAUDIO_SUBEVENT_CSIS_CLIENT_RSI_MATCH
 * @param addr_type for LEAUDIO_SUBEVENT_CSIS_CLIENT_RSI_MATCH
 * @param adv_data
 * @param adv_len
 * @return status
 */
uint8_t coordinated_set_identification_service_client_check_advertisement(btstack_packet_handler_t packet_handler, bd_addr_t addr, bd_addr_type_t addr_type,
                                                                     uint8_t const * const adv_data, uint8_t adv_len);

/**
 * @brief Check if RSI in advertisement matches the given SIRK value. The result is reported via the LEAUDIO_SUBEVENT_CSIS_CLIENT_RSI_MATCH event.
 * @param packet_handler
 * @param packet
 * @param size
 * @return status
 */
uint8_t coordinated_set_identification_service_client_check_hci_event(btstack_packet_handler_t packet_handler, uint8_t const * const packet, uint16_t size);

/**
 * @brief Deinit CSIS Client
 */
void coordinated_set_identification_service_client_deinit(void);

/* API_END */

#if defined __cplusplus
}
#endif

#endif

