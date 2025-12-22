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
 * @title Volume Offset Control Service Server
 * 
 */

#ifndef VOLUME_OFFSET_CONTROL_SERVICE_SERVER_H
#define VOLUME_OFFSET_CONTROL_SERVICE_SERVER_H

#include <stdint.h>
#include "le-audio/le_audio.h"
#include "le-audio/gatt-service/volume_offset_control_service_util.h"

#if defined __cplusplus
extern "C" {
#endif

/**
 * @text The Volume Offset Control Service allows to query your device's volume offset settings such as a Bluetooth 
 * audio stream, microphone, etc. 
 * 
 * To use with your application, add `#import <volume_offset_control_service.gatt>` to your .gatt file. 
 *
 */
#ifndef MAX_NR_VOCS_SERVER_SERVICES
#define MAX_NR_VOCS_SERVER_SERVICES                            5
#endif

#define VOCS_ERROR_CODE_INVALID_CHANGE_COUNTER          0x80
#define VOCS_ERROR_CODE_OPCODE_NOT_SUPPORTED            0x81
#define VOCS_ERROR_CODE_VALUE_OUT_OF_RANGE              0x82

struct vocs_service;

typedef struct {
    uint16_t  value_handle;
    uint16_t  client_configuration_handle;
} vocs_characteristic_t;

typedef struct {
    hci_con_handle_t con_handle;

    att_service_handler_t service_handler;
    uint16_t configurations[VOCS_CHARACTERISTICS_NUM];

    btstack_context_callback_registration_t  scheduled_tasks_callback;
    uint8_t scheduled_tasks;

    struct vocs_service * service;
} vocs_server_connection_t;


typedef struct vocs_service {
    btstack_linked_item_t item;

    // service
    att_service_handler_t service_handler;
    uint16_t start_handle;
    uint16_t end_handle;
    uint16_t service_id;

    vocs_characteristic_t  characteristics[VOCS_CHARACTERISTICS_NUM];

    // ORG_BLUETOOTH_CHARACTERISTIC_OFFSET_STATE
    int16_t  volume_offset;
    uint8_t  volume_offset_state_change_counter;

    // ORG_BLUETOOTH_CHARACTERISTIC_AUDIO_LOCATION
    uint32_t audio_location;

    // ORG_BLUETOOTH_CHARACTERISTIC_VOLUME_OFFSET_CONTROL_POINT

    // ORG_BLUETOOTH_CHARACTERISTIC_AUDIO_OUTPUT_DESCRIPTION
    uint8_t audio_output_description_len;
    char     audio_output_description[MAX_SIZE_VOCS_AUDIO_OUTPUT_DESCRIPTION];

    btstack_packet_handler_t event_callback;

    uint16_t connections_max_num;
    vocs_server_connection_t * connections;
} vocs_server_service_t;

/* API_START */
/**
 * @brief Init Volume Offset Control Service Server with ATT DB. Event emitted to the event callback of the vocs_server_connection_t struct:
 * - LEAUDIO_SUBEVENT_VOCS_SERVER_VOLUME_OFFSET
 * - LEAUDIO_SUBEVENT_VOCS_SERVER_AUDIO_LOCATION
 * - LEAUDIO_SUBEVENT_VOCS_SERVER_AUDIO_OUTPUT_DESCRIPTION
 * -
 */
void volume_offset_control_service_server_init(void);

/**
 * @brief Register individual VOCS Service
 * @param service
 * @param packet_handler
 * @param connections_num
 * @param connections array of vocs_server_connection_t for storage
 * @param out_service_id
 */
void volume_offset_control_service_server_register_service(
        vocs_server_service_t * service, btstack_packet_handler_t packet_handler,
        uint16_t connections_num, vocs_server_connection_t * connections, uint16_t * out_service_id);


/**
 * @brief Set volume offset of the VOCS service. If successful, all registered clients will be notified of change.
 * @param vocs_cid service id
 * @param volume_offset 
 * @return status ERROR_CODE_SUCCESS if successful
 */
uint8_t volume_offset_control_service_server_set_volume_offset(uint16_t vocs_cid, int16_t volume_offset);

/**
 * @brief Set audio location of the VOCS service. If successful, all registered clients will be notified of change.
 * @param vocs_cid service id
 * @param audio_location see VOCS_AUDIO_LOCATION_* defines above
 * @return status ERROR_CODE_SUCCESS if successful
 */
uint8_t volume_offset_control_service_server_set_audio_location(uint16_t vocs_cid, uint32_t audio_location);

/**
 * @brief Set audio output description of the VOCS service. If successful, all registered clients will be notified of change.
 * @param vocs_cid service id
 * @param audio_output_desc
 * @return status ERROR_CODE_SUCCESS if successful
 */
uint8_t volume_offset_control_service_server_set_audio_output_description(uint16_t vocs_cid, const char * audio_output_desc);

/* API_END */

#if defined __cplusplus
}
#endif

#endif

