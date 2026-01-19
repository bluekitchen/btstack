/*
 * Copyright (C) 2015 BlueKitchen GmbH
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
 *
 * BTstack definitions, events, and error codes 
 *
 * Event annotation format (consumed by tool/btstack_event_generator.py):
 * - Each event is defined by @format and annotation tags describing each format token.
 *
 * - @format contains a compact type string, similar to the printf format string
 * - @param appears once per format token outside arrays, in the same order and provides the name for the parameter.
 * - @array appears for the array-open token '[' and provides the list name.
 * - @field appears once per array item format token, in the same order and provides the name for the array field.
 * - The array close token ']' has no @param/@array/@field entry.
 * - @array defines the name of the array
 * - @item appears once per format token in the array, similar to @param
 *
 * Format tokens currently used in this file:
 * - 1: uint8_t
 * - a: int8_t
 * - 2: uint16_t
 * - b: int16_t
 * - 3: uint24_t (returned as uint32_t)
 * - 4: uint32_t
 * - H: hci_con_handle_t (16-bit little endian)
 * - B: bd_addr_t (6 bytes, big endian)
 * - J: uint8_t length/value (used for variable-sized fields/lists)
 * - L: uint16_t
 * - R: pointer to remaining event payload; parsing stops at this field
 * - N: pointer to zero-terminated string, e.g. used for device name
 * - P: pointer to 16-byte value, e.g. used for PIN
 * - T: pointer to text payload; parsing stops at this field
 * - D: pointer to 8-byte value in big endian
 * - F: pointer to le_cs_fae_table_t (72-byte little endian LE CS FAE table)
 * - K: pointer to 16-byte value in big endian, e.g. for cryptographic keys
 * - M: pointer to le_cs_channel_map_t (10-byte little endian LE CS channel map)
 * - Q: pointer to 32-byte value in big endian, e.g. for public key
 * - V: pointer to variable-length data (length from preceding J when present)
 * - X: pointer to gatt_client_service_t
 * - Y: pointer to gatt_client_characteristic_t
 * - Z: pointer to gatt_client_characteristic_descriptor_t
 * - C: uint16_t array element accessor (index-based getter)
 * - [ and ]: array begin/end for array iterator
 *
 * Array notation:
 * - The @array defines the name of the array
 * - The name or the array fields are defined by @field tags
 */

#ifndef BTSTACK_DEFINES_H
#define BTSTACK_DEFINES_H
#include <stdint.h>
#include "btstack_version.h"

#include "btstack_linked_list.h" 

// UNUSED macro
#ifndef UNUSED
#define UNUSED(x) (void)(x)
#endif

// Function annotation for functions that never return
#if defined(__CC_ARM)
#define BTSTACK_NORETURN __declspec(noreturn)
#elif defined(_MSC_VER)
#define BTSTACK_NORETURN __declspec(noreturn)
#elif defined(__GNUC__) || defined(__clang__)
#define BTSTACK_NORETURN __attribute__((noreturn))
#elif defined(__cplusplus)
#define BTSTACK_NORETURN [[noreturn]]
#elif defined(__STDC_VERSION__) && (__STDC_VERSION__ >= 201112L)
#include <stdnoreturn.h>
#define BTSTACK_NORETURN noreturn
#else
#define BTSTACK_NORETURN
#endif

// TYPES

// packet handler
typedef void (*btstack_packet_handler_t) (uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size);

// packet callback supporting multiple registrations
typedef struct {
    btstack_linked_item_t    item;
    btstack_packet_handler_t callback;
} btstack_packet_callback_registration_t;

// context callback supporting multiple registrations
typedef struct {
  btstack_linked_item_t * item;
  void (*callback)(void * context);
  void * context;
} btstack_context_callback_registration_t;

/**
 * @brief 128 bit key used with AES128 in Security Manager
 */
typedef uint8_t sm_key_t[16];

/**
 * @brief 128 bit UUID
 */
typedef uint8_t uuid128_t[16];
/**
 * @brief 32-bit microsecond timestamp used for audio api
 * @note time wraps around every 71.6 minutes
 */
typedef uint32_t btstack_time_us_t;

/**
 * @brief 10-byte LE Channel Sounding channel map as carried in HCI commands and events
 * @note Stored in little-endian byte order.
 */
typedef uint8_t le_cs_channel_map_t[10];

/**
 * @brief 72-byte LE Channel Sounding mode-0 Frequency Actuation Error table as carried in HCI commands and events
 * @note Stored in little-endian byte order.
 */
typedef uint8_t le_cs_fae_table_t[72];

// provide ssize_t on windows
#ifdef _MSC_VER
#include <basetsd.h>
typedef SSIZE_T ssize_t;
#endif

// DEFINES

// hci con handles (12 bit): 0x0000..0x0fff
#define HCI_CON_HANDLE_INVALID  0xffffu


#define DAEMON_EVENT_PACKET     0x05u
    
// L2CAP data
#define L2CAP_DATA_PACKET       0x06u

// RFCOMM data
#define RFCOMM_DATA_PACKET      0x07u

// Attribute protocol data
#define ATT_DATA_PACKET         0x08u

// Security Manager protocol data
#define SM_DATA_PACKET          0x09u

// SDP query result - only used by daemon
// format: type (8), record_id (16), attribute_id (16), attribute_length (16), attribute_value (max 1k)
#define SDP_CLIENT_PACKET       0x0au

// BNEP data
#define BNEP_DATA_PACKET        0x0bu

// Unicast Connectionless Data
#define UCD_DATA_PACKET         0x0cu

// GOEP data
#define GOEP_DATA_PACKET        0x0du

// PBAP data
#define PBAP_DATA_PACKET        0x0eu

// AVRCP browsing data
#define AVRCP_BROWSING_DATA_PACKET     0x0fu

// MAP data
#define MAP_DATA_PACKET        0x10u

// BIP data
#define BIP_DATA_PACKET         0x11

// Mesh Provisioning PDU
#define PROVISIONING_DATA_PACKET 0x12u

// Mesh Proxy PDU
#define MESH_PROXY_DATA_PACKET   0x12u

// Mesh Network PDU
#define MESH_NETWORK_PACKET      0x13u

// Mesh Network PDU
#define MESH_BEACON_PACKET       0x14u

// A2DP media payload packet
#define A2DP_MEDIA_PAYLOAD_PACKET 0x15u

#define A2DP_MEDIA_PACKET_HEADER_OFFSET_LOCAL_SEID 0u
#define A2DP_MEDIA_PACKET_HEADER_OFFSET_MARKER     1u
#define A2DP_MEDIA_PACKET_HEADER_OFFSET_TIMESTAMP  2u
#define A2DP_MEDIA_PACKET_HEADER_SIZE              6u
#define A2DP_MEDIA_PACKET_PAYLOAD_OFFSET           A2DP_MEDIA_PACKET_HEADER_SIZE

// OPP data
#define OPP_DATA_PACKET          0x16u

// debug log messages
#define LOG_MESSAGE_PACKET      0xfcu


// ATT

// ..
// Internal properties reuse some GATT Characteristic Properties fields
#define ATT_DB_VERSION                                     0x01u

// EVENTS

// Events from host controller to host

/**
 * @brief Custom NOP Event - used for internal testing
 */
#define HCI_EVENT_NOP                                      0x00u

/**
 * @format 1
 * @param status
 */
#define HCI_EVENT_INQUIRY_COMPLETE                         0x01u

/** 
 * @format 1B11132
 * @param num_responses
 * @param bd_addr
 * @param page_scan_repetition_mode
 * @param reserved1
 * @param reserved2
 * @param class_of_device
 * @param clock_offset
 */
#define HCI_EVENT_INQUIRY_RESULT                           0x02u

/**
 * @format 12B11
 * @param status
 * @param connection_handle
 * @param bd_addr
 * @param link_type
 * @param encryption_enabled
 */
#define HCI_EVENT_CONNECTION_COMPLETE                      0x03u
/**
 * @format B31
 * @param bd_addr
 * @param class_of_device
 * @param link_type
 */
#define HCI_EVENT_CONNECTION_REQUEST                       0x04u
/**
 * @format 121
 * @param status
 * @param connection_handle
 * @param reason 
 */
#define HCI_EVENT_DISCONNECTION_COMPLETE                   0x05u
/**
 * @format 12
 * @param status
 * @param connection_handle
 */
#define HCI_EVENT_AUTHENTICATION_COMPLETE                 0x06u

// HCI_EVENT_AUTHENTICATION_COMPLETE_EVENT is deprecated, use HCI_EVENT_AUTHENTICATION_COMPLETE instead
#define HCI_EVENT_AUTHENTICATION_COMPLETE_EVENT HCI_EVENT_AUTHENTICATION_COMPLETE

/**
 * @format 1BN
 * @param status
 * @param bd_addr
 * @param remote_name
 */
#define HCI_EVENT_REMOTE_NAME_REQUEST_COMPLETE             0x07u

/**
 * @format 121
 * @param status
 * @param connection_handle
 * @param encryption_enabled 
 */
#define HCI_EVENT_ENCRYPTION_CHANGE                        0x08u

/**
 * @format 12
 * @param status
 * @param connection_handle
 */
#define HCI_EVENT_CHANGE_CONNECTION_LINK_KEY_COMPLETE      0x09u

/**
 * @format 121
 * @param status
 * @param connection_handle
 * @param key_flag 
 */
#define HCI_EVENT_MASTER_LINK_KEY_COMPLETE                 0x0Au

#define HCI_EVENT_READ_REMOTE_SUPPORTED_FEATURES_COMPLETE  0x0Bu

/**
 * @format 12122
 * @param status
 * @param connection_handle
 * @param version
 * @param manufacturer_name
 * @param subversion
 */
#define HCI_EVENT_READ_REMOTE_VERSION_INFORMATION_COMPLETE 0x0Cu

#define HCI_EVENT_QOS_SETUP_COMPLETE                       0x0Du

/**
 * @format 12R
 * @param num_hci_command_packets
 * @param command_opcode
 * @param return_parameters
 */
#define HCI_EVENT_COMMAND_COMPLETE                         0x0Eu
/**
 * @format 112
 * @param status
 * @param num_hci_command_packets
 * @param command_opcode
 */
#define HCI_EVENT_COMMAND_STATUS                           0x0Fu

/**
 * @format 1
 * @param hardware_code
 */
#define HCI_EVENT_HARDWARE_ERROR                           0x10u

/**
 * @format H
 * @param handle
 */
#define HCI_EVENT_FLUSH_OCCURRED                           0x11u

/**
 * @format 1B1
 * @param status
 * @param bd_addr
 * @param role
 */
#define HCI_EVENT_ROLE_CHANGE                              0x12u

// TODO: number_of_handles 1, connection_handle[H*i], hc_num_of_completed_packets[2*i]
#define HCI_EVENT_NUMBER_OF_COMPLETED_PACKETS              0x13u

/**
 * @format 1H12
 * @param status
 * @param handle
 * @param mode
 * @param interval
 */
#define HCI_EVENT_MODE_CHANGE                              0x14u

// TODO: num_keys, bd_addr[B*i], link_key[16 octets * i]
#define HCI_EVENT_RETURN_LINK_KEYS                         0x15u

/**
 * @format B
 * @param bd_addr
 */
#define HCI_EVENT_PIN_CODE_REQUEST                         0x16u

/**
 * @format B
 * @param bd_addr
 */
#define HCI_EVENT_LINK_KEY_REQUEST                         0x17u

// TODO: bd_addr B, link_key 16octets, key_type 1
#define HCI_EVENT_LINK_KEY_NOTIFICATION                    0x18u

// event params contains HCI ccommand
#define HCI_EVENT_LOOPBACK_COMMAND                         0x19u

/**
 * @format 1
 * @param link_type
 */
#define HCI_EVENT_DATA_BUFFER_OVERFLOW                     0x1Au

/**
 * @format H1
 * @param handle
 * @param lmp_max_slots
 */
#define HCI_EVENT_MAX_SLOTS_CHANGED                        0x1Bu

/**
 * @format 1H2
 * @param status
 * @param handle
 * @param clock_offset
 */
#define HCI_EVENT_READ_CLOCK_OFFSET_COMPLETE               0x1Cu

/**
 * @format 1H2
 * @param status
 * @param handle
 * @param packet_types
 * @pnote packet_type is in plural to avoid clash with Java binding Packet.getPacketType()
 */
#define HCI_EVENT_CONNECTION_PACKET_TYPE_CHANGED           0x1Du

/**
 * @format H
 * @param handle
 */
#define HCI_EVENT_QOS_VIOLATION                            0x1Eu

// 0x1f not defined

/**
 * @format H1
 * @param handle
 * @param page_scan_repetition_mode
 */
#define HCI_EVENT_PAGE_SCAN_REPETITION_MODE_CHANGE         0x20u

/**
 * @format 1H1114444
 * @param status
 * @param handle
 * @param unused
 * @param flow_direction
 * @param service_type
 * @param token_rate
 * @param token_bucket_size
 * @param peak_bandwidth
 * @param access_latency
 *
 */
#define HCI_EVENT_FLOW_SPECIFICATION_COMPLETE              0x21u

/**
 * @format 1B1132a
 * @param num_responses
 * @param bd_addr
 * @param page_scan_repetition_mode
 * @param reserved
 * @param class_of_device
 * @param clock_offset
 * @param rssi
 */
#define HCI_EVENT_INQUIRY_RESULT_WITH_RSSI                 0x22u

#define HCI_EVENT_READ_REMOTE_EXTENDED_FEATURES_COMPLETE   0x23u

// 0x24..0x2b not defined

/**
 * @format 1HB111221
 * @param status
 * @param handle
 * @param bd_addr
 * @param link_type
 * @param transmission_interval
 * @param retransmission_interval
 * @param rx_packet_length
 * @param tx_packet_length
 * @param air_mode
 */
#define HCI_EVENT_SYNCHRONOUS_CONNECTION_COMPLETE          0x2Cu

/**
 * @format 1H1122
 * @param status
 * @param handle
 * @param transmission_interval
 * @param retransmission_interval
 * @param rx_packet_length
 * @param tx_packet_length
 */
#define HCI_EVENT_SYNCHRONOUS_CONNECTION_CHANGED          0x2Du

/**
 * @format 1H2222
 * @param status
 * @param handle
 * @param max_tx_latency
 * @param max_rx_latency
 * @param min_remote_timeout
 * @param min_local_timeout
 */
#define HCI_EVENT_SNIFF_SUBRATING                         0x2Eu

// TODO: serialize extended_inquiry_response and provide parser

/**
 * @format 1B1132a
 * @param num_responses
 * @param bd_addr
 * @param page_scan_repetition_mode
 * @param reserved
 * @param class_of_device
 * @param clock_offset
 * @param rssi
 */
#define HCI_EVENT_EXTENDED_INQUIRY_RESPONSE                0x2Fu

 /** 
  * @format 1H
  * @param status
  * @param handle
  */
#define HCI_EVENT_ENCRYPTION_KEY_REFRESH_COMPLETE          0x30u

 /**
  * @format B
  * @param bd_addr
  */
#define HCI_EVENT_IO_CAPABILITY_REQUEST                    0x31u

/**
 * @format B111
 * @param bd_addr
 * @param io_capability
 * @param oob_data_present
 * @param authentication_requirements
 */
#define HCI_EVENT_IO_CAPABILITY_RESPONSE                   0x32u

/**
 * @format B4
 * @param bd_addr
 * @param numeric_value
 */
#define HCI_EVENT_USER_CONFIRMATION_REQUEST                0x33u

/**
 * @format B
 * @param bd_addr
 */
#define HCI_EVENT_USER_PASSKEY_REQUEST                     0x34u

/**
 * @format B
 * @param bd_addr
 */
#define HCI_EVENT_REMOTE_OOB_DATA_REQUEST                  0x35u

/**
 * @format 1B
 * @param status
 * @param bd_addr
 */
#define HCI_EVENT_SIMPLE_PAIRING_COMPLETE                  0x36u

/**
 * @format H2
 * @param handle
 * @param link_supervision_timeout
 */
#define HCI_EVENT_LINK_SUPERVISION_TIMEOUT_CHANGED         0x38u

/**
 * @format H
 * @param handle
 */
#define HCI_EVENT_ENHANCED_FLUSH_COMPLETE                  0x39u

// 0x03a not defined

/**
 * @format B4
 * @param bd_addr
 * @param numeric_value
 */
#define HCI_EVENT_USER_PASSKEY_NOTIFICATION                0x3Bu

/**
 * @format B1
 * @param bd_addr
 * @param notification_type
 */
#define HCI_EVENT_KEYPRESS_NOTIFICATION                    0x3Cu

#define HCI_EVENT_REMOTE_HOST_SUPPORTED_FEATURES           0x3Du

#define HCI_EVENT_LE_META                                  0x3Eu

// 0x3f..0x47 not defined

#define HCI_EVENT_NUMBER_OF_COMPLETED_DATA_BLOCKS          0x48u

// 0x49..0x58 not defined

/**
 * @format 1211
 * @param status
 * @param connection_handle
 * @param encryption_enabled
 * @param encryption_key_size
 */
#define HCI_EVENT_ENCRYPTION_CHANGE_V2                     0x59u

// last used HCI_EVENT in 5.3 is 0x59u

#define HCI_EVENT_VENDOR_SPECIFIC                          0xFFu

/** 
 * @format 11H11B2221
 * @param subevent_code
 * @param status
 * @param connection_handle
 * @param role
 * @param peer_address_type
 * @param peer_address
 * @param conn_interval
 * @param conn_latency
 * @param supervision_timeout
 * @param master_clock_accuracy
 */
#define HCI_SUBEVENT_LE_CONNECTION_COMPLETE                0x01u

// array of advertisements, not handled by event accessor generator
#define HCI_SUBEVENT_LE_ADVERTISING_REPORT                 0x02u

/**
 * @format 11H222
 * @param subevent_code
 * @param status
 * @param connection_handle
 * @param conn_interval
 * @param conn_latency
 * @param supervision_timeout
 */
 #define HCI_SUBEVENT_LE_CONNECTION_UPDATE_COMPLETE         0x03u

/**
 * @format 11HD
 * @param subevent_code
 * @param status
 * @param connection_handle
 * @param le_features
 */
#define HCI_SUBEVENT_LE_READ_REMOTE_FEATURES_COMPLETE 0x04u

/**
 * @format 1HD2
 * @param subevent_code
 * @param connection_handle
 * @param random_number
 * @param encryption_diversifier
 */
#define HCI_SUBEVENT_LE_LONG_TERM_KEY_REQUEST              0x05u

/**
 * @format 1H2222
 * @param subevent_code
 * @param connection_handle
 * @param interval_min
 * @param interval_max
 * @param latency
 * @param timeout
 */
#define HCI_SUBEVENT_LE_REMOTE_CONNECTION_PARAMETER_REQUEST 0x06u

/**
 * @format 1H2222
 * @param subevent_code
 * @param connection_handle
 * @param max_tx_octets
 * @param max_tx_time
 * @param max_rx_octets
 * @param max_rx_time
 */
#define HCI_SUBEVENT_LE_DATA_LENGTH_CHANGE 0x07u

/**
 * @format 11QQ
 * @param subevent_code
 * @param status
 * @param dhkey_x x coordinate of P256 public key
 * @param dhkey_y y coordinate of P256 public key
 */
#define HCI_SUBEVENT_LE_READ_LOCAL_P256_PUBLIC_KEY_COMPLETE 0x08u

 /**
 * @format 11Q
 * @param subevent_code
 * @param status
 * @param dhkey Diffie-Hellman key
 */
#define HCI_SUBEVENT_LE_GENERATE_DHKEY_COMPLETE            0x09u

/**
 * @format 11H11BBB2221
 * @param subevent_code
 * @param status
 * @param connection_handle
 * @param role
 * @param peer_address_type
 * @param peer_addresss
 * @param local_resolvable_private_address
 * @param peer_resolvable_private_address
 * @param conn_interval
 * @param conn_latency
 * @param supervision_timeout
 * @param master_clock_accuracy
 */
#define HCI_SUBEVENT_LE_ENHANCED_CONNECTION_COMPLETE_V1       0x0Au

// array of advertisements, not handled by event accessor generator
#define HCI_SUBEVENT_LE_DIRECT_ADVERTISING_REPORT          0x0Bu

/**
 * @format 11H1
 * @param subevent_code
 * @param status
 * @param connection_handle
 * @param tx_phy
 */
#define HCI_SUBEVENT_LE_PHY_UPDATE_COMPLETE                0x0Cu

// array of advertisements, not handled by event accessor generator
#define HCI_SUBEVENT_LE_EXTENDED_ADVERTISING_REPORT        0x0Du

/**
 * @format 11H11B121
 * @param subevent_code
 * @param status
 * @param sync_handle
 * @param advertising_sid
 * @param advertiser_address_type
 * @param advertiser_address
 * @param advertiser_phy
 * @param periodic_advertising_interval
 * @param advertiser_clock_accuracy
 */
#define HCI_SUBEVENT_LE_PERIODIC_ADVERTISING_SYNC_ESTABLISHMENT 0x0Eu

/**
 * @format 1Haa11JV
 * @param subevent_code
 * @param sync_handle
 * @param tx_power
 * @param rssi
 * @param cte_type
 * @param data_status
 * @param data_length
 * @param data
*/
#define HCI_SUBEVENT_LE_PERIODIC_ADVERTISING_REPORT             0x0Fu

/**
 * @format 1H
 * @param subevent_code
 * @param sync_handle
 */
#define HCI_SUBEVENT_LE_PERIODIC_ADVERTISING_SYNC_LOST          0x10u

/**
 * @format 1
 * @param subevent_code
 */
#define HCI_SUBEVENT_LE_SCAN_TIMEOUT                            0x11u

/**
 * @format 111H1
 * @param subevent_code
 * @param status
 * @param advertising_handle
 * @param connection_handle
 * @param num_completed_exteneded_advertising_events
 */
#define HCI_SUBEVENT_LE_ADVERTISING_SET_TERMINATED              0x12u

/**
 * @format 111B
 * @param subevent_code
 * @param advertising_handle
 * @param scanner_address_type
 * @param scanner_address
 */
#define HCI_SUBEVENT_LE_SCAN_REQUEST_RECEIVED                   0x13u

/**
 * @format 1H1
 * @param subevent_code
 * @param connection_handle
 * @param channel_selection_algorithm
 */
#define HCI_SUBEVENT_LE_CHANNEL_SELECTION_ALGORITHM             0x14u

// array of advertisements, not handled by event accessor generator
#define HCI_SUBEVENT_LE_CONNECTIONLESS_IQ_REPORT                0x15u

// array of advertisements, not handled by event accessor generator
#define HCI_SUBEVENT_LE_CONNECTION_IQ_REPORT                    0x16u

/**
 * @format 11H
 * @param subevent_code
 * @param status
 * @param connection_handle
 */
#define HCI_SUBEVENT_LE_LE_CTE_REQUEST_FAILED                   0x17u

/**
 * @format 11H2H11B121
 * @param subevent_code
 * @param status
 * @param connection_handle
 * @param service_data
 * @param sync_handle
 * @param advertising_sid
 * @param advertiser_address_type
 * @param advertiser_address
 * @param advertiser_phy
 * @param periodic_advertising_interval
 * @param advertiser_clock_accuracy
 */
#define HCI_SUBEVENT_LE_PERIODIC_ADVERTISING_SYNC_TRANSFER_RECEIVED 0x18u

/**
 * @format 11H33331111111222
 * @param subevent_code
 * @param status
 * @param connection_handle
 * @param cig_sync_delay
 * @param cis_sync_delay
 * @param transport_latency_c_to_p
 * @param transport_latency_p_to_c
 * @param phy_c_to_p
 * @param phy_p_to_c
 * @param nse
 * @param bn_c_to_p
 * @param bn_p_to_c
 * @param ft_c_to_p
 * @param ft_p_to_c
 * @param max_pdu_c_to_p
 * @param max_pdu_p_to_c
 * @param iso_interval
 */
#define HCI_SUBEVENT_LE_CIS_ESTABLISHED                          0x19u

/**
 * @format 1HH11
 * @param subevent_code
 * @param acl_connection_handle
 * @param cis_connection_handle
 * @param cig_id
 * @param cis_id
 */
#define HCI_SUBEVENT_LE_CIS_REQUEST                            0x1au

// array of advertisements, not handled by event accessor generator
#define HCI_SUBEVENT_LE_CREATE_BIG_COMPLETE                     0x1Bu

/**
 * @format 111
 * @param subevent_code
 * @param big_handle
 * @param reason
 */
#define HCI_SUBEVENT_LE_TERMINATE_BIG_COMPLETE                   0x1Cu

// array of advertisements, not handled by event accessor generator
#define HCI_SUBEVENT_LE_BIG_SYNC_ESTABLISHED                     0x1Du

/**
 * @format 111
 * @param subevent_code
 * @param big_handle
 * @param reason
 */
#define HCI_SUBEVENT_LE_BIG_SYNC_LOST                            0x1Eu

/**
 * @format 11H1
 * @param subevent_code
 * @param status
 * @param connection_handle
 * @param peer_clock_accuracy
 */
#define HCI_SUBEVENT_LE_REQUEST_PEER_SCA_COMPLETE                0x1Fu

/**
 * @format 1H11
 * @param subevent_code
 * @param connection_handle
 * @param current_path_loss
 * @param zone_entered
 */
#define HCI_SUBEVENT_LE_PATH_LOSS_THRESHOLD                      0x20u

/**
 * @format 11H11a1a
 * @param subevent_code
 * @param status
 * @param connection_handle
 * @param reason
 * @param phy
 * @param tx_power_level
 * @param tx_power_level_flag
 * @param delta
 */
#define HCI_SUBEVENT_LE_TRANSMIT_POWER_REPORTING                 0x21u

/**
 * @format 1H112111232111
 * @param subevent_code
 * @param sync_handle
 * @param num_bis
 * @param nse
 * @param iso_interval
 * @param bn
 * @param pto
 * @param irc
 * @param max_pdu
 * @param sdu_interval
 * @param max_sdu
 * @param phy
 * @param framing
 * @param encryption
 */
#define HCI_SUBEVENT_LE_BIGINFO_ADVERTISING_REPORT                0x22u

/**
 * @format 11H2222
 * @param subevent_code
 * @param status
 * @param connection_handle
 * @param subrate_factor
 * @param peripheral_latency
 * @param continuation_number
 * @param supervision_timeout
 */
#define HCI_SUBEVENT_LE_SUBRATE_CHANGE                            0x23u

// 0x24..0x26 not defined

/**
 * @format 1111
 * @param subevent_code
 * @param advertising_handle
 * @param subevent_start
 * @param subevent_data_count
 */
#define HCI_SUBEVENT_LE_PERIODIC_ADVERTISING_DATA_REQUEST         0x27u

/**
 * @format 11111[aa111JV]
 * @param subevent_code
 * @param advertising_handle
 * @param subevent
 * @param tx_status
 * @param num_responses
 * @array responses
 * @field tx_power[]
 * @field rssi[]
 * @field cte_type[]
 * @field response_slot[]
 * @field data_status[]
 * @field data_length[]
 * @field data[]
 */
#define HCI_SUBEVENT_LE_PERIODIC_ADVERTISING_RESPONSE_REPORT      0x28u

/**
 * @format 11H11BBB22211H
 * @param subevent_code
 * @param status
 * @param connection_handle
 * @param role
 * @param peer_address_type
 * @param peer_addresss
 * @param local_resolvable_private_address
 * @param peer_resolvable_private_address
 * @param conn_interval
 * @param conn_latency
 * @param supervision_timeout
 * @param master_clock_accuracy
 * @param advertising_handle
 * @param sync_handle
 */
#define HCI_SUBEVENT_LE_ENHANCED_CONNECTION_COMPLETE_V2           0x29u

// 0x2a not defined

/**
 * @format 11H11R
 * @param subevent_code
 * @param status
 * @param connection_handle
 * @param max_remote_page
 * @param max_valid_page
 * @param le_features
 */
#define HCI_SUBEVENT_LE_READ_ALL_REMOTE_FEATURES_COMPLETE         0x2Bu

/**
 * @format 11H12111111112212222211
 * @param subevent_code
 * @param status
 * @param connection_handle
 * @param num_config_supported
 * @param max_consecutive_procedures_supported
 * @param num_antennae_supported
 * @param max_antenna_paths_supported
 * @param roles_supported
 * @param modes_supported
 * @param rtt_capability
 * @param rtt_aa_only_n
 * @param rtt_sounding_n
 * @param rtt_random_sequence_n
 * @param nadm_sounding_capability
 * @param nadm_random_capability
 * @param cs_sync_phys_supported
 * @param subfeatures_supported
 * @param t_ip1_times_supported
 * @param t_ip2_times_supported
 * @param t_fcs_times_supported
 * @param t_pm_times_supported
 * @param t_sw_time_supported
 * @param tx_snr_capability
 */
#define HCI_SUBEVENT_LE_CS_READ_REMOTE_SUPPORTED_CAPABILITIES_COMPLETE 0x2Cu

/**
 * @format 11HF
 * @param subevent_code
 * @param status
 * @param connection_handle
 * @param remote_fae_table
 */
#define HCI_SUBEVENT_LE_CS_READ_REMOTE_FAE_TABLE_COMPLETE         0x2Du

/**
 * @format 11H
 * @param subevent_code
 * @param status
 * @param connection_handle
 */
#define HCI_SUBEVENT_LE_CS_SECURITY_ENABLE_COMPLETE               0x2Eu

/**
 * @format 11H11111111111M111111111
 * @param subevent_code
 * @param status
 * @param connection_handle
 * @param config_id
 * @param action
 * @param main_mode_type
 * @param sub_mode_type
 * @param min_main_mode_steps
 * @param max_main_mode_steps
 * @param main_mode_repetition
 * @param mode_0_steps
 * @param role
 * @param rtt_type
 * @param cs_sync_phy
 * @param channel_map
 * @param channel_map_repetition
 * @param channel_selection_type
 * @param ch3c_shape
 * @param ch3c_jump
 * @param reserved
 * @param t_ip1_time
 * @param t_ip2_time
 * @param t_fcs_time
 * @param t_pm_time
 */
#define HCI_SUBEVENT_LE_CS_CONFIG_COMPLETE                        0x2Fu

/**
 * @format 11H111a3122222
 * @param subevent_code
 * @param status
 * @param connection_handle
 * @param config_id
 * @param state
 * @param tone_antenna_config_selection
 * @param selected_tx_power
 * @param subevent_len
 * @param subevents_per_event
 * @param subevent_interval
 * @param event_interval
 * @param procedure_interval
 * @param procedure_count
 * @param max_procedure_len
 */
#define HCI_SUBEVENT_LE_CS_PROCEDURE_ENABLE_COMPLETE              0x30u

/**
 * @format 1H122ba11111[11JV]
 * @param subevent_code
 * @param connection_handle
 * @param config_id
 * @param start_acl_conn_event_counter
 * @param procedure_counter
 * @param frequency_compensation
 * @param reference_power_level
 * @param procedure_done_status
 * @param subevent_done_status
 * @param abort_reason
 * @param num_antenna_paths
 * @param num_steps_reported
 * @array steps
 * @field step_mode[]
 * @field step_channel[]
 * @field step_data_length[]
 * @field step_data[]
 */
#define HCI_SUBEVENT_LE_CS_SUBEVENT_RESULT                        0x31u

/**
 * @format 1H111111[11JV]
 * @param subevent_code
 * @param connection_handle
 * @param config_id
 * @param procedure_done_status
 * @param subevent_done_status
 * @param abort_reason
 * @param num_antenna_paths
 * @param num_steps_reported
 * @array steps
 * @field step_mode[]
 * @field step_channel[]
 * @field step_data_length[]
 * @field step_data[]
 */
#define HCI_SUBEVENT_LE_CS_SUBEVENT_RESULT_CONTINUE               0x32u

/**
 * @format 11
 * @param subevent_code
 * @param status
 */
#define HCI_SUBEVENT_LE_CS_TEST_END_COMPLETE                      0x33u

/**
 * @format 11B1
 * @param subevent_code
 * @param address_type
 * @param address
 * @param condition
 */
#define HCI_SUBEVENT_LE_MONITORED_ADVERTISERS_REPORT              0x34u

/**
 * @format 11H1212
 * @param subevent_code
 * @param status
 * @param connection_handle
 * @param initiator
 * @param frame_space
 * @param phys
 * @param spacing_types
 */
#define HCI_SUBEVENT_LE_FRAME_SPACE_UPDATE_COMPLETE               0x35u

/**
 * @format 1JV
 * @param subevent_code
 * @param utp_data_length
 * @param utp_data
 */
#define HCI_SUBEVENT_LE_UTP_RECEIVE                               0x36u

/**
 * @format 11H22222
 * @param subevent_code
 * @param status
 * @param connection_handle
 * @param connection_interval
 * @param subrate_factor
 * @param peripheral_latency
 * @param continuation_number
 * @param supervision_timeout
 */
#define HCI_SUBEVENT_LE_CONNECTION_RATE_CHANGE                    0x37u

/** Internal BTstack events */
#define BTSTACK_EVENT_FIRST                               BTSTACK_EVENT_STATE

/**
 * @format 1
 * @param state
 */
#define BTSTACK_EVENT_STATE                                0x60u

/**
 * @format 1
 * @param number_connections
 */
#define BTSTACK_EVENT_NR_CONNECTIONS_CHANGED               0x61u

/**
 * @format 
 */
#define BTSTACK_EVENT_POWERON_FAILED                       0x62u

/**
 * @format 11
 * @param discoverable
 * @param connectable
 */
#define BTSTACK_EVENT_SCAN_MODE_CHANGED                    0x66u

// Daemon Events

/**
 * @format 112
 * @param major
 * @param minor
 * @param revision
 */
#define DAEMON_EVENT_VERSION                               0x63u

// data: system bluetooth on/off (bool)
/**
 * @format 1
 * @param system_bluetooth_enabled
 */
#define DAEMON_EVENT_SYSTEM_BLUETOOTH_ENABLED              0x64u

// data: event (8), len(8), status (8) == 0, address (48), name (1984 bits = 248 bytes)

/* 
 * @format 1BT
 * @param status == 0 to match read_remote_name_request
 * @param address
 * @param name
 */
#define DAEMON_EVENT_REMOTE_NAME_CACHED                    0x65u

// internal - data: event(8)
#define DAEMON_EVENT_CONNECTION_OPENED                     0x67u

// internal - data: event(8)
#define DAEMON_EVENT_CONNECTION_CLOSED                     0x68u

// data: event(8), len(8), local_cid(16), credits(8)
#define DAEMON_EVENT_L2CAP_CREDITS                         0x74u

/**
 * @format 12
 * @param status
 * @param psm
 */
#define DAEMON_EVENT_L2CAP_SERVICE_REGISTERED              0x75u

/**
 * @format 11
 * @param status
 * @param channel_id
 */
#define DAEMON_EVENT_RFCOMM_SERVICE_REGISTERED             0x85u

/**
 * @format 11
 * @param status
 * @param server_channel_id
 */
#define DAEMON_EVENT_RFCOMM_PERSISTENT_CHANNEL             0x86u

/**
  * @format 14
  * @param status
  * @param service_record_handle
  */
#define DAEMON_EVENT_SDP_SERVICE_REGISTERED                0x90u



// additional HCI events

/**
 * @brief Indicates HCI transport enters/exits Sleep mode
 * @format 1
 * @param active
 */
#define HCI_EVENT_TRANSPORT_SLEEP_MODE                     0x69u

/**
 * @brief Transport USB Bluetooth Controller info
 * @format 221JV
 * @param vendor_id
 * @param product_id
 * @param bus
 * @param path_len
 * @param path
 */
#define HCI_EVENT_TRANSPORT_USB_INFO                       0x6Au

/**
 * @brief Transport ready 
 */
#define HCI_EVENT_TRANSPORT_READY                          0x6Du

/**
 * @brief Outgoing packet 
 */
#define HCI_EVENT_TRANSPORT_PACKET_SENT                    0x6Eu

/**
 * @format 11H
 * @param big_handle
 * @param bis_index
 * @param con_handle
 */
#define HCI_EVENT_BIS_CAN_SEND_NOW                         0x6Bu

/**
 * @format 11H11
 * @param cig_id
 * @param cis_id
 * @param cis_con_handle
 * @param stream_index
 * @param group_complete
 */
#define HCI_EVENT_CIS_CAN_SEND_NOW                         0x6Cu

/**
 * @format H
 * @param handle
 */
#define HCI_EVENT_SCO_CAN_SEND_NOW                         0x6Fu


// L2CAP EVENTS
    
/**
 * @format 1BH222222111
 * @param status
 * @param address
 * @param handle
 * @param psm
 * @param local_cid
 * @param remote_cid
 * @param local_mtu
 * @param remote_mtu
 * @param flush_timeout
 * @param incoming
 * @param mode
 * @param fcs
 */
#define L2CAP_EVENT_CHANNEL_OPENED                         0x70u

/*
 * @format 2
 * @param local_cid
 */
#define L2CAP_EVENT_CHANNEL_CLOSED                         0x71u

/**
 * @format BH222
 * @param address
 * @param handle
 * @param psm
 * @param local_cid
 * @param remote_cid
 */
#define L2CAP_EVENT_INCOMING_CONNECTION                    0x72u

// ??
// data: event(8), len(8), handle(16)
#define L2CAP_EVENT_TIMEOUT_CHECK                          0x73u

/**
 * @format H2222
 * @param handle
 * @param interval_min
 * @param interval_max
 * @param latency
 * @param timeout_multiplier
 */
#define L2CAP_EVENT_CONNECTION_PARAMETER_UPDATE_REQUEST    0x76u

// data: event(8), len(8), handle(16), result (16) (0 == ok, 1 == fail)
 /** 
  * @format H2
  * @param handle
  * @param result
  */
#define L2CAP_EVENT_CONNECTION_PARAMETER_UPDATE_RESPONSE   0x77u

 /*
 * @format H22
 * @param con_handle
 * @param extended_feature_mask
 * @param fixed_channels_supported
 */
#define L2CAP_EVENT_INFORMATION_RESPONSE                   0x78u

/**
 * @format 2
 * @param local_cid
 */
#define L2CAP_EVENT_CAN_SEND_NOW                           0x79u

/*
 * @format 2
 * @param local_cid
 */
#define L2CAP_EVENT_PACKET_SENT                            0x7au

/*
 * @format 2
 * @param local_cid
 */
#define L2CAP_EVENT_ERTM_BUFFER_RELEASED                   0x7bu

// L2CAP Channel in LE Credit-based Flow-Control Mode (CBM)

/**
 * @format 1BH2222
 * @param address_type
 * @param address
 * @param handle
 * @param psm
 * @param local_cid
 * @param remote_cid
 * @param remote_mtu
 */
#define L2CAP_EVENT_CBM_INCOMING_CONNECTION                 0x7cu

/**
 * @format 11BH122222
 * @param status
 * @param address_type
 * @param address
 * @param handle
 * @param incoming
 * @param psm
 * @param local_cid
 * @param remote_cid
 * @param local_mtu
 * @param remote_mtu
 */
#define L2CAP_EVENT_CBM_CHANNEL_OPENED                      0x7du

/*
 * @format
 */
#define L2CAP_EVENT_TRIGGER_RUN                             0x7eu

/**
 * @format 1BH212
 * @param address_type
 * @param address
 * @param handle
 * @param psm
 * @param num_channels
 * @param local_cid first new cid
 */
#define L2CAP_EVENT_ECBM_INCOMING_CONNECTION               0x7fu

/**
 * @format 11BH122222
 * @param status
 * @param address_type
 * @param address
 * @param handle
 * @param incoming
 * @param psm
 * @param local_cid
 * @param remote_cid
 * @param local_mtu
 * @param remote_mtu
 */
#define L2CAP_EVENT_ECBM_CHANNEL_OPENED              0x8au

/*
 * @format 222
 * @param remote_cid
 * @param mtu
 * @param mps
 */
#define L2CAP_EVENT_ECBM_RECONFIGURED                0x8bu

/*
 * @format 22
 * @param local_cid
 * @param reconfigure_result
 */
#define L2CAP_EVENT_ECBM_RECONFIGURATION_COMPLETE    0x8cu


// RFCOMM EVENTS

/**
 * @format 1B21221
 * @param status
 * @param bd_addr
 * @param con_handle
 * @param server_channel
 * @param rfcomm_cid
 * @param max_frame_size
 * @param incoming
 */
#define RFCOMM_EVENT_CHANNEL_OPENED                        0x80u

/**
 * @format 2
 * @param rfcomm_cid
 */
#define RFCOMM_EVENT_CHANNEL_CLOSED                        0x81u

/**
 * @format B12H
 * @param bd_addr
 * @param server_channel
 * @param rfcomm_cid
 * @param con_handle

 */
#define RFCOMM_EVENT_INCOMING_CONNECTION                   0x82u

/**
 * @format 21
 * @param rfcomm_cid
 * @param line_status
 */
#define RFCOMM_EVENT_REMOTE_LINE_STATUS                    0x83u
        
/**
 * @format 21
 * @param rfcomm_cid
 * @param modem_status
 */
#define RFCOMM_EVENT_REMOTE_MODEM_STATUS                   0x87u

/**
 * note: port configuration not parsed by stack, getters provided by rfcomm.h
 * param rfcomm_cid
 * param remote - 0 for local port, 1 for remote port
 * param baud_rate
 * param data_bits
 * param stop_bits
 * param parity
 * param flow_control
 * param xon
 * param xoff
 */
#define RFCOMM_EVENT_PORT_CONFIGURATION                    0x88u

/**
 * @format 2
 * @param rfcomm_cid
 */
#define RFCOMM_EVENT_CAN_SEND_NOW                          0x89u


/**
 * @format 1
 * @param status
 */
#define SDP_EVENT_QUERY_COMPLETE                                 0x91u 

/**
 * @format 1T
 * @param rfcomm_channel
 * @param name
 */
#define SDP_EVENT_QUERY_RFCOMM_SERVICE                           0x92u

/**
 * @format 22221
 * @param record_id
 * @param attribute_id
 * @param attribute_length
 * @param data_offset
 * @param data
 */
#define SDP_EVENT_QUERY_ATTRIBUTE_BYTE                           0x93u

/**
 * @format 22LV
 * @param record_id
 * @param attribute_id
 * @param attribute_length
 * @param attribute_value
 */
#define SDP_EVENT_QUERY_ATTRIBUTE_VALUE                          0x94u

/**
 * @format 224
 * @param total_count
 * @param record_index
 * @param record_handle
 * @note Not provided by daemon, only used for internal testing
 */
#define SDP_EVENT_QUERY_SERVICE_RECORD_HANDLE                    0x95u

/**
 * @format H221
 * @param handle
 * @param service_id
 * @param connection_id
 * @param att_status  see ATT errors in bluetooth.h
 */
#define GATT_EVENT_QUERY_COMPLETE                                0xA0u

/**
 * @format H22X
 * @param handle
 * @param service_id
 * @param connection_id
 * @param service
 */
#define GATT_EVENT_SERVICE_QUERY_RESULT                          0xA1u

/**
 * @format H22Y
 * @param handle
 * @param service_id
 * @param connection_id
 * @param characteristic
 */
#define GATT_EVENT_CHARACTERISTIC_QUERY_RESULT                   0xA2u

/**
 * @format H222X
 * @param handle
 * @param service_id
 * @param connection_id
 * @param include_handle
 * @param service
 */
#define GATT_EVENT_INCLUDED_SERVICE_QUERY_RESULT                 0xA3u

/**
 * @format H22Z
 * @param handle
 * @param service_id
 * @param connection_id
 * @param characteristic_descriptor
 */
#define GATT_EVENT_ALL_CHARACTERISTIC_DESCRIPTORS_QUERY_RESULT   0xA4u

/**
 * @format H222LV
 * @param handle
 * @param service_id
 * @param connection_id
 * @param value_handle
 * @param value_length
 * @param value
 */
#define GATT_EVENT_CHARACTERISTIC_VALUE_QUERY_RESULT             0xA5u

/**
 * @format H2222LV
 * @param handle
 * @param service_id
 * @param connection_id
 * @param value_handle
 * @param value_offset
 * @param value_length
 * @param value
 */
#define GATT_EVENT_LONG_CHARACTERISTIC_VALUE_QUERY_RESULT        0xA6u

/**
 * @format H222LV
 * @param handle
 * @param service_id
 * @param connection_id
 * @param value_handle
 * @param value_length
 * @param value
 */
#define GATT_EVENT_NOTIFICATION                                  0xA7u

/**
 * @format H222LV
 * @param handle
 * @param service_id
 * @param connection_id
 * @param value_handle
 * @param value_length
 * @param value
 */
#define GATT_EVENT_INDICATION                                    0xA8u

/**
 * @format H222LV
 * @param handle
 * @param service_id
 * @param connection_id
 * @param descriptor_handle
 * @param descriptor_length
 * @param descriptor
 */
#define GATT_EVENT_CHARACTERISTIC_DESCRIPTOR_QUERY_RESULT        0xA9u

/**
 * @format H2222LV
 * @param handle
 * @param service_id
 * @param connection_id
 * @param descriptor_handle
 * @param descriptor_offset
 * @param descriptor_length
 * @param descriptor
 */
#define GATT_EVENT_LONG_CHARACTERISTIC_DESCRIPTOR_QUERY_RESULT   0xAAu

/** 
 * @format H2
 * @param handle
 * @param MTU
 */    
#define GATT_EVENT_MTU                                           0xABu

/**
 * @format H
 * @param handle
 */
#define GATT_EVENT_CAN_WRITE_WITHOUT_RESPONSE                    0xACu

/**
 * @format 11BH
 * @param status
 * @param address_type
 * @param address
 * @param handle
 */
#define GATT_EVENT_CONNECTED                                     0xADu

/**
 * @format H
 * @param handle
 */
#define GATT_EVENT_DISCONNECTED                                  0xAEu

/**
 * @format H22
 * @param handle
 * @param attribute_handle_start
 * @param attribute_handle_end
 */
#define GATT_EVENT_SERVICE_CHANGED                               0xAFu


/** 
 * @format 1BH
 * @param address_type
 * @param address
 * @param handle
 */    
#define ATT_EVENT_CONNECTED                                      0xB3u

/** 
 * @format H
 * @param handle
 */    
#define ATT_EVENT_DISCONNECTED                                   0xB4u

/** 
 * @format H2
 * @param handle
 * @param MTU
 */    
#define ATT_EVENT_MTU_EXCHANGE_COMPLETE                          0xB5u

 /**
  * @format 1H2
  * @param status
  * @param conn_handle
  * @param attribute_handle
  */
#define ATT_EVENT_HANDLE_VALUE_INDICATION_COMPLETE               0xB6u

/**
 * @format
 */
#define ATT_EVENT_CAN_SEND_NOW                                   0xB7u

// TODO: daemon only event

/**
 * @format 12
 * @param status
 * @param service_uuid
 */
 #define BNEP_EVENT_SERVICE_REGISTERED                           0xC0u

/**
 * @format 12222BH1
 * @param status
 * @param bnep_cid
 * @param source_uuid
 * @param destination_uuid
 * @param mtu
 * @param remote_address
 * @param con_handle
 * @param setup_connection_response for outgoing connections
 */
 #define BNEP_EVENT_CHANNEL_OPENED                               0xC1u

/**
 * @format 222B
 * @param bnep_cid
 * @param source_uuid
 * @param destination_uuid
 * @param remote_address
 */
 #define BNEP_EVENT_CHANNEL_CLOSED                               0xC2u

/**
 * @format 222B1
 * @param bnep_cid
 * @param source_uuid
 * @param destination_uuid
 * @param remote_address
 * @param channel_state
 */
#define BNEP_EVENT_CHANNEL_TIMEOUT                               0xC3u    
    
/**
 * @format 222B
 * @param bnep_cid
 * @param source_uuid
 * @param destination_uuid
 * @param remote_address
 */
 #define BNEP_EVENT_CAN_SEND_NOW                                 0xC4u

/**
 * @format H1B1
 * @param handle
 * @param addr_type
 * @param address
 * @param auth_req
 */
#define SM_EVENT_SECURITY_REQUEST                                0xC7u

/**
  * @format H1B1
  * @param handle
  * @param addr_type
  * @param address
  * @param secure_connection - set to 1 if LE Secure Connection pairing will be used
  */
#define SM_EVENT_JUST_WORKS_REQUEST                              0xC8u

 /**
  * @format H1B14
  * @param handle
  * @param addr_type
  * @param address
  * @param secure_connection - set to 1 if LE Secure Connection pairing will be used
  * @param passkey
  */
#define SM_EVENT_PASSKEY_DISPLAY_NUMBER                          0xC9u

 /**
  * @format H1B
  * @param handle
  * @param addr_type
  * @param address
  */
#define SM_EVENT_PASSKEY_DISPLAY_CANCEL                          0xCAu

 /**
  * @format H1B1
  * @param handle
  * @param addr_type
  * @param address
  * @param secure_connection - set to 1 if LE Secure Connection pairing will be used
  */
#define SM_EVENT_PASSKEY_INPUT_NUMBER                            0xCBu

 /**
  * @format H1B14
  * @param handle
  * @param addr_type
  * @param address
  * @param secure_connection - set to 1 if LE Secure Connection pairing will be used
  * @param passkey
  */
#define SM_EVENT_NUMERIC_COMPARISON_REQUEST                      0xCCu

 /**
  * @format H1B
  * @param handle
  * @param addr_type
  * @param address
  */
#define SM_EVENT_IDENTITY_RESOLVING_STARTED                      0xCDu

 /**
  * @format H1B
  * @param handle
  * @param addr_type
  * @param address
  */
#define SM_EVENT_IDENTITY_RESOLVING_FAILED                       0xCEu

 /**
  * @brief Identify resolving succeeded
  *
  * @format H1B1B2
  * @param handle
  * @param addr_type
  * @param address
  * @param identity_addr_type
  * @param identity_address
  * @param index
  *
  */
#define SM_EVENT_IDENTITY_RESOLVING_SUCCEEDED                    0xCFu

 /**
  * @format H1B
  * @param handle
  * @param addr_type
  * @param address
  */
#define SM_EVENT_AUTHORIZATION_REQUEST                           0xD0u

 /**
  * @format H1B1
  * @param handle
  * @param addr_type
  * @param address
  * @param authorization_result
  */
#define SM_EVENT_AUTHORIZATION_RESULT                            0xD1u

 /**
  * @format H1
  * @param handle
  * @param action see SM_KEYPRESS_*
  */
#define SM_EVENT_KEYPRESS_NOTIFICATION                           0xD2u

 /**
  * @brief Emitted during pairing to inform app about address used as identity
  *
  * @format H1B1B2
  * @param handle
  * @param addr_type
  * @param address
  * @param identity_addr_type
  * @param identity_address
  * @param index
  */
#define SM_EVENT_IDENTITY_CREATED                                0xD3u

/**
 * @brief Emitted to inform app that pairing has started.
 * @format H1B
 * @param handle
 * @param addr_type
 * @param address
 */
#define SM_EVENT_PAIRING_STARTED                                 0xD4u

/**
  * @brief Emitted to inform app that pairing is complete. Possible status values:
  *        ERROR_CODE_SUCCESS                            -> pairing success
  *        ERROR_CODE_CONNECTION_TIMEOUT                 -> timeout
  *        ERROR_CODE_REMOTE_USER_TERMINATED_CONNECTION  -> disconnect
  *        ERROR_CODE_AUTHENTICATION_FAILURE             -> SM protocol error, see reason field with SM_REASON_* from bluetooth.h
  *
  * @format H1B111
  * @param handle
  * @param addr_type
  * @param address
  * @param status
  * @param reason if status == ERROR_CODE_AUTHENTICATION_FAILURE
  * @param ctkd_active
  */
#define SM_EVENT_PAIRING_COMPLETE                                0xD5u


/**
 * @brief Proactive Authentication for bonded devices started.
 * @format H1B
 * @param handle
 * @param addr_type
 * @param address
 */
#define SM_EVENT_REENCRYPTION_STARTED                            0xD6u

/**
 * @brief Proactive Authentication for bonded devices complete. Possible status values:
 *         ERROR_CODE_SUCCESS                           -> connection secure
 *         ERROR_CODE_CONNECTION_TIMEOUT                -> timeout
 *         ERROR_CODE_PIN_OR_KEY_MISSING                -> remote did not provide (as Peripheral) or use LTK (as Central)
 * @format H1B1
 * @param handle
 * @param addr_type
 * @param address
 * @param status
 */
#define SM_EVENT_REENCRYPTION_COMPLETE                           0xD7u

// GAP

/**
 * @format H11
 * @param handle
 * @param security_level
 * @param status
 */
#define GAP_EVENT_SECURITY_LEVEL                                 0xD8u

/**
 * @format 1B
 * @param status
 * @param address
 */
#define GAP_EVENT_DEDICATED_BONDING_COMPLETED                    0xD9u

/**
 * @format 11BaJV
 * @param advertising_event_type
 * @param address_type
 * @param address
 * @param rssi
 * @param data_length
 * @param data
 */
#define GAP_EVENT_ADVERTISING_REPORT                             0xDAu

/**
 * @format 21B111aa21BJV
 * @param advertising_event_type
 * @param address_type
 * @param address
 * @param primary_phy
 * @param secondary_phy
 * @param advertising_sid
 * @param tx_power
 * @param rssi
 * @param periodic_advertising_interval
 * @param direct_address_type
 * @param direct_address
 * @param data_length
 * @param data
 */
#define GAP_EVENT_EXTENDED_ADVERTISING_REPORT                    0xDBu

 /**
 * @format B1321a122221JV
 * @param bd_addr
 * @param page_scan_repetition_mode
 * @param class_of_device
 * @param clock_offset
 * @param rssi_available
 * @param rssi
 * @param device_id_available
 * @param device_id_vendor_id_source
 * @param device_id_vendor_id
 * @param device_id_product_id
 * @param device_id_version
 * @param name_available
 * @param name_len
 * @param name
 */
#define GAP_EVENT_INQUIRY_RESULT                                 0xDCu

/**
 * @format 1
 * @param status
 */
#define GAP_EVENT_INQUIRY_COMPLETE                               0xDDu

/**
 * @format H1
 * @param con_handle
 * @param rssi (signed integer -127..127)
 * @note Classic: rssi is in dB relative to Golden Receive Power Range
 * @note LE: rssi is absolute dBm
 */
#define GAP_EVENT_RSSI_MEASUREMENT                               0xDEu

/**
 * @format 1KKKK
 * @param oob_data_present 0 = none, 1 = p_192, 2 = p_256, 3 = both
 * @param c_192 Simple Pairing Hash C derived from P-192 public key
 * @param r_192 Simple Pairing Randomizer derived from P-192 public key
 * @param c_256 Simple Pairing Hash C derived from P-256 public key
 * @param r_256 Simple Pairing Randomizer derived from P-256 public key
 */
#define GAP_EVENT_LOCAL_OOB_DATA                                 0xDFu


/**
 * @format HB11
 * @param con_handle
 * @param bd_addr
 * @param ssp
 * @param initiator
 */
#define GAP_EVENT_PAIRING_STARTED                                0xE0u

/**
 * @format HB1
 * @param con_handle
 * @param bd_addr
 * @param status
 */
#define GAP_EVENT_PAIRING_COMPLETE                               0xE1u

// Meta Events, see below for sub events
#define HCI_EVENT_META_GAP                                       0xE7u
#define HCI_EVENT_HSP_META                                       0xE8u
#define HCI_EVENT_HFP_META                                       0xE9u
#define HCI_EVENT_ANCS_META                                      0xEAu
#define HCI_EVENT_AVDTP_META                                     0xEBu
#define HCI_EVENT_AVRCP_META                                     0xECu
#define HCI_EVENT_GOEP_META                                      0xEDu
#define HCI_EVENT_PBAP_META                                      0xEEu
#define HCI_EVENT_HID_META                                       0xEFu
#define HCI_EVENT_A2DP_META                                      0xF0u
#define HCI_EVENT_HIDS_META                                      0xF1u
#define HCI_EVENT_GATTSERVICE_META                               0xF2u
#define HCI_EVENT_BIP_META                                       0xF3u
#define HCI_EVENT_MAP_META                                       0xF4u
#define HCI_EVENT_MESH_META                                      0xF5u
#define HCI_EVENT_LEAUDIO_META                                   0xF6u
#define HCI_EVENT_OPP_META                                       0xF7u

// Potential other meta groups
// #define HCI_EVENT_BNEP_META                                0xxx
// #define HCI_EVENT_GAP_META                                 0xxx
// #define HCI_EVENT_GATT_META                                0xxx
// #define HCI_EVENT_PAN_META                                 0xxx
// #define HCI_EVENT_SDP_META                                 0xxx
// #define HCI_EVENT_SM_META                                  0xxx

/** GAP Subevent */


/**
 * @format 1111
 * @param subevent_code
 * @param advertisement_handle
 * @param status
 * @param selected_tx_power
 */
#define GAP_SUBEVENT_ADVERTISING_SET_INSTALLED                   0x00u

/**
 * @format 11
 * @param subevent_code
 * @param advertisement_handle
 */
#define GAP_SUBEVENT_ADVERTISING_SET_REMOVED                     0x01u

/**
 * @format 11121C
 * @param subevent_code
 * @param status
 * @param big_handle
 * @param iso_interval_1250us
 * @param num_bis
 * @param bis_con_handles
 */
#define GAP_SUBEVENT_BIG_CREATED                                 0x02u

/**
 * @format 11
 * @param subevent_code
 * @param big_handle
 */
#define GAP_SUBEVENT_BIG_TERMINATED                              0x03u

/**
 * @format 11121C
 * @param subevent_code
 * @param status
 * @param big_handle
 * @param iso_interval_1250us
 * @param num_bis
 * @param bis_con_handles
 */
#define GAP_SUBEVENT_BIG_SYNC_CREATED                            0x04u

/**
 * @format 11
 * @param subevent_code
 * @param big_handle
 */
#define GAP_SUBEVENT_BIG_SYNC_STOPPED                            0x05u

/**
 * @format 1111C
 * @param subevent_code
 * @param status
 * @param cig_id
 * @param num_cis
 * @param cis_con_handles
 */
#define GAP_SUBEVENT_CIG_CREATED                                 0x06u

/**
 * @format 1111HH211111
 * @param subevent_code
 * @param status
 * @param cig_id
 * @param cis_id
 * @param cis_con_handle
 * @param acl_con_handle
 * @param iso_interval_1250us
 * @param number_of_subevents
 * @param burst_number_c_to_p
 * @param burst_number_p_to_c
 * @param flush_timeout_c_to_p
 * @param flush_timeout_p_to_c
 */

#define GAP_SUBEVENT_CIS_CREATED                                 0x07u

/**
 * Generic version of
 * - HCI_SUBEVENT_LE_CONNECTION_COMPLETE
 * - HCI_SUBEVENT_LE_ENHANCED_CONNECTION_COMPLETE_V1
 * - HCI_SUBEVENT_LE_ENHANCED_CONNECTION_COMPLETE_V2
 * @format 11H11BBB22211H
 * @param subevent_code
 * @param status
 * @param connection_handle
 * @param role
 * @param peer_address_type
 * @param peer_address
 * @param local_resolvable_private_address - 00..00 if not valid
 * @param peer_resolvable_private_address  - 00..00 if not valid
 * @param conn_interval
 * @param conn_latency
 * @param supervision_timeout
 * @param master_clock_accuracy
 * @param advertising_handle - 0xff   if not set
 * @param sync_handle        - 0xffff if not set
 */
#define GAP_SUBEVENT_LE_CONNECTION_COMPLETE                     0x08u

/**
 * @brief Inform higher layer that bonding for remote device has been deleted
 *
 * @format 11B1H
 * @param subevent_code
 * @param addr_type
 * @param address
 * @param index used by le_device_db and att_server
 * @param handle or HCI_CON_HANDLE_INVALID
 */
#define GAP_SUBEVENT_BONDING_DELETED                            0x09u

/** HSP Subevent */

/**
 * @format 1H1B
 * @param subevent_code
 * @param acl_handle
 * @param status 0 == OK
 * @param bd_addr
 */
#define HSP_SUBEVENT_RFCOMM_CONNECTION_COMPLETE             0x01u

/**
 * @format 1H
 * @param subevent_code
 * @param acl_handle
 */
#define HSP_SUBEVENT_RFCOMM_DISCONNECTION_COMPLETE           0x02u

/**
 * @format 1H1H
 * @param subevent_code
 * @param acl_handle
 * @param status 0 == OK
 * @param sco_handle
 */
#define HSP_SUBEVENT_AUDIO_CONNECTION_COMPLETE             0x03u

/**
 * @format 1HH
 * @param subevent_code
 * @param acl_handle
 * @param sco_handle
 */
#define HSP_SUBEVENT_AUDIO_DISCONNECTION_COMPLETE          0x04u

/**
 * @format 1H
 * @param subevent_code
 * @param acl_handle
 */
#define HSP_SUBEVENT_RING                                  0x05u

/**
 * @format 1H1
 * @param subevent_code
 * @param acl_handle
 * @param gain Valid range: [0,15]
 */
#define HSP_SUBEVENT_MICROPHONE_GAIN_CHANGED               0x06u

/**
 * @format 1H1
 * @param subevent_code
 * @param acl_handle
 * @param gain Valid range: [0,15]
 */
#define HSP_SUBEVENT_SPEAKER_GAIN_CHANGED                  0x07u

/**
 * @format 1HJV
 * @param subevent_code
 * @param acl_handle
 * @param value_length
 * @param value
 */
#define HSP_SUBEVENT_HS_COMMAND                            0x08u

/**
 * @format 1HJV
 * @param subevent_code
 * @param acl_handle
 * @param value_length
 * @param value
 */
#define HSP_SUBEVENT_AG_INDICATION                         0x09u

/**
 * @format 1H
 * @param subevent_code
 * @param acl_handle
 */
#define HSP_SUBEVENT_BUTTON_PRESSED                        0x0au

/** HFP Subevent */

/**
 * @format 1H1B
 * @param subevent_code
 * @param acl_handle
 * @param status 0 == OK
 * @param bd_addr
 */
#define HFP_SUBEVENT_SERVICE_LEVEL_CONNECTION_ESTABLISHED    0x01u

/**
 * @format 1H
 * @param subevent_code
 * @param acl_handle
 */
#define HFP_SUBEVENT_SERVICE_LEVEL_CONNECTION_RELEASED       0x02u

/**
 * @format 1H1HB1222
 * @param subevent_code
 * @param acl_handle
 * @param status 0 == OK
 * @param sco_handle
 * @param bd_addr
 * @param negotiated_codec
 * @param sco_packet_types see SCO_PACKET_TYPES_* in btstack_defines.h
 * @param rx_packet_length
 * @param tx_packet_length
 */
#define HFP_SUBEVENT_AUDIO_CONNECTION_ESTABLISHED            0x03u

/**
 * @format 1HH
 * @param subevent_code
 * @param acl_handle
 * @param sco_handle
 */
#define HFP_SUBEVENT_AUDIO_CONNECTION_RELEASED               0x04u

/**
 * @format 1H1
 * @param subevent_code
 * @param acl_handle
 * @param status 0 == OK
 */
#define HFP_SUBEVENT_COMPLETE                                0x05u

/**
 * @format 1H111T
 * @param subevent_code
 * @param acl_handle
 * @param indicator_index
 * @param indicator_min_range
 * @param indicator_max_range
 * @param indicator_name
 */
#define HFP_SUBEVENT_AG_INDICATOR_MAPPING                    0x06u

/**
 * @format 1H1111111T
 * @param subevent_code
 * @param acl_handle
 * @param indicator_index
 * @param indicator_status
 * @param indicator_min_range
 * @param indicator_max_range
 * @param indicator_mandatory
 * @param indicator_enabled
 * @param indicator_status_changed
 * @param indicator_name
 */
#define HFP_SUBEVENT_AG_INDICATOR_STATUS_CHANGED              0x07u

/**
 * @format 1H11T
 * @param subevent_code
 * @param acl_handle
 * @param network_operator_mode
 * @param network_operator_format
 * @param network_operator_name
 */
#define HFP_SUBEVENT_NETWORK_OPERATOR_CHANGED                 0x08u

/**
 * @format 1H1
 * @param subevent_code
 * @param acl_handle
 * @param error
 */
#define HFP_SUBEVENT_EXTENDED_AUDIO_GATEWAY_ERROR             0x09u

/**
 * @format 1H
 * @param subevent_code
 * @param acl_handle
 */
#define HFP_SUBEVENT_START_RINGING                            0x0Au

/**
 * @format 1H
 * @param subevent_code
 * @param acl_handle
 */
#define HFP_SUBEVENT_RING                                     0x0Bu

/**
 * @format 1H
 * @param subevent_code
 * @param acl_handle
 */
#define HFP_SUBEVENT_STOP_RINGING                             0x0Cu

/**
 * @format 1HT
 * @param subevent_code
 * @param acl_handle
 * @param number
 */
#define HFP_SUBEVENT_PLACE_CALL_WITH_NUMBER                   0x0Du

/**
 * @format 1H
 * @param subevent_code
 * @param acl_handle
 */
#define HFP_SUBEVENT_ATTACH_NUMBER_TO_VOICE_TAG               0x0Eu

/**
 * @format 1HT
 * @param subevent_code
 * @param acl_handle
 * @param number
 */
#define HFP_SUBEVENT_NUMBER_FOR_VOICE_TAG                     0x0Fu

/**
 * @format 1HT
 * @param subevent_code
 * @param acl_handle
 * @param dtmf code
 */
#define HFP_SUBEVENT_TRANSMIT_DTMF_CODES                      0x10u

/**
 * @format 1H
 * @param subevent_code
 * @param acl_handle
 */
#define HFP_SUBEVENT_CALL_ANSWERED                            0x11u

/**
 * @format 1H
 * @param subevent_code
 * @param acl_handle
 */
#define HFP_SUBEVENT_CALL_TERMINATED                          0x12u

/**
 * @format 1H
 * @param subevent_code
 * @param acl_handle
 */
#define HFP_SUBEVENT_CONFERENCE_CALL                          0x13u


/**
 * @format 1H1
 * @param subevent_code
 * @param acl_handle
 * @param gain
 */
#define HFP_SUBEVENT_SPEAKER_VOLUME                           0x14u

/**
 * @format 1H1
 * @param subevent_code
 * @param acl_handle
 * @param gain
 */
#define HFP_SUBEVENT_MICROPHONE_VOLUME                        0x15u

/**
 * @format 1H1JVJV
 * @param subevent_code
 * @param acl_handle
 * @param type
 * @param number_length
 * @param number
 * @param alpha_length
 * @param alpha
 */
#define HFP_SUBEVENT_CALL_WAITING_NOTIFICATION                0x16u

/**
 * @format 1H1JVJV
 * @param subevent_code
 * @param acl_handle
 * @param type
 * @param number_length
 * @param number
 * @param alpha_length
 * @param alpha
 */
#define HFP_SUBEVENT_CALLING_LINE_IDENTIFICATION_NOTIFICATION 0x17u

/**
 * @format 1H111111T
 * @param subevent_code
 * @param acl_handle
 * @param clcc_idx
 * @param clcc_dir
 * @param clcc_status
 * @param clcc_mode
 * @param clcc_mpty
 * @param bnip_type
 * @param bnip_number
 */
#define HFP_SUBEVENT_ENHANCED_CALL_STATUS                     0x18u

/**
 * @format 1H11T
 * @param subevent_code
 * @param acl_handle
 * @param status
 * @param bnip_type
 * @param bnip_number
 */
#define HFP_SUBEVENT_SUBSCRIBER_NUMBER_INFORMATION            0x19u

/**
 * @format 1HT
 * @param subevent_code
 * @param acl_handle
 * @param value
 */
#define HFP_SUBEVENT_RESPONSE_AND_HOLD_STATUS                 0x1Au

/**
 * @format 1HT
 * @param subevent_code
 * @param acl_handle
 * @param command
 */
#define HFP_SUBEVENT_AT_MESSAGE_SENT                          0x1Bu

/**
 * @format 1HT
 * @param subevent_code
 * @param acl_handle
 * @param command
 */
#define HFP_SUBEVENT_AT_MESSAGE_RECEIVED                      0x1Cu

/**
 * @format 1H1
 * @param subevent_code
 * @param acl_handle
 * @param status
 */
#define HFP_SUBEVENT_IN_BAND_RING_TONE                        0x1Du

/**
 * @format 1H11
 * @param subevent_code
 * @param acl_handle
 * @param status      0-success
 * @param enhanced    0-legacy, 1-enhanced
 */
#define HFP_SUBEVENT_VOICE_RECOGNITION_ACTIVATED                0x1Eu

/**
 * @format 1H1
 * @param subevent_code
 * @param acl_handle
 * @param status      0-success
 */
#define HFP_SUBEVENT_VOICE_RECOGNITION_DEACTIVATED               0x1Fu

/**
 * @format 1H1
 * @param subevent_code
 * @param acl_handle
 * @param status
 */
#define HFP_SUBEVENT_ENHANCED_VOICE_RECOGNITION_ACTIVATED  0x20u

/**
 * @format 1H1
 * @param subevent_code
 * @param acl_handle
 * @param status
 */
#define HFP_SUBEVENT_ENHANCED_VOICE_RECOGNITION_AG_MESSAGE_SENT     0x24u

/**
 * @format 1H11211LV
 * @param subevent_code
 * @param acl_handle
 * @param status
 * @param state
 * @param text_id
 * @param text_type
 * @param text_operation
 * @param text_length
 * @param text
 */
#define HFP_SUBEVENT_ENHANCED_VOICE_RECOGNITION_AG_STATE            0x25u

/**
 * @format 1H1
 * @param subevent_code
 * @param acl_handle
 * @param status
 */
#define HFP_SUBEVENT_ECHO_CANCELING_AND_NOISE_REDUCTION_DEACTIVATE   0x26u

/**
 * @format 1H21
 * @param subevent_code
 * @param acl_handle
 * @param uuid
 * @param value
 */
#define HFP_SUBEVENT_HF_INDICATOR                                    0x27u

/**
 * @format 1H21
 * @param subevent_code
 * @param acl_handle
 * @param uuid
 * @param enabled
 */
#define HFP_SUBEVENT_HF_INDICATOR_STATE                              0x28u

/**
 * @format 1H2T
 * @param subevent_code
 * @param acl_handle
 * @param command_id
 * @param command_string
 */
#define HFP_SUBEVENT_CUSTOM_AT_COMMAND                               0x29u

/**
 * @format 1H1
 * @param subevent_code
 * @param acl_handle
 * @param status 0 == OK
 */
#define HFP_SUBEVENT_CUSTOM_AT_MESSAGE_SENT                          0x2Au

/**
 * @format 1H1
 * @param subevent_code
 * @param acl_handle
 * @param supported
 */
#define HFP_SUBEVENT_APPLE_EXTENSION_SUPPORTED                       0x2Bu

/**
 * @format 1H221JV
 * @param subevent_code
 * @param acl_handle
 * @param vendor_id
 * @param product_id
 * @param features
 * @param version_len
 * @param version
 */
#define HFP_SUBEVENT_APPLE_ACCESSORY_INFORMATION                     0x2Cu

/**
 * @format 1H1
 * @param subevent_code
 * @param acl_handle
 * @param battery_level range:0..9
 */
#define HFP_SUBEVENT_APPLE_BATTERY_LEVEL                             0x2Du

/**
 * @format 1H1
 * @param subevent_code
 * @param acl_handle
 * @param docket 0 = undocked, 1 = docked
 */
#define HFP_SUBEVENT_APPLE_DOCKED_STATE                              0x2Eu


// ANCS Client

/**
 * @format 1H
 * @param subevent_code
 * @param handle
 */ 
#define ANCS_SUBEVENT_CLIENT_CONNECTED                              0xF0u

/**
 * @format 1H2T
 * @param subevent_code
 * @param handle
 * @param attribute_id
 * @param text
 */ 
#define ANCS_SUBEVENT_CLIENT_NOTIFICATION                           0xF1u

/**
 * @format 1H
 * @param subevent_code
 * @param handle
 */ 
#define ANCS_SUBEVENT_CLIENT_DISCONNECTED                           0xF2u


/** AVDTP Subevent */

/**
 * @format 12111
 * @param subevent_code
 * @param avdtp_cid
 * @param local_seid
 * @param is_initiator
 * @param signal_identifier
 */
#define AVDTP_SUBEVENT_SIGNALING_ACCEPT                     0x01u

/**
 * @format 12111
 * @param subevent_code
 * @param avdtp_cid
 * @param local_seid 
 * @param is_initiator
 * @param signal_identifier 
 */
#define AVDTP_SUBEVENT_SIGNALING_REJECT                     0x02u

/**
 * @format 12111
 * @param subevent_code
 * @param avdtp_cid
 * @param local_seid
 * @param is_initiator
 * @param signal_identifier
 */
#define AVDTP_SUBEVENT_SIGNALING_GENERAL_REJECT             0x03u

/**
 * @format 12B21
 * @param subevent_code
 * @param avdtp_cid
 * @param bd_addr
 * @param con_handle
 * @param status 0 == OK
 */
#define AVDTP_SUBEVENT_SIGNALING_CONNECTION_ESTABLISHED     0x04u

/**
 * @format 12
 * @param subevent_code
 * @param avdtp_cid
 */
#define AVDTP_SUBEVENT_SIGNALING_CONNECTION_RELEASED        0x05u

/**
 * @format 121111
 * @param subevent_code
 * @param avdtp_cid
 * @param remote_seid        0x01u – 0x3Eu
 * @param in_use      0-not in use, 1-in use
 * @param media_type  0-audio, 1-video, 2-multimedia
 * @param sep_type    0-source, 1-sink
 */
#define AVDTP_SUBEVENT_SIGNALING_SEP_FOUND                  0x06u

/**
 * @format 12111111111
 * @param subevent_code
 * @param avdtp_cid
 * @param remote_seid
 * @param media_type
 * @param sampling_frequency_bitmap
 * @param channel_mode_bitmap
 * @param block_length_bitmap
 * @param subbands_bitmap
 * @param allocation_method_bitmap
 * @param min_bitpool_value
 * @param max_bitpool_value
 */
#define AVDTP_SUBEVENT_SIGNALING_MEDIA_CODEC_SBC_CAPABILITY          0x07u

/**
 * @format 12111111112
 * @param subevent_code
 * @param avdtp_cid
 * @param remote_seid
 * @param media_type
 * @param layer_bitmap
 * @param crc
 * @param channel_mode_bitmap
 * @param media_payload_format
 * @param sampling_frequency_bitmap
 * @param vbr
 * @param bit_rate_index_bitmap
 */
#define AVDTP_SUBEVENT_SIGNALING_MEDIA_CODEC_MPEG_AUDIO_CAPABILITY   0x08u

/**
 * @format 1211121311
 * @param subevent_code
 * @param avdtp_cid
 * @param remote_seid
 * @param media_type
 * @param object_type_bitmap
 * @param sampling_frequency_bitmap
 * @param channels_bitmap
 * @param bit_rate
 * @param vbr
 * @param drc
 */
#define AVDTP_SUBEVENT_SIGNALING_MEDIA_CODEC_MPEG_AAC_CAPABILITY     0x09u

/**
 * @format 1211111132
 * @param subevent_code
 * @param avdtp_cid
 * @param remote_seid
 * @param media_type
 * @param version
 * @param channel_mode_bitmap
 * @param sampling_frequency_bitmap
 * @param vbr
 * @param bit_rate_index_bitmap
 * @param maximum_sul
 */
#define AVDTP_SUBEVENT_SIGNALING_MEDIA_CODEC_ATRAC_CAPABILITY        0x0Au

/**
 * @format 12112LV
 * @param subevent_code
 * @param avdtp_cid
 * @param remote_seid
 * @param media_type
 * @param media_codec_type
 * @param media_codec_information_len
 * @param media_codec_information
 */
#define AVDTP_SUBEVENT_SIGNALING_MEDIA_CODEC_OTHER_CAPABILITY        0x0Bu


/**
 * @format 121
 * @param subevent_code
 * @param avdtp_cid
 * @param remote_seid
 */
#define AVDTP_SUBEVENT_SIGNALING_MEDIA_TRANSPORT_CAPABILITY         0x0Cu


/**
 * @format 121
 * @param subevent_code
 * @param avdtp_cid
 * @param remote_seid
 */
#define AVDTP_SUBEVENT_SIGNALING_REPORTING_CAPABILITY        0x0Du


/**
 * @format 121111
 * @param subevent_code
 * @param avdtp_cid
 * @param remote_seid
 * @param recovery_type
 * @param maximum_recovery_window_size
 * @param maximum_number_media_packets
 */
#define AVDTP_SUBEVENT_SIGNALING_RECOVERY_CAPABILITY        0x0Eu


/**
 * @format 1212LV
 * @param subevent_code
 * @param avdtp_cid
 * @param remote_seid
 * @param cp_type
 * @param cp_type_value_len
 * @param cp_type_value
 */
#define AVDTP_SUBEVENT_SIGNALING_CONTENT_PROTECTION_CAPABILITY        0x0Fu


/**
 * @format 12111111111
 * @param subevent_code
 * @param avdtp_cid
 * @param remote_seid
 * @param fragmentation
 * @param transport_identifiers_num
 * @param transport_session_identifier_1
 * @param transport_session_identifier_2
 * @param transport_session_identifier_3
 * @param tcid_1
 * @param tcid_2
 * @param tcid_3
 */
#define AVDTP_SUBEVENT_SIGNALING_MULTIPLEXING_CAPABILITY        0x10u


/**
 * @format 121
 * @param subevent_code
 * @param avdtp_cid
 * @param remote_seid
 */
#define AVDTP_SUBEVENT_SIGNALING_DELAY_REPORTING_CAPABILITY        0x11u


/**
 * @format 121111
 * @param subevent_code
 * @param avdtp_cid
 * @param remote_seid
 * @param back_ch
 * @param media
 * @param recovery
 */
#define AVDTP_SUBEVENT_SIGNALING_HEADER_COMPRESSION_CAPABILITY        0x12u

/**
 * @format 121
 * @param subevent_code
 * @param avdtp_cid
 * @param remote_seid
 */
#define AVDTP_SUBEVENT_SIGNALING_CAPABILITIES_DONE                    0x13u


/**
 * @format 12111121111111
 * @param subevent_code
 * @param avdtp_cid
 * @param local_seid
 * @param remote_seid
 * @param reconfigure
 * @param media_type
 * @param sampling_frequency
 * @param channel_mode
 * @param num_channels
 * @param block_length
 * @param subbands
 * @param allocation_method
 * @param min_bitpool_value
 * @param max_bitpool_value
 */
#define AVDTP_SUBEVENT_SIGNALING_MEDIA_CODEC_SBC_CONFIGURATION        0x14u

/**
 * @format 12111111111211
 * @param subevent_code
 * @param avdtp_cid
 * @param local_seid
 * @param remote_seid
 * @param reconfigure
 * @param media_type
 * @param layer
 * @param crc
 * @param channel_mode
 * @param num_channels
 * @param media_payload_format
 * @param sampling_frequency
 * @param vbr
 * @param bit_rate_index
 */
#define AVDTP_SUBEVENT_SIGNALING_MEDIA_CODEC_MPEG_AUDIO_CONFIGURATION   0x15u

/**
 * @format 121111131311
 * @param subevent_code
 * @param avdtp_cid
 * @param local_seid
 * @param remote_seid
 * @param reconfigure
 * @param media_type
 * @param object_type
 * @param sampling_frequency
 * @param num_channels
 * @param bit_rate
 * @param vbr
 * @param drc
 */
#define AVDTP_SUBEVENT_SIGNALING_MEDIA_CODEC_MPEG_AAC_CONFIGURATION     0x16u

/**
 * @format 1211111112112
 * @param subevent_code
 * @param avdtp_cid
 * @param local_seid
 * @param remote_seid
 * @param reconfigure
 * @param media_type
 * @param version
 * @param channel_mode
 * @param num_channels
 * @param sampling_frequency
 * @param vbr
 * @param bit_rate_index
 * @param maximum_sul
 */
#define AVDTP_SUBEVENT_SIGNALING_MEDIA_CODEC_ATRAC_CONFIGURATION        0x17u

/**
 * @format 1211112LV
 * @param subevent_code
 * @param avdtp_cid
 * @param local_seid
 * @param remote_seid
 * @param reconfigure
 * @param media_type
 * @param media_codec_type
 * @param media_codec_information_len
 * @param media_codec_information
 */
#define AVDTP_SUBEVENT_SIGNALING_MEDIA_CODEC_OTHER_CONFIGURATION        0x18u

/**
 * @format 12B111
 * @param subevent_code
 * @param avdtp_cid
 * @param bd_addr
 * @param local_seid
 * @param remote_seid
 * @param status 0 == OK
 */
#define AVDTP_SUBEVENT_STREAMING_CONNECTION_ESTABLISHED     0x19u

/**
 * @format 121
 * @param subevent_code
 * @param avdtp_cid
 * @param local_seid
 */
#define AVDTP_SUBEVENT_STREAMING_CONNECTION_RELEASED        0x1Au

/**
 * @format 1212
 * @param subevent_code
 * @param avdtp_cid
 * @param local_seid
 * @param sequence_number
 */
#define AVDTP_SUBEVENT_STREAMING_CAN_SEND_MEDIA_PACKET_NOW   0x1Bu


/**
 * @format 12
 * @param subevent_code
 * @param avdtp_cid
 */
#define AVDTP_SUBEVENT_SIGNALING_SEP_DICOVERY_DONE           0x1Cu

/**
 * @format 1212
 * @param subevent_code
 * @param avdtp_cid
 * @param local_seid
 * @param delay_100us
 */
#define AVDTP_SUBEVENT_SIGNALING_DELAY_REPORT               0x1Du

/**
 * @format 121114113
 * @param subevent_code
 * @param avdtp_cid
 * @param remote_seid
 * @param media_type
 * @param object_type
 * @param sampling_frequency_bitmap
 * @param channels_bitmap
 * @param vbr
 * @param bit_rate_index_bitmap
 */
#define AVDTP_SUBEVENT_SIGNALING_MEDIA_CODEC_MPEG_D_USAC_CAPABILITY     0x1Eu

/**
 * @format 12111113113
 * @param subevent_code
 * @param avdtp_cid
 * @param local_seid
 * @param remote_seid
 * @param reconfigure
 * @param media_type
 * @param object_type
 * @param sampling_frequency
 * @param num_channels
 * @param vbr
 * @param bit_rate
 */
#define AVDTP_SUBEVENT_SIGNALING_MEDIA_CODEC_MPEG_D_USAC_CONFIGURATION     0x1Fu

/** A2DP Subevent */
/* Stream goes through following states:
 * - OPEN         - indicated with A2DP_SUBEVENT_STREAM_ESTABLISHED event 
 * - START        - indicated with A2DP_SUBEVENT_STREAM_STARTED event
 * - SUSPEND      - indicated with A2DP_SUBEVENT_STREAM_SUSPENDED event
 * - ABORT/STOP   - indicated with A2DP_SUBEVENT_STREAM_RELEASED event

 OPEN state will be followed by ABORT/STOP. Stream is ready but media transfer is not started. 
 START can come only after the stream is OPENED, and indicates that media transfer is started. 
 SUSPEND is optional, it pauses the stream.
 */

/**
 * @format 121            Sent only by A2DP source.
 * @param subevent_code
 * @param a2dp_cid
 * @param local_seid
 */
#define A2DP_SUBEVENT_STREAMING_CAN_SEND_MEDIA_PACKET_NOW         0x01u

/**
 * @format 12111121111111
 * @param subevent_code
 * @param a2dp_cid
 * @param local_seid
 * @param remote_seid
 * @param reconfigure
 * @param media_type
 * @param sampling_frequency
 * @param channel_mode
 * @param num_channels
 * @param block_length
 * @param subbands
 * @param allocation_method
 * @param min_bitpool_value
 * @param max_bitpool_value
 */
#define A2DP_SUBEVENT_SIGNALING_MEDIA_CODEC_SBC_CONFIGURATION      0x02u

/**
 * @format 12111111111211
 * @param subevent_code
 * @param a2dp_cid
 * @param local_seid
 * @param remote_seid
 * @param reconfigure
 * @param media_type
 * @param layer
 * @param crc
 * @param channel_mode
 * @param num_channels
 * @param media_payload_format
 * @param sampling_frequency
 * @param vbr
 * @param bit_rate_index
 */
#define A2DP_SUBEVENT_SIGNALING_MEDIA_CODEC_MPEG_AUDIO_CONFIGURATION   0x03u

/**
 * @format 121111131311
 * @param subevent_code
 * @param a2dp_cid
 * @param local_seid
 * @param remote_seid
 * @param reconfigure
 * @param media_type
 * @param object_type
 * @param sampling_frequency
 * @param num_channels
 * @param bit_rate
 * @param vbr
 * @param drc
 */
#define A2DP_SUBEVENT_SIGNALING_MEDIA_CODEC_MPEG_AAC_CONFIGURATION     0x04u

/**
 * @format 1211111112112
 * @param subevent_code
 * @param a2dp_cid
 * @param local_seid
 * @param remote_seid
 * @param reconfigure
 * @param media_type
 * @param version
 * @param channel_mode
 * @param num_channels
 * @param sampling_frequency
 * @param vbr
 * @param bit_rate_index
 * @param maximum_sul
 */
#define A2DP_SUBEVENT_SIGNALING_MEDIA_CODEC_ATRAC_CONFIGURATION        0x05u

/**
 * @format 12111113113
 * @param subevent_code
 * @param avdtp_cid
 * @param local_seid
 * @param remote_seid
 * @param reconfigure
 * @param media_type
 * @param object_type
 * @param sampling_frequency
 * @param num_channels
 * @param vbr
 * @param bit_rate
 */
#define A2DP_SUBEVENT_SIGNALING_MEDIA_CODEC_MPEG_D_USAC_CONFIGURATION        0x6u

/**
 * @format 1211112LV
 * @param subevent_code
 * @param a2dp_cid
 * @param local_seid
 * @param remote_seid
 * @param reconfigure
 * @param media_type
 * @param media_codec_type
 * @param media_codec_information_len
 * @param media_codec_information
 */
#define A2DP_SUBEVENT_SIGNALING_MEDIA_CODEC_OTHER_CONFIGURATION    0x07u

/**
 * @format 12B111          Stream is opened but not started.
 * @param subevent_code 
 * @param a2dp_cid
 * @param bd_addr
 * @param local_seid
 * @param remote_seid
 * @param status
 */
#define A2DP_SUBEVENT_STREAM_ESTABLISHED                           0x08u

/**
 * @format 121            If ENABLE_AVDTP_ACCEPTOR_EXPLICIT_START_STREAM_CONFIRMATION, user must explicitly accept stream start.
 * @param subevent_code
 * @param a2dp_cid
 * @param local_seid
 */
#define A2DP_SUBEVENT_START_STREAM_REQUESTED                       0x09u

/**
 * @format 121            Indicates that media transfer is started.
 * @param subevent_code
 * @param a2dp_cid
 * @param local_seid
 */
#define A2DP_SUBEVENT_STREAM_STARTED                               0x0Au

/**
 * @format 121           Stream is paused.
 * @param subevent_code
 * @param a2dp_cid
 * @param local_seid
 */
#define A2DP_SUBEVENT_STREAM_SUSPENDED                              0x0Bu

/**
 * @format 121           Stream is stopped or aborted.
 * @param subevent_code
 * @param a2dp_cid
 * @param local_seid
 */
#define A2DP_SUBEVENT_STREAM_STOPPED                                0x0Cu

/**
 * @format 121            Stream is released.
 * @param subevent_code
 * @param a2dp_cid
 * @param local_seid
 */
#define A2DP_SUBEVENT_STREAM_RELEASED                               0x0Du

/**
 * @format 1211
 * @param subevent_code
 * @param a2dp_cid
 * @param local_seid
 * @param signal_identifier
 */
#define A2DP_SUBEVENT_COMMAND_ACCEPTED                              0x0Eu

/**
 * @format 12111
 * @param subevent_code
 * @param a2dp_cid
 * @param local_seid
 * @param is_initiator
 * @param signal_identifier
 */
#define A2DP_SUBEVENT_COMMAND_REJECTED                              0x0Fu

/**
 * @format 12B21
 * @param subevent_code
 * @param a2dp_cid
 * @param bd_addr
 * @param con_handle
 * @param status 0 == OK
 */
#define A2DP_SUBEVENT_SIGNALING_CONNECTION_ESTABLISHED              0x10u

/**
 * @format 12            Signaling channel is released.
 * @param subevent_code
 * @param a2dp_cid
 */
#define A2DP_SUBEVENT_SIGNALING_CONNECTION_RELEASED                  0x11u

/**
 * @format 1211          Stream was reconfigured
 * @param subevent_code
 * @param a2dp_cid
 * @param local_seid
 * @param status
 */
#define A2DP_SUBEVENT_STREAM_RECONFIGURED                            0x12u

/**
 * @format 12111111111
 * @param subevent_code
 * @param a2dp_cid
 * @param remote_seid
 * @param media_type
 * @param sampling_frequency_bitmap
 * @param channel_mode_bitmap
 * @param block_length_bitmap
 * @param subbands_bitmap
 * @param allocation_method_bitmap
 * @param min_bitpool_value
 * @param max_bitpool_value
 */
#define A2DP_SUBEVENT_SIGNALING_MEDIA_CODEC_SBC_CAPABILITY          0x13u

/**
 * @format 12111111112
 * @param subevent_code
 * @param a2dp_cid
 * @param remote_seid
 * @param media_type
 * @param layer_bitmap
 * @param crc
 * @param channel_mode_bitmap
 * @param media_payload_format
 * @param sampling_frequency_bitmap
 * @param vbr
 * @param bit_rate_index_bitmap
 */
#define A2DP_SUBEVENT_SIGNALING_MEDIA_CODEC_MPEG_AUDIO_CAPABILITY   0x14u

/**
 * @format 1211121311
 * @param subevent_code
 * @param a2dp_cid
 * @param remote_seid
 * @param media_type
 * @param object_type_bitmap
 * @param sampling_frequency_bitmap
 * @param channels_bitmap
 * @param bit_rate
 * @param vbr
 * @param drc
 */
#define A2DP_SUBEVENT_SIGNALING_MEDIA_CODEC_MPEG_AAC_CAPABILITY     0x15u

/**
 * @format 1211111132
 * @param subevent_code
 * @param a2dp_cid
 * @param remote_seid
 * @param media_type
 * @param version
 * @param channel_mode_bitmap
 * @param sampling_frequency_bitmap
 * @param vbr
 * @param bit_rate_index_bitmap
 * @param maximum_sul
 */
#define A2DP_SUBEVENT_SIGNALING_MEDIA_CODEC_ATRAC_CAPABILITY        0x16u

/**
 * @format 121114113
 * @param subevent_code
 * @param a2dp_cid
 * @param remote_seid
 * @param media_type
 * @param object_type
 * @param sampling_frequency_bitmap
 * @param channels_bitmap
 * @param vbr
 * @param bit_rate_index_bitmap
 */
#define A2DP_SUBEVENT_SIGNALING_MEDIA_CODEC_MPEG_D_USAC_CAPABILITY    0x17u

/**
 * @format 12112LV
 * @param subevent_code
 * @param a2dp_cid
 * @param remote_seid
 * @param media_type
 * @param media_codec_type
 * @param media_codec_information_len
 * @param media_codec_information
 */
#define A2DP_SUBEVENT_SIGNALING_MEDIA_CODEC_OTHER_CAPABILITY        0x18u

/**
 * @format 121
 * @param subevent_code
 * @param a2dp_cid
 * @param remote_seid
 */
#define A2DP_SUBEVENT_SIGNALING_DELAY_REPORTING_CAPABILITY           0x19u


/**
 * @format 1212
 * @param subevent_code
 * @param a2dp_cid
 * @param local_seid
 * @param delay_100us
 */
#define A2DP_SUBEVENT_SIGNALING_DELAY_REPORT                         0x1Au

/**
 * @format 121
 * @param subevent_code
 * @param a2dp_cid
 * @param remote_seid
 */
#define A2DP_SUBEVENT_SIGNALING_CAPABILITIES_DONE                    0x1Bu

/**
 * @format 12
 * @param subevent_code
 * @param a2dp_cid
 */
#define A2DP_SUBEVENT_SIGNALING_CAPABILITIES_COMPLETE                0x1Cu


/** AVRCP Subevent */

/**
 * @format 1211
 * @param subevent_code
 * @param avrcp_cid
 * @param command_type
 * @param play_status
 */
#define AVRCP_SUBEVENT_NOTIFICATION_PLAYBACK_STATUS_CHANGED                         0x01u

/**
 * @format 121D
 * @param subevent_code
 * @param avrcp_cid
 * @param command_type
 * @param identifier
 */
#define AVRCP_SUBEVENT_NOTIFICATION_TRACK_CHANGED                                   0x02u

/**
 * @format 121
 * @param subevent_code
 * @param avrcp_cid
 * @param command_type
 */
#define AVRCP_SUBEVENT_NOTIFICATION_EVENT_TRACK_REACHED_END                         0x03u

/**
 * @format 121
 * @param subevent_code
 * @param avrcp_cid
 * @param command_type
 */
#define AVRCP_SUBEVENT_NOTIFICATION_EVENT_TRACK_REACHED_START                       0x04u              

/**
 * @format 1214
 * @param subevent_code
 * @param avrcp_cid
 * @param command_type
 * @param playback_position  If no track currently selected, then return 0xFFuFFFFFF in the INTERIM response.
 */
#define AVRCP_SUBEVENT_NOTIFICATION_EVENT_PLAYBACK_POS_CHANGED                      0x05u

/**
 * @format 1211
 * @param subevent_code
 * @param avrcp_cid
 * @param command_type
 * @param battery_status  see avrcp_battery_status_t
 */
#define AVRCP_SUBEVENT_NOTIFICATION_EVENT_BATT_STATUS_CHANGED                       0x06u

/**
 * @format 1211
 * @param subevent_code
 * @param avrcp_cid
 * @param command_type
 * @param system_status  see avrcp_system_status_t
 */
#define AVRCP_SUBEVENT_NOTIFICATION_EVENT_SYSTEM_STATUS_CHANGED                     0x07u

/**
 * @format 12111
 * @param subevent_code
 * @param avrcp_cid
 * @param command_type
 * @param attribute_id  see avrcp_player_application_setting_attribute_id_t
 * @param value_id  see avrcp_shuffle_mode_t, avrcp_repeat_mode_t
 */
#define AVRCP_SUBEVENT_NOTIFICATION_EVENT_PLAYER_APPLICATION_SETTING_CHANGED        0x08u

/**
 * @format 121
 * @param subevent_code
 * @param avrcp_cid
 * @param command_type
 */
#define AVRCP_SUBEVENT_NOTIFICATION_NOW_PLAYING_CONTENT_CHANGED                     0x09u

/**
 * @format 121
 * @param subevent_code
 * @param avrcp_cid
 * @param command_type
 */
#define AVRCP_SUBEVENT_NOTIFICATION_AVAILABLE_PLAYERS_CHANGED                       0x0Au

/**
 * @format 12122
 * @param subevent_code
 * @param avrcp_cid
 * @param command_type
 * @param player_id
 * @param uid_counter
 */
#define AVRCP_SUBEVENT_NOTIFICATION_ADDRESSED_PLAYER_CHANGED                        0x0Bu

/**
 * @format 1212
 * @param subevent_code
 * @param avrcp_cid
 * @param command_type
 * @param uid_counter of the currently browsed player
 */
#define AVRCP_SUBEVENT_NOTIFICATION_EVENT_UIDS_CHANGED                              0x0Cu

/**
 * @format 1211
 * @param subevent_code
 * @param avrcp_cid
 * @param command_type
 * @param absolute_volume
 */
#define AVRCP_SUBEVENT_NOTIFICATION_VOLUME_CHANGED                                  0x0Du
         

/**
 * @format 1211
 * @param subevent_code
 * @param avrcp_cid
 * @param command_type
 * @param absolute_volume
 */
#define AVRCP_SUBEVENT_SET_ABSOLUTE_VOLUME_RESPONSE                      0x10u

/**
 * @format 12111
 * @param subevent_code
 * @param avrcp_cid
 * @param status
 * @param enabled      1 enabled, 0 disabled
 * @param event_id
 */
#define AVRCP_SUBEVENT_NOTIFICATION_STATE                               0x11u

/**
 * @format 112B2
 * @param subevent_code
 * @param status 0 == OK
 * @param avrcp_cid
 * @param bd_addr
 * @param con_handle
 */
#define AVRCP_SUBEVENT_CONNECTION_ESTABLISHED                           0x12u

/**
 * @format 12
 * @param subevent_code
 * @param avrcp_cid
 */
#define AVRCP_SUBEVENT_CONNECTION_RELEASED                              0x13u

/**
 * @format 12111
 * @param subevent_code
 * @param avrcp_cid
 * @param command_type
 * @param repeat_mode
 * @param shuffle_mode
 */
#define AVRCP_SUBEVENT_SHUFFLE_AND_REPEAT_MODE                          0x14u

/**
 * @format 121441
 * @param subevent_code
 * @param avrcp_cid
 * @param command_type
 * @param song_length
 * @param song_position
 * @param play_status
 */
 #define AVRCP_SUBEVENT_PLAY_STATUS                                     0x15u

/**
 * @format 1211
 * @param subevent_code
 * @param avrcp_cid
 * @param command_type
 * @param operation_id
 */
#define AVRCP_SUBEVENT_OPERATION_START                                    0x16u

/**
 * @format 1211111
 * @param subevent_code
 * @param avrcp_cid
 * @param command_type
 * @param command_opcode
 * @param pdu_id
 * @param operation_id
 * @param status
 */
#define AVRCP_SUBEVENT_OPERATION_COMPLETE                                 0x17u

/**
 * @format 121
 * @param subevent_code
 * @param avrcp_cid
 * @param command_type
 */
#define AVRCP_SUBEVENT_PLAYER_APPLICATION_VALUE_RESPONSE                   0x18u

/**
 * @format 12
 * @param subevent_code
 * @param avrcp_cid
 */
#define AVRCP_SUBEVENT_PLAY_STATUS_QUERY                                    0x19u

/**
 * @format 1211JV
 * @param subevent_code
 * @param avrcp_cid
 * @param operation_id
 * @param button_pressed
 * @param operands_length
 * @param operand
 */
#define AVRCP_SUBEVENT_OPERATION                                            0x1Au 

/**
 * @format 1211
 * @param subevent_code
 * @param avrcp_cid
 * @param command_type
 * @param track
 */
#define AVRCP_SUBEVENT_NOW_PLAYING_TRACK_INFO                               0x1Bu

/**
 * @format 1211
 * @param subevent_code
 * @param avrcp_cid
 * @param command_type
 * @param total_tracks
 */
#define AVRCP_SUBEVENT_NOW_PLAYING_TOTAL_TRACKS_INFO                        0x1Cu

/**
 * @format 1214
 * @param subevent_code
 * @param avrcp_cid
 * @param command_type
 * @param song_length in ms
 */
#define AVRCP_SUBEVENT_NOW_PLAYING_SONG_LENGTH_MS_INFO                      0x1Du

/**
 * @format 121JV
 * @param subevent_code
 * @param avrcp_cid
 * @param command_type
 * @param value_len
 * @param value
 */
#define AVRCP_SUBEVENT_NOW_PLAYING_TITLE_INFO                                 0x1Eu

 /*
 * @format 121JV
 * @param subevent_code
 * @param avrcp_cid
 * @param command_type
 * @param value_len
 * @param value
 */
#define AVRCP_SUBEVENT_NOW_PLAYING_ARTIST_INFO                                0x1Fu

 /*
 * @format 121JV
 * @param subevent_code
 * @param avrcp_cid
 * @param command_type
 * @param value_len
 * @param value
 */
#define AVRCP_SUBEVENT_NOW_PLAYING_ALBUM_INFO                                 0x20u

 /*
 * @format 121JV
 * @param subevent_code
 * @param avrcp_cid
 * @param command_type
 * @param value_len
 * @param value
 */
#define AVRCP_SUBEVENT_NOW_PLAYING_GENRE_INFO                                 0x21u

/*
* @format 121JV
* @param subevent_code
* @param avrcp_cid
* @param command_type
* @param value_len
* @param value
*/
#define AVRCP_SUBEVENT_NOW_PLAYING_COVER_ART_INFO                             0x22u

/*
 * @format 1211
 * @param subevent_code
 * @param avrcp_cid
 * @param command_type
 * @param status
 */
#define AVRCP_SUBEVENT_NOW_PLAYING_INFO_DONE                                  0x23u

/**
 * @format 1214
 * @param subevent_code
 * @param avrcp_cid
 * @param command_type
 * @param playback_position_ms
 */
#define AVRCP_SUBEVENT_NOTIFICATION_PLAYBACK_POS_CHANGED                      0x24u

/*
 * @format 12111
 * @param subevent_code
 * @param avrcp_cid
 * @param command_type
 * @param status
 * @param event_id
 */
#define AVRCP_SUBEVENT_GET_CAPABILITY_EVENT_ID                                0x25u
/*
 * @format 1211
 * @param subevent_code
 * @param avrcp_cid
 * @param command_type
 * @param status
 */
#define AVRCP_SUBEVENT_GET_CAPABILITY_EVENT_ID_DONE                           0x26u

/*
 * @format 12113
 * @param subevent_code
 * @param avrcp_cid
 * @param command_type
 * @param status
 * @param company_id
 */
#define AVRCP_SUBEVENT_GET_CAPABILITY_COMPANY_ID                              0x27u
/*
 * @format 1211
 * @param subevent_code
 * @param avrcp_cid
 * @param command_type
 * @param status
 */
#define AVRCP_SUBEVENT_GET_CAPABILITY_COMPANY_ID_DONE                         0x28u

/**
 * @format 1211LV
 * @param subevent_code
 * @param avrcp_cid
 * @param command_type
 * @param pdu_id
 * @param params_len
 * @param params
*/
#define AVRCP_SUBEVENT_CUSTOM_COMMAND_RESPONSE                               0x29u


/**
 * @format 1B2
 * @param subevent_code
 * @param bd_addr
 * @param browsing_cid
 */
#define AVRCP_SUBEVENT_INCOMING_BROWSING_CONNECTION                          0x30u

/**
 * @format 11B2
 * @param subevent_code
 * @param status 0 == OK
 * @param bd_addr
 * @param browsing_cid
 */
#define AVRCP_SUBEVENT_BROWSING_CONNECTION_ESTABLISHED                        0x31u

/**
 * @format 12
 * @param subevent_code
 * @param browsing_cid
 */
#define AVRCP_SUBEVENT_BROWSING_CONNECTION_RELEASED                           0x32u

/**
 * @format 12211
 * @param subevent_code
 * @param browsing_cid
 * @param uid_counter
 * @param browsing_status
 * @param bluetooth_status
 */
#define AVRCP_SUBEVENT_BROWSING_DONE                                          0x33u

/**
 * @format 121444
 * @param subevent_code
 * @param browsing_cid
 * @param scope
 * @param start_item
 * @param end_item
 * @param attr_bitmap
 */
#define AVRCP_SUBEVENT_BROWSING_GET_FOLDER_ITEMS                              0x34u

/**
 * @format 121
 * @param subevent_code
 * @param browsing_cid
 * @param scope
 */
#define AVRCP_SUBEVENT_BROWSING_GET_TOTAL_NUM_ITEMS                           0x35u

/**
 * @format 122
 * @param subevent_code
 * @param browsing_cid
 * @param player_id
 */
#define AVRCP_SUBEVENT_BROWSING_SET_BROWSED_PLAYER                            0x36u

/**
 * @format 11B22
 * @param subevent_code
 * @param status 0 == OK
 * @param bd_addr
 * @param avrcp_cid
 * @param cover_art_cid
 */
#define AVRCP_SUBEVENT_COVER_ART_CONNECTION_ESTABLISHED                       0x37u

/**
 * @format 121
 * @param subevent_code
 * @param cover_art_cid
 * @param status
 */
#define AVRCP_SUBEVENT_COVER_ART_OPERATION_COMPLETE                           0x38u

/**
 * @format 12
 * @param subevent_code
 * @param cover_art_cid
 */
#define AVRCP_SUBEVENT_COVER_ART_CONNECTION_RELEASED                          0x39u

/**
 * @format 1221D
 * @param subevent_code
 * @param browsing_cid
 * @param uid_counter
 * @param direction
 * @param folder_id
 */
#define AVRCP_SUBEVENT_BROWSING_CHANGE_PATH                                   0x40u

/**
 * @format 1221DJV
 * @param subevent_code
 * @param browsing_cid
 * @param uid_counter
 * @param scope
 * @param item_id
 * @param attributes_len
 * @param attributes
 */
#define AVRCP_SUBEVENT_BROWSING_GET_ITEM_ATTRIBUTES                                   0x41u

/**
 * @format 122JV
 * @param subevent_code
 * @param browsing_cid
 * @param characterset
 * @param value_length
 * @param value
 */

#define AVRCP_SUBEVENT_BROWSING_SEARCH                                                 0x42u

/**
 * @format 1221D
 * @param subevent_code
 * @param avrcp_cid
 * @param uid_counter
 * @param scope
 * @param item_id
 */
#define AVRCP_SUBEVENT_PLAY_ITEM                                                       0x43u

/**
 * @format 1221D
 * @param subevent_code
 * @param avrcp_cid
 * @param uid_counter
 * @param scope
 * @param item_id
 */
#define AVRCP_SUBEVENT_ADD_TO_NOW_PLAYING                                              0x44u

/**
 * @format 12JV
 * @param subevent_code
 * @param avrcp_cid
 * @param num_attributes
 * @param attributes_ids
 */
#define AVRCP_SUBEVENT_PLAYER_APPLICATION_SETTING_ATTRIBUTES_LIST                       0x45u

/**
 * @format 121JV
 * @param subevent_code
 * @param avrcp_cid
 * @param attribute_id
 * @param num_values
 * @param values_ids
 */
#define AVRCP_SUBEVENT_PLAYER_APPLICATION_SETTING_VALUES_LIST                           0x46u

/**
 * @format 121112JV
 * @param subevent_code
 * @param avrcp_cid
 * @param num_attributes
 * @param attribute_index
 * @param attribute_id
 * @param character_set_id
 * @param attribute_name_len
 * @param attribute_name
 */
#define AVRCP_SUBEVENT_PLAYER_APPLICATION_SETTING_ATTRIBUTES_NAMES_LIST                 0x47u

/**
 * @format 1211112JV
 * @param subevent_code
 * @param avrcp_cid
 * @param attribute_id
 * @param num_values
 * @param value_index
 * @param value_id
 * @param character_set_id
 * @param value_name_len
 * @param value_name
 */
#define AVRCP_SUBEVENT_PLAYER_APPLICATION_SETTING_VALUES_NAMES_LIST                     0x48u

/**
 * @format 12BH
 * @param subevent_code
 * @param goep_cid
 * @param address
 * @param handle
 */
#define GOEP_SUBEVENT_INCOMING_CONNECTION                                  0x01u

/**
 * @format 121BH1
 * @param subevent_code
 * @param goep_cid
 * @param status
 * @param bd_addr
 * @param con_handle
 * @param incoming
 */
#define GOEP_SUBEVENT_CONNECTION_OPENED                                    0x02u

/**
 * @format 12
 * @param subevent_code
 * @param goep_cid
*/
#define GOEP_SUBEVENT_CONNECTION_CLOSED                                    0x03u

/**
 * @format 12
 * @param subevent_code
 * @param goep_cid
*/
#define GOEP_SUBEVENT_CAN_SEND_NOW                                         0x04u

/**
 * @format 121BH1
 * @param subevent_code
 * @param pbap_cid
 * @param status
 * @param bd_addr
 * @param con_handle
 * @param incoming
 */
#define PBAP_SUBEVENT_CONNECTION_OPENED                                    0x01u

/**
 * @format 12
 * @param subevent_code
 * @param goep_cid
*/
#define PBAP_SUBEVENT_CONNECTION_CLOSED                                    0x02u

/**
 * @format 121
 * @param subevent_code
 * @param goep_cid
 * @param status
 */
#define PBAP_SUBEVENT_OPERATION_COMPLETED                                  0x03u

/**
 * @format 1212
 * @param subevent_code
 * @param goep_cid
 * @param status
 * @param phonebook_size
 */
#define PBAP_SUBEVENT_PHONEBOOK_SIZE                                       0x04u

/**
 * @format 1211
 * @param subevent_code
 * @param goep_cid
 * @param user_id_required
 * @param full_access 
 */
#define PBAP_SUBEVENT_AUTHENTICATION_REQUEST                               0x05u

/**
 * @format 12JVJV
 * @param subevent_code
 * @param goep_cid
 * @param name_len
 * @param name 
 * @param handle_len
 * @param handle 
 */
#define PBAP_SUBEVENT_CARD_RESULT                                          0x06u

/**
 * @format 121
 * @param subevent_code
 * @param goep_cid
 * @param phonebook
 */
#define PBAP_SUBEVENT_RESET_MISSED_CALLS                                   0x0Au

/**
 * @format 12411
 * @param subevent_code
 * @param goep_cid
 * @param vcard_selector
 * @param vcard_selector_operator
 * @param phonebook
 */
#define PBAP_SUBEVENT_QUERY_PHONEBOOK_SIZE                                 0x0Bu

/**
 * @format 1244122411
 * @param subevent_code
 * @param goep_cid
 * @param continuation - value provided by caller of pbap_server_send_pull_response
 * @param property_selector
 * @param format
 * @param max_list_count 0xffff for unlimited
 * @param list_start_offset
 * @param vcard_selector
 * @param vcard_selector_operator
 * @param phonebook
 */
#define PBAP_SUBEVENT_PULL_PHONEBOOK                                      0x0Cu

/**
 * @format 124122411JV1
 * @param subevent_code
 * @param goep_cid
 * @param continuation - value provided by caller of pbap_server_send_pull_response
 * @param order
 * @param max_list_count 0xffff for unlimited
 * @param list_start_offset
 * @param vcard_selector
 * @param vcard_selector_operator
 * @param search_property
 * @param search_value_len
 * @param search_value
 * @param phonebook
 */
#define PBAP_SUBEVENT_PULL_VCARD_LISTING                                   0x0Du

/**
 * @format 124411T
 * @param subevent_code
 * @param goep_cid
 * @param continuation - value provided by caller of pbap_server_send_pull_response
 * @param property_selector
 * @param format
 * @param phonebook
 * @param name
 */
#define PBAP_SUBEVENT_PULL_VCARD_ENTRY                                     0x0Eu


// OPP Meta Event Group

/**
 * @format 121BH1
 * @param subevent_code
 * @param opp_cid
 * @param status
 * @param bd_addr
 * @param con_handle
 * @param incoming
 */
#define OPP_SUBEVENT_CONNECTION_OPENED                                     0x01u

/**
 * @format 12
 * @param subevent_code
 * @param opp_cid
*/
#define OPP_SUBEVENT_CONNECTION_CLOSED                                     0x02u

/**
 * @format 1242
 * @param subevent_code
 * @param opp_cid
 * @param position
 * @param buffer_size
 */
#define OPP_SUBEVENT_PUSH_OBJECT_DATA                                      0x03u

/**
 * @format 124JVJV
 * @param subevent_code
 * @param opp_cid
 * @param object_size
 * @param name_len
 * @param name
 * @param type_len
 * @param type
 */
#define OPP_SUBEVENT_PUSH_OBJECT                                           0x04u

/**
 * @format 1242
 * @param subevent_code
 * @param opp_cid
 * @param position
 * @param buffer_size
 */
#define OPP_SUBEVENT_PULL_DEFAULT_OBJECT                                   0x05u

/**
 * @format 121
 * @param subevent_code
 * @param opp_cid
 * @param status
 */
#define OPP_SUBEVENT_OPERATION_COMPLETED                                   0x06u


// HID Meta Event Group

/**
 * @format 12BH1
 * @param subevent_code
 * @param hid_cid
 * @param address
 * @param handle
 * @param status
 */
#define HID_SUBEVENT_INCOMING_CONNECTION                                   0x01u

/**
 * @format 121BH1
 * @param subevent_code
 * @param hid_cid
 * @param status
 * @param bd_addr
 * @param con_handle
 * @param incoming
 */
#define HID_SUBEVENT_CONNECTION_OPENED                                     0x02u

/**
 * @format 12
 * @param subevent_code
 * @param hid_cid
*/
#define HID_SUBEVENT_CONNECTION_CLOSED                                     0x03u

/**
 * @format 12
 * @param subevent_code
 * @param hid_cid
*/
#define HID_SUBEVENT_CAN_SEND_NOW                                          0x04u

/**
 * @format 12
 * @param subevent_code
 * @param hid_cid
*/
#define HID_SUBEVENT_SUSPEND                                               0x05u

/**
 * @format 12
 * @param subevent_code
 * @param hid_cid
*/
#define HID_SUBEVENT_EXIT_SUSPEND                                          0x06u

/**
 * @format 12
 * @param subevent_code
 * @param hid_cid
*/
#define HID_SUBEVENT_VIRTUAL_CABLE_UNPLUG                                  0x07u

/** 
 * @format 121LV
 * @param subevent_code
 * @param hid_cid
 * @param handshake_status
 * @param report_len
 * @param report
*/
#define HID_SUBEVENT_GET_REPORT_RESPONSE                                   0x08u

/** 
 * @format 121
 * @param subevent_code
 * @param hid_cid
 * @param handshake_status
*/
#define HID_SUBEVENT_SET_REPORT_RESPONSE                                   0x09u

/** 
 * @format 1211
 * @param subevent_code
 * @param hid_cid
 * @param handshake_status
 * @param protocol_mode
*/
#define HID_SUBEVENT_GET_PROTOCOL_RESPONSE                                 0x0Au

/** 
 * @format 1211
 * @param subevent_code
 * @param hid_cid
 * @param handshake_status
 * @param protocol_mode
*/
#define HID_SUBEVENT_SET_PROTOCOL_RESPONSE                                 0x0Bu

/** 
 * @format 12LV
 * @param subevent_code
 * @param hid_cid
 * @param report_len
 * @param report
*/
#define HID_SUBEVENT_REPORT                                                0x0Cu

/**
 * @format 121
 * @param subevent_code
 * @param hid_cid
 * @param status
 */
#define HID_SUBEVENT_DESCRIPTOR_AVAILABLE                                  0x0Du

/**
 * @format 1222
 * @param subevent_code
 * @param hid_cid
 * @param host_max_latency
 * @param host_min_timeout
 */
#define HID_SUBEVENT_SNIFF_SUBRATING_PARAMS                                0x0Eu

// HIDS Meta Event Group

/**
 * @format 12
 * @param subevent_code
 * @param con_handle
*/
#define HIDS_SUBEVENT_CAN_SEND_NOW                                          0x01u

/**
 * @format 121
 * @param subevent_code
 * @param con_handle
 * @param protocol_mode
*/
#define HIDS_SUBEVENT_PROTOCOL_MODE                                         0x02u

/**
 * @format 121
 * @param subevent_code
 * @param con_handle
 * @param enable
*/
#define HIDS_SUBEVENT_BOOT_MOUSE_INPUT_REPORT_ENABLE                        0x03u

/**
 * @format 121
 * @param subevent_code
 * @param con_handle
 * @param enable
*/
#define HIDS_SUBEVENT_BOOT_KEYBOARD_INPUT_REPORT_ENABLE                     0x04u

/**
 * @format 1211
 * @param subevent_code
 * @param con_handle
 * @param report_id
 * @param enable
*/
#define HIDS_SUBEVENT_INPUT_REPORT_ENABLE                                   0x05u

/**
 * @format 1211
 * @param subevent_code
 * @param con_handle
 * @param report_id
 * @param enable
*/
#define HIDS_SUBEVENT_OUTPUT_REPORT_ENABLE                                  0x06u

/**
 * @format 1211
 * @param subevent_code
 * @param con_handle
 * @param report_id
 * @param enable
*/
#define HIDS_SUBEVENT_FEATURE_REPORT_ENABLE                                 0x07u

/**
 * @format 12
 * @param subevent_code
 * @param con_handle
*/
#define HIDS_SUBEVENT_SUSPEND                                               0x08u

/**
 * @format 12
 * @param subevent_code
 * @param con_handle
*/
#define HIDS_SUBEVENT_EXIT_SUSPEND                                          0x09u

/**
 * @format 1211JV
 * @param subevent_code
 * @param con_handle
 * @param report_id
 * @param report_type
 * @param report_length
 * @param report_data
*/
#define HIDS_SUBEVENT_SET_REPORT                                            0x0au

/**
 * @format 1211
 * @param subevent_code
 * @param con_handle
 * @param measurement_type 0 - force magnitude, 1 - torque magnitude, see cycling_power_sensor_measurement_context_t
 * @param is_enhanced
*/
#define GATTSERVICE_SUBEVENT_CYCLING_POWER_START_CALIBRATION               0x01u

/**
 * @format 12
 * @param subevent_code
 * @param con_handle
*/
#define GATTSERVICE_SUBEVENT_CYCLING_POWER_BROADCAST_START                 0x02u

/**
 * @format 12
 * @param subevent_code
 * @param con_handle
*/
#define GATTSERVICE_SUBEVENT_CYCLING_POWER_BROADCAST_STOP                  0x03u

/**
 * @format 12111
 * @param subevent_code
 * @param bas_cid
 * @param status
 * @param num_instances
 * @param poll_bitmap
*/
#define GATTSERVICE_SUBEVENT_BATTERY_SERVICE_CONNECTED                     0x04u

/**
 * @format 12111
 * @param subevent_code
 * @param bas_cid
 * @param service_index
 * @param att_status  see ATT errors in bluetooth.h
 * @param level
*/
#define GATTSERVICE_SUBEVENT_BATTERY_SERVICE_LEVEL                         0x05u

/**
 * @format 12
 * @param subevent_code
 * @param service_id
*/
#define GATTSERVICE_SUBEVENT_BATTERY_SERVICE_LEVEL_BROADCAST_START           0x06u

/**
 * @format 12
 * @param subevent_code
 * @param service_id
*/
#define GATTSERVICE_SUBEVENT_BATTERY_SERVICE_LEVEL_BROADCAST_STOP            0x07u

/**
 * @format 1H1
 * @param subevent_code
 * @param con_handle
 * @param att_status
 */
#define GATTSERVICE_SUBEVENT_DEVICE_INFORMATION_DONE                       0x08u

/**
 * @format 1H1T
 * @param subevent_code
 * @param con_handle
 * @param att_status
 * @param value
 */
#define GATTSERVICE_SUBEVENT_DEVICE_INFORMATION_MANUFACTURER_NAME          0x09u

/**
 * @format 1H1T
 * @param subevent_code
 * @param con_handle
 * @param att_status
 * @param value
 */
#define GATTSERVICE_SUBEVENT_DEVICE_INFORMATION_MODEL_NUMBER               0x0Au

/**
 * @format 1H1T
 * @param subevent_code
 * @param con_handle
 * @param att_status
 * @param value
 */
#define GATTSERVICE_SUBEVENT_DEVICE_INFORMATION_SERIAL_NUMBER              0x0Bu

/**
 * @format 1H1T
 * @param subevent_code
 * @param con_handle
 * @param att_status
 * @param value
 */
#define GATTSERVICE_SUBEVENT_DEVICE_INFORMATION_HARDWARE_REVISION          0x0Cu

/**
 * @format 1H1T
 * @param subevent_code
 * @param con_handle
 * @param att_status
 * @param value
 */
#define GATTSERVICE_SUBEVENT_DEVICE_INFORMATION_FIRMWARE_REVISION          0x0Du

/**
 * @format 1H1T
 * @param subevent_code
 * @param con_handle
 * @param att_status
 * @param value
 */
#define GATTSERVICE_SUBEVENT_DEVICE_INFORMATION_SOFTWARE_REVISION          0x0Eu

/**
 * @format 1H1413
 * @param subevent_code
 * @param con_handle
 * @param att_status
 * @param manufacturer_id_low
 * @param manufacturer_id_high
 * @param organizationally_unique_id
 */
#define GATTSERVICE_SUBEVENT_DEVICE_INFORMATION_SYSTEM_ID                  0x0Fu

/**
 * @format 1H122
 * @param subevent_code
 * @param con_handle
 * @param att_status
 * @param value_a
 * @param value_b
 */
#define GATTSERVICE_SUBEVENT_DEVICE_INFORMATION_IEEE_REGULATORY_CERTIFICATION     0x10u

/**
 * @format 1H11222
 * @param subevent_code
 * @param con_handle
 * @param att_status
 * @param vendor_source_id
 * @param vendor_id
 * @param product_id
 * @param product_version
 */
#define GATTSERVICE_SUBEVENT_DEVICE_INFORMATION_PNP_ID                    0x11u

/**
 * @format 1H1TTTT
 * @param subevent_code
 * @param con_handle
 * @param att_status
 * @param label
 * @param device_id
 * @param issuer
 * @param authority
 */
#define GATTSERVICE_SUBEVENT_DEVICE_INFORMATION_UDI_FOR_MEDICAL_DEVICES   0x12u

/**
 * @format 1H1
 * @param subevent_code
 * @param con_handle
 * @param status
 */
#define GATTSERVICE_SUBEVENT_SCAN_PARAMETERS_SERVICE_CONNECTED            0x13u

/**
 * @format 1H
 * @param subevent_code
 * @param con_handle
 */
#define GATTSERVICE_SUBEVENT_SCAN_PARAMETERS_SERVICE_DISCONNECTED         0x14u

/**
 * @format 1H
 * @param subevent_code
 * @param con_handle
 */
#define GATTSERVICE_SUBEVENT_SPP_SERVICE_CONNECTED                        0x15u

/**
 * @format 1H
 * @param subevent_code
 * @param con_handle
 */
#define GATTSERVICE_SUBEVENT_SPP_SERVICE_DISCONNECTED                     0x16u

/**
 * @format 12111
 * @param subevent_code
 * @param hids_cid
 * @param status
 * @param protocol_mode
 * @param num_instances
 */
#define GATTSERVICE_SUBEVENT_HID_SERVICE_CONNECTED                        0x17u

/**
 * @format 12
 * @param subevent_code
 * @param hids_cid
 */
#define GATTSERVICE_SUBEVENT_HID_SERVICE_DISCONNECTED                     0x18u

/**
 * @format 1211LV
 * @param subevent_code
 * @param hids_cid
 * @param service_index
 * @param report_id
 * @param report_len
 * @param report
 */
#define GATTSERVICE_SUBEVENT_HID_REPORT                                   0x19u

/**
 * @format 1212111
 * @param subevent_code
 * @param hids_cid
 * @param service_index
 * @param base_usb_hid_version      Version number of base USB HID Specification implemented by HID Device
 * @param country_code              Country HID Device hardware is localized for (not localized: 0x00)
 * @param remote_wake               Indicates whether HID Device is capable of sending a wake-signal to a HID Host
 * @param normally_connectable      Indicates whether HID Device will be advertising when bonded but not connected.
 */
#define GATTSERVICE_SUBEVENT_HID_INFORMATION                              0x1Au

/**
 * @format 1211
 * @param subevent_code
 * @param hids_cid
 * @param service_index
 * @param protocol_mode    see hid_protocol_mode_t in btstack_hid.h
 */
#define GATTSERVICE_SUBEVENT_HID_PROTOCOL_MODE                            0x1Bu

/**
 * @format 121
 * @param subevent_code
 * @param hids_cid
 * @param configuration
 */
#define GATTSERVICE_SUBEVENT_HID_SERVICE_REPORTS_NOTIFICATION             0x1Cu

/**
 * @format 1211
 * @param subevent_code
 * @param hids_cid
 * @param service_index
 * @param report_id
 */
#define GATTSERVICE_SUBEVENT_HID_REPORT_WRITTEN                           0x1Du

/**
 * @format 1H22
 * @param subevent_code
 * @param con_handle
 * @param max_scan_interval
 * @param min_scan_window
 */
#define GATTSERVICE_SUBEVENT_SCAN_PARAMETERS_SERVICE_SCAN_INTERVAL_UPDATE 0x1Eu

/**
 * @format 1H22
 * @param subevent_code
 * @param con_handle
 * @param attribute_handle_start
 * @param attribute_handle_end
 */
#define GATTSERVICE_SUBEVENT_GATT_SERVICE_CHANGED                          0x1Fu

/**
 * @format 1HK2
 * @param subevent_code
 * @param con_handle
 * @param database_hash
 * @param database_version valid if != 0
 */
#define GATTSERVICE_SUBEVENT_GATT_DATABASE_HASH                            0x20u

/**
 * @format 1H211
 * @param subevent_code
 * @param con_handle
 * @param cid
 * @param num_included_services
 * @param status
 */
#define GATTSERVICE_SUBEVENT_CLIENT_CONNECTED                              0x21u

/**
 * @format 1H21
 * @param subevent_code
 * @param con_handle
 * @param cid
 * @param status
 */
#define GATTSERVICE_SUBEVENT_CLIENT_DISCONNECTED                           0x22u

/**
 * @format 1H211
 * @param subevent_code
 * @param con_handle
 * @param lls_cid
 * @param num_included_services
 * @param status
 */
#define GATTSERVICE_SUBEVENT_LLS_CLIENT_CONNECTED                          0x23u

/**
 * @format 1H21
 * @param subevent_code
 * @param con_handle
 * @param lls_cid
 * @param status
 */
#define GATTSERVICE_SUBEVENT_LLS_CLIENT_DISCONNECTED                       0x24u

/**
 * @format 1221
 * @param subevent_code
 * @param lls_cid
 * @param characteristic_uuid
 * @param att_status
 */
#define GATTSERVICE_SUBEVENT_LLS_CLIENT_WRITE_DONE                         0x25u

/**
 * @format 12
 * @param subevent_code
 * @param lls_cid
 */
#define GATTSERVICE_SUBEVENT_LLS_CLIENT_START_ALERTING                     0x26u

/**
 * @format 121
 * @param subevent_code
 * @param lls_cid
 * @param timeout
 */
#define GATTSERVICE_SUBEVENT_LLS_CLIENT_STOP_ALERTING                      0x27u

/**
 * @format 1211
 * @param subevent_code
 * @param lls_cid
 * @param status
 * @param value
 */
#define GATTSERVICE_SUBEVENT_LLS_CLIENT_ALERT_LEVEL                        0x28u

/**
 * @format 1H211
 * @param subevent_code
 * @param con_handle
 * @param ias_cid
 * @param num_included_services
 * @param status
*/
#define GATTSERVICE_SUBEVENT_IAS_CLIENT_CONNECTED                          0x29u

/**
 * @format 1H21
 * @param subevent_code
 * @param con_handle
 * @param ias_cid
 * @param status
*/
#define GATTSERVICE_SUBEVENT_IAS_CLIENT_DISCONNECTED                       0x2Au

/**
 * @format 12
 * @param subevent_code
 * @param ias_cid
 */
#define GATTSERVICE_SUBEVENT_IAS_CLIENT_START_ALERTING                     0x2Bu

/**
 * @format 121
 * @param subevent_code
 * @param ias_cid
 * @param timeout
 */
#define GATTSERVICE_SUBEVENT_IAS_CLIENT_STOP_ALERTING                      0x2Cu

/**
 * @format 1H211
 * @param subevent_code
 * @param con_handle
 * @param txps_cid
 * @param num_included_services
 * @param status
*/
#define GATTSERVICE_SUBEVENT_TXPS_CLIENT_CONNECTED                         0x2Du

/**
 * @format 1H21
 * @param subevent_code
 * @param con_handle
 * @param txps_cid
 * @param status
*/
#define GATTSERVICE_SUBEVENT_TXPS_CLIENT_DISCONNECTED                      0x2Eu

/**
 * @format 121
 * @param subevent_code
 * @param txps_cid
 * @param value
 */
#define GATTSERVICE_SUBEVENT_TXPS_CLIENT_TX_POWER_LEVEL                    0x2Fu

/**
 * @format 11
 * @param subevent_code
 * @param alert_level
 */
#define GATTSERVICE_SUBEVENT_LLS_SERVER_START_ALERTING                     0x30u

/**
 * @format 111
 * @param subevent_code
 * @param alert_level
 * @param timeout
 */
#define GATTSERVICE_SUBEVENT_LLS_SERVER_STOP_ALERTING                      0x31u

/**
 * @format 11
 * @param subevent_code
 * @param alert_level
 */
#define GATTSERVICE_SUBEVENT_IAS_SERVER_START_ALERTING                     0x32u

/**
 * @format 111
 * @param subevent_code
 * @param alert_level
 * @param timeout
 */
#define GATTSERVICE_SUBEVENT_IAS_SERVER_STOP_ALERTING                      0x33u


// LE Audio

/**
 * @format 1H1
 * @param subevent_code
 * @param con_handle
 * @param status
*/
#define LEAUDIO_SUBEVENT_BASS_SERVER_CONNECTED                              0x01u

/**
 * @format 1H
 * @param subevent_code
 * @param con_handle
*/
#define LEAUDIO_SUBEVENT_BASS_SERVER_DISCONNECTED                           0x02u

/**
 * @format 1H
 * @param subevent_code
 * @param con_handle
*/
#define LEAUDIO_SUBEVENT_BASS_SERVER_SCAN_STOPPED                         0x03u

/**
 * @format 1H
 * @param subevent_code
 * @param con_handle
*/
#define LEAUDIO_SUBEVENT_BASS_SERVER_SCAN_STARTED                          0x04u

/**
 * @format 1H1K
 * @param subevent_code
 * @param con_handle
 * @param source_id
 * @param broadcast_code
*/
#define LEAUDIO_SUBEVENT_BASS_SERVER_BROADCAST_CODE                         0x05u

/**
 * @format 1H11
 * @param subevent_code
 * @param con_handle
 * @param source_id
 * @param pa_sync
 */
#define LEAUDIO_SUBEVENT_BASS_SERVER_SOURCE_ADDED                            0x06u

/**
 * @format 1H11
 * @param subevent_code
 * @param con_handle
 * @param source_id
 * @param pa_sync
 */
#define LEAUDIO_SUBEVENT_BASS_SERVER_SOURCE_MODIFIED                         0x07u

/**
 * @format 1H11
 * @param subevent_code
 * @param con_handle
 * @param source_id
 * @param pa_sync
 */
#define LEAUDIO_SUBEVENT_BASS_SERVER_SOURCE_DELETED                          0x08u

/**
 * @format 1H21
 * @param subevent_code
 * @param con_handle
 * @param bass_cid
 * @param status
*/
#define LEAUDIO_SUBEVENT_BASS_CLIENT_CONNECTED                                0x09u

/**
 * @format 12
 * @param subevent_code
 * @param bass_cid
*/
#define LEAUDIO_SUBEVENT_BASS_CLIENT_DISCONNECTED                             0x0Au

/**
 * @format 1211
 * @param subevent_code
 * @param bass_cid
 * @param status
 * @param opcode
*/
#define LEAUDIO_SUBEVENT_BASS_CLIENT_SCAN_OPERATION_COMPLETE                   0x0Bu

/**
 * @format 1211B1311K1
 * @param subevent_code
 * @param bass_cid
 * @param source_id
 * @param source_address_type
 * @param source_address
 * @param source_adv_sid
 * @param broadcast_id
 * @param pa_sync_state
 * @param big_encryption
 * @param bad_code
 * @param subgroups_num
*/
#define LEAUDIO_SUBEVENT_BASS_CLIENT_NOTIFY_RECEIVE_STATE_BASE                  0x0Cu

/**
 * @format 1214122JV3JV1JV2JV2JV
 * @param subevent_code
 * @param bass_cid
 * @param source_id
 * @param bis_sync_state
 * @param metadata_mask
 * @param preferred_audio_contexts_mask
 * @param streaming_audio_contexts_mask
 * @param program_info_length
 * @param program_info
 * @param language_code
 * @param ccids_num
 * @param ccids
 * @param parental_rating
 * @param program_info_uri_length
 * @param program_info_uri
 * @param extended_metadata_type
 * @param extended_metadata_value_length
 * @param extended_metadata_value
 * @param vendor_specific_metadata_type
 * @param vendor_specific_metadata_value_length
 * @param vendor_specific_metadata_value
*/
#define LEAUDIO_SUBEVENT_BASS_CLIENT_NOTIFY_RECEIVE_STATE_SUBGROUP                 0x0Du

/**
 * @format 121
 * @param subevent_code
 * @param bass_cid
 * @param source_id
*/
#define LEAUDIO_SUBEVENT_BASS_CLIENT_NOTIFICATION_COMPLETE                         0x0Eu

/**
 * @format 12111
 * @param subevent_code
 * @param bass_cid
 * @param status
 * @param opcode
 * @param source_id
*/
#define LEAUDIO_SUBEVENT_BASS_CLIENT_SOURCE_OPERATION_COMPLETE                     0x0Fu

/**
 * @format 1H1
 * @param subevent_code
 * @param con_handle
 * @param status
*/
#define LEAUDIO_SUBEVENT_ASCS_SERVER_CONNECTED                              0x10u

/**
 * @format 1H
 * @param subevent_code
 * @param con_handle
*/
#define LEAUDIO_SUBEVENT_ASCS_SERVER_DISCONNECTED                           0x11u

/**
 * @format 1H111122111421
 * @param subevent_code
 * @param con_handle
 * @param ase_id
 * @param target_latency
 * @param target_phy
 * @param coding_format
 * @param company_id
 * @param vendor_specific_codec_id
 * @param specific_codec_configuration_mask
 * @param sampling_frequency_index
 * @param frame_duration_index
 * @param audio_channel_allocation_mask
 * @param octets_per_frame 
 * @param frame_blocks_per_sdu 
*/
#define LEAUDIO_SUBEVENT_ASCS_SERVER_CODEC_CONFIGURATION                      0x12u


/**
 * @format 1H1113112123
 * @param subevent_code
 * @param con_handle
 * @param ase_id
 * @param cig_id
 * @param cis_id
 * @param sdu_interval
 * @param framing
 * @param phy
 * @param max_sdu
 * @param retransmission_number
 * @param max_transport_latency
 * @param presentation_delay_us
*/
#define LEAUDIO_SUBEVENT_ASCS_SERVER_QOS_CONFIGURATION                         0x13u

/**
 * @format 1H1122JV3JV1JV2JV2JV
 * @param subevent_code
 * @param con_handle
 * @param ase_id
 * @param metadata_mask
 * @param preferred_audio_contexts_mask
 * @param streaming_audio_contexts_mask
 * @param program_info_length
 * @param program_info
 * @param language_code
 * @param ccids_num
 * @param ccids
 * @param parental_rating
 * @param program_info_uri_length
 * @param program_info_uri
 * @param extended_metadata_type
 * @param extended_metadata_value_length
 * @param extended_metadata_value
 * @param vendor_specific_metadata_type
 * @param vendor_specific_metadata_value_length
 * @param vendor_specific_metadata_value
*/
#define LEAUDIO_SUBEVENT_ASCS_SERVER_METADATA                                    0x14u


// used by server to emit control point operation operation
/**
 * @format 1H1
 * @param subevent_code
 * @param con_handle
 * @param ase_id
*/ 
#define LEAUDIO_SUBEVENT_ASCS_SERVER_START_READY                                 0x15u

/**
 * @format 121122JV3JV1JV2JV2JV
 * @param subevent_code
 * @param con_handle
 * @param ase_id
 * @param metadata_mask
 * @param preferred_audio_contexts_mask
 * @param streaming_audio_contexts_mask
 * @param program_info_length
 * @param program_info
 * @param language_code
 * @param ccids_num
 * @param ccids
 * @param parental_rating
 * @param program_info_uri_length
 * @param program_info_uri
 * @param extended_metadata_type
 * @param extended_metadata_value_length
 * @param extended_metadata_value
 * @param vendor_specific_metadata_type
 * @param vendor_specific_metadata_value_length
 * @param vendor_specific_metadata_value
*/
#define LEAUDIO_SUBEVENT_ASCS_SERVER_ENABLE                                       0x16u

/**
 * @format 1H1
 * @param subevent_code
 * @param con_handle
 * @param ase_id
*/ 
#define LEAUDIO_SUBEVENT_ASCS_SERVER_DISABLE                                      0x17u

/**
 * @format 1H1
 * @param subevent_code
 * @param con_handle
 * @param ase_id
*/ 
#define LEAUDIO_SUBEVENT_ASCS_SERVER_RELEASE                                      0x18u

/**
 * @format 1H1
 * @param subevent_code
 * @param con_handle
 * @param ase_id
*/ 
#define LEAUDIO_SUBEVENT_ASCS_SERVER_STOP_READY                                   0x19u

/**
 * @format 1H1
 * @param subevent_code
 * @param con_handle
 * @param ase_id
*/
#define LEAUDIO_SUBEVENT_ASCS_SERVER_RELEASED                                     0x1Au

/**
 * @format 1H21JVJV
 * @param subevent_code
 * @param con_handle
 * @param ascs_cid
 * @param status
 * @param sink_ase_num
 * @param sink_ase_ids
 * @param source_ase_num
 * @param source_ase_ids 
*/
#define LEAUDIO_SUBEVENT_ASCS_CLIENT_CONNECTED                                    0x1Bu

/**
 * @format 1H21
 * @param subevent_code
 * @param con_handle
 * @param cid
 * @param status
*/
#define LEAUDIO_SUBEVENT_ASCS_CLIENT_DISCONNECTED                                 0x1Cu

/**
 * @format 12111123333122111421
 * @param subevent_code
 * @param ascs_cid
 * @param ase_id
 * @param framing
 * @param preferred_phy
 * @param preferred_retransmission_number
 * @param max_transport_latency
 * @param presentation_delay_min
 * @param presentation_delay_max
 * @param preferred_presentation_delay_min
 * @param preferred_presentation_delay_max
 * @param coding_format
 * @param company_id
 * @param vendor_specific_codec_id
 * @param specific_codec_configuration_mask
 * @param sampling_frequency_index
 * @param frame_duration_index
 * @param audio_channel_allocation_mask
 * @param octets_per_frame 
 * @param frame_blocks_per_sdu 
*/
#define LEAUDIO_SUBEVENT_ASCS_CLIENT_CODEC_CONFIGURATION                          0x1Du

/**
 * @format 121113112123
 * @param subevent_code
 * @param ascs_cid
 * @param ase_id
 * @param cig_id
 * @param cis_id
 * @param sdu_interval
 * @param framing
 * @param phy
 * @param max_sdu
 * @param retransmission_number
 * @param max_transport_latency
 * @param presentation_delay_us
*/
#define LEAUDIO_SUBEVENT_ASCS_CLIENT_QOS_CONFIGURATION                             0x1Eu

/**
 * @format 121122JV3JV1JV2JV2JV
 * @param subevent_code
 * @param ascs_cid
 * @param ase_id
 * @param metadata_mask
 * @param preferred_audio_contexts_mask
 * @param streaming_audio_contexts_mask
 * @param program_info_length
 * @param program_info
 * @param language_code
 * @param ccids_num
 * @param ccids
 * @param parental_rating
 * @param program_info_uri_length
 * @param program_info_uri
 * @param extended_metadata_type
 * @param extended_metadata_value_length
 * @param extended_metadata_value
 * @param vendor_specific_metadata_type
 * @param vendor_specific_metadata_value_length
 * @param vendor_specific_metadata_value
*/
#define LEAUDIO_SUBEVENT_ASCS_CLIENT_METADATA                                       0x1Fu

/**
 * @format 1211
 * @param subevent_code
 * @param ascs_cid
 * @param ase_id
 * @param state
*/
#define LEAUDIO_SUBEVENT_ASCS_CLIENT_STREAMENDPOINT_STATE                            0x20u

/**
 * @format 1H1
 * @param subevent_code
 * @param con_handle
 * @param ase_id
*/
#define LEAUDIO_SUBEVENT_ASCS_CLIENT_ENABLE                                          0x21u

/**
 * @format 121111
 * @param subevent_code
 * @param ascs_cid
 * @param opcode
 * @param ase_id
 * @param response_code
 * @param reason
*/ 
#define LEAUDIO_SUBEVENT_ASCS_CLIENT_CONTROL_POINT_OPERATION_RESPONSE                 0x22u


/**
 * @format 1H1
 * @param subevent_code
 * @param con_handle
 * @param status
*/
#define LEAUDIO_SUBEVENT_PACS_SERVER_CONNECTED                                        0x23u

/**
 * @format 1H
 * @param subevent_code
 * @param con_handle
*/
#define LEAUDIO_SUBEVENT_PACS_SERVER_DISCONNECTED                                     0x24u

/**
 * @format 1H41
 * @param subevent_code
 * @param con_handle
 * @param audio_locations
 * @param role              see le_audio_role_t
*/
#define LEAUDIO_SUBEVENT_PACS_SERVER_AUDIO_LOCATIONS                                  0x25u

/**
 * @format 1H21
 * @param subevent_code
 * @param con_handle
 * @param pacs_cid
 * @param status
*/
#define LEAUDIO_SUBEVENT_PACS_CLIENT_CONNECTED                                        0x26u

/**
 * @format 1H21
 * @param subevent_code
 * @param con_handle
 * @param cid
 * @param status
*/
#define LEAUDIO_SUBEVENT_PACS_CLIENT_DISCONNECTED                                     0x27u

/**
 * @format 121
 * @param subevent_code
 * @param pacs_cid
 * @param status
*/
#define LEAUDIO_SUBEVENT_PACS_CLIENT_OPERATION_DONE                                   0x28u

/**
 * @format 12114
 * @param subevent_code
 * @param pacs_cid
 * @param status
 * @param le_audio_role
 * @param audio_locations_mask
*/
#define LEAUDIO_SUBEVENT_PACS_CLIENT_AUDIO_LOCATIONS                                  0x29u

/**
 * @format 12122
 * @param subevent_code
 * @param pacs_cid
 * @param status
 * @param sink_mask
 * @param source_mask
*/
#define LEAUDIO_SUBEVENT_PACS_CLIENT_AVAILABLE_AUDIO_CONTEXTS                         0x2Au

/**
 * @format 12122
 * @param subevent_code
 * @param pacs_cid
 * @param status
 * @param sink_mask
 * @param source_mask
*/
#define LEAUDIO_SUBEVENT_PACS_CLIENT_SUPPORTED_AUDIO_CONTEXTS                         0x2Bu

/**
 * @format 1211221211221222JV3JV1JV2JV2JV
 * @param subevent_code
 * @param pacs_cid
 * @param le_audio_role
 * @param coding_format
 * @param company_id
 * @param vendor_specific_codec_id
 * @param codec_capability_mask
 * @param supported_sampling_frequencies_mask
 * @param supported_frame_durations_mask
 * @param supported_audio_channel_counts_mask
 * @param supported_octets_per_frame_min_num 
 * @param supported_octets_per_frame_max_num 
 * @param supported_max_codec_frames_per_sdu 
 * @param metadata_mask
 * @param preferred_audio_contexts_mask
 * @param streaming_audio_contexts_mask
 * @param program_info_length
 * @param program_info
 * @param language_code
 * @param ccids_num
 * @param ccids
 * @param parental_rating
 * @param program_info_uri_length
 * @param program_info_uri
 * @param extended_metadata_type
 * @param extended_metadata_value_length
 * @param extended_metadata_value
 * @param vendor_specific_metadata_type
 * @param vendor_specific_metadata_value_length
 * @param vendor_specific_metadata_value
*/
#define LEAUDIO_SUBEVENT_PACS_CLIENT_PACK_RECORD                                    0x2Cu

/**
 * @format 121
 * @param subevent_code
 * @param pacs_cid
 * @param le_audio_role
*/
#define LEAUDIO_SUBEVENT_PACS_CLIENT_PACK_RECORD_DONE                               0x2Du


/**
 * @format 1H1
 * @param subevent_code
 * @param con_handle
 * @param status
*/
#define LEAUDIO_SUBEVENT_CSIS_SERVER_CONNECTED                                  0x2Eu

/**
 * @format 1H
 * @param subevent_code
 * @param con_handle
*/
#define LEAUDIO_SUBEVENT_CSIS_SERVER_DISCONNECTED                               0x2Fu

/**
 * @format 1H1
 * @param subevent_code
 * @param con_handle
 * @param lock
*/
#define LEAUDIO_SUBEVENT_CSIS_SERVER_MEMBER_LOCK                                0x30u

/**
 * @format 1H1
 * @param subevent_code
 * @param con_handle
 * @param set_size
*/
#define LEAUDIO_SUBEVENT_CSIS_SERVER_COORDINATED_SET_SIZE                       0x31u

/**
 * @format 1B
 * @param subevent_code
 * @param rsi
*/
#define LEAUDIO_SUBEVENT_CSIS_SERVER_RSI                                        0x32u

/**
 * @format 1H21
 * @param subevent_code
 * @param con_handle
 * @param csis_cid
 * @param status
*/
#define LEAUDIO_SUBEVENT_CSIS_CLIENT_CONNECTED                                  0x33u

/**
 * @format 1H21
 * @param subevent_code
 * @param con_handle
 * @param csis_cid
 * @param status
*/
#define LEAUDIO_SUBEVENT_CSIS_CLIENT_DISCONNECTED                               0x34u

/**
 * @format 1211
 * @param subevent_code
 * @param csis_cid
 * @param status
 * @param lock
*/
#define LEAUDIO_SUBEVENT_CSIS_CLIENT_LOCK_WRITE_COMPLETE                        0x35u

/**
 * @format 1211
 * @param subevent_code
 * @param csis_cid
 * @param status
 * @param lock
*/
#define LEAUDIO_SUBEVENT_CSIS_CLIENT_LOCK                                       0x36u

/**
 * @format 1211
 * @param subevent_code
 * @param csis_cid
 * @param status
 * @param coordinated_set_size
*/
#define LEAUDIO_SUBEVENT_CSIS_CLIENT_COORDINATED_SET_SIZE                       0x37u

/**
 * @format 1211
 * @param subevent_code
 * @param csis_cid
 * @param status
 * @param rank
*/
#define LEAUDIO_SUBEVENT_CSIS_CLIENT_RANK                                       0x38u

/**
 * @format 1211K
 * @param subevent_code
 * @param csis_cid
 * @param status
 * @param sirk_type
 * @param sirk
*/
#define LEAUDIO_SUBEVENT_CSIS_CLIENT_SIRK                                       0x39u

/**
 * @format 11B1
 * @param subevent_code
 * @param source_address_type
 * @param source_address
 * @param match
 */
#define LEAUDIO_SUBEVENT_CSIS_CLIENT_RSI_MATCH                                  0x3Au


/**
 * @format 1H21
 * @param subevent_code
 * @param con_handle
 * @param service_id
 * @param status
*/
#define LEAUDIO_SUBEVENT_AICS_SERVER_CONNECTED                                 0x3Bu

/**
 * @format 1H2
 * @param subevent_code
 * @param con_handle
 * @param service_id
*/
#define LEAUDIO_SUBEVENT_AICS_SERVER_DISCONNECTED                              0x3Cu

/**
 * @format 1H11
 * @param subevent_code
 * @param con_handle
 * @param service_id
 * @param state
*/
#define LEAUDIO_SUBEVENT_AICS_SERVER_MUTE_MODE                                 0x3Du

/**
 * @format 1H21
 * @param subevent_code
 * @param con_handle
 * @param service_id
 * @param state
*/
#define LEAUDIO_SUBEVENT_AICS_SERVER_GAIN_MODE                                 0x3Eu

/**
 * @format 1H21
 * @param subevent_code
 * @param con_handle
 * @param service_id
 * @param gain_db
*/
#define LEAUDIO_SUBEVENT_AICS_SERVER_GAIN_CHANGED                              0x3Fu

/**
 * @format 1H2JV
 * @param subevent_code
 * @param con_handle
 * @param service_id
 * @param description_len
 * @param description 
*/
#define LEAUDIO_SUBEVENT_AICS_SERVER_AUDIO_INPUT_DESC_CHANGED                   0x40u


/**
 * @format 1H211
 * @param subevent_code
 * @param con_handle
 * @param aics_cid
 * @param aics_index
 * @param status
*/
#define LEAUDIO_SUBEVENT_AICS_CLIENT_CONNECTED                                        0x41u

/**
 * @format 1H21
 * @param subevent_code
 * @param con_handle
 * @param aics_cid
 * @param status
*/
#define LEAUDIO_SUBEVENT_AICS_CLIENT_DISCONNECTED                                     0x42u

/**
 * @format 12111111
 * @param subevent_code
 * @param aics_cid
 * @param aics_index
 * @param gain_setting
 * @param mute
 * @param gain_mode
 * @param change_counter
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_AICS_CLIENT_AUDIO_INPUT_STATE                                0x43u

/**
 * @format 1211111
 * @param subevent_code
 * @param aics_cid
 * @param aics_index
 * @param units
 * @param minimum_value
 * @param maximum_value
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_AICS_CLIENT_GAIN_SETTINGS_PROPERTIES                         0x44u

/**
 * @format 12111
 * @param subevent_code
 * @param aics_cid
 * @param aics_index
 * @param input_type
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_AICS_CLIENT_AUDIO_INPUT_TYPE                                 0x45u

/**
 * @format 12111
 * @param subevent_code
 * @param aics_cid
 * @param aics_index
 * @param input_status
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_AICS_CLIENT_AUDIO_INPUT_STATUS                               0x46u

/**
 * @format 121JV1
 * @param subevent_code
 * @param aics_cid
 * @param aics_index
 * @param value_len        // Capped at ATT_MTU - 3
 * @param value
 * @param att_status
 */
#define LEAUDIO_SUBEVENT_AICS_CLIENT_AUDIO_INPUT_DESCRIPTION                                0x47u

/**
 * @format 12121
 * @param subevent_code
 * @param aics_cid
 * @param aics_index
 * @param characteristic_uuid
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_AICS_CLIENT_WRITE_DONE                                       0x48u

/**
 * @format 1H1
 * @param subevent_code
 * @param con_handle
 * @param status
*/
#define LEAUDIO_SUBEVENT_MICS_SERVER_CONNECTED                                        0x49u

/**
 * @format 1H
 * @param subevent_code
 * @param con_handle
*/
#define LEAUDIO_SUBEVENT_MICS_SERVER_DISCONNECTED                                     0x4Au


/**
 * @format 1H1
 * @param subevent_code
 * @param con_handle
 * @param mute
*/
#define LEAUDIO_SUBEVENT_MICS_SERVER_MUTE                                             0x4Bu

/**
 * @format 1H211
 * @param subevent_code
 * @param con_handle
 * @param mics_cid
 * @param aics_services_num
 * @param status
 */
#define LEAUDIO_SUBEVENT_MICS_CLIENT_CONNECTED                                        0x4Cu

/**
 * @format 1H21
 * @param subevent_code
 * @param con_handle
 * @param mics_cid
 * @param status
*/
#define LEAUDIO_SUBEVENT_MICS_CLIENT_DISCONNECTED                                     0x4Du

/**
 * @format 12111111
 * @param subevent_code
 * @param mics_cid
 * @param aics_index
 * @param gain_setting
 * @param mute
 * @param gain_mode
 * @param change_counter
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_MICS_CLIENT_AUDIO_INPUT_STATE                                0x4Eu

/**
 * @format 1211111
 * @param subevent_code
 * @param mics_cid
 * @param aics_index
 * @param units
 * @param minimum_value
 * @param maximum_value
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_MICS_CLIENT_GAIN_SETTINGS_PROPERTIES                         0x4Fu

/**
 * @format 12111
 * @param subevent_code
 * @param mics_cid
 * @param aics_index
 * @param input_type
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_MICS_CLIENT_AUDIO_INPUT_TYPE                                 0x50u

/**
 * @format 12111
 * @param subevent_code
 * @param mics_cid
 * @param aics_index
 * @param input_status
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_MICS_CLIENT_AUDIO_INPUT_STATUS                               0x51u

/**
 * @format 121JV1
 * @param subevent_code
 * @param mics_cid
 * @param aics_index
 * @param value_len        // Capped at ATT_MTU - 3
 * @param value
 * @param att_status
 */
#define LEAUDIO_SUBEVENT_MICS_CLIENT_AUDIO_DESCRIPTION                                0x52u

/**
 * @format 12121
 * @param subevent_code
 * @param mics_cid
 * @param aics_index
 * @param characteristic_uuid
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_MICS_CLIENT_WRITE_DONE                                       0x53u

/**
 * @format 1211
 * @param subevent_code
 * @param cid
 * @param state
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_MICS_CLIENT_MUTE                                             0x54u

/**
 * @format 1H1
 * @param subevent_code
 * @param con_handle
 * @param status
*/
#define LEAUDIO_SUBEVENT_VCS_SERVER_CONNECTED                                         0x55u

/**
 * @format 1H
 * @param subevent_code
 * @param con_handle
*/
#define LEAUDIO_SUBEVENT_VCS_SERVER_DISCONNECTED                                      0x56u

/**
 * @format 1H111
 * @param subevent_code
 * @param con_handle
 * @param volume_setting
 * @param volume_change_step
 * @param mute
*/
#define LEAUDIO_SUBEVENT_VCS_SERVER_VOLUME_STATE                                      0x57u

/**
 * @format 1H1
 * @param subevent_code
 * @param con_handle
 * @param flags
*/
#define LEAUDIO_SUBEVENT_VCS_SERVER_VOLUME_FLAGS                                      0x58u

/**
 * @format 1H2111
 * @param subevent_code
 * @param con_handle
 * @param vcs_cid
 * @param aics_services_num
 * @param vocs_services_num
 * @param status
 */
#define LEAUDIO_SUBEVENT_VCS_CLIENT_CONNECTED                                         0x59u

/**
 * @format 1H21
 * @param subevent_code
 * @param con_handle
 * @param vcs_cid
 * @param status
*/
#define LEAUDIO_SUBEVENT_VCS_CLIENT_DISCONNECTED                                      0x5Au

/**
 * @format 121111
 * @param subevent_code
 * @param vcs_cid
 * @param volume_setting
 * @param mute
 * @param change_counter
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_VCS_CLIENT_VOLUME_STATE                                      0x5Bu

/**
 * @format 1211
 * @param subevent_code
 * @param vcs_cid
 * @param flags
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_VCS_CLIENT_VOLUME_FLAGS                                      0x5Cu

/**
 * @format 12111111
 * @param subevent_code
 * @param vcs_cid
 * @param aics_index
 * @param gain_setting
 * @param mute
 * @param gain_mode
 * @param change_counter
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_VCS_CLIENT_AUDIO_INPUT_STATE                                0x5Du

/**
 * @format 1211111
 * @param subevent_code
 * @param vcs_cid
 * @param aics_index
 * @param units
 * @param minimum_value
 * @param maximum_value
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_VCS_CLIENT_GAIN_SETTINGS_PROPERTIES                         0x5Eu

/**
 * @format 12111
 * @param subevent_code
 * @param vcs_cid
 * @param aics_index
 * @param input_type
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_VCS_CLIENT_AUDIO_INPUT_TYPE                                 0x5Fu

/**
 * @format 12111
 * @param subevent_code
 * @param vcs_cid
 * @param aics_index
 * @param input_status
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_VCS_CLIENT_AUDIO_INPUT_STATUS                               0x60u

/**
 * @format 121JV1
 * @param subevent_code
 * @param vcs_cid
 * @param aics_index
 * @param value_len        // Capped at ATT_MTU - 3
 * @param value
 * @param att_status
 */
#define LEAUDIO_SUBEVENT_VCS_CLIENT_AUDIO_DESCRIPTION                                0x61u

/**
 * @format 12121
 * @param subevent_code
 * @param vcs_cid
 * @param vocs_index
 * @param volume_offset
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_VCS_CLIENT_VOLUME_OFFSET                                    0x62u

/**
 * @format 12141
 * @param subevent_code
 * @param vcs_cid
 * @param vocs_index
 * @param audio_location
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_VCS_CLIENT_AUDIO_LOCATION                                   0x63u

/**
 * @format 121JV1
 * @param subevent_code
 * @param vcs_cid
 * @param vocs_index
 * @param description_len
 * @param description
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_VCS_CLIENT_AUDIO_OUTPUT_DESCRIPTION                         0x64u


/**
 * @format 12121
 * @param subevent_code
 * @param vcs_cid
 * @param included_service_index
 * @param characteristic_uuid
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_VCS_CLIENT_WRITE_DONE                                        0x65u

/**
 * @format 1H1
 * @param subevent_code
 * @param vocs_cid
 * @param status
*/
#define LEAUDIO_SUBEVENT_VOCS_SERVER_CONNECTED                                        0x66u

/**
 * @format 12
 * @param vocs_cid
 * @param con_handle
*/
#define LEAUDIO_SUBEVENT_VOCS_SERVER_DISCONNECTED                                     0x67u

/**
 * @format 1H22
 * @param subevent_code
 * @param con_handle
 * @param vocs_cid
 * @param volume_offset
*/
#define LEAUDIO_SUBEVENT_VOCS_SERVER_VOLUME_OFFSET                                    0x68u

/**
 * @format 1H24
 * @param subevent_code
 * @param con_handle
 * @param vocs_cid
 * @param audio_location
*/
#define LEAUDIO_SUBEVENT_VOCS_SERVER_AUDIO_LOCATION                                   0x69u

/**
 * @format 1H2JV
 * @param subevent_code
 * @param con_handle
 * @param vocs_cid
 * @param description_len
 * @param description 
*/
#define LEAUDIO_SUBEVENT_VOCS_SERVER_AUDIO_OUTPUT_DESCRIPTION                         0x6Au

/**
 * @format 1H211
 * @param subevent_code
 * @param con_handle
 * @param vocs_cid
 * @param vocs_index
 * @param status
*/
#define LEAUDIO_SUBEVENT_VOCS_CLIENT_CONNECTED                                        0x6Bu

/**
 * @format 1H21
 * @param subevent_code
 * @param con_handle
 * @param vocs_cid
 * @param status
*/
#define LEAUDIO_SUBEVENT_VOCS_CLIENT_DISCONNECTED                                     0x6Cu

/**
 * @format 121211
 * @param subevent_code
 * @param vocs_cid
 * @param vocs_index
 * @param volume_offset
 * @param change_counter
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_VOCS_CLIENT_OFFSET_STATE                                     0x6Du

/**
 * @format 12141
 * @param subevent_code
 * @param vocs_cid
 * @param vocs_index
 * @param audio_location
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_VOCS_CLIENT_AUDIO_LOCATION                                   0x6Eu

/**
 * @format 121JV1
 * @param subevent_code
 * @param vocs_cid
 * @param vocs_index
 * @param description_len
 * @param description 
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_VOCS_CLIENT_AUDIO_OUTPUT_DESCRIPTION                         0x6Fu

/**
 * @format 1H1
 * @param subevent_code
 * @param con_handle
 * @param status
*/
#define LEAUDIO_SUBEVENT_MCS_SERVER_CONNECTED                                         0x70u

/**
 * @format 1H
 * @param subevent_code
 * @param con_handle
*/
#define LEAUDIO_SUBEVENT_MCS_SERVER_DISCONNECTED                                     0x71u

/**
 * @format 1H211
 * @param subevent_code
 * @param con_handle
 * @param media_player_id
 * @param media_state
 * @param characteristic_id
 */
#define LEAUDIO_SUBEVENT_MCS_SERVER_VALUE_CHANGED                                    0x72u

/**
 * @format 1H211
 * @param subevent_code
 * @param con_handle
 * @param mcs_cid
 * @param num_included_clients
 * @param status
*/
#define LEAUDIO_SUBEVENT_MCS_CLIENT_CONNECTED                                        0x73u

/**
 * @format 1H21
 * @param subevent_code
 * @param con_handle
 * @param mcs_cid
 * @param status
*/
#define LEAUDIO_SUBEVENT_MCS_CLIENT_DISCONNECTED                                     0x74u

/**
 * @format 12JV
 * @param subevent_code
 * @param mcs_cid
 * @param value_len        // Capped at ATT_MTU - 3
 * @param value
 */
#define LEAUDIO_SUBEVENT_MCS_CLIENT_MEDIA_PLAYER_NAME                                0x75u

/**
 * @format 12JV
 * @param subevent_code
 * @param mcs_cid
 * @param value_len         // If the media player has an icon, the length of the characteristic is six octets, otherwise 0
 * @param value
 */
#define LEAUDIO_SUBEVENT_MCS_CLIENT_MEDIA_PLAYER_ICON_OBJECT_ID                      0x76u

/**
 * @format 12JV
 * @param subevent_code
 * @param mcs_cid
 * @param value_len
 * @param value
 */
#define LEAUDIO_SUBEVENT_MCS_CLIENT_MEDIA_PLAYER_ICON_URI                            0x77u

/**
 * @format 12
 * @param subevent_code
 * @param mcs_cid
 */
#define LEAUDIO_SUBEVENT_MCS_CLIENT_TRACK_CHANGED                                    0x78u

/**
 * @format 12JV
 * @param subevent_code
 * @param mcs_cid
 * @param value_len
 * @param value
 */
#define LEAUDIO_SUBEVENT_MCS_CLIENT_TRACK_TITLE                                      0x79u

/**
 * @format 124
 * @param subevent_code
 * @param mcs_cid
 * @param duration_10ms     // The length of the current track in 0.01-second resolution as a 32-bit signed integer.
 */
#define LEAUDIO_SUBEVENT_MCS_CLIENT_TRACK_DURATION                                   0x7Au

/**
 * @format 124
 * @param subevent_code
 * @param mcs_cid
 * @param position_10ms     //  The offset from the start of the track to the current playing position in 0.01-second resolution as a 32-bit signed integer.
 *                          //  If the media player has no current track, the Track Position characteristic value shall be 0xFFFFFFFF.
 */
#define LEAUDIO_SUBEVENT_MCS_CLIENT_TRACK_POSITION                                   0x7Bu

/**
 * @format 122
 * @param subevent_code
 * @param mcs_cid
 * @param speed
 */
#define LEAUDIO_SUBEVENT_MCS_CLIENT_PLAYBACK_SPEED                                   0x7Cu

/**
 * @format 121
 * @param subevent_code
 * @param mcs_cid
 * @param multiplier
 */
#define LEAUDIO_SUBEVENT_MCS_CLIENT_SEEKING_SPEED                                    0x7Du

/**
 * @format 12JV
 * @param subevent_code
 * @param mcs_cid
 * @param value_len             // If the media player has a current track, the length of the characteristic is six octets, otherwise 0
 * @param value
 */
#define LEAUDIO_SUBEVENT_MCS_CLIENT_CURRENT_TRACK_SEGMENTS_OBJECT_ID                 0x7Eu

/**
 * @format 12JV
 * @param subevent_code
 * @param mcs_cid
 * @param value_len             // If the media player has a current track, the length of the characteristic is six octets, otherwise 0
 * @param value
 */
#define LEAUDIO_SUBEVENT_MCS_CLIENT_CURRENT_TRACK_OBJECT_ID                          0x7Fu

/**
 * @format 12JV
 * @param subevent_code
 * @param mcs_cid
 * @param value_len             // If the media player has a next track, the length of the characteristic is six octets, otherwise 0
 * @param value
 */
#define LEAUDIO_SUBEVENT_MCS_CLIENT_NEXT_TRACK_OBJECT_ID                             0x80u

/**
 * @format 12JV
 * @param subevent_code
 * @param mcs_cid
 * @param value_len             // If the media player has a parent group, the length of the characteristic is six octets, otherwise 0
 * @param value
 */
#define LEAUDIO_SUBEVENT_MCS_CLIENT_PARENT_GROUP_OBJECT_ID                           0x81u

/**
 * @format 12JV
 * @param subevent_code
 * @param mcs_cid
 * @param value_len             // If the media player has a parent group, the length of the characteristic is six octets, otherwise 0
 * @param value
 */
#define LEAUDIO_SUBEVENT_MCS_CLIENT_CURRENT_GROUP_OBJECT_ID                          0x82u


/**
 * @format 121
 * @param subevent_code
 * @param mcs_cid
 * @param order
 */
#define LEAUDIO_SUBEVENT_MCS_CLIENT_PLAYING_ORDER                                    0x83u

/**
 * @format 122
 * @param subevent_code
 * @param mcs_cid
 * @param bitmap
 */
#define LEAUDIO_SUBEVENT_MCS_CLIENT_PLAYING_ORDER_SUPPORTED                          0x84u

/**
 * @format 121
 * @param subevent_code
 * @param mcs_cid
 * @param state
 */
#define LEAUDIO_SUBEVENT_MCS_CLIENT_MEDIA_STATE                                      0x85u

/**
 * @format 124
 * @param subevent_code
 * @param mcs_cid
 * @param bitmap
 */
#define LEAUDIO_SUBEVENT_MCS_CLIENT_CONTROL_POINT_OPCODES_SUPPORTED                  0x86u

/**
 * @format 1211
 * @param subevent_code
 * @param mcs_cid
 * @param requested_opcode
 * @param result_code
 */
#define LEAUDIO_SUBEVENT_MCS_CLIENT_CONTROL_POINT_NOTIFICATION                       0x87u

/**
 * @format 121
 * @param subevent_code
 * @param mcs_cid
 * @param requested_opcode
 */
#define LEAUDIO_SUBEVENT_MCS_CLIENT_SEARCH_CONTROL_POINT_NOTIFICATION                0x88u

/**
 * @format 12JV
 * @param subevent_code
 * @param mcs_cid
 * @param value_len             //  If there are search results, the length of the characteristic is six octets
 * @param value
 */
#define LEAUDIO_SUBEVENT_MCS_CLIENT_SEARCH_RESULT_OBJECT_ID                          0x89u

/**
 * @format 121
 * @param subevent_code
 * @param mcs_cid
 * @param ccid
 */
#define LEAUDIO_SUBEVENT_MCS_CLIENT_CONTENT_CONTROL_ID                               0x8Au

/**
 * @format 1221
 * @param subevent_code
 * @param mcs_cid
 * @param characteristic_uuid
 * @param att_status
 */
#define LEAUDIO_SUBEVENT_MCS_CLIENT_WRITE_DONE                                       0x8Bu

/**
 * @format 1211
 * @param subevent_code
 * @param mcs_cid
 * @param opcode
 * @param result_code
 */
#define LEAUDIO_SUBEVENT_MCS_CLIENT_MEDIA_CONTROL_POINT_NOTIFICATION_RESULT          0x8Cu

/**
 * @format 121
 * @param subevent_code
 * @param mcs_cid
 * @param result_code
 */
#define LEAUDIO_SUBEVENT_MCS_CLIENT_SEARCH_CONTROL_POINT_NOTIFICATION_RESULT         0x8Du

/**
 * @format 1H2114
 * @param subevent_code
 * @param con_handle
 * @param media_player_id
 * @param media_state
 * @param opcode
 * @param data
 */
#define LEAUDIO_SUBEVENT_MCS_SERVER_MEDIA_CONTROL_POINT_NOTIFICATION_TASK           0x8Eu

/**
 * @format 1H21JV
 * @param subevent_code
 * @param con_handle
 * @param media_player_id
 * @param media_state
 * @param data_length
 * @param data
 */
#define LEAUDIO_SUBEVENT_MCS_SERVER_SEARCH_CONTROL_POINT_NOTIFICATION_TASK           0x8Fu

/**
 * @format 1H1
 * @param subevent_code
 * @param con_handle
 * @param status
*/
#define LEAUDIO_SUBEVENT_OTS_SERVER_CONNECTED                                        0x90u

/**
 * @format 1H
 * @param subevent_code
 * @param con_handle
*/
#define LEAUDIO_SUBEVENT_OTS_SERVER_DISCONNECTED                                     0x91u

/**
 * @format 1H11JV
 * @param subevent_code
 * @param con_handle
 * @param filter_index
 * @param filter_type
 * @param data_length
 * @param data
 */
#define LEAUDIO_SUBEVENT_OTS_SERVER_FILTER                                          0x92u


/**
 * @format 1H21441
 * @param subevent_code
 * @param con_handle
 * @param ots_cid
 * @param ots_index
 * @param oacp_features
 * @param olcp_features
 * @param status
*/
#define LEAUDIO_SUBEVENT_OTS_CLIENT_CONNECTED                                        0x96u

/**
 * @format 1H21
 * @param subevent_code
 * @param con_handle
 * @param ots_cid
 * @param status
*/
#define LEAUDIO_SUBEVENT_OTS_CLIENT_DISCONNECTED                                     0x97u

/**
 * @format 12121
 * @param subevent_code
 * @param ots_cid
 * @param ots_index
 * @param characteristic_uuid
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_OTS_CLIENT_WRITE_DONE                                       0x98u

/**
 * @format 12441
 * @param subevent_code
 * @param ots_cid
 * @param oacp_features
 * @param olcp_features
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_OTS_CLIENT_FEATURES                                        0x99u

/**
 * @format 12JV1
 * @param subevent_code
 * @param ots_cid
 * @param value_len
 * @param value
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_OTS_CLIENT_OBJECT_NAME                                      0x9Au

/**
 * @format 12JV1
 * @param subevent_code
 * @param ots_cid
 * @param value_len
 * @param value
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_OTS_CLIENT_OBJECT_TYPE                                      0x9Bu

/**
 * @format 12441
 * @param subevent_code
 * @param ots_cid
 * @param current_size
 * @param allocated_size
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_OTS_CLIENT_OBJECT_SIZE                                      0x9Cu

/**
 * @format 122111111
 * @param subevent_code
 * @param ots_cid
 * @param year
 * @param month
 * @param day
 * @param hours
 * @param minutes
 * @param seconds
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_OTS_CLIENT_OBJECT_FIRST_CREATED                             0x9Du

/**
 * @format 122111111
 * @param subevent_code
 * @param ots_cid
 * @param year
 * @param month
 * @param day
 * @param hours
 * @param minutes
 * @param seconds
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_OTS_CLIENT_OBJECT_LAST_MODIFIED                             0x9Eu

/**
 * @format 12JV1
 * @param subevent_code
 * @param ots_cid
 * @param value_len
 * @param value
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_OTS_CLIENT_OBJECT_ID                                        0x9Fu

/**
 * @format 1241
 * @param subevent_code
 * @param ots_cid
 * @param bitmask
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_OTS_CLIENT_OBJECT_PROPERTIES                                0xA1u

/**
 * @format 1211JV1
 * @param subevent_code
 * @param ots_cid
 * @param index
 * @param type
 * @param value_len
 * @param value
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_OTS_CLIENT_FILTER                                            0xA2u

/**
 * @format 121JV1
 * @param subevent_code
 * @param ots_cid
 * @param flags
 * @param id_len
 * @param id
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_OTS_CLIENT_OBJECT_CHANGED                                   0xA3u

/**
 * @format 12111
 * @param subevent_code
 * @param ots_cid
 * @param opcode
 * @param result_code
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_OTS_CLIENT_OLCP_RESPONSE                                    0xA4u
 
/**
 * @format 12111
 * @param subevent_code
 * @param ots_cid
 * @param opcode
 * @param result_code
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_OTS_CLIENT_OACP_RESPONSE                                    0xA5u

/**
 * @format 121444
 * @param subevent_code
 * @param ots_cid
 * @param state
 * @param length
 * @param offset
 * @param bytes_transferred_num
*/
#define LEAUDIO_SUBEVENT_OTS_CLIENT_DATA_CHUNK                                       0xA6u

/**
 * @format 122
 * @param subevent_code
 * @param ots_cid
 * @param characterictic_uuid
 */
#define LEAUDIO_SUBEVENT_OTS_CLIENT_TIMEOUT                                          0xA7u



/**
 * @format 1H21
 * @param subevent_code
 * @param con_handle
 * @param bearer_id
 * @param opcode
 */
#define LEAUDIO_SUBEVENT_TBS_SERVER_CALL_CONTROL_POINT_NOTIFICATION_TASK            0xC0u

/**
 * @format 1H21
 * @param subevent_code
 * @param con_handle
 * @param bearer_id
 * @param call_id
 */
#define LEAUDIO_SUBEVENT_TBS_SERVER_CALL_DEREGISTER_DONE                            0xC1u

/**
 * @format 1H211
 * @param subevent_code
 * @param con_handle
 * @param tbs_cid
 * @param num_services
 * @param status
 */
#define LEAUDIO_SUBEVENT_TBS_CLIENT_CONNECTED                                       0xC2u

/**
 * @format 1H21
 * @param subevent_code
 * @param con_handle
 * @param tbs_cid
 * @param status
*/
#define LEAUDIO_SUBEVENT_TBS_CLIENT_DISCONNECTED                                    0xC3u

/**
 * @format 12JV
 * @param subevent_code
 * @param tbs_cid
 * @param length
 * @param name
 */
#define LEAUDIO_SUBEVENT_TBS_CLIENT_BEARER_PROVIDER_NAME                            0xC4u

/**
 * @format 12JV
 * @param subevent_code
 * @param tbs_cid
 * @param length
 * @param uci
 */
#define LEAUDIO_SUBEVENT_TBS_CLIENT_BEARER_UCI                                      0xC5u

/**
 * @format 121
 * @param subevent_code
 * @param tbs_cid
 * @param technology
 */
#define LEAUDIO_SUBEVENT_TBS_CLIENT_BEARER_TECHNOLOGY                               0xC6u

/**
 * @format 12JV
 * @param subevent_code
 * @param tbs_cid
 * @param length
 * @param list
 */
#define LEAUDIO_SUBEVENT_TBS_CLIENT_BEARER_URI_SCHEMES_SUPPORTED_LIST               0xC7u

/**
 * @format 121
 * @param subevent_code
 * @param tbs_cid
 * @param strength
 */
#define LEAUDIO_SUBEVENT_TBS_CLIENT_BEARER_SIGNAL_STRENGTH                          0xC8u

/**
 * @format 121
 * @param subevent_code
 * @param tbs_cid
 * @param interval
 */
#define LEAUDIO_SUBEVENT_TBS_CLIENT_BEARER_SIGNAL_STRENGTH_REPORTING_INTERVAL       0xC9u

/**
 * @format 12J[J111V]
 * @param subevent_code
 * @param tbs_cid
 * @param list_length
 * @param list
 * @param length
 * @param call_index
 * @param state
 * @param flags
 * @param uri
 * @param list_end
 */
#define LEAUDIO_SUBEVENT_TBS_CLIENT_BEARER_LIST_CURRENT_CALLS                       0xCAu

/**
 * @format 121
 * @param subevent_code
 * @param tbs_cid
 * @param id
 */
#define LEAUDIO_SUBEVENT_TBS_CLIENT_CONTENT_CONTROL_ID                              0xCBu

/**
 * @format 122
 * @param subevent_code
 * @param tbs_cid
 * @param flags
 */
#define LEAUDIO_SUBEVENT_TBS_CLIENT_STATUS_FLAGS                                    0xCCu

/**
 * @format 12J1V
 * @param subevent_code
 * @param tbs_cid
 * @param length
 * @param call_index
 * @param uri
 */
#define LEAUDIO_SUBEVENT_TBS_CLIENT_INCOMING_CALL_TARGET_BEARER_URI                 0xCDu

/**
 * @format 12J[111]
 * @param subevent_code
 * @param tbs_cid
 * @param list_length
 * @param list
 * @param call_index
 * @param call_state
 * @param flags
 * @param list_end
 */
#define LEAUDIO_SUBEVENT_TBS_CLIENT_CALL_STATE                                      0xCEu

/**
 * @format 12111
 * @param subevent_code
 * @param tbs_cid
 * @param requested_opcode
 * @param call_index
 * @param result_code
 */
#define LEAUDIO_SUBEVENT_TBS_CLIENT_CALL_CONTROL_POINT                              0xCFu

/**
 * @format 122
 * @param subevent_code
 * @param tbs_cid
 * @param mask
 */
#define LEAUDIO_SUBEVENT_TBS_CLIENT_CALL_CONTROL_POINT_OPTIONAL_OPCODES             0xD0u

/**
 * @format 1211
 * @param subevent_code
 * @param tbs_cid
 * @param call_index
 * @param reason
 */
#define LEAUDIO_SUBEVENT_TBS_CLIENT_TERMINATION_REASON                              0xD1u

/**
 * @format 12J1V
 * @param subevent_code
 * @param tbs_cid
 * @param length
 * @param call_index
 * @param uri
 */
#define LEAUDIO_SUBEVENT_TBS_CLIENT_INCOMING_CALL                                   0xD2u

/**
 * @format 12J1V
 * @param subevent_code
 * @param tbs_cid
 * @param length
 * @param call_index
 * @param name
 */
#define LEAUDIO_SUBEVENT_TBS_CLIENT_CALL_FRIENDLY_NAME                              0xD3u

/**
 * @format 12121
 * @param subevent_code
 * @param tbs_cid
 * @param service_index
 * @param uuid16
 * @param att_status
 */
#define LEAUDIO_SUBEVENT_TBS_CLIENT_WRITE_DONE                                      0xD4u

/**
 * @format 1221
 * @param subevent_code
 * @param con_handle
 * @param supported_roles
 * @param status
 */
#define LEAUDIO_SUBEVENT_TMAS_CLIENT_SUPPORTED_ROLES_BITMAP                         0xD5u


/**
 * @format 1H21
 * @param subevent_code
 * @param con_handle
 * @param has_cid
 * @param status
*/
#define LEAUDIO_SUBEVENT_HAS_CLIENT_CONNECTED                                       0xD6u

/**
 * @format 1H21
 * @param subevent_code
 * @param con_handle
 * @param has_cid
 * @param status
*/
#define LEAUDIO_SUBEVENT_HAS_CLIENT_DISCONNECTED                                    0xD7u

/**
 * @format 1211
 * @param subevent_code
 * @param has_cid
 * @param features
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_HAS_CLIENT_HEARING_AID_FEATURES                            0xD8u

/**
 * @format 1211
 * @param subevent_code
 * @param has_cid
 * @param features
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_HAS_CLIENT_ACTIVE_PRESET_INDEX                             0xD9u

/**
 * @format 1211111JV
 * @param subevent_code
 * @param has_cid
 * @param is_last
 * @param prev_index
 * @param newly_added_preset_index
 * @param newly_added_preset_is_writable
 * @param newly_added_preset_is_available
 * @param newly_added_preset_name_length
 * @param newly_added_preset_name
*/
#define LEAUDIO_SUBEVENT_HAS_CLIENT_GENERIC_UPDATE                        0xDAu

/**
 * @format 1211
 * @param subevent_code
 * @param has_cid
 * @param is_last
 * @param preset_index
*/
#define LEAUDIO_SUBEVENT_HAS_CLIENT_PRESET_RECORD_DELETED                 0xDBu

/**
 * @format 1211
 * @param subevent_code
 * @param has_cid
 * @param is_last
 * @param preset_index
*/
#define LEAUDIO_SUBEVENT_HAS_CLIENT_PRESET_RECORD_AVAILABLE               0xDCu

/**
 * @format 1211
 * @param subevent_code
 * @param has_cid
 * @param is_last
 * @param preset_index
*/
#define LEAUDIO_SUBEVENT_HAS_CLIENT_PRESET_RECORD_UNAVAILABLE             0xDDu

/**
 * @format 1221
 * @param subevent_code
 * @param has_cid
 * @param characteristic_uuid
 * @param att_status
 */
#define LEAUDIO_SUBEVENT_HAS_CLIENT_WRITE_DONE                             0xDEu

/**
 * @format 1H111111
 * @param subevent_code
 * @param con_handle
 * @param att_status
 * @param gmap_role
 * @param ugg_features
 * @param ugt_features
 * @param bgs_features
 * @param bgr_features
*/
#define LEAUDIO_SUBEVENT_GMAS_CLIENT_PEER_INFO                             0xDFu


/**
 * @format 12121
 * @param subevent_code
 * @param vocs_cid
 * @param included_service_index
 * @param characteristic_uuid
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_VOCS_CLIENT_WRITE_DONE                            0xE0u

// MAP Meta Event Group

/**
 * @format 121BH1
 * @param subevent_code
 * @param map_cid
 * @param status
 * @param bd_addr
 * @param con_handle
 * @param incoming
 */
#define MAP_ACCESS_CLIENT_SUBEVENT_CONNECTION_OPENED                                    0x01u

/**
 * @format 12
 * @param subevent_code
 * @param map_cid
*/
#define MAP_ACCESS_CLIENT_SUBEVENT_CONNECTION_CLOSED                                    0x02u

/**
 * @format 121
 * @param subevent_code
 * @param map_cid
 * @param status
 */
#define MAP_ACCESS_CLIENT_SUBEVENT_OPERATION_COMPLETED                                  0x03u

/**
 * @format 12LV
 * @param subevent_code
 * @param map_cid
 * @param name_len
 * @param name
 */
#define MAP_ACCESS_CLIENT_SUBEVENT_FOLDER_LISTING_ITEM                                  0x04u

/**
 * @format 12P
 * @param subevent_code
 * @param map_cid
 * @param id
 */
#define MAP_ACCESS_CLIENT_SUBEVENT_CONVERSATION_LISTING_ITEM                            0x05u

/**
 * @format 12
 * @param subevent_code
 * @param map_cid
 */
#define MAP_ACCESS_CLIENT_SUBEVENT_PARSING_DONE                                         0x06u


/**
 * @format 12DK11JV
 * @param subevent_code
 * @param map_cid
 * @param handle
 * @param conversation_id
 * @param type
 * @param read
 * @param datetime_len
 * @param datetime
 */
#define MAP_ACCESS_CLIENT_SUBEVENT_MESSAGE_LISTING_ITEM                                 0x07u

/**
 * @format 1242
 * @param subevent_code
 * @param opp_cid
 * @param position
 * @param buffer_size
 */
#define MAP_ACCESS_CLIENT_SUBEVENT_PUSH_OBJECT_DATA                                     0x08u


/**
 * @format 121BH1
 * @param subevent_code
 * @param map_cid
 * @param status
 * @param bd_addr
 * @param con_handle
 * @param incoming
 */
#define MAP_ACCESS_SERVER_SUBEVENT_CONNECTION_OPENED                                    0x20u

/**
 * @format 12
 * @param subevent_code
 * @param map_cid
*/
#define MAP_ACCESS_SERVER_SUBEVENT_CONNECTION_CLOSED                                    0x21u
/**
 * @format 121
 * @param subevent_code
 * @param map_cid
 * @param status
 */
#define MAP_ACCESS_SERVER_SUBEVENT_OPERATION_COMPLETED                                  0x22u

 /**
  * @format 124JV
  * @param subevent_code
  * @param map_cid
  * @param continuation
  * @param name_len
  * @param name
  */
#define MAP_ACCESS_SERVER_SUBEVENT_GET_MESSAGE                                           0x23u

/**
 * @format 1211JV
 * @param subevent_code
 * @param map_cid
 * @param status_indicator
 * @param status_value
 * @param name_len
 * @param name
 */
#define MAP_ACCESS_SERVER_SUBEVENT_SET_MESSAGE_STATUS                                    0x24u

/**
 * @format 12
 * @param subevent_code
 * @param map_cid
 */
#define MAP_ACCESS_SERVER_SUBEVENT_UPDATE_INBOX                                          0x25u

/**
 * @format 1241111JVJV
 * @param subevent_code
 * @param map_cid
 * @param continuation
 * @param opcode
 * @param charset
 * @param attachment
 * @param modify_text
 * @param message_handle_len
 * @param message_handle
 * @param name_len
 * @param name
 */
#define MAP_ACCESS_SERVER_SUBEVENT_PUSH_MESSAGE                                         0x26u

/**
 * @format 1241
 * @param subevent_code
 * @param map_cid
 * @param connection_id
 * @param notification_status
 */
#define MAP_ACCESS_SERVER_SUBEVENT_SET_NOTIFICATION_REGISTRATION                        0x27u

/**
 * @format 1244
 * @param subevent_code
 * @param map_cid
 * @param connection_id
 * @param notification_filter_mask
 */
#define MAP_ACCESS_SERVER_SUBEVENT_SET_NOTIFICATION_FILTER                              0x28u

/**
 * @format 121JV
 * @param subevent_code
 * @param map_cid
 * @param chat_state
 * @param last_activity_len
 * @param last_activity
 */
#define MAP_ACCESS_SERVER_SUBEVENT_SET_OWNER_STATUS                                     0x29u

/**
 * @format 121
 * @param subevent_code
 * @param map_cid
 * @param mas_instance_id
 */
#define MAP_ACCESS_SERVER_SUBEVENT_GET_MAS_INSTANCE_INFORMATION                          0x2Au

/**
 * @format 12422
 * @param subevent_code
 * @param map_cid
 * @param continuation
 * @param max_list_count
 * @param start_index
 */
#define MAP_ACCESS_SERVER_SUBEVENT_GET_FOLDER_LISTING_ITEM                               0x2Bu

/**
 * @format 12422JV
 * @param subevent_code
 * @param map_cid
 * @param continuation internal state set from app via map_access_server_send_get_put_response
 * @param max_list_count
 * @param list_start_offset
 * @param name_len
 * @param name
 */
#define MAP_ACCESS_SERVER_SUBEVENT_GET_MESSAGE_LISTING                                  0x2Cu

/**
 * @format 1242JVJVJVJV
 * @param subevent_code
 * @param map_cid
 * @param continuation internal state set from app via map_access_server_send_get_put_response
 * @param max_list_count
 * @param conversation_id_len
 * @param conversation_id
 * @param filter_recipient_len
 * @param filter_recipient
 * @param filter_period_begin_len
 * @param filter_period_begin
 * @param filter_period_end_len
 * @param filter_period_end
 */
#define MAP_ACCESS_SERVER_SUBEVENT_GET_CONVERSATION_LISTING                                 0x2Du


/**
 * @format 121BH1
 * @param subevent_code
 * @param map_cid
 * @param status
 * @param bd_addr
 * @param con_handle
 * @param incoming
 */
#define MAP_NOTIFICATION_CLIENT_SUBEVENT_CONNECTION_OPENED                                    0x40u

/**
 * @format 12
 * @param subevent_code
 * @param map_cid
*/
#define MAP_NOTIFICATION_CLIENT_SUBEVENT_CONNECTION_CLOSED                                    0x41u

/**
 * @format 121
 * @param subevent_code
 * @param map_cid
 * @param status
 */
#define MAP_NOTIFICATION_CLIENT_SUBEVENT_OPERATION_COMPLETED                                  0x42u

/**
 * @format 121BH1
 * @param subevent_code
 * @param map_cid
 * @param status
 * @param bd_addr
 * @param con_handle
 * @param incoming
 */
#define MAP_NOTIFICATION_SERVER_SUBEVENT_CONNECTION_OPENED                                          0x60u

/**
 * @format 12
 * @param subevent_code
 * @param map_cid
*/
#define MAP_NOTIFICATION_SERVER_SUBEVENT_CONNECTION_CLOSED                                          0x61u

/**
 * @format 121
 * @param subevent_code
 * @param map_cid
 * @param status
 */
#define MAP_NOTIFICATION_SERVER_SUBEVENT_OPERATION_COMPLETED                                        0x62u

/**
 * @format 1214
 * @param subevent_code
 * @param map_cid
 * @param mas_instance_id
 * @param length
 */
#define MAP_NOTIFICATION_SERVER_SUBEVENT_NOTIFICATION_EVENT                                         0x63u

// MESH Meta Event Group

/**
 * @format 1
 * @param subevent_code
 */
#define MESH_SUBEVENT_CAN_SEND_NOW                                          0x01u

/**
 * @format 11
 * @param subevent_code
 * @param status
 */
#define MESH_SUBEVENT_PB_TRANSPORT_PDU_SENT                                          0x02u

/**
 * @format 1121
 * @param subevent_code
 * @param status
 * @param pb_transport_cid
 * @param pb_type
 */
#define MESH_SUBEVENT_PB_TRANSPORT_LINK_OPEN                                         0x03u

/**
 * @format 112
 * @param subevent_code
 * @param pb_transport_cid
 * @param reason
 */
#define MESH_SUBEVENT_PB_TRANSPORT_LINK_CLOSED                                       0x04u

/**
 * @format 121
 * @param subevent_code
 * @param pb_transport_cid
 * @param attention_time in seconds
 */
#define MESH_SUBEVENT_PB_PROV_ATTENTION_TIMER                                        0x10u

/**
 * Device Role
 * @format 12
 * @param subevent_code
 * @param pb_transport_cid
 */
#define MESH_SUBEVENT_PB_PROV_START_EMIT_PUBLIC_KEY_OOB                              0x11u

/**
 * Device Role
 * @format 12
 * @param subevent_code
 * @param pb_transport_cid
 */
#define MESH_SUBEVENT_PB_PROV_STOP_EMIT_PUBLIC_KEY_OOB                               0x12u

/**
 * Device Role
 * @format 12
 * @param subevent_code
 * @param pb_transport_cid
 */
#define MESH_SUBEVENT_PB_PROV_INPUT_OOB_REQUEST                                      0x13u

/**
 * Device Role
 * @format 124
 * @param subevent_code
 * @param pb_transport_cid
 * @param output_oob number
 */
#define MESH_SUBEVENT_PB_PROV_START_EMIT_OUTPUT_OOB                                  0x15u

/**
 * Device Role
 * @format 12
 * @param subevent_code
 * @param pb_transport_cid
 */
#define MESH_SUBEVENT_PB_PROV_STOP_EMIT_OUTPUT_OOB                                   0x16u

/**
 * Provisioner Role
 * @format 12
 * @param subevent_code
 * @param pb_transport_cid
 */
#define MESH_SUBEVENT_PB_PROV_START_RECEIVE_PUBLIC_KEY_OOB                           0x17u

/**
 * Provisioner Role
 * @format 12
 * @param subevent_code
 * @param pb_transport_cid
 */
#define MESH_SUBEVENT_PB_PROV_STOP_RECEIVE_PUBLIC_KEY_OOB                            0x18u

/**
 * Provisioner Role
 * @format 12
 * @param subevent_code
 * @param pb_transport_cid
 */
#define MESH_SUBEVENT_PB_PROV_OUTPUT_OOB_REQUEST                                     0x19u

/**
 * Provisioner Role
 * @format 124
 * @param subevent_code
 * @param pb_transport_cid
 * @param output_oob number
 */
#define MESH_SUBEVENT_PB_PROV_START_EMIT_INPUT_OOB                                   0x1au

/**
 * Provisioner Role
 * @format 12
 * @param subevent_code
 * @param pb_transport_cid
 */
#define MESH_SUBEVENT_PB_PROV_STOP_EMIT_INPUT_OOB                                    0x1bu

/**
 * Provisioner Role
 * @format 1212111212
 * @param subevent_code
 * @param pb_transport_cid
 * @param num_elements
 * @param algorithms
 * @param public_key
 * @param static_oob_type
 * @param output_oob_size
 * @param output_oob_action
 * @param input_oob_size
 * @param input_oob_action
 */
#define MESH_SUBEVENT_PB_PROV_CAPABILITIES                                           0x1cu

/**
 * @format 12
 * @param subevent_code
 * @param pb_transport_cid
 */
#define MESH_SUBEVENT_PB_PROV_COMPLETE                                               0x1du

/**
 * @format 11
 * @param subevent_code
 * @param attention_time in seconds
 */
#define MESH_SUBEVENT_ATTENTION_TIMER                                                0x1eu

/**
 * @format 1H
 * @param subevent_code
 * @param con_handle
 */
#define MESH_SUBEVENT_PROXY_CONNECTED                                                0x20u

/**
 * @format 1H
 * @param subevent_code
 * @param con_handle
 */
#define MESH_SUBEVENT_PROXY_PDU_SENT                                                 0x21u

/**
 * @format 1H
 * @param subevent_code
 * @param con_handle
 */
#define MESH_SUBEVENT_PROXY_DISCONNECTED                                             0x22u

/**
 * @format 1H
 * @param subevent_code
 * @param con_handle
 */
#define MESH_SUBEVENT_MESSAGE_SENT                                                   0x23u

/**
 * @format 114411
 * @param subevent_code
 * @param element_index
 * @param model_identifier
 * @param state_identifier
 * @param reason
 * @param value
 */
#define MESH_SUBEVENT_STATE_UPDATE_BOOL                                              0x24u

/**
 * @format 114412
 * @param subevent_code
 * @param element_index
 * @param model_identifier
 * @param state_identifier
 * @param reason
 * @param value
 */
#define MESH_SUBEVENT_STATE_UPDATE_INT16                                              0x25u

// Mesh Client Events
/**
 * @format 11442
 * @param subevent_code
 * @param element_index
 * @param model_identifier
 * @param opcode
 * @param dest
 */
#define MESH_SUBEVENT_MESSAGE_NOT_ACKNOWLEDGED                                        0x30u

/**
 * @format 121114
 * @param subevent_code
 * @param dest
 * @param status
 * @param present_value
 * @param target_value       optional, if value > 0, than remaining_time_ms must be read
 * @param remaining_time_ms  
 */
#define MESH_SUBEVENT_GENERIC_ON_OFF                                                  0x31u

/**
 * @format 121224
 * @param subevent_code
 * @param dest
 * @param status
 * @param present_value
 * @param target_value       optional, if value > 0, than remaining_time_ms must be read
 * @param remaining_time_ms  
 */
#define MESH_SUBEVENT_GENERIC_LEVEL                                                   0x32u

/**
 * @format 1222211
 * @param subevent_code
 * @param dest
 * @param netkey_index
 * @param appkey_index
 * @param company_id
 * @param test_id
 * @param acknowledged
 */
#define MESH_SUBEVENT_HEALTH_PERFORM_TEST                                            0x33u

/**
 * @format 11
 * @param subevent_code
 * @param element_index
 */
#define MESH_SUBEVENT_HEALTH_ATTENTION_TIMER_CHANGED                                 0x34u

/**
 * @format 1211
 * @param subevent_code
 * @param dest
 * @param status
 * @param transition_time_gdtt  
 */
#define MESH_SUBEVENT_GENERIC_DEFAULT_TRANSITION_TIME                                0x35u

/**
 * @format 1211
 * @param subevent_code
 * @param dest
 * @param foundation_status
 * @param secure_network_beacon_state  
 */
#define MESH_SUBEVENT_CONFIGURATION_BEACON                                           0x36u

// Composition Data has variable of element descriptions, with two lists of model lists
// Use .. getters to access data
#define MESH_SUBEVENT_CONFIGURATION_COMPOSITION_DATA                                 0x37u

/**
 * @format 1211
 * @param subevent_code
 * @param dest
 * @param foundation_status
 * @param default_ttl  
 */
#define MESH_SUBEVENT_CONFIGURATION_DEFAULT_TTL                                      0x38u

/**
 * @format 1211
 * @param subevent_code
 * @param dest
 * @param foundation_status
 * @param gatt_proxy_state  
 */
#define MESH_SUBEVENT_CONFIGURATION_GATT_PROXY                                       0x39u

/**
 * @format 121111
 * @param subevent_code
 * @param dest
 * @param foundation_status
 * @param relay
 * @param retransmit_count                          the number of times that packet is transmitted for each packet that is relayed.
 * @param retransmit_interval_ms                    retransmission interval in ms
 */
#define MESH_SUBEVENT_CONFIGURATION_RELAY                                            0x40u


/**
 * @format 12122111114
 * @param subevent_code
 * @param dest                                      element_address
 * @param foundation_status
 * @param publish_address
 * @param appkey_index
 * @param credential_flag
 * @param publish_ttl
 * @param publish_period
 * @param publish_retransmit_count
 * @param publish_retransmit_interval_steps
 * @param model_identifier
 */
#define MESH_SUBEVENT_CONFIGURATION_MODEL_PUBLICATION                                0x41u

/**
 * @format 12124
 * @param subevent_code
 * @param dest
 * @param foundation_status
 * @param address  
 * @param model_identifier
 */
#define MESH_SUBEVENT_CONFIGURATION_MODEL_SUBSCRIPTION                               0x42u

/**
 * @format 1214112
 * @param subevent_code
 * @param dest
 * @param foundation_status
 * @param model_identifier
 * @param num_subscription_addresses
 * @param subscription_address_pos
 * @param subscription_address_item
 */
#define MESH_SUBEVENT_CONFIGURATION_MODEL_SUBSCRIPTION_LIST_ITEM                     0x43u   


/**
 * @format 121
 * @param subevent_code
 * @param dest
 * @param foundation_status
 */
#define MESH_SUBEVENT_CONFIGURATION_NETKEY_INDEX                                      0x44u

/**
 * @format 121112
 * @param subevent_code
 * @param dest
 * @param foundation_status
 * @param num_netkey_indexes
 * @param netkey_index_pos
 * @param netkey_index_item
 */
#define MESH_SUBEVENT_CONFIGURATION_NETKEY_INDEX_LIST_ITEM                             0x45u

/**
 * @format 12122
 * @param subevent_code
 * @param dest
 * @param foundation_status
 * @param netkey_index_item
 * @param appkey_index_item
 */
#define MESH_SUBEVENT_CONFIGURATION_APPKEY_INDEX                                       0x46u

/**
 * @format 12121122
 * @param subevent_code
 * @param dest
 * @param foundation_status
 * @param netkey_index
 * @param num_appkey_indexes
 * @param appkey_index_pos
 * @param netkey_index_item
 * @param appkey_index_item
 */
 #define MESH_SUBEVENT_CONFIGURATION_APPKEY_INDEX_LIST_ITEM                            0x47u

/**
 * @format 12121
 * @param subevent_code
 * @param dest
 * @param foundation_status
 * @param netkey_index_item
 * @param identity_status
 */
#define MESH_SUBEVENT_CONFIGURATION_NODE_IDENTITY                                      0x48u

/**
 * @format 12124
 * @param subevent_code
 * @param dest
 * @param foundation_status
 * @param appkey_index
 * @param model_identifier
 */
#define MESH_SUBEVENT_CONFIGURATION_MODEL_APP                                           0x49u

/**
 * @format 1214112
 * @param subevent_code
 * @param dest
 * @param foundation_status
 * @param model_id
 * @param num_appkey_indexes
 * @param appkey_index_pos
 * @param appkey_index_item
 */
#define MESH_SUBEVENT_CONFIGURATION_MODEL_APP_LIST_ITEM                                 0x50u

/**
 * @format 121
 * @param subevent_code
 * @param dest
 * @param foundation_status
 */
#define MESH_SUBEVENT_CONFIGURATION_NODE_RESET                                          0x51u

/**
 * @format 1211
 * @param subevent_code
 * @param dest
 * @param foundation_status
 * @param friend_state
 */
#define MESH_SUBEVENT_CONFIGURATION_FRIEND                                              0x52u

/**
 * @format 12121
 * @param subevent_code
 * @param dest
 * @param foundation_status
 * @param netkey_index
 * @param phase
 */
#define MESH_SUBEVENT_CONFIGURATION_KEY_REFRESH_PHASE                                   0x53u

/**
 * @format 121222122
 * @param subevent_code
 * @param dest
 * @param foundation_status
 * @param heartbeat_destination
 * @param count_S
 * @param period_S
 * @param ttl
 * @param features
 * @param netkey_index
 */
#define MESH_SUBEVENT_CONFIGURATION_HEARTBEAT_PUBLICATION                               0x54u

/**
 * @format 121222211
 * @param subevent_code
 * @param dest
 * @param foundation_status
 * @param heartbeat_destination
 * @param heartbeat_source
 * @param count_S
 * @param period_S
 * @param min_hops
 * @param max_hops
 */
#define MESH_SUBEVENT_CONFIGURATION_HEARTBEAT_SUBSCRIPTION                              0x55u

/**
 * @format 12123
 * @param subevent_code
 * @param dest
 * @param foundation_status
 * @param lpn_address
 * @param poll_timeout
 */
#define MESH_SUBEVENT_CONFIGURATION_LOW_POWER_NODE_POLL_TIMEOUT                         0x56u

/**
 * @format 12112
 * @param subevent_code
 * @param dest
 * @param foundation_status
 * @param transmit_count
 * @param transmit_interval_steps_ms
 */
#define MESH_SUBEVENT_CONFIGURATION_NETWORK_TRANSMIT                                    0x57u


/**
 * @format 1H1
 * @param subevent_code
 * @param con_handle
 * @param status
*/
#define LEAUDIO_SUBEVENT_OTS_SERVER_CONNECTED                                        0x90u

/**
 * @format 1H
 * @param subevent_code
 * @param con_handle
*/
#define LEAUDIO_SUBEVENT_OTS_SERVER_DISCONNECTED                                     0x91u

/**
 * @format 1H11JV
 * @param subevent_code
 * @param con_handle
 * @param filter_index
 * @param filter_type
 * @param data_length
 * @param data
 */
#define LEAUDIO_SUBEVENT_OTS_SERVER_FILTER                                          0x92u


/**
 * @format 1H2144
 * @param subevent_code
 * @param con_handle
 * @param ots_cid
 * @param status
 * @param oacp_features
 * @param olcp_features
*/
#define LEAUDIO_SUBEVENT_OTS_CLIENT_CONNECTED                                        0x96u

/**
 * @format 1H21
 * @param subevent_code
 * @param con_handle
 * @param ots_cid
 * @param status
*/
#define LEAUDIO_SUBEVENT_OTS_CLIENT_DISCONNECTED                                     0x97u

/**
 * @format 12121
 * @param subevent_code
 * @param ots_cid
 * @param ots_index
 * @param characteristic_uuid
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_OTS_CLIENT_WRITE_DONE                                       0x98u

/**
 * @format 12441
 * @param subevent_code
 * @param ots_cid
 * @param oacp_features
 * @param olcp_features
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_OTS_CLIENT_FEATURES                                        0x99u

/**
 * @format 12JV1
 * @param subevent_code
 * @param ots_cid
 * @param value_len
 * @param value
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_OTS_CLIENT_OBJECT_NAME                                      0x9Au

/**
 * @format 12JV1
 * @param subevent_code
 * @param ots_cid
 * @param value_len
 * @param value
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_OTS_CLIENT_OBJECT_TYPE                                      0x9Bu

/**
 * @format 12441
 * @param subevent_code
 * @param ots_cid
 * @param current_size
 * @param allocated_size
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_OTS_CLIENT_OBJECT_SIZE                                      0x9Cu

/**
 * @format 122111111
 * @param subevent_code
 * @param ots_cid
 * @param year
 * @param month
 * @param day
 * @param hours
 * @param minutes
 * @param seconds
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_OTS_CLIENT_OBJECT_FIRST_CREATED                             0x9Du

/**
 * @format 122111111
 * @param subevent_code
 * @param ots_cid
 * @param year
 * @param month
 * @param day
 * @param hours
 * @param minutes
 * @param seconds
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_OTS_CLIENT_OBJECT_LAST_MODIFIED                             0x9Eu

/**
 * @format 12JV1
 * @param subevent_code
 * @param ots_cid
 * @param value_len
 * @param value
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_OTS_CLIENT_OBJECT_ID                                        0x9Fu

/**
 * @format 1241
 * @param subevent_code
 * @param ots_cid
 * @param bitmask
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_OTS_CLIENT_OBJECT_PROPERTIES                                0xA1u

/**
 * @format 1211JV1
 * @param subevent_code
 * @param ots_cid
 * @param index
 * @param type
 * @param value_len
 * @param value
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_OTS_CLIENT_FILTER                                            0xA2u

/**
 * @format 121JV1
 * @param subevent_code
 * @param ots_cid
 * @param flags
 * @param id_len
 * @param id
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_OTS_CLIENT_OBJECT_CHANGED                                   0xA3u

/**
 * @format 12111
 * @param subevent_code
 * @param ots_cid
 * @param opcode
 * @param result_code
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_OTS_CLIENT_OLCP_RESPONSE                                    0xA4u
 
/**
 * @format 12111
 * @param subevent_code
 * @param ots_cid
 * @param opcode
 * @param result_code
 * @param att_status
*/
#define LEAUDIO_SUBEVENT_OTS_CLIENT_OACP_RESPONSE                                    0xA5u

/**
 * @format 121444
 * @param subevent_code
 * @param ots_cid
 * @param state
 * @param length
 * @param offset
 * @param bytes_transferred_num
*/
#define LEAUDIO_SUBEVENT_OTS_CLIENT_DATA_CHUNK                                       0xA6u

/**
 * @format 122
 * @param subevent_code
 * @param ots_cid
 * @param characterictic_uuid
 */
#define LEAUDIO_SUBEVENT_OTS_CLIENT_TIMEOUT                                          0xA7u




#endif
