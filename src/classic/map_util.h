/*
 * Copyright (C) 2019 BlueKitchen GmbH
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
 * FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL MATTHIAS
 * RINGWALD OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT,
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

#ifndef MAP_UTIL_H
#define MAP_UTIL_H

#if defined __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include "btstack_config.h"
#include "classic/map.h"

#include "yxml.h"
#include "btstack_tlv_builder.h"

/* API_START */

#define ISO_8601_LENGTH                  20
/**
 * @brief Create SDP record for Message Access Service
 * @param service
 * @param service_record_handle
 * @param instance_id
 * @param rfcomm_channel_nr
 * @param goep_l2cap_psm
 * @param supported_message_types
 * @param supported_features
 * @param name
 */

    void map_util_create_access_service_sdp_record(uint8_t* service, uint32_t service_record_handle, uint8_t instance_id,
        uint8_t rfcomm_channel_nr, uint16_t goep_l2cap_psm, uint8_t supported_message_types, uint32_t supported_features, const char* name);


/**
 * @brief Create SDP record for Message Notification Service
 * @param service
 * @param service_record_handle
 * @param instance_id
 * @param rfcomm_channel_nr
 * @param goep_l2cap_psm
 * @param supported_message_types
 * @param supported_features
 * @param name
 */

void map_util_create_notification_service_sdp_record(uint8_t * service, uint32_t service_record_handle, uint8_t instance_id,
                                                     uint8_t rfcomm_channel_nr, uint16_t goep_l2cap_psm, map_message_type_t supported_message_types, uint32_t supported_features, const char * name);

/**
 * @brief XML parser for message listing
 */

typedef enum {
    MAP_UTIL_PARSER_TYPE_INVALID = 0,
    MAP_UTIL_PARSER_TYPE_FOLDER_LISTING,
    MAP_UTIL_PARSER_TYPE_MESSAGE_LISTING,
    MAP_UTIL_PARSER_TYPE_CONVERSATION_LISTING,
} map_util_xml_parser_type;

typedef struct {
    btstack_packet_handler_t callback;
    uint16_t cid;
    yxml_t   xml_parser;
    uint8_t  payload_type;
    uint8_t  xml_buffer[50];
    int      cur_attr;
    char     attr_val[MAP_MAX_VALUE_LEN];
    union {
        struct {
            int message_found;
            map_message_type_t   msg_type;
            map_message_status_t msg_status;
            map_message_handle_t msg_handle;
            map_conversation_id_t conv_id;
            char datetime[ISO_8601_LENGTH + 1];
        } msg_listing;
        struct {
            int conv_found;
            map_conversation_id_t conv_id;
        } conv_listing;
        struct {
            int folder_found;
            int name_found;
            char name[MAP_MAX_VALUE_LEN];
        } folder_listing;
    };
} map_util_xml_parser;

void map_util_xml_parser_init (map_util_xml_parser      *mu_parser,
                               map_util_xml_parser_type  payload_type,
                               btstack_packet_handler_t  callback,
                               uint16_t cid);
void map_util_xml_parser_parse (map_util_xml_parser *mu_parser,
                                const uint8_t       *data,
                                uint16_t             data_len);


/**
 * @brief Init response
 * @note Only one response can be prepared in parallel
 * @param response
 */
void map_util_app_param_init_header(map_application_parameters_t * app_params);

/**
 * Set MaxListCount application parameter
 * @param app_params
 * @param max_list_count 0x0000 to 0xFFFF
 */
void map_util_app_param_set_max_list_count(map_application_parameters_t * app_params, uint16_t max_list_count);

/**
 * Set ListStartOffset application parameter
 * @param app_params
 * @param list_start_offset 0x0000 to 0xFFFF
 */
void map_util_app_param_set_list_start_offset(map_application_parameters_t * app_params, uint16_t list_start_offset);

/**
 * Set NewMessage application parameter
 * @param app_params
 * @param new_message OFF: false, ON: true
 */
void map_util_app_param_set_new_message(map_application_parameters_t * app_params, bool new_message);

/**
 * Set ListingSize application parameter
 * @param app_params
 * @param listing_size 0x0000 to 0xFFFF
 */
void map_util_app_param_set_listing_size(map_application_parameters_t * app_params, uint16_t listing_size);

/**
 * Set MSETime application parameter
 * @param app_params
 * @param mse_time format "YYYYMMDDTHHMMSS±HHMM"
 */
void map_util_app_param_set_mse_time(map_application_parameters_t * app_params, const char * mse_time);

/**
 * Set DatabaseIdentifier application parameter
 * @param app_params
 * @param database_id_hex max 32 bytes
 */
//void map_util_app_param_set_database_identifier_hex(map_application_parameters_t * app_params, const char * database_id_hex);

/**
 * Set DatabaseIdentifier application parameter
 * @param app_params
 * @param database_id max 16 bytes
 */
void map_util_app_param_set_database_identifier(map_application_parameters_t * app_params, const map_database_id_t database_id);


/**
 * Set ConversationListingVersionCounter application parameter
 * @param app_params
 * @param listing_version_counter_hex max 32 bytes
 */
//void map_util_app_param_set_conversation_listing_version_counter_hex(map_application_parameters_t * app_params, const char * listing_version_counter_hex);

/**
 * Set ConversationListingVersionCounter application parameter
 * @param app_params
 * @param listing_version_counter_hex max 16 bytes
 */
void map_util_app_param_set_conversation_listing_version_counter(map_application_parameters_t * app_params, const map_conversation_listing_version_counter_t listing_version_counter);


/**
 * Set ConversationID application parameter
 * @param app_params
 * @param conversation_id_hex max 32 bytes
 */
//void map_util_app_param_set_conversation_id_hex(map_application_parameters_t * app_params, const char * conversation_id_hex);

/**
 * Set ConversationID application parameter
 * @param app_params
 * @param conversation_id max 16 bytes
 */
void map_util_app_param_set_conversation_id(map_application_parameters_t * app_params, const map_conversation_id_t conversation_id);

/**
 * Set FolderVersionCounter application parameter
 * @param app_params
 * @param folder_version_counter_hex max 32 bytes
 */
//void map_util_app_param_set_folder_version_counter_hex(map_application_parameters_t * app_params, const char * folder_version_counter_hex);

/**
 * Set FolderVersionCounter application parameter
 * @param app_params
 * @param folder_version_counter max 16 bytes
 */
void map_util_app_param_set_folder_version_counter(map_application_parameters_t * app_params, map_folder_version_counter_t folder_version_counter);


/**
 * Set OwnerUCI application parameter
 * @param app_params
 * @param owner_uci
 */
void map_util_app_param_set_owner_uci(map_application_parameters_t * app_params, const char * owner_uci);

/**
 * Set StatusIndicator application parameter
 * @param app_params
 * @param status_indicator
 */
void map_util_app_param_set_status_indicator(map_application_parameters_t * app_params, map_app_param_sub_status_indicator_t status_indicator);

/**
 * Set StatusValue application parameter
 * @param app_params
 * @param status_value
 */
void map_util_app_param_set_status_value(map_application_parameters_t * app_params, map_app_param_sub_status_value_t status_value);

/**
 * Set Charset application parameter
 * @param app_params
 * @param charset
 */
void map_util_app_param_set_charset(map_application_parameters_t * app_params, map_app_param_sub_charset_t charset);

/**
 * Set MessageHandle application parameter
 * @param app_params
 * @param message_handle_hex
 */
//void map_util_app_param_set_message_handle_hex(map_application_parameters_t * app_params, const char * message_handle_hex);

/**
 * Set MessageHandle application parameter
 * @param app_params
 * @param message_handle
 */
void map_util_app_param_set_message_handle(map_application_parameters_t * app_params, const map_message_handle_t message_handle);

/**
 * Set Attachment application parameter
 * @param app_params
 * @param attachment
 */
void map_util_app_param_set_attachment(map_application_parameters_t * app_params, map_app_param_sub_attachment_t attachment);

/**
 * Set ModifyText application parameter
 * @param app_params
 * @param modify_text
 */
void map_util_app_param_set_modify_text(map_application_parameters_t * app_params, map_app_param_sub_modify_text_t modify_text);

/**
 * Set ExtendedData application parameter
 * @param app_params
 * @param extended_data
 */
void map_util_app_param_set_extended_data(map_application_parameters_t * app_params, const char * extended_data);

/**
 * Set PresenceAvailability application parameter
 * @param app_params
 * @param presence_availability  0 to 255
 */
void map_util_app_param_set_presence_availability(map_application_parameters_t * app_params, uint8_t presence_availability);

/**
 * Set ChatState application parameter
 * @param app_params
 * @param chat_state  0 to 255
 */
void map_util_app_param_set_chat_state(map_application_parameters_t * app_params, uint8_t chat_state);


/* API_END */

// only for testing
    
void map_message_str_to_handle(const char * value, map_message_handle_t * msg_handle);
void map_conversation_id_to_str(char* p, const map_conversation_id_t conversation_id);

#if defined __cplusplus
}
#endif
#endif
