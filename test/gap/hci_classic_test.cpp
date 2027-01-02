#include <stdint.h>
#include <string.h>

#include "CppUTest/TestHarness.h"
#include "CppUTest/CommandLineTestRunner.h"
#include "CppUTestExt/MockSupport.h"

#include "btstack_run_loop.h"
#include "btstack_run_loop_posix.h"
#include "gap.h"
#include "hci.h"
#include "btstack_event.h"

static void (*packet_handler)(uint8_t packet_type, uint8_t *packet, uint16_t size);
static uint8_t classic_connection_event[15];
static int classic_connection_event_count;

static void classic_connection_event_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    UNUSED(channel);
    if (packet_type != HCI_EVENT_PACKET) return;
    if (size != sizeof(classic_connection_event)) return;
    if (hci_event_packet_get_type(packet) != HCI_EVENT_META_GAP) return;
    if (hci_event_gap_meta_get_subevent_code(packet) != GAP_SUBEVENT_CLASSIC_CONNECTION_COMPLETE) return;
    memcpy(classic_connection_event, packet, size);
    classic_connection_event_count++;
}

static int hci_transport_test_send_packet(uint8_t packet_type, uint8_t *packet, int size){
    UNUSED(packet_type);
    UNUSED(packet);
    UNUSED(size);
    return 0;
}

static void hci_transport_test_init(const void *transport_config){
    UNUSED(transport_config);
}

static int hci_transport_test_open(void){
    return 0;
}

static int hci_transport_test_close(void){
    return 0;
}

static void hci_transport_test_register_packet_handler(void (*handler)(uint8_t packet_type, uint8_t *packet, uint16_t size)){
    packet_handler = handler;
}

static const hci_transport_t hci_transport_test = {
        .name                        = "TEST",
        .init                        = &hci_transport_test_init,
        .open                        = &hci_transport_test_open,
        .close                       = &hci_transport_test_close,
        .register_packet_handler     = &hci_transport_test_register_packet_handler,
        .send_packet                 = &hci_transport_test_send_packet,
};

TEST_GROUP(HCI_CLASSIC){
    hci_stack_t *hci_stack;

    void setup(void){
        hci_init(&hci_transport_test, NULL);
        hci_stack = hci_get_stack();
        hci_simulate_working_fuzz();
        hci_setup_test_connections_fuzz();
        mock().expectOneCall("hci_can_send_packet_now_using_packet_buffer").andReturnValue(1);
        classic_connection_event_count = 0;
    }

    void teardown(void){
        mock().clear();
    }
};

TEST(HCI_CLASSIC, create_connection_command_status_error_emits_gap_completion){
    bd_addr_t address = { 0x66, 0x55, 0x44, 0x33, 0x00, 0x01 };
    hci_connection_t * conn = hci_connection_for_bd_addr_and_type(address, BD_ADDR_TYPE_ACL);
    CHECK(conn != NULL);
    conn->state = SENT_CREATE_CONNECTION;
    hci_stack->outgoing_addr_type = BD_ADDR_TYPE_ACL;
    memcpy(hci_stack->outgoing_addr, address, sizeof(address));

    btstack_packet_callback_registration_t registration = {};
    registration.callback = classic_connection_event_handler;
    hci_add_event_handler(&registration);

    uint8_t event[] = { HCI_EVENT_COMMAND_STATUS, 4, ERROR_CODE_COMMAND_DISALLOWED, 1, 0x05, 0x04 };
    packet_handler(HCI_EVENT_PACKET, event, sizeof(event));

    CHECK_EQUAL(1, classic_connection_event_count);
    CHECK_EQUAL(ERROR_CODE_COMMAND_DISALLOWED, gap_subevent_classic_connection_complete_get_status(classic_connection_event));
    CHECK_EQUAL(HCI_CON_HANDLE_INVALID, gap_subevent_classic_connection_complete_get_connection_handle(classic_connection_event));
    bd_addr_t event_address;
    gap_subevent_classic_connection_complete_get_bd_addr(classic_connection_event, event_address);
    MEMCMP_EQUAL(address, event_address, sizeof(address));
    CHECK_EQUAL(HCI_LINK_TYPE_ACL, gap_subevent_classic_connection_complete_get_link_type(classic_connection_event));
    CHECK_EQUAL(0, gap_subevent_classic_connection_complete_get_encryption_enabled(classic_connection_event));
    CHECK_EQUAL(0, gap_subevent_classic_connection_complete_get_incoming(classic_connection_event));
    hci_remove_event_handler(&registration);
}

TEST(HCI_CLASSIC, outgoing_connection_complete_emits_gap_completion){
    bd_addr_t address = { 0x66, 0x55, 0x44, 0x33, 0x00, 0x01 };
    hci_connection_t * conn = hci_connection_for_bd_addr_and_type(address, BD_ADDR_TYPE_ACL);
    CHECK(conn != NULL);
    conn->state = SENT_CREATE_CONNECTION;

    btstack_packet_callback_registration_t registration = {};
    registration.callback = classic_connection_event_handler;
    hci_add_event_handler(&registration);

    uint8_t event[] = { HCI_EVENT_CONNECTION_COMPLETE, 11, ERROR_CODE_SUCCESS, 0x42, 0x00,
                        0x01, 0x00, 0x33, 0x44, 0x55, 0x66, HCI_LINK_TYPE_ACL, 1 };
    packet_handler(HCI_EVENT_PACKET, event, sizeof(event));

    CHECK_EQUAL(1, classic_connection_event_count);
    CHECK_EQUAL(ERROR_CODE_SUCCESS, gap_subevent_classic_connection_complete_get_status(classic_connection_event));
    CHECK_EQUAL(0x0042, gap_subevent_classic_connection_complete_get_connection_handle(classic_connection_event));
    bd_addr_t event_address;
    gap_subevent_classic_connection_complete_get_bd_addr(classic_connection_event, event_address);
    MEMCMP_EQUAL(address, event_address, sizeof(address));
    CHECK_EQUAL(HCI_LINK_TYPE_ACL, gap_subevent_classic_connection_complete_get_link_type(classic_connection_event));
    CHECK_EQUAL(1, gap_subevent_classic_connection_complete_get_encryption_enabled(classic_connection_event));
    CHECK_EQUAL(0, gap_subevent_classic_connection_complete_get_incoming(classic_connection_event));
    hci_remove_event_handler(&registration);
}

TEST(HCI_CLASSIC, outgoing_connection_failure_emits_gap_completion){
    bd_addr_t address = { 0x66, 0x55, 0x44, 0x33, 0x00, 0x01 };
    hci_connection_t * conn = hci_connection_for_bd_addr_and_type(address, BD_ADDR_TYPE_ACL);
    CHECK(conn != NULL);
    conn->state = SENT_CREATE_CONNECTION;

    btstack_packet_callback_registration_t registration = {};
    registration.callback = classic_connection_event_handler;
    hci_add_event_handler(&registration);

    uint8_t event[] = { HCI_EVENT_CONNECTION_COMPLETE, 11, ERROR_CODE_PAGE_TIMEOUT, 0x00, 0x00,
                        0x01, 0x00, 0x33, 0x44, 0x55, 0x66, HCI_LINK_TYPE_ACL, 0 };
    packet_handler(HCI_EVENT_PACKET, event, sizeof(event));

    CHECK_EQUAL(1, classic_connection_event_count);
    CHECK_EQUAL(ERROR_CODE_PAGE_TIMEOUT, gap_subevent_classic_connection_complete_get_status(classic_connection_event));
    CHECK_EQUAL(HCI_CON_HANDLE_INVALID, gap_subevent_classic_connection_complete_get_connection_handle(classic_connection_event));
    bd_addr_t event_address;
    gap_subevent_classic_connection_complete_get_bd_addr(classic_connection_event, event_address);
    MEMCMP_EQUAL(address, event_address, sizeof(address));
    CHECK_EQUAL(0, gap_subevent_classic_connection_complete_get_incoming(classic_connection_event));
    hci_remove_event_handler(&registration);
}

TEST(HCI_CLASSIC, incoming_connection_complete_sets_incoming_flag){
    bd_addr_t address = { 0x66, 0x55, 0x44, 0x33, 0x00, 0x01 };
    hci_connection_t * conn = hci_connection_for_bd_addr_and_type(address, BD_ADDR_TYPE_ACL);
    CHECK(conn != NULL);
    conn->state = ACCEPTED_CONNECTION_REQUEST;

    btstack_packet_callback_registration_t registration = {};
    registration.callback = classic_connection_event_handler;
    hci_add_event_handler(&registration);

    uint8_t event[] = { HCI_EVENT_CONNECTION_COMPLETE, 11, ERROR_CODE_SUCCESS, 0x42, 0x00,
                        0x01, 0x00, 0x33, 0x44, 0x55, 0x66, HCI_LINK_TYPE_ACL, 0 };
    packet_handler(HCI_EVENT_PACKET, event, sizeof(event));

    CHECK_EQUAL(1, classic_connection_event_count);
    CHECK_EQUAL(ERROR_CODE_SUCCESS, gap_subevent_classic_connection_complete_get_status(classic_connection_event));
    CHECK_EQUAL(0x0042, gap_subevent_classic_connection_complete_get_connection_handle(classic_connection_event));
    CHECK_EQUAL(1, gap_subevent_classic_connection_complete_get_incoming(classic_connection_event));
    hci_remove_event_handler(&registration);
}

TEST(HCI_CLASSIC, connection_complete_without_connection_does_not_emit_gap_completion){
    btstack_packet_callback_registration_t registration = {};
    registration.callback = classic_connection_event_handler;
    hci_add_event_handler(&registration);

    uint8_t event[] = { HCI_EVENT_CONNECTION_COMPLETE, 11, ERROR_CODE_SUCCESS, 0x42, 0x00,
                        0x99, 0x88, 0x77, 0x66, 0x55, 0x44, HCI_LINK_TYPE_ACL, 0 };
    packet_handler(HCI_EVENT_PACKET, event, sizeof(event));

    CHECK_EQUAL(0, classic_connection_event_count);
    hci_remove_event_handler(&registration);
}

TEST(HCI_CLASSIC, sco_implicit_flow_control_accumulates_received_payload_bytes){
    hci_connection_t *conn = hci_connection_for_handle(0x0004);
    CHECK(conn != NULL);

    hci_stack->synchronous_flow_control_enabled = 0;
    hci_stack->sco_packets_total_num = 10;
    hci_stack->sco_data_packet_length = 60;
    conn->sco_payload_length = 60;
    conn->sco_voice_setting = 0;
    conn->sco_tx_active = 1;
    conn->sco_tx_ready = 0;

    uint8_t packet[3 + 24] = { 0x04, 0x00, 24 };
    packet_handler(HCI_SCO_DATA_PACKET, packet, sizeof(packet));
    CHECK_EQUAL(24, conn->sco_tx_ready);
    CHECK_FALSE(hci_can_send_sco_packet_now_for_con_handle(conn->con_handle));

    packet_handler(HCI_SCO_DATA_PACKET, packet, sizeof(packet));
    CHECK_EQUAL(48, conn->sco_tx_ready);
    CHECK_FALSE(hci_can_send_sco_packet_now_for_con_handle(conn->con_handle));

    packet_handler(HCI_SCO_DATA_PACKET, packet, sizeof(packet));
    CHECK_EQUAL(72, conn->sco_tx_ready);
    CHECK_TRUE(hci_can_send_sco_packet_now_for_con_handle(conn->con_handle));
}

TEST(HCI_CLASSIC, link_watchdog_can_be_enabled_for_one_acl_connection){
    hci_connection_t * conn = hci_connection_for_handle(0x0003);
    CHECK(conn != NULL);

    gap_enable_link_watchdog_for_connection(conn->con_handle, 100);

    CHECK_EQUAL(160, conn->automatic_flush_timeout);
    CHECK_TRUE(conn->link_watchdog_enabled);
    CHECK_EQUAL(160, hci_automatic_flush_timeout_for_connection(conn->con_handle));
    CHECK_EQUAL(0, hci_automatic_flush_timeout());
}

TEST(HCI_CLASSIC, automatic_flush_timeout_can_be_set_without_link_watchdog){
    hci_connection_t * conn = hci_connection_for_handle(0x0003);
    CHECK(conn != NULL);
    hci_stack->local_supported_features[6] |= 1u << 6u;

    CHECK_EQUAL(ERROR_CODE_SUCCESS, gap_set_automatic_flush_timeout_for_connection(conn->con_handle, 100));

    CHECK_EQUAL(160, conn->automatic_flush_timeout);
    CHECK_FALSE(conn->link_watchdog_enabled);
    CHECK_EQUAL(160, hci_automatic_flush_timeout_for_connection(conn->con_handle));
}

int main(int argc, const char *argv[]){
    btstack_run_loop_init(btstack_run_loop_posix_get_instance());
    return CommandLineTestRunner::RunAllTests(argc, argv);
}
