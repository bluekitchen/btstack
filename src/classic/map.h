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

#ifndef MAP_H
#define MAP_H

#if defined __cplusplus
extern "C" {
#endif
 
#include "btstack_config.h"
#include "btstack_tlv_builder.h"
#include <stdint.h>

/* API_START */
#define MAP_MAX_VALUE_LEN                33   // conversation handle * 2 + 1 for zero-termination
#define MAP_MESSAGE_HANDLE_SIZE          8
#define MAP_CONVERSATION_ID_SIZE         16
#define MAP_DATABASE_ID_SIZE             16
#define MAP_CONVERSATION_LISTING_VERSION_COUNTER_SIZE 16
#define MAP_FOLDER_VERSION_COUNTER_SIZE  16
/**
 * @brief MAP Message handle
 */
typedef uint8_t map_message_handle_t[MAP_MESSAGE_HANDLE_SIZE];

/**
 * @brief MAP Conversation ID
 */
typedef uint8_t map_conversation_id_t[MAP_CONVERSATION_ID_SIZE];

/**
 * @brief MAP Database Identifier
 */
typedef uint8_t map_database_id_t[MAP_DATABASE_ID_SIZE];

/**
 * @brief MAP Conversation Listing Version Counter
 */
typedef uint8_t map_conversation_listing_version_counter_t[MAP_CONVERSATION_LISTING_VERSION_COUNTER_SIZE];

/**
 * @brief MAP Folder Version Counter
 */
typedef uint8_t map_folder_version_counter_t[MAP_FOLDER_VERSION_COUNTER_SIZE];


typedef enum {
    MAP_MESSAGE_TYPE_UNKNOWN = 0,
    MAP_MESSAGE_TYPE_EMAIL,
    MAP_MESSAGE_TYPE_SMS_GSM,
    MAP_MESSAGE_TYPE_SMS_CDMA,
    MAP_MESSAGE_TYPE_MMS,
    MAP_MESSAGE_TYPE_IM,
    MAP_MESSAGE_TYPE_MAX
} map_message_type_t;

typedef enum {
    MAP_MESSAGE_STATUS_UNREAD = 0,
    MAP_MESSAGE_STATUS_READ,
    MAP_MESSAGE_STATUS_UNKNOWN
} map_message_status_t;

typedef enum {
    MAP_RECEPTION_STATUS_COMPLETE,    // Complete message has been received by the MSE
    MAP_RECEPTION_STATUS_FRACTIONED,  // Only a part of the message has been received by the MSE (e.g., fractioned email of push-service)
    MAP_RECEPTION_STATUS_NOTIFICATION // Only a notification of the message has been received by the MSE
} map_reception_status_t;

typedef enum {
    MAP_FEATURE_NOTIFICATION_REGISTRATION = 0,
    MAP_FEATURE_NOTIFICATION,
    MAP_FEATURE_BROWSING,
    MAP_FEATURE_UPLOADING,
    MAP_FEATURE_DELETE,
    MAP_FEATURE_INSTANCE_INFORMATION,
    MAP_FEATURE_EXTENDED_EVENT_REPORT_1_1,
    MAP_FEATURE_EVENT_REPORT_VERSION_1_2,
    MAP_FEATURE_MESSAGE_FORMAT_VERSION_1_1,
    MAP_FEATURE_MESSAGES_LISTING_FORMAT_VERSION_1_1,
    MAP_FEATURE_PERSISTENT_MESSAGE_HANDLES,
    MAP_FEATURE_DATABASE_IDENTIFIER,
    MAP_FEATURE_FOLDER_VERSION_COUNTER,
    MAP_FEATURE_CONVERSATION_VERSION_COUNTERS,
    MAP_FEATURE_PARTICIPANT_PRESENCE_CHANGE_NOTIFICATION,
    MAP_FEATURE_PARTICIPANT_CHAT_STATE_CHANGE_NOTIFICATION,
    MAP_FEATURE_PBAP_CONTACT_CROSS_REFERENCE,
    MAP_FEATURE_NOTIFICATION_FILTERING,
    MAP_FEATURE_UTC_OFFSET_TIMESTAMP_FORMAT,
    MAP_FEATURE_MAPSUPPORTEDFEATURES_IN_CONNECT_REQUEST,
    MAP_FEATURE_CONVERSATION_LISTING,
    MAP_FEATURE_OWNER_STATUS_BIT,
    MAP_FEATURE_MESSAGE_FORWARDING
} map_feature_t;

typedef struct {
    char handle[MAP_MESSAGE_HANDLE_SIZE];
    char datetime[MAP_MAX_VALUE_LEN];
    
    char subject[MAP_MAX_VALUE_LEN];
    char sender_name[MAP_MAX_VALUE_LEN];
    char sender_addressing[MAP_MAX_VALUE_LEN];
    
    map_message_type_t type;
    
    uint16_t attachment_size;
    uint8_t flags; // 0 - read, 1 - text
} map_message_t;

// max type header len
#define MAP_ACCESS_MAX_TYPE_LEN 42
#define BT_UINT128_LEN_BYTES 16
// should be 32 - but - BT SIG PTS Test tool expects the version as a 16-bytes binary representation like BT SIG PBAP
// but doesnt accept the BT SIG MAP Spec's up to 32 bytes human-readable hex string
#define BT_UINT128_LEN_BYTES 16
#define BT_UINT128hex_LEN_BYTES 32

// MAP Supported Features
#define MAP_SUPPORTED_FEATURES_NOTIFICATION_REGISTRATION                    (1 <<  0) // Notification Registration
#define MAP_SUPPORTED_FEATURES_NOTIFICATION                                 (1 <<  1) // Notification
#define MAP_SUPPORTED_FEATURES_BROWSING                                     (1 <<  2) // Browsing
#define MAP_SUPPORTED_FEATURES_UPLOADING                                    (1 <<  3) // Uploading
#define MAP_SUPPORTED_FEATURES_DELETE                                       (1 <<  4) // Delete
#define MAP_SUPPORTED_FEATURES_INSTANCE_INFORMATION                         (1 <<  5) // Instance Information
#define MAP_SUPPORTED_FEATURES_EXTENDED_EVENT_REPORT_1_1                    (1 <<  6) // Extended Event Report 1.1
#define MAP_SUPPORTED_FEATURES_EVENT_REPORT_VERSION_1_2                     (1 <<  7) // Event Report Version 1.2
#define MAP_SUPPORTED_FEATURES_MESSAGE_FORMAT_VERSION_1_1                   (1 <<  8) // Message Format Version 1.1
#define MAP_SUPPORTED_FEATURES_MESSAGES_LISTING_FORMAT_VERSION_1_1          (1 <<  9) // Messages-Listing Format Version 1.1
#define MAP_SUPPORTED_FEATURES_PERSISTENT_MESSAGE_HANDLES                   (1 << 10) // Persistent Message Handles
#define MAP_SUPPORTED_FEATURES_DATABASE_IDENTIFIER                          (1 << 11) // Database Identifier
#define MAP_SUPPORTED_FEATURES_FOLDER_VERSION_COUNTER                       (1 << 12) // Folder Version Counter
#define MAP_SUPPORTED_FEATURES_CONVERSATION_VERSION_COUNTERS                (1 << 13) // Conversation Version Counters
#define MAP_SUPPORTED_FEATURES_PARTICIPANT_PRESENCE_CHANGE_NOTIFICATION     (1 << 14) // Participant Presence Change Notification
#define MAP_SUPPORTED_FEATURES_PARTICIPANT_CHAT_STATE_CHANGE_NOTIFICATION   (1 << 15) // Participant Chat State Change Notification
#define MAP_SUPPORTED_FEATURES_PBAP_CONTACT_CROSS_REFERENCE                 (1 << 16) // PBAP Contact Cross Reference
#define MAP_SUPPORTED_FEATURES_NOTIFICATION_FILTERING                       (1 << 17) // Notification Filtering
#define MAP_SUPPORTED_FEATURES_UTC_OFFSET_TIMESTAMP_FORMAT                  (1 << 18) // UTC Offset Timestamp Format
#define MAP_SUPPORTED_FEATURES_MAPSUPPORTEDFEATURES_IN_CONNECT_REQUEST      (1 << 19) // Reserved
#define MAP_SUPPORTED_FEATURES_CONVERSATION_LISTING                         (1 << 20) // Conversation listing
#define MAP_SUPPORTED_FEATURES_OWNER_STATUS                                 (1 << 21) // Owner status
#define MAP_SUPPORTED_FEATURES_MESSAGE_FORWARDING                           (1 << 22) // Message Forwarding
#define MAP_SUPPORTED_FEATURES_UNACKNOWLEDGED_MESSAGE_INDICATION            (1 << 23) // PTS: UnacknowledgedMessageIndication???
#define MAP_SUPPORTED_FEATURES_EVENTREPORT_1_3                              (1 << 24) // PTS: EventReport_1_3 ???
#define MAP_SUPPORTED_FEATURES_ALL                                          0x1FFFFFF  // we support all features

// SupportedMessageTypes
#define MAP_SUPPORTED_MESSAGE_TYPE_EMAIL                                    (1 << 0) //  EMAIL
#define MAP_SUPPORTED_MESSAGE_TYPE_SMS_GSM                                  (1 << 1) //  SMS_GSM
#define MAP_SUPPORTED_MESSAGE_TYPE_SMS_CDMA                                 (1 << 2) //  SMS_CDMA
#define MAP_SUPPORTED_MESSAGE_TYPE_MMS                                      (1 << 3) //  MMS
#define MAP_SUPPORTED_MESSAGE_TYPE_IM                                       (1 << 4) //  IM

// MAP vCardSelectorOperator
#define MAP_MSG_SELECTOR_OPERATOR_OR          0
#define MAP_MSG_SELECTOR_OPERATOR_AND         1

typedef uint8_t map_string_t[MAP_ACCESS_MAX_TYPE_LEN];
typedef uint8_t map_utf8_t[MAP_ACCESS_MAX_TYPE_LEN];
typedef uint8_t map_uint128_t[BT_UINT128_LEN_BYTES];
typedef uint8_t map_uint128hex_t[BT_UINT128hex_LEN_BYTES];
typedef uint8_t map_uint64_t[8];
typedef uint8_t map_uint64hex_t[16 + 1]; // \0 terminated?
typedef uint8_t map_UTCstmpoffstr_t[20];

// Data extracted from "Message Access Profile"
// Bluetooth  Profile Specification
// *  Revision : v1.4.2
// *  Revision Date : 2019 - 08 - 13
// *  Group Prepared By : Audio, Telephony, and Automotive Working Group

typedef enum {
    MAP_APP_PARAM_MAX_LIST_COUNT = 0x01,
    MAP_APP_PARAM_LIST_START_OFFSET = 0x02,
    MAP_APP_PARAM_FILTER_MESSAGE_TYPE = 0x03,
    MAP_APP_PARAM_FILTER_PERIOD_BEGIN = 0x04,
    MAP_APP_PARAM_FILTER_PERIOD_END = 0x05,
    MAP_APP_PARAM_FILTER_READ_STATUS = 0x06,
    MAP_APP_PARAM_FILTER_RECIPIENT = 0x07,
    MAP_APP_PARAM_FILTER_ORIGINATOR = 0x08,
    MAP_APP_PARAM_FILTER_PRIORITY = 0x09,
    MAP_APP_PARAM_ATTACHMENT = 0x0A,
    MAP_APP_PARAM_TRANSPARENT = 0x0B,
    MAP_APP_PARAM_RETRY = 0x0C,
    MAP_APP_PARAM_NEW_MESSAGE = 0x0D,
    MAP_APP_PARAM_NOTIFICATION_STATUS = 0x0E,
    MAP_APP_PARAM_MAS_INSTANCE_ID = 0x0F,
    MAP_APP_PARAM_PARAMETER_MASK = 0x10,
    MAP_APP_PARAM_FOLDER_LISTING_SIZE = 0x11,
    MAP_APP_PARAM_LISTING_SIZE = 0x12,
    MAP_APP_PARAM_SUBJECT_LENGTH = 0x13,
    MAP_APP_PARAM_CHARSET = 0x14,
    MAP_APP_PARAM_FRACTION_REQUEST = 0x15,
    MAP_APP_PARAM_FRACTION_DELIVER = 0x16,
    MAP_APP_PARAM_STATUS_INDICATOR = 0x17,
    MAP_APP_PARAM_STATUS_VALUE = 0x18,
    MAP_APP_PARAM_MSE_TIME = 0x19,
    MAP_APP_PARAM_DATABASE_IDENTIFIER = 0x1A,
    MAP_APP_PARAM_CONVERSATION_LISTING_VERSION_COUNTER = 0x1B,
    MAP_APP_PARAM_PRESENCE_AVAILABILITY = 0x1C,
    MAP_APP_PARAM_PRESENCE_TEXT = 0x1D,
    MAP_APP_PARAM_LAST_ACTIVITY = 0x1E,
    MAP_APP_PARAM_FILTER_LAST_ACTIVITY_BEGIN = 0x1F,
    MAP_APP_PARAM_FILTER_LAST_ACTIVITY_END = 0x20,
    MAP_APP_PARAM_CHAT_STATE = 0x21,
    MAP_APP_PARAM_CONVERSATION_ID = 0x22,
    MAP_APP_PARAM_FOLDER_VERSION_COUNTER = 0x23,
    MAP_APP_PARAM_FILTER_MESSAGE_HANDLE = 0x24,
    MAP_APP_PARAM_NOTIFICATION_FILTER_MASK = 0x25,
    MAP_APP_PARAM_CONVPARAMETER_MASK = 0x26,
    MAP_APP_PARAM_OWNER_UCI = 0x27,
    MAP_APP_PARAM_EXTENDED_DATA = 0x28,
    MAP_APP_PARAM_MAP_SUPPORTED_FEATURES = 0x29,
    MAP_APP_PARAM_MESSAGE_HANDLE = 0x2A,
    MAP_APP_PARAM_MODIFY_TEXT = 0x2B,
} map_app_params_t;

typedef enum {
    MAP_APP_PARAM_SUB_FILTER_MESSAGE_TYPE_NO_FILTER = 0,
    MAP_APP_PARAM_SUB_FILTER_MESSAGE_TYPE_NO_SMS_GSM = 1 << 0,
    MAP_APP_PARAM_SUB_FILTER_MESSAGE_TYPE_NO_SMS_CDMA = 1 << 1,
    MAP_APP_PARAM_SUB_FILTER_MESSAGE_TYPE_NO_EMAIL = 1 << 2,
    MAP_APP_PARAM_SUB_FILTER_MESSAGE_TYPE_NO_MMS = 1 << 3,
    MAP_APP_PARAM_SUB_FILTER_MESSAGE_TYPE_NO_IM = 1 << 4
} map_app_param_sub_filter_message_type_t;

typedef enum {
    MAP_APP_PARAM_SUB_FILTER_READSTATUS_ALL         = 0x00,
    MAP_APP_PARAM_SUB_FILTER_READSTATUS_UNREAD_ONLY = 0x01,
    MAP_APP_PARAM_SUB_FILTER_READSTATUS_READ_ONLY   = 0x02
} map_app_param_sub_filter_read_status_t;

typedef enum {
    MAP_APP_PARAM_SUB_FILTER_PRIORITY_ALL            = 0x00,
    MAP_APP_PARAM_SUB_FILTER_PRIORITY_HIGH_PRIOS     = 0x01,
    MAP_APP_PARAM_SUB_FILTER_PRIORITY_NON_HIGH_PRIOS = 0x02
} map_app_param_sub_filter_priority_t;

typedef enum {
    MAP_APP_PARAM_SUB_ATTACHMENT_OFF = 0,
    MAP_APP_PARAM_SUB_ATTACHMENT_ON = 1
} map_app_param_sub_attachment_t;

typedef enum {
    MAP_APP_PARAM_SUB_TRANSPARENT_OFF = 0,
    MAP_APP_PARAM_SUB_TRANSPARENT_ON  = 1
} map_app_param_sub_transparent_t;

typedef enum {
    MAP_APP_PARAM_SUB_RETRY_OFF = 0,
    MAP_APP_PARAM_SUB_RETRY_ON  = 1
} map_app_param_sub_retry_t;

typedef enum {
    MAP_APP_PARAM_SUB_NEW_MESSAGE_OFF = 0,
    MAP_APP_PARAM_SUB_NEW_MESSAGE_ON  = 1
} map_app_param_sub_new_message_t;

typedef enum {
    MAP_APP_PARAM_SUB_NOTIFICATION_STATUS_OFF = 0,
    MAP_APP_PARAM_SUB_NOTIFICATION_STATUS_ON  = 1
} map_app_param_sub_notification_status_t;

typedef enum {
    MAP_APP_PARAM_SUB_PARAMETER_MASK_SUBJECT                        = 1 << 0,
    MAP_APP_PARAM_SUB_PARAMETER_MASK_DATETIME                       = 1 << 1,
    MAP_APP_PARAM_SUB_PARAMETER_MASK_SENDER_NAME                    = 1 << 2,
    MAP_APP_PARAM_SUB_PARAMETER_MASK_SENDER_ADDRESSING              = 1 << 3,
    MAP_APP_PARAM_SUB_PARAMETER_MASK_RECIPIENT_NAME                 = 1 << 4,
    MAP_APP_PARAM_SUB_PARAMETER_MASK_RECIPIENT_ADDRESSING           = 1 << 5,
    MAP_APP_PARAM_SUB_PARAMETER_MASK_TYPE                           = 1 << 6,
    MAP_APP_PARAM_SUB_PARAMETER_MASK_SIZE                           = 1 << 7,
    MAP_APP_PARAM_SUB_PARAMETER_MASK_RECEPTION_STATUS               = 1 << 8,
    MAP_APP_PARAM_SUB_PARAMETER_MASK_TEXT                           = 1 << 9,
    MAP_APP_PARAM_SUB_PARAMETER_MASK_ATTACHMENT_SIZE                = 1 << 10,
    MAP_APP_PARAM_SUB_PARAMETER_MASK_PRIORITY                       = 1 << 11,
    MAP_APP_PARAM_SUB_PARAMETER_MASK_READ                           = 1 << 12,
    MAP_APP_PARAM_SUB_PARAMETER_MASK_SENT                           = 1 << 13,
    MAP_APP_PARAM_SUB_PARAMETER_MASK_ALL                            = N_BITS(14),
    MAP_APP_PARAM_SUB_PARAMETER_MASK_RFU                            = 0x3FFFF << 1
} map_app_param_sub_parameter_mask_t;

typedef enum {
    MAP_APP_PARAM_SUB_CHARSET_NATIVE = 0,
    MAP_APP_PARAM_SUB_CHARSET_UTF_8 = 1
} map_app_param_sub_charset_t;

typedef enum {
    MAP_APP_PARAM_SUB_FRACTION_REQUEST_FIRST = 0,
    MAP_APP_PARAM_SUB_FRACTION_REQUEST_NEXT = 1
} map_app_param_sub_fraction_request_t;

typedef enum {
    MAP_APP_PARAM_SUB_FRACTION_DELIVER_MORE = 0,
    MAP_APP_PARAM_SUB_FRACTION_DELIVER_LAST = 1
} map_app_param_sub_fraction_deliver_t;

typedef enum {
    MAP_APP_PARAM_SUB_STATUS_INDICATOR_READ_STATUS = 0,
    MAP_APP_PARAM_SUB_STATUS_INDICATOR_DELETED_STATUS = 1,
    MAP_APP_PARAM_SUB_STATUS_INDICATOR_SET_EXTENDED_DATA = 2
} map_app_param_sub_status_indicator_t;

typedef enum {
    MAP_APP_PARAM_SUB_STATUS_VALUE_YES = 0,
    MAP_APP_PARAM_SUB_STATUS_VALUE_NO = 1
} map_app_param_sub_status_value_t;

typedef enum {
    // Bit mask settings; see Section 5.14.3.1
    MAP_APP_PARAM_SUB_NOTIFICATION_FILTER_MASK_NEW_MESSAGE                    = 1 << 0,
    MAP_APP_PARAM_SUB_NOTIFICATION_FILTER_MASK_MESSAGE_DELETED                = 1 << 1,
    MAP_APP_PARAM_SUB_NOTIFICATION_FILTER_MASK_MESSAGE_SHIFT                  = 1 << 2,
    MAP_APP_PARAM_SUB_NOTIFICATION_FILTER_MASK_SENDING_SUCCESS                = 1 << 3,
    MAP_APP_PARAM_SUB_NOTIFICATION_FILTER_MASK_SENDING_FAILURE                = 1 << 4,
    MAP_APP_PARAM_SUB_NOTIFICATION_FILTER_MASK_DELIVERY_SUCCESS               = 1 << 5,
    MAP_APP_PARAM_SUB_NOTIFICATION_FILTER_MASK_DELIVERY_FAILURE               = 1 << 6,
    MAP_APP_PARAM_SUB_NOTIFICATION_FILTER_MASK_MEMORY_FULL                    = 1 << 7,
    MAP_APP_PARAM_SUB_NOTIFICATION_FILTER_MASK_MEMORY_AVAILABLE               = 1 << 8,
    MAP_APP_PARAM_SUB_NOTIFICATION_FILTER_MASK_READ_STATUS_CHANGED            = 1 << 9,
    MAP_APP_PARAM_SUB_NOTIFICATION_FILTER_MASK_CONVERSATION_CHANGED           = 1 << 10,
    MAP_APP_PARAM_SUB_NOTIFICATION_FILTER_MASK_PARTICIPANT_PRESENCE_CHANGED   = 1 << 11,
    MAP_APP_PARAM_SUB_NOTIFICATION_FILTER_MASK_PARTICIPANT_CHAT_STATE_CHANGED = 1 << 12,
    MAP_APP_PARAM_SUB_NOTIFICATION_FILTER_MASK_MESSAGE_EXTENDED_DATA_CHANGED  = 1 << 13,
    MAP_APP_PARAM_SUB_NOTIFICATION_FILTER_MASK_MESSAGE_REMOVED                = 1 << 14,
    MAP_APP_PARAM_SUB_NOTIFICATION_FILTER_MASK_ALL                            = N_BITS(15),
    MAP_APP_PARAM_SUB_NOTIFICATION_FILTER_MASK_RFU                            = 0x1FFFF << 15
} map_app_param_sub_notification_filter_mask_t;

typedef enum {
    MAP_APP_PARAM_SUB_MODIFY_TEXT_REPLACE = 0,
    MAP_APP_PARAM_SUB_MODIFY_TEXT_PREPEND = 1
} map_app_param_sub_modify_text_t;

typedef enum {
    // Bit mask settings; see Section 5.13.3.10
    MAP_APP_PARAM_SUB_CONV_PARAMETER_MASK_CONVERSATION_NAME                   = 1 << 0,
    MAP_APP_PARAM_SUB_CONV_PARAMETER_MASK_CONVERSATION_LAST_ACTIVITY          = 1 << 1,
    MAP_APP_PARAM_SUB_CONV_PARAMETER_MASK_CONVERSATION_READ_STATUS            = 1 << 2,
    MAP_APP_PARAM_SUB_CONV_PARAMETER_MASK_CONVERSATION_VERSION_COUNTER        = 1 << 3,
    MAP_APP_PARAM_SUB_CONV_PARAMETER_MASK_CONVERSATION_SUMMARY                = 1 << 4,
    MAP_APP_PARAM_SUB_CONV_PARAMETER_MASK_PARTICIPANTS                        = 1 << 5,
    MAP_APP_PARAM_SUB_CONV_PARAMETER_MASK_PARTICIPANT_UCI                     = 1 << 6,
    MAP_APP_PARAM_SUB_CONV_PARAMETER_MASK_PARTICIPANT_DISPLAY_NAME            = 1 << 7,
    MAP_APP_PARAM_SUB_CONV_PARAMETER_MASK_PARTICIPANT_CHAT_STATE              = 1 << 8,
    MAP_APP_PARAM_SUB_CONV_PARAMETER_MASK_PARTICIPANT_LAST_ACTIVITY           = 1 << 9,
    MAP_APP_PARAM_SUB_CONV_PARAMETER_MASK_PARTICIPANT_X_BT_UID                = 1 << 10,
    MAP_APP_PARAM_SUB_CONV_PARAMETER_MASK_PARTICIPANT_NAME                    = 1 << 11,
    MAP_APP_PARAM_SUB_CONV_PARAMETER_MASK_PARTICIPANT_PRESENCE_AVAILABILITY   = 1 << 12,
    MAP_APP_PARAM_SUB_CONV_PARAMETER_MASK_PARTICIPANT_PRESENCE_TEXT           = 1 << 13,
    MAP_APP_PARAM_SUB_CONV_PARAMETER_MASK_PARTICIPANT_PRIORITY                = 1 << 14,
    MAP_APP_PARAM_SUB_CONV_PARAMETER_MASK_ALL                                 = N_BITS(15),
    MAP_APP_PARAM_SUB_CONV_PARAMETER_MASK_RFU                                 = 0x1FFFF << 15
} map_app_param_sub_conv_parameter_mask_t;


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

// TODO: copied from PBAP_server, to be adapted to MAS server
// max app params for vcard listing and folder response:
// - NewMissedCalls
// - DatabaseIdentifier
// - PrimaryFolderVersion,
// - SecondaryFolderVersion
#define MAP_SERVER_MAX_APP_PARAMS_LEN 200

typedef struct{
    uint8_t  data[MAP_SERVER_MAX_APP_PARAMS_LEN];
    uint16_t pos;

    btstack_tlv_builder_context_t response_builder;
} map_application_parameters_t;
/* API_END */

#if defined __cplusplus
}
#endif
#endif
