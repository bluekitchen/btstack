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

#define BTSTACK_FILE__ "map_access_client.c"

#include "btstack_config.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "hci_cmd.h"
#include "btstack_debug.h"
#include "hci.h"
#include "btstack_memory.h"
#include "bluetooth_sdp.h"
#include "btstack_event.h"

#include "classic/goep_client.h"
#include "classic/obex.h"
#include "classic/obex_parser.h"
#include "classic/sdp_client.h"
#include "classic/sdp_client_rfcomm.h"
#include "classic/sdp_util.h"

#include "classic/map_access_client.h"
#include "classic/map_util.h"
#include "hci_event_builder.h"

#define MAP_MAX_NUM_ENTRIES 1024

#define event_init(evb, packet, size, event, subevent) log_debug("hci_event_builder_init(evb:%s, packet:%s, size:%u, event:%s, subevent:%s)",#evb,#packet,size, #event, #subevent); hci_event_builder_init(evb, packet, size, event, subevent);  
#define event_add_08(evb, value)                       log_debug("hci_event_builder_add_08(evb:%s, value:0x%02X)", #evb, value);                                                    hci_event_builder_add_08(evb, value);                        
#define event_add_16(evb, value)                       log_debug("hci_event_builder_add_16(evb:%s, value:0x%04X)", #evb, value);                                                    hci_event_builder_add_16(evb, value);                        
#define event_add_32(evb, value)                       log_debug("hci_event_builder_add_32(evb:%s, value:0x%08X)", #evb, value);                                                    hci_event_builder_add_32(evb, value);                        
#define event_add_bd_addr(evb, bd_addr)                log_debug("hci_event_builder_add_bd_addr(evb:%s, bd_addr:%s)", #evb, bd_addr_to_str(bd_addr));                               hci_event_builder_add_bd_addr(evb, bd_addr);                 
#define event_add_con_handle(evb, con_handle)          log_debug("hci_event_builder_add_con_handle(evb:%s, con_handle:0x%04X)", #evb, con_handle);                                  hci_event_builder_add_con_handle(evb, con_handle);           
#define event_emit(evb, client_handler)                log_debug("hci_event_builder_emit_event(evb:%s, client_handler:%s(%p))", #evb, #client_handler, client_handler);             hci_event_builder_emit_event(evb, client_handler);           
                                                                                                                                                                                                                           


 // map access service bb582b40-420c-11db-b0de-0800200c9a66
static const uint8_t map_access_client_service_uuid[] = { 0xbb, 0x58, 0x2b, 0x40, 0x42, 0xc, 0x11, 0xdb, 0xb0, 0xde, 0x8, 0x0, 0x20, 0xc, 0x9a, 0x66 };
static uint32_t map_access_client_supported_features = 0xFFFFFFFF;

#define SET_STATE(mac, new_state) do { log_debug("SET_STATE: %s (%u)", #new_state, new_state); set_state(mac, new_state); } while (0)
static void set_state(map_access_client_t* mac, map_access_client_state_t new_state) {
    switch (new_state) {
    case MAP_INIT:
    case MAP_CONNECTED:
    case MAP_W4_CONNECT_RESPONSE:
        mac->handle_can_send_now = NULL;
        break;
    default:
        break;
    }
    mac->state = new_state;
}


static btstack_linked_list_t map_access_clients;

static void map_access_client_emit_connected_event(map_access_client_t* context, uint8_t status) {
    uint8_t packet[15];
    hci_event_builder_context_t evb;
    event_init(&evb, packet, sizeof(packet), HCI_EVENT_MAP_META, MAP_SUBEVENT_CONNECTION_OPENED);
    event_add_16(&evb, context->goep_client.cid);
    event_add_08(&evb, status);
    event_add_bd_addr(&evb, context->bd_addr);
    event_add_con_handle(&evb, context->con_handle);
    event_add_08(&evb, context->incoming);
    hci_dump_btstack_event(packet, hci_event_builder_get_length(&evb));
    (*context->client_handler)(HCI_EVENT_PACKET, 0, packet,hci_event_builder_get_length(&evb));
}

static void map_access_client_emit_connection_closed_event(map_access_client_t* context) {
    uint8_t packet[5];
    hci_event_builder_context_t evb;
    event_init(&evb, packet, sizeof(packet), HCI_EVENT_MAP_META, MAP_SUBEVENT_CONNECTION_CLOSED);
    event_add_16(&evb, context->goep_client.cid);
    hci_dump_btstack_event(packet, hci_event_builder_get_length(&evb));
    (*context->client_handler)(HCI_EVENT_PACKET, 0, packet,hci_event_builder_get_length(&evb));
}

static void map_access_client_emit_operation_complete_event(map_access_client_t* context, uint8_t status) {
    uint8_t packet[6];
    hci_event_builder_context_t evb;
    event_init(&evb, packet, sizeof(packet), HCI_EVENT_MAP_META, MAP_SUBEVENT_OPERATION_COMPLETED);
    event_add_16(&evb, context->goep_client.cid);
    event_add_08(&evb, status);
    hci_dump_btstack_event(packet, hci_event_builder_get_length(&evb));
    (*context->client_handler)(HCI_EVENT_PACKET, 0, packet,hci_event_builder_get_length(&evb));
}

static void map_access_client_emit_push_object_data_event(map_access_client_t* context, uint32_t cur_position, uint16_t buf_size) {
    uint8_t packet[11];
    hci_event_builder_context_t evb;
    event_init(&evb, packet, sizeof(packet), HCI_EVENT_MAP_META, MAP_CLIENT_SUBEVENT_PUSH_OBJECT_DATA);
    event_add_16(&evb, context->cid);
    event_add_32(&evb, cur_position);
    event_add_16(&evb, buf_size);
    hci_dump_btstack_event(packet, hci_event_builder_get_length(&evb));
    (*context->client_handler)(HCI_EVENT_PACKET, 0, packet,hci_event_builder_get_length(&evb));
}

// we re-use the goep cid as map cid, so both refer to the same object
static map_access_client_t* map_access_client_for_cid(uint16_t cid) {
    btstack_linked_list_iterator_t it;
    btstack_linked_list_iterator_init(&it, &map_access_clients);
    while (btstack_linked_list_iterator_has_next(&it)) {
        map_access_client_t* map_access_client = (map_access_client_t*)btstack_linked_list_iterator_next(&it);
        if (map_access_client->cid == cid) {
            return map_access_client;
        }
    }
    return NULL;
}

static map_access_client_t* map_access_client_for_map_cid(uint16_t map_cid) {
    return map_access_client_for_cid(map_cid);
}

static map_access_client_t* map_access_client_for_goep_cid(uint16_t goep_cid) {
    return map_access_client_for_cid(goep_cid);
}

static void map_access_client_parser_callback_connect(void* user_data, uint8_t header_id, uint16_t total_len, uint16_t data_offset, const uint8_t* data_buffer, uint16_t data_len) {
    map_access_client_t* client = (map_access_client_t*)user_data;
    switch (header_id) {
    case OBEX_HEADER_CONNECTION_ID:
        if (obex_parser_header_store(client->obex_header_buffer, sizeof(client->obex_header_buffer), total_len, data_offset, data_buffer, data_len) == OBEX_PARSER_HEADER_COMPLETE) {
            goep_client_set_connection_id(client->goep_client.cid, big_endian_read_32(client->obex_header_buffer, 0));
        }
        break;
    default:
        break;
    }
}

static void map_access_client_parser_callback_get_operation(void* user_data, uint8_t header_id, uint16_t total_len, uint16_t data_offset, const uint8_t* data_buffer, uint16_t data_len) {
    map_access_client_t* map_access_client = (map_access_client_t*)user_data;
    switch (header_id) {
    case OBEX_HEADER_SINGLE_RESPONSE_MODE:
        obex_parser_header_store(&map_access_client->obex_srm.srm_value, 1, total_len, data_offset, data_buffer, data_len);
        break;
    case OBEX_HEADER_SINGLE_RESPONSE_MODE_PARAMETER:
        obex_parser_header_store(&map_access_client->obex_srm.srmp_value, 1, total_len, data_offset, data_buffer, data_len);
        break;
    case OBEX_HEADER_NAME:
    case OBEX_HEADER_BODY:
    case OBEX_HEADER_END_OF_BODY:
        switch (map_access_client->state) {
        case MAP_W4_FOLDERS:
        case MAP_W4_MESSAGES_IN_FOLDER:
        case MAP_W4_CONVERSATION_LISTING:
            map_util_xml_parser_parse(&map_access_client->mu_parser,
                (uint8_t*)data_buffer,
                data_len);
            if (map_access_client->state == OBEX_HEADER_END_OF_BODY)
                map_util_xml_parser_parse(&map_access_client->mu_parser,
                    NULL, 0);
            break;
        case MAP_W4_SET_OWNER_STATUS_OK:
        case MAP_W4_SET_MESSAGE_STATUS:
            break;
        case MAP_W4_PUSH_MESSAGE_HANDLE:
            break;
        case MAP_W4_MESSAGE:
        case MAP_W4_MAS_INSTANCE_INFO:
        case MAP_W4_GET_OWNER_STATUS:
            map_access_client->client_handler(MAP_DATA_PACKET, map_access_client->goep_client.cid, (uint8_t*)data_buffer, data_len);
            break;

        default:
            printf("unexpected state: %d\n", map_access_client->state);
            btstack_unreachable();
            break;
        }
        break;
    default:
        // ignore other headers
        break;
    }
}

static void map_access_client_prepare_srm_header(map_access_client_t* map_access_client) {
    obex_srm_client_set_waiting(&map_access_client->obex_srm, map_access_client->flow_control_enabled);
    obex_srm_client_prepare_header(&map_access_client->obex_srm, map_access_client->goep_client.cid);
}

static void prepare_obex_operation(map_access_client_t* client, uint8_t op) {
    obex_parser_callback_t callback;

    switch (op) {
    case OBEX_OPCODE_GET:
    case OBEX_OPCODE_PUT:
    case OBEX_OPCODE_SETPATH:
        callback = map_access_client_parser_callback_get_operation;
        break;
    case OBEX_OPCODE_CONNECT:
        callback = map_access_client_parser_callback_connect;
        break;
    default:
        callback = NULL;
        break;
    }

    obex_parser_init_for_response(&client->obex_parser, op, callback, client);
    obex_srm_client_reset_fields(&client->obex_srm);
    client->obex_parser_waiting_for_response = true;
}

/*
* @brief internal helper function for serialisation of Map Access Client APP-Parameters
*/
static void app_param_08(uint8_t type, uint8_t* param_08, uint8_t* application_parameters, uint16_t* pos) {
    if (param_08) {
        application_parameters[(*pos)++] = type;
        application_parameters[(*pos)++] = 1;
        application_parameters[(*pos)++] = *param_08;
    }
}
/*
* @brief internal helper function for serialisation of Map Access Client APP-Parameters
*/
static void app_param_16(uint8_t type, uint16_t* param_16, uint8_t* application_parameters, uint16_t* pos) {
    if (param_16) {
        application_parameters[(*pos)++] = type;
        application_parameters[(*pos)++] = 2;
        big_endian_store_16(application_parameters, *pos, *param_16);
        *pos += 2;
    }
}
/*
* @brief internal helper function for serialisation of Map Access Client APP-Parameters
*/
static void app_param_32(uint8_t type, uint32_t* param_32, uint8_t* application_parameters, uint16_t* pos) {
    if (param_32) {
        application_parameters[(*pos)++] = type;
        application_parameters[(*pos)++] = 4;
        big_endian_store_32(application_parameters, *pos, *param_32);
        *pos += 4;
    }
}
/*
* @brief internal helper function for serialisation of Map Access Client APP-Parameters
*/
static void app_param_str(uint8_t type, void* param_str, size_t param_str_size, uint8_t* application_parameters, uint16_t* pos) {
    if (param_str) {
        uint8_t len = btstack_min((uint32_t)param_str_size, (uint32_t)strlen((char*)param_str));
        application_parameters[(*pos)++] = type;
        application_parameters[(*pos)++] = len;
        memcpy(&application_parameters[*pos], param_str, len);
        *pos += len;
    }
}
/*
* @brief internal helper function for serialisation of Map Access Client APP-Parameters
*/
static void app_param_bytes(uint8_t type, void* param, size_t param_size, uint8_t* application_parameters, uint16_t* pos) {
    if (param) {
        uint8_t len = (uint8_t)param_size;
        application_parameters[(*pos)++] = type;
        application_parameters[(*pos)++] = len;
        memcpy(&application_parameters[*pos], param, len);
        *pos += len;
    }
}

/*
* @brief API: internal boilder plate guard rails for API calls from APP
*/
static map_access_client_t* api_init(uint16_t map_cid, uint8_t* status) {
    map_access_client_t* map_access_client = map_access_client_for_map_cid(map_cid);
    if (map_access_client == NULL) {
        *status = ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER;
            return NULL;
    } else if (map_access_client->state != MAP_CONNECTED) {
        *status = BTSTACK_BUSY;
            return NULL;
    }
    else {
        map_access_client->request_number = 0;
        *status = ERROR_CODE_SUCCESS;
            return map_access_client;
    }
}

enum repeat { one_time = false, repeat = true };

/*
* @brief API: internal boilder plate API calls internal state progression
*/
static void prepare_W2_send(map_access_client_t* mac, void (*handler)(map_access_client_t* mac), map_access_client_state_t state) {
    mac->handle_can_send_now = handler;
    mac->state = state;
}

static void prepare_W4_response(map_access_client_t* map_access_client, map_access_client_state_t state, uint8_t OBEX_opcode) {
    map_access_client->state = state;
    prepare_obex_operation(map_access_client, OBEX_opcode);
    if (state != MAP_CONNECTED) {
        map_access_client->request_number++;
    }
    goep_client_execute(map_access_client->goep_client.cid);
}
/*
* MAP Disconnect
*/
static void can_send_now_handler_disconnect(map_access_client_t* map_access_client) {
    goep_client_request_create_disconnect(map_access_client->goep_client.cid);
    // prepare response
    prepare_obex_operation(map_access_client, OBEX_OPCODE_DISCONNECT);
    SET_STATE(map_access_client, MAP_W4_DISCONNECT_RESPONSE);
    obex_srm_client_init(&map_access_client->obex_srm);
    // send packet
    goep_client_execute(map_access_client->goep_client.cid);
}

uint8_t map_access_client_disconnect(uint16_t map_cid) {
    uint8_t status; map_access_client_t* map_access_client = api_init(map_cid, &status);
    if (map_access_client) {
        prepare_W2_send(map_access_client, can_send_now_handler_disconnect, MAP_W2_SEND_DISCONNECT_REQUEST);
        goep_client_request_can_send_now(map_access_client->goep_client.cid);
    }
    return status;
}

/*
* MAP Update Inbox
*/
static void can_send_now_handler_update_inbox(map_access_client_t* map_access_client) {
    goep_client_request_create_put(map_access_client->goep_client.cid);
    goep_client_header_add_type(map_access_client->goep_client.cid, "x-bt/MAP-messageUpdate");

    goep_client_body_add_static(map_access_client->goep_client.cid, (uint8_t*)"0", 1);
    SET_STATE(map_access_client, MAP_W4_UPDATE_INBOX);
    // prepare response
    prepare_obex_operation(map_access_client, OBEX_OPCODE_PUT);
    obex_srm_client_init(&map_access_client->obex_srm);
    map_access_client->request_number++;
    // send packet
    goep_client_execute(map_access_client->goep_client.cid);
}

uint8_t map_access_client_update_inbox(uint16_t map_cid) {
    uint8_t status; map_access_client_t* map_access_client = api_init(map_cid, &status);
    if (map_access_client) {
        prepare_W2_send(map_access_client, can_send_now_handler_update_inbox, MAP_W2_SEND_UPDATE_INBOX);
        goep_client_request_can_send_now(map_access_client->goep_client.cid);
    }
    return status;
}

/*
* MAP get_folder_listing
*/
static void can_send_now_handler_get_folder_listing(map_access_client_t* map_access_client) {
    goep_client_request_create_get(map_access_client->goep_client.cid);
    if (map_access_client->request_number == 0) {
        obex_srm_client_init(&map_access_client->obex_srm);
        map_access_client_prepare_srm_header(map_access_client);
        goep_client_header_add_type(map_access_client->goep_client.cid, "x-obex/folder-listing");
    }
    SET_STATE(map_access_client, MAP_W4_FOLDERS);
    prepare_obex_operation(map_access_client, OBEX_OPCODE_GET);
    map_access_client->request_number++;
    goep_client_execute(map_access_client->goep_client.cid);
}

uint8_t map_access_client_get_folder_listing(uint16_t map_cid) {
    uint8_t status; map_access_client_t* map_access_client = api_init(map_cid, &status);
    if (map_access_client) {
        prepare_W2_send(map_access_client, can_send_now_handler_get_folder_listing, MAP_W2_SEND_GET_FOLDERS);
        map_util_xml_parser_init(&map_access_client->mu_parser,
            MAP_UTIL_PARSER_TYPE_FOLDER_LISTING,
            map_access_client->client_handler,
            map_cid);
        goep_client_request_can_send_now(map_access_client->goep_client.cid);
    }
    return status;
}


/*
* MAP get_message_listing
*/
static void can_send_now_handler_get_message_listing(map_access_client_t* map_access_client) {
    union mac_opts_u* mac_opts = map_access_client->mac_opts;
    uint8_t application_parameters[100];
    uint16_t pos = 0;

    goep_client_request_create_get(map_access_client->goep_client.cid);
    if (map_access_client->request_number == 0) {
        obex_srm_client_init(&map_access_client->obex_srm);
        map_access_client_prepare_srm_header(map_access_client);
        goep_client_header_add_type(map_access_client->goep_client.cid, "x-bt/MAP-msg-listing");

        if (mac_opts) {
            get_messages_listing_t* opts = &mac_opts->get_messages_listing;

            /* folder_name */
            if (opts->folder_name) {
                goep_client_header_add_name(map_access_client->goep_client.cid, opts->folder_name);
            }

            /* ConversationID */
            app_param_str((uint8_t)MAP_APP_PARAM_CONVERSATION_ID, opts->ConversationID, sizeof(*opts->ConversationID), application_parameters, &pos);

            /* MaxListCount */
            app_param_16(MAP_APP_PARAM_MAX_LIST_COUNT, opts->MaxListCount, application_parameters, &pos);

            /* ListStartOffset */
            app_param_bytes(MAP_APP_PARAM_LIST_START_OFFSET, opts->ListStartOffset, sizeof(*opts->ListStartOffset), application_parameters, &pos);

            /* SubjectLength */
            app_param_08((uint8_t)MAP_APP_PARAM_SUBJECT_LENGTH, opts->SubjectLength, application_parameters, &pos);

            /* ParameterMask */
            app_param_32((uint8_t)MAP_APP_PARAM_PARAMETER_MASK, opts->ParameterMask, application_parameters, &pos);

            /* FilterMessageType */
            app_param_08((uint8_t)MAP_APP_PARAM_FILTER_MESSAGE_TYPE, opts->FilterMessageType, application_parameters, &pos);

            /* FilterPeriodBegin */
            app_param_str((uint8_t)MAP_APP_PARAM_FILTER_PERIOD_BEGIN, opts->FilterPeriodBegin, sizeof(*opts->FilterPeriodBegin), application_parameters, &pos);

            /* FilterPeriodEnd */
            app_param_str((uint8_t)MAP_APP_PARAM_FILTER_PERIOD_END, opts->FilterPeriodEnd, sizeof(*opts->FilterPeriodEnd), application_parameters, &pos);

            /* FilterReadStatus */
            app_param_08((uint8_t)MAP_APP_PARAM_FILTER_READ_STATUS, opts->FilterReadStatus, application_parameters, &pos);

            /* FilterRecipient */
            app_param_str((uint8_t)MAP_APP_PARAM_FILTER_RECIPIENT, opts->FilterRecipient, sizeof(*opts->FilterRecipient), application_parameters, &pos);

            /* FilterOriginator */
            app_param_str((uint8_t)MAP_APP_PARAM_FILTER_ORIGINATOR, opts->FilterOriginator, sizeof(*opts->FilterOriginator), application_parameters, &pos);

            /* FilterPriority */
            app_param_08((uint8_t)MAP_APP_PARAM_FILTER_PRIORITY, opts->FilterPriority, application_parameters, &pos);

            /* FilterMessageHandle */
            app_param_str((uint8_t)MAP_APP_PARAM_FILTER_MESSAGE_HANDLE, opts->FilterMessageHandle, sizeof(*opts->FilterMessageHandle), application_parameters, &pos);
        }

        if (pos > 0) {
            goep_client_header_add_application_parameters(map_access_client->goep_client.cid, &application_parameters[0], pos);
        }
    }
    prepare_W4_response(map_access_client, MAP_W4_MESSAGES_IN_FOLDER, OBEX_OPCODE_GET);
}

uint8_t map_access_client_get_message_listing(uint16_t map_cid, get_messages_listing_t* opts) {
    uint8_t status; map_access_client_t* map_access_client = api_init(map_cid, &status);
    if (map_access_client) {
        prepare_W2_send(map_access_client, can_send_now_handler_get_message_listing, MAP_W2_SEND_GET_MESSAGE_LISTING);
        map_access_client->mac_opts = (union mac_opts_u*)opts;
        map_util_xml_parser_init(&map_access_client->mu_parser,
            MAP_UTIL_PARSER_TYPE_MESSAGE_LISTING,
            map_access_client->client_handler,
            map_cid);
        goep_client_request_can_send_now(map_access_client->goep_client.cid);
    }
    return status;
}

uint8_t map_access_client_next_packet(uint16_t map_cid) {
    uint8_t status; map_access_client_t* map_access_client = api_init(map_cid, &status);
    if (map_access_client) {
        if (map_access_client->flow_wait_for_user == false) {
            return ERROR_CODE_SUCCESS;
        }
        switch (map_access_client->state) {
        case MAP_W2_SEND_GET_MESSAGE_LISTING:
            goep_client_request_can_send_now(map_access_client->goep_client.cid);
            break;
        default:
            break;
        }
    }
    return status;
}

uint8_t map_access_client_set_flow_control_mode(uint16_t map_cid, int enable) {
    uint8_t status; map_access_client_t* map_access_client = api_init(map_cid, &status);
    if (map_access_client) {
        switch (map_access_client->state) {
        case MAP_CONNECTED:
        case MAP_W4_MESSAGE:
            map_access_client->flow_control_enabled = enable;
            return ERROR_CODE_SUCCESS;
        default:
            return BTSTACK_BUSY;
        }
    }
    return status;
}

/*
* MAP_W2_SEND_CONNECT_REQUEST
*/
static void can_send_now_handler_connect_request(map_access_client_t* map_access_client) {
    uint8_t application_parameters[6];
    uint16_t pos = 0;
    goep_client_request_create_connect(map_access_client->goep_client.cid, OBEX_VERSION, 0, OBEX_MAX_PACKETLEN_DEFAULT);
    goep_client_header_add_target(map_access_client->goep_client.cid, map_access_client_service_uuid, 16);

    if (goep_client_get_map_supported_features(map_access_client->goep_client.cid) != MAP_FEATURES_NOT_PRESENT) {
        app_param_32((uint8_t)MAP_APP_PARAM_MAP_SUPPORTED_FEATURES, &map_access_client_supported_features, application_parameters, &pos);
        goep_client_header_add_application_parameters(map_access_client->goep_client.cid, &application_parameters[0], 6);
    }

    SET_STATE(map_access_client, MAP_W4_CONNECT_RESPONSE);
    prepare_obex_operation(map_access_client, OBEX_OPCODE_CONNECT);
    obex_srm_client_init(&map_access_client->obex_srm);
    map_access_client->obex_parser_waiting_for_response = true;
    goep_client_execute(map_access_client->goep_client.cid);
}

/*
* MAP_W2_SET_PATH_ELEMENT
*/
static void can_send_now_handler_set_path_element(map_access_client_t* map_access_client) {
    uint8_t path_element[20];
    uint16_t path_element_start, path_element_len;
    int done;

    path_element_start = map_access_client->set_path_offset;
    while (map_access_client->current_folder[map_access_client->set_path_offset] != '\0' &&
        map_access_client->current_folder[map_access_client->set_path_offset] != '/') {
        map_access_client->set_path_offset++;
    }
    path_element_len = map_access_client->set_path_offset - path_element_start;
    memcpy(path_element, &map_access_client->current_folder[path_element_start], path_element_len);
    path_element[path_element_len] = 0;

    if (map_access_client->current_folder[map_access_client->set_path_offset] == '/') {
        map_access_client->set_path_offset++;
    }

    done = map_access_client->current_folder[map_access_client->set_path_offset] == '\0';
    log_info("Path element '%s', done %u", path_element, done);
    UNUSED(done);

    goep_client_request_create_set_path(map_access_client->goep_client.cid, 1 << 1);
    goep_client_header_add_name(map_access_client->goep_client.cid, (const char*)path_element);
    SET_STATE(map_access_client, MAP_W4_SET_PATH_ELEMENT_COMPLETE);
    prepare_obex_operation(map_access_client, OBEX_OPCODE_SETPATH);
    obex_srm_client_init(&map_access_client->obex_srm);
    map_access_client->request_number++;
    goep_client_execute(map_access_client->goep_client.cid);
}

/*
* MAP_W2_SET_PATH_ROOT
*/
static void can_send_now_handler_set_path_root(map_access_client_t* map_access_client) {
    goep_client_request_create_set_path(map_access_client->goep_client.cid, 1 << 1);
    goep_client_header_add_name(map_access_client->goep_client.cid, "");
    SET_STATE(map_access_client, MAP_W4_SET_PATH_ROOT_COMPLETE);
    map_access_client->handle_can_send_now = can_send_now_handler_set_path_element;
    prepare_obex_operation(map_access_client, OBEX_OPCODE_SETPATH);
    obex_srm_client_init(&map_access_client->obex_srm);
    map_access_client->request_number++;
    goep_client_execute(map_access_client->goep_client.cid);
}

uint8_t map_access_client_set_path(uint16_t map_cid, const char* path) {
    uint8_t status;
    map_access_client_t* map_access_client = api_init(map_cid, &status);
    if (map_access_client) {
        prepare_W2_send(map_access_client, can_send_now_handler_set_path_root, MAP_W2_SET_PATH_ROOT);
        map_access_client->current_folder = path;
        map_access_client->set_path_offset = 0;
        goep_client_request_can_send_now(map_access_client->goep_client.cid);
    }
    return status;
}

/*
* MAP_W2_SEND_GET_MESSAGE_WITH_HANDLE
*/
static void can_send_now_handler_get_message_with_handle(map_access_client_t* map_access_client) {
    uint8_t application_parameters[100];
    uint8_t charset = (uint8_t)MAP_APP_PARAM_SUB_CHARSET_UTF_8;
    uint16_t pos = 0;
    char handle_or_id_to_str_buffer[MAP_CONVERSATION_ID_SIZE * 2 + 1];

    goep_client_request_create_get(map_access_client->goep_client.cid);
    if (map_access_client->request_number == 0) {
        obex_srm_client_init(&map_access_client->obex_srm);
        map_access_client_prepare_srm_header(map_access_client);

        map_message_handle_to_str(handle_or_id_to_str_buffer, map_access_client->message_handle);
        goep_client_header_add_name(map_access_client->goep_client.cid, handle_or_id_to_str_buffer);
        goep_client_header_add_type(map_access_client->goep_client.cid, "x-bt/message");

        app_param_08((uint8_t)MAP_APP_PARAM_ATTACHMENT, &map_access_client->message_attachment, application_parameters, &pos);
        app_param_08((uint8_t)MAP_APP_PARAM_CHARSET, &charset, application_parameters, &pos);

        goep_client_header_add_application_parameters(map_access_client->goep_client.cid, &application_parameters[0], pos);
    }
    else {
        map_access_client_prepare_srm_header(map_access_client);
    }

    SET_STATE(map_access_client, MAP_W4_MESSAGE);
    map_access_client->flow_next_triggered = 0;
    //map_access_client->flow_wait_for_user = false;
    prepare_obex_operation(map_access_client, OBEX_OPCODE_GET);
    map_access_client->request_number++;
    goep_client_execute(map_access_client->goep_client.cid);
}

uint8_t map_access_client_get_message_with_handle(uint16_t map_cid, const map_message_handle_t map_message_handle, uint8_t with_attachment) {
    uint8_t status;
    map_access_client_t* map_access_client = api_init(map_cid, &status);
    if (map_access_client) {
        prepare_W2_send(map_access_client, can_send_now_handler_get_message_with_handle, MAP_W2_SEND_GET_MESSAGE_WITH_HANDLE);
        memcpy(map_access_client->message_handle, map_message_handle, MAP_MESSAGE_HANDLE_SIZE);
        map_access_client->message_attachment = with_attachment;
        goep_client_request_can_send_now(map_access_client->goep_client.cid);
    }
    return status;
}

/*
* MAP_W2_SEND_PUSH_MESSAGE
*/
static void can_send_now_handler_push_message(map_access_client_t* map_access_client) {
    uint8_t application_parameters[100];
    uint8_t charset = (uint8_t) MAP_APP_PARAM_SUB_CHARSET_UTF_8;
    uint16_t pos = 0;
    union mac_opts_u* mac_opts = map_access_client->mac_opts;

    goep_client_request_create_put(map_access_client->goep_client.cid);
    if (map_access_client->request_number == 0) {
        obex_srm_client_init(&map_access_client->obex_srm);
        map_access_client_prepare_srm_header(map_access_client);
        goep_client_header_add_type(map_access_client->goep_client.cid, "x-bt/message");
        goep_client_header_add_length(map_access_client->goep_client.cid, map_access_client->msg_body_size);

        if (mac_opts) {
            push_message_t* opts = &mac_opts->push_message;
            app_param_08((uint8_t)MAP_APP_PARAM_CHARSET, &charset, application_parameters, &pos);
            goep_client_header_add_name(map_access_client->goep_client.cid, (const char*) opts->name_header);
            app_param_str((uint8_t)MAP_APP_PARAM_MESSAGE_HANDLE, opts->Message_Handle, sizeof(*opts->Message_Handle), application_parameters, &pos);
            app_param_08((uint8_t)MAP_APP_PARAM_ATTACHMENT, opts->Attachment, application_parameters, &pos);
            app_param_08((uint8_t)MAP_APP_PARAM_MODIFY_TEXT, opts->ModifyText, application_parameters, &pos);
            app_param_str((uint8_t)MAP_APP_PARAM_CONVERSATION_ID, opts->ConversationID, sizeof(*opts->ConversationID), application_parameters, &pos);
            goep_client_header_add_application_parameters(map_access_client->goep_client.cid, &application_parameters[0], pos);
        }        
    }

    uint32_t used_space = 0;
    uint32_t chunk_pos = map_access_client->msg_body_total_pos - map_access_client->msg_body_offset;

    goep_client_body_fillup_static(map_access_client->goep_client.cid, map_access_client->msg_body + chunk_pos, map_access_client->msg_body_size - chunk_pos, &used_space);
    map_access_client->msg_body_total_pos += used_space;

    // state
    prepare_obex_operation(map_access_client, OBEX_OPCODE_PUT);  //opp_client_prepare_put_operation(opp_client);
    map_access_client->request_number++;
    if (map_access_client->msg_body_total_pos >= map_access_client->msg_body_size) {
        // if the object has been transferred completely
        // wait for the confirmation.
        SET_STATE(map_access_client, MAP_W4_PUSH_MESSAGE_HANDLE);
        map_access_client->handle_can_send_now = NULL;
        goep_client_execute_with_final_bit(map_access_client->goep_client.cid, true);
    }
    else {
        // there still is more data to transfer
        goep_client_execute_with_final_bit(map_access_client->goep_client.cid, false);

        if (map_access_client->obex_srm.srm_state == OBEX_SRM_CLIENT_STATE_ENABLED) {
            SET_STATE(map_access_client, MAP_W2_SEND_PUSH_MESSAGE);
        }
        else {
            SET_STATE(map_access_client, MAP_W4_PUSH_MESSAGE_HANDLE);
        }

        if (chunk_pos + used_space >= map_access_client->msg_body_size) {
            // we've used up all the data of the current chunk,
            // request the next one.
            uint16_t buf_size;
            map_access_client->msg_body = NULL;
            buf_size = goep_client_body_get_outgoing_buffer_len(map_access_client->goep_client.cid);
            map_access_client_emit_push_object_data_event(map_access_client, map_access_client->msg_body_total_pos, buf_size);
        }
        else {
            // we do have data readily available. If SRM is enabled
            // we immediately can request the next can_send.
            if (map_access_client->obex_srm.srm_state == OBEX_SRM_CLIENT_STATE_ENABLED) {
                goep_client_request_can_send_now(map_access_client->goep_client.cid);
            }
        }
    }
}

uint8_t map_access_client_push_message(uint16_t map_cid, const uint8_t* msg_body, const uint16_t msg_body_size, push_message_t* opts) {
    uint8_t status;
    map_access_client_t* map_access_client = api_init(map_cid, &status);
    if (map_access_client) {
        prepare_W2_send(map_access_client, can_send_now_handler_push_message, MAP_W2_SEND_PUSH_MESSAGE);
        map_access_client->msg_body = msg_body;
        map_access_client->msg_body_size = msg_body_size;
        map_access_client->mac_opts = (union mac_opts_u*)opts;
        goep_client_request_can_send_now(map_access_client->goep_client.cid);
    }
    return status;
}

/*
* MAP_W2_SEND_GET_CONVERSATION_LISTING
*/
static void can_send_now_handler_get_conversation_listing(map_access_client_t* map_access_client) {
    uint8_t application_parameters[100];
    uint16_t pos = 0;
    union mac_opts_u* mac_opts = map_access_client->mac_opts;

    goep_client_request_create_get(map_access_client->goep_client.cid);
    if (map_access_client->request_number == 0) {
        obex_srm_client_init(&map_access_client->obex_srm);
        map_access_client_prepare_srm_header(map_access_client);
        goep_client_header_add_type(map_access_client->goep_client.cid, "x-bt/MAP-convo-listing");

        if (mac_opts) {
            get_conversation_listing_t* opts = &mac_opts->get_conversation_listing;
            app_param_16(MAP_APP_PARAM_MAX_LIST_COUNT, opts->MaxListCount, application_parameters, &pos);
            app_param_16(MAP_APP_PARAM_LIST_START_OFFSET, opts->ListStartOffset, application_parameters, &pos);
            app_param_str((uint8_t)MAP_APP_PARAM_FILTER_LAST_ACTIVITY_BEGIN, opts->FilterLastActivityBegin, sizeof(*opts->FilterLastActivityBegin), application_parameters, &pos);
            app_param_str((uint8_t)MAP_APP_PARAM_FILTER_LAST_ACTIVITY_END, opts->FilterLastActivityEnd, sizeof(*opts->FilterLastActivityEnd), application_parameters, &pos);
            app_param_08((uint8_t)MAP_APP_PARAM_FILTER_READ_STATUS, opts->FilterReadStatus, application_parameters, &pos);
            app_param_str((uint8_t)MAP_APP_PARAM_FILTER_RECIPIENT, opts->FilterRecipient, sizeof(*opts->FilterRecipient), application_parameters, &pos);
            goep_client_header_add_application_parameters(map_access_client->goep_client.cid, &application_parameters[0], pos);
        }
    }

    SET_STATE(map_access_client, MAP_W4_CONVERSATION_LISTING);
    prepare_obex_operation(map_access_client, OBEX_OPCODE_GET);
    map_access_client->request_number++;
    goep_client_execute(map_access_client->goep_client.cid);
}

uint8_t map_access_client_get_conversation_listing(uint16_t map_cid, get_conversation_listing_t* opts) {
    uint8_t status;
    map_access_client_t* map_access_client = api_init(map_cid, &status);
    if (map_access_client) {
        prepare_W2_send(map_access_client, can_send_now_handler_get_conversation_listing, MAP_W2_SEND_GET_CONVERSATION_LISTING);
        map_access_client->mac_opts = (union mac_opts_u*) opts;
        map_util_xml_parser_init(&map_access_client->mu_parser,
            MAP_UTIL_PARSER_TYPE_CONVERSATION_LISTING,
            map_access_client->client_handler,
            map_cid);
        goep_client_request_can_send_now(map_access_client->goep_client.cid);
    }
    return status;
}

/*
* Handle set message status
*/
static void can_send_now_handler_set_message_status(map_access_client_t* map_access_client) {
    uint8_t application_parameters[100];
    uint16_t pos = 0;
    union mac_opts_u* mac_opts = map_access_client->mac_opts;
    char handle_or_id_to_str_buffer[MAP_CONVERSATION_ID_SIZE * 2 + 1];

    goep_client_request_create_put(map_access_client->goep_client.cid);
    goep_client_header_add_type(map_access_client->goep_client.cid, "x-bt/messageStatus");

    map_message_handle_to_str(handle_or_id_to_str_buffer, map_access_client->message_handle);
    goep_client_header_add_name(map_access_client->goep_client.cid, handle_or_id_to_str_buffer);
    if (mac_opts) {
        message_status_t* opts = &mac_opts->message_status;
        app_param_08((uint8_t)MAP_APP_PARAM_STATUS_INDICATOR, (uint8_t *)opts->StatusIndicator, application_parameters, &pos);
        app_param_08((uint8_t)MAP_APP_PARAM_STATUS_VALUE, opts->StatusValue, application_parameters, &pos);
        app_param_str((uint8_t)MAP_APP_PARAM_EXTENDED_DATA, opts->ExtendedData, sizeof(*opts->ExtendedData), application_parameters, &pos);
    }

    goep_client_header_add_application_parameters(map_access_client->goep_client.cid, &application_parameters[0], pos);

    goep_client_body_add_static(map_access_client->goep_client.cid, (uint8_t*)"0", 1);
    SET_STATE(map_access_client, MAP_W4_SET_MESSAGE_STATUS);
    prepare_obex_operation(map_access_client, OBEX_OPCODE_PUT);
    map_access_client->request_number++;
    goep_client_execute(map_access_client->goep_client.cid);
}

uint8_t map_access_client_set_message_status(uint16_t map_cid, const map_message_handle_t map_message_handle, message_status_t* opts) {
    uint8_t status;
    map_access_client_t* map_access_client = api_init(map_cid, &status);
    if (map_access_client) {
        prepare_W2_send(map_access_client, can_send_now_handler_set_message_status, MAP_W2_SEND_SET_MESSAGE_STATUS);
        map_access_client->mac_opts = (union mac_opts_u*)opts;
        memcpy(map_access_client->message_handle, map_message_handle, MAP_MESSAGE_HANDLE_SIZE);
        goep_client_request_can_send_now(map_access_client->goep_client.cid);
    }
    return status;
}

/*
* Handle set owner status
*/
static void can_send_now_handler_set_owner_status(map_access_client_t* map_access_client) {
    uint8_t application_parameters[100];
    uint16_t pos = 0;
    char handle_or_id_to_str_buffer[MAP_CONVERSATION_ID_SIZE * 2 + 1];
    union mac_opts_u* mac_opts = map_access_client->mac_opts;

    goep_client_request_create_put(map_access_client->goep_client.cid);
    goep_client_header_add_type(map_access_client->goep_client.cid, "x-bt/ownerStatus");

    if (mac_opts) {
        owner_status_t* opts = &mac_opts->owner_status;
        if (opts->MapMessageHandle) {
            map_message_handle_to_str(handle_or_id_to_str_buffer, *opts->MapMessageHandle);
            goep_client_header_add_name(map_access_client->goep_client.cid, handle_or_id_to_str_buffer);
        }

        app_param_08((uint8_t)MAP_APP_PARAM_PRESENCE_AVAILABILITY, opts->PresenceAvailability, application_parameters, &pos);
        app_param_08((uint8_t)MAP_APP_PARAM_CHAT_STATE, opts->ChatState, application_parameters, &pos);
        app_param_str((uint8_t)MAP_APP_PARAM_LAST_ACTIVITY, opts->LastActivity, sizeof(*opts->LastActivity), application_parameters, &pos);
        goep_client_header_add_application_parameters(map_access_client->goep_client.cid, &application_parameters[0], pos);
    }
    goep_client_body_add_static(map_access_client->goep_client.cid, (uint8_t*)"0", 1);
    SET_STATE(map_access_client, MAP_W4_SET_OWNER_STATUS_OK);
    prepare_obex_operation(map_access_client, OBEX_OPCODE_PUT);
    map_access_client->request_number++;
    goep_client_execute(map_access_client->goep_client.cid);
}

uint8_t map_access_client_set_owner_status(uint16_t map_cid, owner_status_t* opts) {
    uint8_t status;
    map_access_client_t* map_access_client = api_init(map_cid, &status);
    if (map_access_client) {
        prepare_W2_send(map_access_client, can_send_now_handler_set_owner_status, MAP_W2_SEND_SET_OWNER_STATUS);
        map_access_client->mac_opts = (union mac_opts_u*)opts;
        goep_client_request_can_send_now(map_access_client->goep_client.cid);
    }
    return status;
}

/*
* Handle get owner status
*/
static void can_send_now_handler_get_owner_status(map_access_client_t* map_access_client) {
    uint8_t application_parameters[100];
    uint16_t pos = 0;
    char handle_or_id_to_str_buffer[MAP_CONVERSATION_ID_SIZE * 2 + 1];
    union mac_opts_u* mac_opts = map_access_client->mac_opts;

    if (map_access_client->request_number == 0) {
        obex_srm_client_init(&map_access_client->obex_srm);
        map_access_client_prepare_srm_header(map_access_client);
        goep_client_request_create_get(map_access_client->goep_client.cid);
        goep_client_header_add_type(map_access_client->goep_client.cid, "x-bt/ownerStatus");

        map_conversation_id_to_str(handle_or_id_to_str_buffer, map_access_client->message_handle);

        if (mac_opts) {
            owner_status_t* opts = &mac_opts->owner_status;
            app_param_str((uint8_t)MAP_APP_PARAM_CONVERSATION_ID, mac_opts->owner_status.ConversationID, sizeof(*opts->ConversationID), application_parameters, &pos);
            goep_client_header_add_application_parameters(map_access_client->goep_client.cid, &application_parameters[0], pos);
        }
    }
    SET_STATE(map_access_client, MAP_W4_GET_OWNER_STATUS);
    prepare_obex_operation(map_access_client, OBEX_OPCODE_PUT);
    map_access_client->request_number++;
    goep_client_execute(map_access_client->goep_client.cid);
}


uint8_t map_access_client_get_owner_status(uint16_t map_cid, owner_status_t* opts) {
    uint8_t status;
    map_access_client_t* map_access_client = api_init(map_cid, &status);
    if (map_access_client) {
        prepare_W2_send(map_access_client, can_send_now_handler_get_owner_status, MAP_W2_SEND_GET_OWNER_STATUS);
        map_access_client->mac_opts = (union mac_opts_u*)opts;
        goep_client_request_can_send_now(map_access_client->goep_client.cid);
    }
    return status;
}

/*
* Handle set notification
*/
static void can_send_now_handler_set_notification(map_access_client_t* map_access_client) {
    uint8_t application_parameters[100];
    uint16_t pos = 0;

    goep_client_request_create_put(map_access_client->goep_client.cid);
    goep_client_header_add_type(map_access_client->goep_client.cid, "x-bt/MAP-NotificationRegistration");

    app_param_08((uint8_t)MAP_APP_PARAM_NOTIFICATION_STATUS, &map_access_client->notifications_enabled, application_parameters, &pos);
    goep_client_header_add_application_parameters(map_access_client->goep_client.cid, &application_parameters[0], pos);
    goep_client_body_add_static(map_access_client->goep_client.cid, (uint8_t*)"0", 1);

    SET_STATE(map_access_client, MAP_W4_SET_NOTIFICATION);
    prepare_obex_operation(map_access_client, OBEX_OPCODE_PUT);
    obex_srm_client_init(&map_access_client->obex_srm);
    map_access_client->request_number++;
    goep_client_execute(map_access_client->goep_client.cid);
}

uint8_t map_access_client_set_notifications(uint16_t map_cid, bool enabled) {
    uint8_t status;
    map_access_client_t* map_access_client = api_init(map_cid, &status);
    if (map_access_client) {
        prepare_W2_send(map_access_client, can_send_now_handler_set_notification, MAP_W2_SET_NOTIFICATION);
        map_access_client->notifications_enabled = enabled;
        goep_client_request_can_send_now(map_access_client->goep_client.cid);
    }
    return status;
}

/*
* Handle set notification filter
*/
static void can_send_now_handler_set_notification_filter(map_access_client_t* map_access_client) {
    uint8_t application_parameters[100];
    uint16_t pos = 0;

    goep_client_request_create_put(map_access_client->goep_client.cid);
    goep_client_header_add_type(map_access_client->goep_client.cid, "x-bt/MAP-notification-filter");

    app_param_32((uint8_t)MAP_APP_PARAM_NOTIFICATION_FILTER_MASK, &map_access_client->notification_filter_mask, application_parameters, &pos);
    goep_client_header_add_application_parameters(map_access_client->goep_client.cid, &application_parameters[0], pos);
    goep_client_body_add_static(map_access_client->goep_client.cid, (uint8_t*)"0", 1);

    SET_STATE(map_access_client, MAP_W4_SET_NOTIFICATION_FILTER);
    prepare_obex_operation(map_access_client, OBEX_OPCODE_PUT);
    obex_srm_client_init(&map_access_client->obex_srm);
    map_access_client->request_number++;
    goep_client_execute(map_access_client->goep_client.cid);
}

uint8_t map_access_client_set_notification_filter(uint16_t map_cid, uint32_t filter_mask) {
    uint8_t status;
    map_access_client_t* map_access_client = api_init(map_cid, &status);
    if (map_access_client) {
        prepare_W2_send(map_access_client, can_send_now_handler_set_notification_filter, MAP_W2_SET_NOTIFICATION_FILTER);
        map_access_client->notification_filter_mask = filter_mask;
        goep_client_request_can_send_now(map_access_client->goep_client.cid);
    }
    return status;
}

/*
* Handle get MAS instance info
*/
static void can_send_now_handler_get_mas_instance_info(map_access_client_t* map_access_client) {
    uint8_t application_parameters[100];
    uint16_t pos = 0;

    goep_client_request_create_get(map_access_client->goep_client.cid);

    if (map_access_client->request_number == 0) {
        obex_srm_client_init(&map_access_client->obex_srm);
        map_access_client_prepare_srm_header(map_access_client);
        goep_client_header_add_type(map_access_client->goep_client.cid, "x-bt/MASInstanceInformation");

        app_param_08((uint8_t)MAP_APP_PARAM_MAS_INSTANCE_ID, &map_access_client->mas_instance_id, application_parameters, &pos);
        goep_client_header_add_application_parameters(map_access_client->goep_client.cid, &application_parameters[0], pos);
    }

    SET_STATE(map_access_client, MAP_W4_MAS_INSTANCE_INFO);
    prepare_obex_operation(map_access_client, OBEX_OPCODE_GET);
    map_access_client->request_number++;
    goep_client_execute(map_access_client->goep_client.cid);
}

uint8_t map_access_client_get_mas_instance_info(uint16_t map_cid, uint8_t mas_instance_id) {
    uint8_t status;
    map_access_client_t* map_access_client = api_init(map_cid, &status);
    if (map_access_client) {
        prepare_W2_send(map_access_client, can_send_now_handler_get_mas_instance_info, MAP_W2_SEND_GET_MAS_INSTANCE_INFO);
        map_access_client->mas_instance_id = mas_instance_id;
        goep_client_request_can_send_now(map_access_client->goep_client.cid);
    }
    return status;
}

/*
* central handler called by GOEP before we can send a MAP packet
* we call separate handlers called can_send_now_handler_...
* for each separate packet map message type
*/
static void map_access_client_handle_can_send_now(uint16_t goep_cid) {

    map_access_client_t* map_access_client = map_access_client_for_goep_cid(goep_cid);
    //union mac_opts_u* mac_opts = map_access_client->mac_opts;
    btstack_assert(map_access_client != NULL);

    /* move each W2_SEND and W4_RESP into their own functions and have them nearby each other */
    if (map_access_client->handle_can_send_now) {
        // clear pointer to avoid getting called again
        //void (*handle_can_send_now)(map_access_client_t* mac) = map_access_client->handle_can_send_now;
        //map_access_client->handle_can_send_now = NULL;
        //handle_can_send_now(map_access_client);
		map_access_client->handle_can_send_now(map_access_client);
        return;
    }

    switch (map_access_client->state) {
    default:
        break;
    }
}


static void map_access_client_packet_handler_hci(uint8_t* packet, uint16_t size) {
    UNUSED(size);
    uint8_t status;
    map_access_client_t* map_access_client;
    switch (hci_event_packet_get_type(packet)) {
    case HCI_EVENT_GOEP_META:
        switch (hci_event_goep_meta_get_subevent_code(packet)) {
        case GOEP_SUBEVENT_CONNECTION_OPENED:
            map_access_client = map_access_client_for_goep_cid(goep_subevent_connection_opened_get_goep_cid(packet));
            btstack_assert(map_access_client != NULL);
            status = goep_subevent_connection_opened_get_status(packet);
            map_access_client->con_handle = goep_subevent_connection_opened_get_con_handle(packet);
            map_access_client->incoming = goep_subevent_connection_opened_get_incoming(packet);
            goep_subevent_connection_opened_get_bd_addr(packet, map_access_client->bd_addr);
            if (status) {
                log_info("GOEP: connection failed %u", status);
                SET_STATE(map_access_client, MAP_INIT);
                map_access_client_emit_connected_event(map_access_client, status);
            }
            else {
                log_info("GOEP: connection established");
                map_access_client->goep_client.cid = goep_subevent_connection_opened_get_goep_cid(packet);
                SET_STATE(map_access_client, MAP_W2_SEND_CONNECT_REQUEST);
                map_access_client->handle_can_send_now = can_send_now_handler_connect_request;
                goep_client_request_can_send_now(map_access_client->goep_client.cid);
            }
            break;
        case GOEP_SUBEVENT_CONNECTION_CLOSED:
            map_access_client = map_access_client_for_goep_cid(goep_subevent_connection_closed_get_goep_cid(packet));
            btstack_assert(map_access_client != NULL);
            if (map_access_client->state != MAP_CONNECTED) {
                map_access_client_emit_operation_complete_event(map_access_client, OBEX_DISCONNECTED);
            }
            SET_STATE(map_access_client, MAP_INIT);
            btstack_linked_list_remove(&map_access_clients, (btstack_linked_item_t*)map_access_client);
            map_access_client_emit_connection_closed_event(map_access_client);
            break;
        case GOEP_SUBEVENT_CAN_SEND_NOW:
            map_access_client_handle_can_send_now(goep_subevent_can_send_now_get_goep_cid(packet));
            break;
        default:
            break;
        }
        break;
    default:
        break;
    }
}

static void map_access_client_packet_handler_goep(uint16_t goep_cid, uint8_t* packet, uint16_t size) {
    map_access_client_t* map_access_client = map_access_client_for_goep_cid(goep_cid);
    btstack_assert(map_access_client != NULL);

    if (map_access_client->obex_parser_waiting_for_response == false) {
        return;
    }

    obex_parser_object_state_t parser_state;
    parser_state = obex_parser_process_data(&map_access_client->obex_parser, packet, size);
    if (parser_state != OBEX_PARSER_OBJECT_STATE_COMPLETE) {
        return;
    }

    map_access_client->obex_parser_waiting_for_response = false;
    obex_parser_operation_info_t op_info;
    obex_parser_get_operation_info(&map_access_client->obex_parser, &op_info);

    switch (map_access_client->state) {
    case MAP_W4_CONNECT_RESPONSE:
        switch (op_info.response_code) {
        case OBEX_RESP_SUCCESS:
            log_info("map: obex connected succesfully");
            SET_STATE(map_access_client, MAP_CONNECTED);
            map_access_client_emit_connected_event(map_access_client, ERROR_CODE_SUCCESS);
            break;
        default:
            log_error("map: obex connect failed, result 0x%02x", packet[0]);
            SET_STATE(map_access_client, MAP_INIT);
            map_access_client_emit_connected_event(map_access_client, OBEX_CONNECT_FAILED);
            break;
        }
        break;
    case MAP_W4_DISCONNECT_RESPONSE:
        SET_STATE(map_access_client, MAP_INIT);
        goep_client_disconnect(map_access_client->goep_client.cid);
        break;

    case MAP_W4_SET_PATH_ROOT_COMPLETE:
    case MAP_W4_SET_PATH_ELEMENT_COMPLETE:
        if (op_info.response_code == OBEX_RESP_SUCCESS) {
            // more path?
            if (map_access_client->current_folder[map_access_client->set_path_offset]) {
                SET_STATE(map_access_client, MAP_W2_SET_PATH_ELEMENT);
                goep_client_request_can_send_now(map_access_client->goep_client.cid);
            }
            else {
                map_access_client->current_folder = NULL;
                SET_STATE(map_access_client, MAP_CONNECTED);
                map_access_client_emit_operation_complete_event(map_access_client, ERROR_CODE_SUCCESS);
            }
        }
        else if (packet[0] == OBEX_RESP_NOT_FOUND) {
            SET_STATE(map_access_client, MAP_CONNECTED);
            map_access_client_emit_operation_complete_event(map_access_client, OBEX_NOT_FOUND);
        }
        else {
            SET_STATE(map_access_client, MAP_CONNECTED);
            map_access_client_emit_operation_complete_event(map_access_client, OBEX_UNKNOWN_ERROR);
        }
        break;

    case MAP_W4_FOLDERS:
    case MAP_W4_UPDATE_INBOX:
    case MAP_W4_MESSAGES_IN_FOLDER:
    case MAP_W4_MESSAGE:
    case MAP_W4_PUSH_MESSAGE_HANDLE:
    case MAP_W4_CONVERSATION_LISTING:
    case MAP_W4_SET_MESSAGE_STATUS:
    case MAP_W4_SET_NOTIFICATION:
    case MAP_W4_SET_NOTIFICATION_FILTER:
    case MAP_W4_MAS_INSTANCE_INFO:
    case MAP_W4_GET_OWNER_STATUS:
        switch (op_info.response_code) {
        case OBEX_RESP_CONTINUE:
            obex_srm_client_handle_headers(&map_access_client->obex_srm);
            if (obex_srm_client_is_srm_active(&map_access_client->obex_srm)) {
                prepare_obex_operation(map_access_client, map_access_client->state == MAP_W4_PUSH_MESSAGE_HANDLE ? OBEX_OPCODE_PUT : OBEX_OPCODE_GET);
                break;
            }
            SET_STATE(map_access_client,
                (map_access_client->state == MAP_W4_FOLDERS ? MAP_W2_SEND_GET_FOLDERS :
                    map_access_client->state == MAP_W4_MESSAGES_IN_FOLDER ? MAP_W2_SEND_GET_MESSAGE_LISTING :
                    map_access_client->state == MAP_W4_CONVERSATION_LISTING ? MAP_W2_SEND_GET_CONVERSATION_LISTING :
                    map_access_client->state == MAP_W4_MESSAGE ? MAP_W2_SEND_GET_MESSAGE_WITH_HANDLE :
                    map_access_client->state == MAP_W4_PUSH_MESSAGE_HANDLE ? MAP_W2_SEND_PUSH_MESSAGE :
                    MAP_CONNECTED));

            goep_client_request_can_send_now(map_access_client->goep_client.cid);
            break;
        case OBEX_RESP_SUCCESS:
            SET_STATE(map_access_client, MAP_CONNECTED);
            map_access_client_emit_operation_complete_event(map_access_client, ERROR_CODE_SUCCESS);
            break;
        case OBEX_RESP_NOT_IMPLEMENTED:
            SET_STATE(map_access_client, MAP_CONNECTED);
            map_access_client_emit_operation_complete_event(map_access_client, OBEX_UNKNOWN_ERROR);
            break;
        case OBEX_RESP_NOT_FOUND:
            SET_STATE(map_access_client, MAP_CONNECTED);
            map_access_client_emit_operation_complete_event(map_access_client, OBEX_NOT_FOUND);
            break;
        case OBEX_RESP_UNAUTHORIZED:
        case OBEX_RESP_FORBIDDEN:
        case OBEX_RESP_NOT_ACCEPTABLE:
        case OBEX_RESP_UNSUPPORTED_MEDIA_TYPE:
        case OBEX_RESP_ENTITY_TOO_LARGE:
            SET_STATE(map_access_client, MAP_CONNECTED);
            map_access_client_emit_operation_complete_event(map_access_client, OBEX_NOT_ACCEPTABLE);
            break;
        default:
            log_info("unexpected obex response 0x%02x", op_info.response_code);
            SET_STATE(map_access_client, MAP_CONNECTED);
            map_access_client_emit_operation_complete_event(map_access_client, OBEX_UNKNOWN_ERROR);
            break;
        }
        break;

    default:
        btstack_unreachable();
        break;
    }
}

static void map_access_client_packet_handler(uint8_t packet_type, uint16_t channel, uint8_t* packet, uint16_t size) {
    UNUSED(channel);

    switch (packet_type) {
    case HCI_EVENT_PACKET:
        map_access_client_packet_handler_hci(packet, size);
        break;
    case GOEP_DATA_PACKET:
        map_access_client_packet_handler_goep(channel, packet, size);
        break;
    default:
        break;
    }
}

uint8_t map_access_client_connect(map_access_client_t* map_access_client, l2cap_ertm_config_t* l2cap_ertm_config,
    uint16_t l2cap_ertm_buffer_size, uint8_t* l2cap_ertm_buffer,
    btstack_packet_handler_t handler, bd_addr_t addr, uint8_t instance_id,
    uint16_t* out_cid) {

    memset(map_access_client, 0, sizeof(map_access_client_t));
    SET_STATE(map_access_client, MAP_W4_GOEP_CONNECTION);
    map_access_client->request_number = 0;
    map_access_client->client_handler = handler;
    uint8_t status = goep_client_connect(&map_access_client->goep_client, l2cap_ertm_config,
        l2cap_ertm_buffer, l2cap_ertm_buffer_size, &map_access_client_packet_handler,
        addr, BLUETOOTH_SERVICE_CLASS_MESSAGE_ACCESS_SERVER, instance_id,
        &map_access_client->cid);
    btstack_assert(status == ERROR_CODE_SUCCESS);
    btstack_linked_list_add(&map_access_clients, (btstack_linked_item_t*)map_access_client);
    *out_cid = map_access_client->cid;
    return status;
}

void map_access_client_init(void) {
    map_access_clients = NULL;
}
