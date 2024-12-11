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
#ifndef MAP_ACCESS_APP_PARAMS
#define MAP_ACCESS_APP_PARAMS
 // lengths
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


#define app_param_read_uint8_t              BT_APP_PARAM_READ_08
#define app_param_read_uint16_t             BT_APP_PARAM_READ_16
#define app_param_read_uint32_t             BT_APP_PARAM_READ_32
#define app_param_read_map_string_t         BT_APP_PARAM_READ_ARR
#define app_param_read_map_string_t         BT_APP_PARAM_READ_ARR
#define app_param_read_map_UTCstmpoffstr_t  BT_APP_PARAM_READ_ARR
#define app_param_read_map_uint64_t         BT_APP_PARAM_READ_ARR
#define app_param_read_map_uint64hex_t      BT_APP_PARAM_READ_ARR
#define app_param_read_map_uint128_t        BT_APP_PARAM_READ_ARR
#define app_param_read_map_uint128hex_t     BT_APP_PARAM_READ_ARR

#define app_param_write_uint8_t             BT_APP_PARAM_WRITE_08
#define app_param_write_uint16_t            BT_APP_PARAM_WRITE_16
#define app_param_write_uint32_t            BT_APP_PARAM_WRITE_32
#define app_param_write_map_string_t        BT_APP_PARAM_WRITE_ARR
#define app_param_write_map_UTCstmpoffstr_t BT_APP_PARAM_WRITE_ARR
#define app_param_write_map_utf8_t          BT_APP_PARAM_WRITE_ARR 
#define app_param_write_map_uint64_t        BT_APP_PARAM_WRITE_ARR 
#define app_param_write_map_uint64hex_t     BT_APP_PARAM_WRITE_ARR 
#define app_param_write_map_uint128_t       BT_APP_PARAM_WRITE_ARR 
#define app_param_write_map_uint128hex_t    BT_APP_PARAM_WRITE_ARR 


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
    MAP_APP_PARAMS_OPTIONS_MAX_LIST_COUNT = 0x00, 
    MAP_APP_PARAMS_OPTIONS_LIST_START_OFFSET = 0x00, 
    MAP_APP_PARAMS_OPTIONS_FILTER_MESSAGE_TYPE = 0x00, 
    MAP_APP_PARAMS_OPTIONS_FILTER_PERIOD_BEGIN = 0x00, 
    MAP_APP_PARAMS_OPTIONS_FILTER_PERIOD_END = 0x00, 
    MAP_APP_PARAMS_OPTIONS_FILTER_READ_STATUS = 0x00, 
    MAP_APP_PARAMS_OPTIONS_FILTER_RECIPIENT = 0x00, 
    MAP_APP_PARAMS_OPTIONS_FILTER_ORIGINATOR = 0x00, 
    MAP_APP_PARAMS_OPTIONS_FILTER_PRIORITY = 0x00, 
    MAP_APP_PARAMS_OPTIONS_ATTACHMENT = 0x00, 
    MAP_APP_PARAMS_OPTIONS_TRANSPARENT = 0x00, 
    MAP_APP_PARAMS_OPTIONS_RETRY = 0x00, 
    MAP_APP_PARAMS_OPTIONS_NEW_MESSAGE = 0x00, 
    MAP_APP_PARAMS_OPTIONS_NOTIFICATION_STATUS = 0x00, 
    MAP_APP_PARAMS_OPTIONS_MAS_INSTANCE_ID = 0x00, 
    MAP_APP_PARAMS_OPTIONS_PARAMETER_MASK = 0x00, 
    MAP_APP_PARAMS_OPTIONS_FOLDER_LISTING_SIZE = 0x00, 
    MAP_APP_PARAMS_OPTIONS_LISTING_SIZE = 0x00, 
    MAP_APP_PARAMS_OPTIONS_SUBJECT_LENGTH = 0x00, 
    MAP_APP_PARAMS_OPTIONS_CHARSET = 0x00, 
    MAP_APP_PARAMS_OPTIONS_FRACTION_REQUEST = 0x00, 
    MAP_APP_PARAMS_OPTIONS_FRACTION_DELIVER = 0x00, 
    MAP_APP_PARAMS_OPTIONS_STATUS_INDICATOR = 0x00, 
    MAP_APP_PARAMS_OPTIONS_STATUS_VALUE = 0x00, 
    MAP_APP_PARAMS_OPTIONS_MSE_TIME = 0x00, 
    MAP_APP_PARAMS_OPTIONS_DATABASE_IDENTIFIER = 0x00, 
    MAP_APP_PARAMS_OPTIONS_CONVERSATION_LISTING_VERSION_COUNTER = 0x00, 
    MAP_APP_PARAMS_OPTIONS_PRESENCE_AVAILABILITY = 0x00, 
    MAP_APP_PARAMS_OPTIONS_PRESENCE_TEXT = 0x00, 
    MAP_APP_PARAMS_OPTIONS_LAST_ACTIVITY = 0x00, 
    MAP_APP_PARAMS_OPTIONS_FILTER_LAST_ACTIVITY_BEGIN = 0x00, 
    MAP_APP_PARAMS_OPTIONS_FILTER_LAST_ACTIVITY_END = 0x00, 
    MAP_APP_PARAMS_OPTIONS_CHAT_STATE = 0x00, 
    MAP_APP_PARAMS_OPTIONS_CONVERSATION_ID = 0x00, 
    MAP_APP_PARAMS_OPTIONS_FOLDER_VERSION_COUNTER = 0x00, 
    MAP_APP_PARAMS_OPTIONS_FILTER_MESSAGE_HANDLE = 0x00, 
    MAP_APP_PARAMS_OPTIONS_NOTIFICATION_FILTER_MASK = 0x00, 
    MAP_APP_PARAMS_OPTIONS_CONV_PARAMETER_MASK = 0x00, 
    MAP_APP_PARAMS_OPTIONS_OWNER_UCI = 0x01, 
    MAP_APP_PARAMS_OPTIONS_EXTENDED_DATA = 0x00, 
    MAP_APP_PARAMS_OPTIONS_MAP_SUPPORTED_FEATURES = 0x00, 
    MAP_APP_PARAMS_OPTIONS_MESSAGE_HANDLE = 0x00, 
    MAP_APP_PARAMS_OPTIONS_MODIFY_TEXT = 0x00,
} map_app_params_options_t;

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


/*
enum MAP_APP_PARAM_SUB_MAX_LIST_COUNT {
    MAP_APP_PARAM_SUB_MAX_LIST_COUNT_MIN = 0,
    MAP_APP_PARAM_SUB_MAX_LIST_COUNT_MAX = 0xFFFF
};
enum MAP_APP_PARAM_SUB_LIST_START_OFFSET {
    MAP_APP_PARAM_SUB_LIST_START_OFFSET_MIN = 0,
    MAP_APP_PARAM_SUB_LIST_START_OFFSET_MAX = 0xFFFF
};
 enum MAP_APP_PARAM_SUB_MAS_INSTANCE_ID {
    MAP_APP_PARAM_SUB_MAS_INSTANCE_ID_min = 0,
    MAP_APP_PARAM_SUB_MAS_INSTANCE_ID_max = 255
};
enum MAP_APP_PARAM_SUB_FOLDER_LISTING_SIZE {
    MAP_APP_PARAM_SUB_FOLDER_LISTING_SIZE_min = 0,
    MAP_APP_PARAM_SUB_FOLDER_LISTING_SIZE_max = 0xFFFF
};
enum MAP_APP_PARAM_SUB_LISTING_SIZE {
    MAP_APP_PARAM_SUB_LISTING_SIZE_min = 0,
    MAP_APP_PARAM_SUB_LISTING_SIZE_max = 0xFFFF
};
enum MAP_APP_PARAM_SUB_SUBJECT_LENGTH {
    MAP_APP_PARAM_SUB_SUBJECT_LENGTH_MIN = 1,
    MAP_APP_PARAM_SUB_SUBJECT_LENGTH_MIN = 255
};

enum MAP_APP_PARAM_SUB_FILTER_PERIOD_BEGIN {
    MAP_APP_PARAM_SUB_FILTER_PERIOD_BEGIN_MIN = 0
};
enum MAP_APP_PARAM_SUB_FILTER_PERIOD_END {
    MAP_APP_PARAM_SUB_FILTER_PERIOD_END_MIN = 0
};
enum MAP_APP_PARAM_SUB_FILTER_RECIPIENT {
    MAP_APP_PARAM_SUB_FILTER_RECIPIENT_MIN = 0   // wildcards "*" may be used if required
};
enum MAP_APP_PARAM_SUB_FILTER_ORIGINATOR {
    MAP_APP_PARAM_SUB_FILTER_ORIGINATOR_MIN = 0  // wildcards "*" may be used if required
};

enum MAP_APP_PARAM_SUB_MSE_TIME {
    MAP_APP_PARAM_SUB_MSE_TIME_min = 0
};
enum MAP_APP_PARAM_SUB_DATABASE_IDENTIFIER {
    MAP_APP_PARAM_SUB_DATABASE_IDENTIFIER_min = 0
};
enum MAP_APP_PARAM_SUB_CONVERSATION_LISTING_VERSION_COUNTER {
    MAP_APP_PARAM_SUB_CONVERSATION_LISTING_VERSION_COUNTER_min = 0
};
enum MAP_APP_PARAM_SUB_PRESENCE_AVAILABILITY {
    MAP_APP_PARAM_SUB_PRESENCE_AVAILABILITY_MIN = 0
};
enum MAP_APP_PARAM_SUB_PRESENCE_TEXT {
    MAP_APP_PARAM_SUB_PRESENCE_TEXT_MIN = 0
};
enum MAP_APP_PARAM_SUB_LAST_ACTIVITY {
    MAP_APP_PARAM_SUB_LAST_ACTIVITY_MIN = 0
};
enum MAP_APP_PARAM_SUB_FILTER_LAST_ACTIVITY_BEGIN {
    MAP_APP_PARAM_SUB_FILTER_LAST_ACTIVITY_BEGIN_MIN = 0
};
enum MAP_APP_PARAM_SUB_FILTER_LAST_ACTIVITY_END {
    MAP_APP_PARAM_SUB_FILTER_LAST_ACTIVITY_END_MIN = 0
};
enum MAP_APP_PARAM_SUB_CHAT_STATE {
    MAP_APP_PARAM_SUB_CHAT_STATE_MIN = 0
};
enum MAP_APP_PARAM_SUB_CONVERSATION_ID {
    MAP_APP_PARAM_SUB_CONVERSATION_ID_MIN = 0
};
enum MAP_APP_PARAM_SUB_FOLDER_VERSION_COUNTER {
    MAP_APP_PARAM_SUB_FOLDER_VERSION_COUNTER_MIN = 0
};
enum MAP_APP_PARAM_SUB_FILTER_MESSAGE_HANDLE {
    MAP_APP_PARAM_SUB_FILTER_MESSAGE_HANDLE_MIN = 0
};

enum MAP_APP_PARAM_SUB_OWNER_UCI {
    // Text UTF - 8
    MAP_APP_PARAM_SUB_OWNER_UCI_MIN = 0
};
enum MAP_APP_PARAM_SUB_EXTENDED_DATA {
    // Text UTF - 8
    MAP_APP_PARAM_SUB_EXTENDED_DATA_MIN = 0
};
enum MAP_APP_PARAM_SUB_MAP_SUPPORTED_FEATURES {
    MAP_APP_PARAM_SUB_MAP_SUPPORTED_FEATURES_MIN = 0
};
enum MAP_APP_PARAM_SUB_MESSAGE_HANDLE {
    // 64 - bit value in hex string format
    MAP_APP_PARAM_SUB_MESSAGE_HANDLE_MIN = 0
};
*/


#endif //#ifndef MAP_ACCESS_APP_PARAMS