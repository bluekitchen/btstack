#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "btstack_event.h"
#include "classic/avrcp.h"
#include "classic/avrcp_browsing.h"
#include "classic/avrcp_browsing_target.h"

avrcp_context_t avrcp_target_context;
avrcp_context_t avrcp_controller_context;

static avrcp_connection_t avrcp_connection;
static avrcp_browsing_connection_t browsing_connection;
static btstack_packet_handler_t browsing_packet_handler;
static uint8_t sent_packet[sizeof(browsing_connection.cmd_operands) + 3];
static uint16_t sent_len;
static unsigned send_requests;
static uint16_t remote_mtu = 403;

avrcp_connection_t * avrcp_get_connection_for_browsing_cid_for_role(avrcp_role_t role, uint16_t cid){
    assert(role == AVRCP_TARGET);
    assert(cid == browsing_connection.l2cap_browsing_cid);
    return &avrcp_connection;
}

avrcp_browsing_connection_t * avrcp_get_browsing_connection_for_l2cap_cid_for_role(avrcp_role_t role, uint16_t cid){
    assert(role == AVRCP_TARGET);
    assert(cid == browsing_connection.l2cap_browsing_cid);
    return &browsing_connection;
}

void avrcp_browsing_register_target_packet_handler(btstack_packet_handler_t callback){
    browsing_packet_handler = callback;
}

void avrcp_browsing_request_can_send_now(avrcp_browsing_connection_t * connection, uint16_t cid){
    assert(connection == &browsing_connection);
    assert(cid == browsing_connection.l2cap_browsing_cid);
    send_requests++;
}

uint8_t l2cap_send(uint16_t cid, const uint8_t * packet, uint16_t len){
    assert(cid == browsing_connection.l2cap_browsing_cid);
    assert(len <= sizeof(sent_packet));
    memcpy(sent_packet, packet, len);
    sent_len = len;
    return ERROR_CODE_SUCCESS;
}

uint16_t l2cap_get_remote_mtu_for_local_cid(uint16_t cid){
    assert(cid == browsing_connection.l2cap_browsing_cid);
    return remote_mtu;
}

void hci_dump_log(int log_level, const char * format, ...){
    (void)log_level;
    (void)format;
}

static bool check_response_size(uint16_t response_size){
    uint8_t response[394];
    for (uint16_t i = 0; i < response_size; i++){
        response[i] = (uint8_t)i;
    }

    memset(&avrcp_connection, 0, sizeof(avrcp_connection));
    memset(&browsing_connection, 0, sizeof(browsing_connection));
    avrcp_connection.browsing_connection = &browsing_connection;
    browsing_connection.l2cap_browsing_cid = 0x40;
    browsing_connection.state = AVCTP_CONNECTION_OPENED;
    sent_len = 0;
    send_requests = 0;
    remote_mtu = 3 + 6 + response_size;

    uint8_t status = avrcp_browsing_target_send_accept_set_browsed_player(0x40, 1, 1, response, response_size);
    if ((status != ERROR_CODE_SUCCESS) || (send_requests != 1)){
        fprintf(stderr, "response_size=%u: status=%u, send_requests=%u\n", response_size, status, send_requests);
        return false;
    }

    uint8_t can_send_event[] = { L2CAP_EVENT_CAN_SEND_NOW, 0 };
    browsing_packet_handler(HCI_EVENT_PACKET, 0x40, can_send_event, sizeof(can_send_event));

    uint16_t expected_operands_len = 6 + response_size;
    uint16_t expected_packet_len = 3 + expected_operands_len;
    if ((browsing_connection.cmd_operands_length != expected_operands_len) ||
        (sent_len != expected_packet_len)){
        fprintf(stderr, "response_size=%u: stored operands=%u, sent packet=%u; expected %u and %u\n",
                response_size, browsing_connection.cmd_operands_length, sent_len,
                expected_operands_len, expected_packet_len);
        return false;
    }
    return memcmp(&sent_packet[3 + 6], response, response_size) == 0;
}

static bool check_mtu_rejection(void){
    uint8_t response[250] = { 0 };
    memset(&avrcp_connection, 0, sizeof(avrcp_connection));
    memset(&browsing_connection, 0, sizeof(browsing_connection));
    avrcp_connection.browsing_connection = &browsing_connection;
    browsing_connection.l2cap_browsing_cid = 0x40;
    browsing_connection.state = AVCTP_CONNECTION_OPENED;
    remote_mtu = 258;
    send_requests = 0;

    uint8_t status = avrcp_browsing_target_send_accept_set_browsed_player(0x40, 1, 1, response, sizeof(response));
    if ((status != L2CAP_DATA_LEN_EXCEEDS_REMOTE_MTU) || (send_requests != 0) ||
        (browsing_connection.state != AVCTP_CONNECTION_OPENED)){
        fprintf(stderr, "MTU rejection: status=%u, send_requests=%u, state=%u\n",
                status, send_requests, browsing_connection.state);
        return false;
    }
    remote_mtu = 0;
    status = avrcp_browsing_target_send_accept_set_browsed_player(0x40, 1, 1, response, sizeof(response));
    if ((status != L2CAP_DATA_LEN_EXCEEDS_REMOTE_MTU) || (send_requests != 0)) return false;
    return true;
}

static bool check_other_response_mtu(void){
    uint8_t attributes[50] = { 0 };
    memset(&avrcp_connection, 0, sizeof(avrcp_connection));
    memset(&browsing_connection, 0, sizeof(browsing_connection));
    avrcp_connection.browsing_connection = &browsing_connection;
    browsing_connection.l2cap_browsing_cid = 0x40;
    browsing_connection.state = AVCTP_CONNECTION_OPENED;
    browsing_connection.start_item = 0;
    browsing_connection.end_item = 0;
    send_requests = 0;

    remote_mtu = 57;
    if (avrcp_browsing_target_send_get_item_attributes_response(0x40, AVRCP_STATUS_SUCCESS,
            attributes, sizeof(attributes), 1) != L2CAP_DATA_LEN_EXCEEDS_REMOTE_MTU) return false;
    if (send_requests != 0 || browsing_connection.state != AVCTP_CONNECTION_OPENED) return false;
    remote_mtu = 58;
    if (avrcp_browsing_target_send_get_item_attributes_response(0x40, AVRCP_STATUS_SUCCESS,
            attributes, sizeof(attributes), 1) != ERROR_CODE_SUCCESS) return false;
    if (send_requests != 1) return false;

    browsing_connection.state = AVCTP_CONNECTION_OPENED;
    send_requests = 0;
    remote_mtu = 60;
    if (avrcp_browsing_target_send_get_folder_items_response(0x40, 1,
            attributes, sizeof(attributes), 1) != L2CAP_DATA_LEN_EXCEEDS_REMOTE_MTU) return false;
    if (send_requests != 0 || browsing_connection.state != AVCTP_CONNECTION_OPENED) return false;
    remote_mtu = 61;
    if (avrcp_browsing_target_send_get_folder_items_response(0x40, 1,
            attributes, sizeof(attributes), 1) != ERROR_CODE_SUCCESS) return false;
    return send_requests == 1;
}

int main(void){
    avrcp_browsing_target_init();
    if (!check_response_size(249)) return 1;
    if (!check_response_size(250)) return 1;
    if (!check_response_size(394)) return 1;
    if (!check_mtu_rejection()) return 1;
    if (!check_other_response_mtu()) return 1;
    puts("PASS: AVRCP Browsing response lengths and MTU checks");
    return 0;
}
