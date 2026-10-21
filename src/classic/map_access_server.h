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
#include "classic/map.h"

#include "classic/obex.h"
#include "classic/obex_parser.h"
#include "classic/obex_message_builder.h"

// max name header len
#define MAP_ACCESS_SERVER_NAME_MAX_LEN 32

// max type header len
#define MAP_ACCESS_SERVER_TYPE_MAX_LEN 42

#define MAP_ACCESS_SERVER_OBEX_HEADER_BUFFER_MAX_SIZE 20

// max APP_PARAM_BUFFER len
#define MAP_ACCESS_SERVER_APP_PARAM_BUFFER_MAX_SIZE 200

typedef struct {
    uint8_t srm_value;
    uint8_t srmp_value;
} obex_srm_t;

typedef enum {
    MAP_AS_SRM_STATE_DISABLED = 0,
    MAP_AS_SRM_STATE_SEND_CONFIRM,
    MAP_AS_SRM_STATE_SEND_CONFIRM_WAIT,
    MAP_AS_SRM_STATE_ENABLED,
    MAP_AS_SRM_STATE_ENABLED_WAIT,
} map_access_server_srm_state_t;

typedef enum {
    MAP_AS_STATE_W4_OPEN,
    MAP_AS_STATE_W4_CONNECT_OPCODE,
    MAP_AS_STATE_W4_CONNECT_REQUEST,
    MAP_AS_STATE_SEND_CONNECT_RESPONSE_ERROR,
    MAP_AS_STATE_SEND_CONNECT_RESPONSE_SUCCESS,
    MAP_AS_STATE_CONNECTED,
    MAP_AS_STATE_W4_REQUEST,
    MAP_AS_STATE_W4_USER_DATA,
    MAP_AS_STATE_W4_GET_OPCODE,
    MAP_AS_STATE_W4_GET_REQUEST,
    MAP_AS_STATE_W4_PUT_OPCODE,
    MAP_AS_STATE_W4_PUT_REQUEST,
    MAP_AS_STATE_SEND_INTERNAL_RESPONSE,
    MAP_AS_STATE_SEND_RESPONSE_CONTINUE,
    MAP_AS_STATE_SEND_USER_RESPONSE,
    MAP_AS_STATE_SEND_DISCONNECT_RESPONSE,
    MAP_AS_STATE_ABOUT_TO_SEND,
} map_access_server_state_t;

typedef struct {
    uint8_t entry;
    uint16_t goep_cid;
    bd_addr_t bd_addr;
    hci_con_handle_t con_handle;
    bool     incoming;
    map_access_server_state_t state;
    obex_parser_t obex_parser;
    uint8_t obex_header_buffer[MAP_ACCESS_SERVER_OBEX_HEADER_BUFFER_MAX_SIZE];
    uint16_t map_supported_features;
    mas_folder_t map_server_dir;
    mas_folder_t  map_folder;
    // SRM
    obex_srm_t  obex_srm;
    map_access_server_srm_state_t srm_state;
    // request
    struct {
        char name[MAP_ACCESS_SERVER_NAME_MAX_LEN];
        char type[MAP_ACCESS_SERVER_TYPE_MAX_LEN];
        map_object_type_t object_type; // parsed from type string
        struct {
            uint32_t ConnectionID;
        } hdr;
        uint32_t continuation;
        obex_app_param_parser_t app_param_parser;
        uint8_t app_param_buffer[MAP_ACCESS_SERVER_APP_PARAM_BUFFER_MAX_SIZE];
        struct {
            uint16_t max_list_count;
            uint16_t list_start_offset;
            map_mse_time_t filter_period_begin;
            map_mse_time_t filter_period_end;
            map_string_t filter_recipient;
            uint8_t attachment;
            uint8_t notification_status;
            uint8_t mas_instance_id;
            uint8_t charset;
            uint8_t status_indicator;
            uint8_t status_value;
            map_mse_time_t last_activity;
            uint8_t chat_state;
            map_conversation_id_t conversation_id;
            uint32_t notification_filter_mask;
            uint32_t map_supported_features;
            map_message_handle_t message_handle;
            uint8_t modify_text;
        } app_params;
    } request;

    // response
    struct {
        uint8_t code;
        char *hdr_name; // pointer to a name string for the response header provided by the application or NULL
        char *hdr_type; // pointer to a type string for the response header provided by the application or NULL
        bool SRMP_wait;
        bool hdr_finalized; // all header data set?

        uint16_t body_len;
        const uint8_t* body_data;
        bool folder_version_set;

        map_application_parameters_t * app_params;
    } response;
} map_server_connection_t;

/* API_START */
/**
 * @brief Init MAP Access Server
 * @param connections storage for MAP server connections
 * @param connections_num max num connections that can be stored
 * @param packet_handler
 * @param rfcomm_channel_nr
 * @param l2cap_psm
 */
void map_access_server_init(uint8_t connections_num, map_server_connection_t * connections,
                            btstack_packet_handler_t packet_handler, uint8_t rfcomm_channel_nr, uint16_t l2cap_psm);

/**
 * @brief Get max size for body
 * @note should be called after setting app params to get actual max body size
 * @param map_cid
 * @return
 */
uint16_t map_access_server_get_max_body_size(uint16_t map_cid);

/**
 * @brief Set Name, Type and SRMP Wait flag for response
 * @param map_cid
 * @param hdr_name
 * @param type_name
 * @param SRMP_wait
 * @return
 */
uint8_t map_access_server_set_response_type_and_name(uint16_t map_cid, char* hdr_name, char* type_name, bool SRMP_wait);

/**
 * @brief Send app_params without body
 * @param map_cid
 * @param app_params
 * @param response_code
 * @return
 */
uint16_t map_access_server_send_response(uint16_t map_cid, map_application_parameters_t * app_params, uint8_t response_code);

/**
 * @brief Send application parameters with body data
 * @details A Continue response uses an OBEX Body header. A final response with
 * body data uses an OBEX End-of-Body header.
 * @param map_cid
 * @param app_params
 * @param response_code
 * @param continuation provided in next event for next get request
 * @param body_len length of body data
 * @param body body data; may be NULL if body_len is zero
 * @return
 */
uint16_t map_access_server_send_response_with_body(uint16_t map_cid, map_application_parameters_t * app_params, uint8_t response_code, uint32_t continuation, size_t body_len, const uint8_t* body);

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
/* API_END */

#if defined __cplusplus
}
#endif
#endif // MAP_ACCESS_SERVER_H
