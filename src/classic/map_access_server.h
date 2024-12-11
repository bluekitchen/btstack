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
 *  @brief TODO
 */

#ifndef MAP_ACCESS_SERVER_H
#define MAP_ACCESS_SERVER_H

#if defined __cplusplus
extern "C" {
#endif
#include "btstack_config.h"
#include "btstack_defines.h"
#include "classic/map_access_app_params.h"

// BT SIG Mapp Access Server Spec tests up to 2 open connections
#define MAS_MAX_CONNECTIONS 2

// max name header len
#define MAP_SERVER_MAX_NAME_LEN 32

// max type header len
#define MAP_SERVER_MAX_TYPE_LEN 42

#define MAP_SERVER_MAX_OBEX_HEADER_BUF 20

// max APP_PARAM_BUFFER len
#define MAP_SERVER_MAX_APP_PARAM_BUFFER 200



// max search value len
#define MAP_SERVER_MAX_SEARCH_VALUE_LEN 32

// we asume our own MAS ConnectionIDs are in the range of 1..31 max
#define HIGHEST_MAS_CONNECTION_ID_VALUE 31

    /* API_START */

    // lengths
#define BT_UINT128_LEN_BYTES 16
// should be 32 - but - BT SIG PTS Test tool expects the version as a 16-bytes binary representation like BT SIG PBAP
// but doesnt accept the BT SIG MAP Spec's up to 32 bytes human-readable hex string
#define BT_UINT128_HEX_LEN_BYTES 16

typedef uint8_t mas_string_t[MAP_SERVER_MAX_TYPE_LEN];
typedef uint8_t mas_utf8_t[MAP_SERVER_MAX_TYPE_LEN];
typedef uint8_t mas_uint128hex_t[BT_UINT128_HEX_LEN_BYTES];
typedef uint8_t mas_uint64_t[8];
typedef uint8_t mas_uint64hex_t[16+1]; // \0 terminated?
typedef uint8_t mas_UTCstmpoffstr_t[20];

// MAP Format
typedef enum {
    MAP_FORMAT_MSG_10 = 0,
    MAP_FORMAT_MSG_11
} map_format_msg_t;

// MAP Object Types
typedef enum {
    MAP_OBJECT_TYPE_INVALID = 0,
    MAP_OBJECT_TYPE_UNKNOWN,
    MAP_OBJECT_TYPE_GET_FOLDER_LISTING,
    MAP_OBJECT_TYPE_GET_MSG_LISTING,
    MAP_OBJECT_TYPE_GET_CONVO_LISTING,
    MAP_OBJECT_TYPE_GET_MAS_INSTANCE_INFORMATION,
    MAP_OBJECT_TYPE_GET_MESSAGE,
    MAP_OBJECT_TYPE_PUT_MESSAGE_STATUS,
    MAP_OBJECT_TYPE_PUT_MESSAGE_UPDATE,
    MAP_OBJECT_TYPE_PUT_MESSAGE,
    MAP_OBJECT_TYPE_PUT_MESSAGE_CONTINUE,
#ifdef MAP_PTS_BUG_TC_MAP_OLD_MAP_MSE_GOEP_SRM_BV_04
    MAP_OBJECT_TYPE_PUT_EMPTY,
#endif
    MAP_OBJECT_TYPE_PUT_NOTIFICATION_REGISTRATION,
    MAP_OBJECT_TYPE_PUT_SET_NOTIFICATION_FILTER,
    MAP_OBJECT_TYPE_PUT_OWNER_STATUS
} map_object_type_t;

// MAP Folders
typedef enum {
    MAS_FOLDER_MIN, MAS_FOLDER_INVALID = 0,
    MAS_FOLDER_ROOT,
    MAS_FOLDER_TELECOM,
    MAS_FOLDER_TELECOM_MSG, 
    MAS_FOLDER_TELECOM_MSG_INBOX,
    MAS_FOLDER_TELECOM_MSG_OUTBOX,
    MAS_FOLDER_TELECOM_MSG_DRAFT,
    MAS_FOLDER_TELECOM_MSG_SENT,
    MAS_FOLDER_MAX,
} mas_folder_t;

enum msg_status_read { no, yes };

/**
 * @brief Init MAP Access Server
 * @param packet_handler
 * @param rfcomm_channel_nr
 * @param l2cap_psm
 */
void map_access_server_init(btstack_packet_handler_t packet_handler, uint8_t rfcomm_channel_nr, uint16_t l2cap_psm);

/**
 * @brief Set app param for response
 * @note Only one response can be prepared in parallel
 * @param map_cid
 * @param app_param
 * @param param
 * @return
 */
uint8_t map_access_server_set_response_app_param(uint16_t map_cid, map_app_params_t app_param, void* param);

/**
 * @brief Set Name, Type and SRMP Wait flag for response
 * @param map_cid
 * @param hdr_name
 * @param type_name
 * @param SRMP_wait
 */
void map_access_server_set_response_type_and_name(uint16_t map_cid, char* hdr_name, char* type_name, bool SRMP_wait);

/**
 * @brief Get max size for body
 * @note should be called after setting app params to get actual max body size
 * @param map_cid
 * @return
 */
uint16_t map_access_server_get_max_body_size(uint16_t map_cid);

/**
 * @brief Send response without body
 * @param map_cid
 * @param response_code
 * @return
 */
uint16_t map_access_server_send_response(uint16_t map_cid, uint8_t response_code);

/**
 * @brief Send response with provided body. Body will be sent in multiple OBEX messages if needed
 * @param map_cid
 * @param response_code
 * @param continuation provided in next event for next get request
 * @param body_len
 * @param body
 * @return
 */
uint16_t map_access_server_send_response_with_body(uint16_t map_cid, uint8_t response_code, uint32_t continuation, size_t body_len, const uint8_t* body);

/**
 * @brief Get description for message direction for a given folder path
 * @param path
 * @return
 */

const char* map_access_server_get_folder_message_listing_direction(char* path);

/**
 * @brief Get description for sent flag for a given folder path
 * @param path
 * @return
 */
const char* map_access_server_get_folder_message_listing_sent(char* path);


#if defined __cplusplus
}
#endif
#endif // MAP_ACCESS_SERVER_H
