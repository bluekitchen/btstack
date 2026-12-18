// hal_cpu
#include "hal_cpu.h"
void hal_cpu_disable_irqs(void){}
void hal_cpu_enable_irqs(void){}
void hal_cpu_enable_irqs_and_sleep(void){}

// mock_sm.c
#include "ble/sm.h"
void sm_add_event_handler(btstack_packet_callback_registration_t * callback_handler){
    (void) callback_handler;
}
void sm_request_pairing(hci_con_handle_t con_handle){
    (void) con_handle;
}

// mock_hci_transport.h
#include "hci_transport.h"
static void mock_hci_transport_receive_packet(uint8_t packet_type, const uint8_t * packet, uint16_t size);
static const hci_transport_t * mock_hci_transport_mock_get_instance(void);
static int mock_hci_transport_can_send_packet_now(uint8_t packet_type);

// mock_hci_transport.c
#include <stddef.h>
static uint8_t  mock_hci_transport_outgoing_packet_buffer[HCI_ACL_PAYLOAD_SIZE];
static uint16_t mock_hci_transport_outgoing_packet_size;

static void (*mock_hci_transport_packet_handler)(uint8_t packet_type, uint8_t * packet, uint16_t size);
static void mock_hci_transport_register_packet_handler(void (*packet_handler)(uint8_t packet_type, uint8_t * packet, uint16_t size)){
    mock_hci_transport_packet_handler = packet_handler;
}
static int mock_hci_transport_send_packet(uint8_t packet_type, uint8_t *packet, int size){
    UNUSED(packet_type);
    mock_hci_transport_outgoing_packet_size = size;
    memcpy(mock_hci_transport_outgoing_packet_buffer, packet, size);
    return 0;
}
static const hci_transport_t * mock_hci_transport_mock_get_instance(void){
    static hci_transport_t mock_hci_transport = {
        /*  .transport.name                          = */  "mock",
        /*  .transport.init                          = */  NULL,
        /*  .transport.open                          = */  NULL,
        /*  .transport.close                         = */  NULL,
        /*  .transport.register_packet_handler       = */  &mock_hci_transport_register_packet_handler,
        /*  .transport.can_send_packet_now           = */  mock_hci_transport_can_send_packet_now,
        /*  .transport.send_packet                   = */  &mock_hci_transport_send_packet,
        /*  .transport.set_baudrate                  = */  NULL,
        /*  .transport.reset_link                    = */  NULL,
        /*  .transport.set_sco_config                = */  NULL,
    };
    return &mock_hci_transport;
}

static bool can_send_now = true;
void allow_sending() {
    can_send_now = true;
}
static void disallow_sending() {
    can_send_now = false;
}

static int mock_hci_transport_can_send_packet_now(uint8_t packet_type) {
    UNUSED(packet_type);
    return can_send_now;
}

static void mock_hci_transport_receive_packet(uint8_t packet_type, const uint8_t * packet, uint16_t size){
    (*mock_hci_transport_packet_handler)(packet_type, (uint8_t *) packet, size);
}

//

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "CppUTest/TestHarness.h"
#include "CppUTest/CommandLineTestRunner.h"
#include "CppUTestExt/MockSupport.h"

#include "hci_dump.h"
#include "btstack_debug.h"
#include "hci.h"
#include "l2cap.h"
#include "btstack_memory.h"
#include "btstack_run_loop_embedded.h"
#include "hci_dump_posix_stdout.h"
#include "btstack_event.h"

#define TEST_PACKET_SIZE       100
#define HCI_CON_HANDLE_TEST_LE 0x0005
#define TEST_PSM 0x1001

static bool l2cap_channel_accept_incoming;
static uint16_t initial_credits = L2CAP_LE_AUTOMATIC_CREDITS;
static uint8_t data_channel_buffer[TEST_PACKET_SIZE];
static uint16_t l2cap_cid;
static bool l2cap_channel_opened;
static uint8_t l2cap_channel_open_status;
static btstack_packet_callback_registration_t l2cap_event_callback_registration;

// l2cap fuzz api
extern "C" void l2cap_setup_test_channels_fuzz(void);
extern "C" void l2cap_free_channels_fuzz(void);
extern "C" l2cap_channel_t * l2cap_get_dynamic_channel_fuzz(void);

// l2cap random public function
extern "C"  void l2cap_finalize_channel_close(l2cap_channel_t * channel);

const uint8_t le_data_channel_conn_request_1[] = {
        0x05, 0x20, 0x12, 0x00, 0x0e, 0x00, 0x05, 0x00, 0x14, 0x01, 0x0a, 0x00, 0x01, 0x10, 0x41, 0x00,
        0x64, 0x00, 0x30, 0x00, 0xff, 0xff
};

const uint8_t le_data_channel_invalid_pdu[] = {
        0x05, 0x20, 0x12, 0x00, 0x0e, 0x00, 0x05, 0x00, 0x11, 0x01, 0x0a, 0x00, 0x01, 0x10, 0x41, 0x00,
        0x64, 0x00, 0x30, 0x00, 0xff, 0xff
};

const uint8_t le_data_channel_conn_response_1[] = {
        0x05, 0x20, 0x12, 0x00, 0x0e, 0x00, 0x05, 0x00, 0x15, 0x01, 0x0a, 0x00, 0x41, 0x00, 0x64, 0x00,
        0x30, 0x00, 0xff, 0xff, 0x00, 0x00
};

const uint8_t le_data_channel_data_1[] = {
        0x05, 0x20, 0x04, 0x00, 0x00, 0x00, 0x41, 0x00
};

static void l2cap_channel_packet_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    UNUSED(channel);
    UNUSED(size);
    uint16_t cid;
    switch (packet_type) {
        case HCI_EVENT_PACKET:
            switch (hci_event_packet_get_type(packet)) {
                case L2CAP_EVENT_CBM_INCOMING_CONNECTION:
                    cid = l2cap_event_cbm_incoming_connection_get_local_cid(packet);
                    if (l2cap_channel_accept_incoming){
                        l2cap_cbm_accept_connection(cid, data_channel_buffer, sizeof(data_channel_buffer), initial_credits);
                    } else {
                        l2cap_cbm_decline_connection(cid, L2CAP_CBM_CONNECTION_RESULT_NO_RESOURCES_AVAILABLE);
                    }
                    break;
                case L2CAP_EVENT_CBM_CHANNEL_OPENED:
                    l2cap_channel_opened = true;
                    l2cap_channel_open_status = l2cap_event_cbm_channel_opened_get_status(packet);
                    break;
                default:
                    break;
            }
            break;
        default:
            break;
    }
}

TEST_GROUP(L2CAP_CHANNELS){
    const hci_transport_t * hci_transport;
    void setup(void){
        btstack_memory_init();
        btstack_run_loop_init(btstack_run_loop_embedded_get_instance());
        hci_transport = mock_hci_transport_mock_get_instance();
        hci_init(hci_transport, NULL);
        l2cap_init();
        l2cap_event_callback_registration.callback = &l2cap_channel_packet_handler;
        l2cap_add_event_handler(&l2cap_event_callback_registration);
        l2cap_register_fixed_channel(&l2cap_channel_packet_handler, L2CAP_CID_ATTRIBUTE_PROTOCOL);
        hci_dump_init(hci_dump_posix_stdout_get_instance());
        l2cap_channel_opened = false;
        l2cap_channel_open_status = 0xff;
        allow_sending();
        btstack_memory_simulate_malloc_failure(false);
    }
    void teardown(void){
        l2cap_remove_event_handler(&l2cap_event_callback_registration);
        l2cap_deinit();
        hci_deinit();
        btstack_memory_deinit();
        btstack_run_loop_deinit();
    }
};

TEST(L2CAP_CHANNELS, fixed_channel){
    hci_setup_test_connections_fuzz();
    CHECK_EQUAL(ERROR_CODE_INVALID_HCI_COMMAND_PARAMETERS,
                l2cap_send_connectionless(HCI_CON_HANDLE_TEST_LE, L2CAP_CID_ATTRIBUTE_PROTOCOL, NULL, 1));
    // channel does not exist
    l2cap_request_can_send_fix_channel_now_event(HCI_CON_HANDLE_TEST_LE, 0x003f);
    // att
    l2cap_request_can_send_fix_channel_now_event(HCI_CON_HANDLE_TEST_LE, L2CAP_CID_ATTRIBUTE_PROTOCOL);
    //
    (void) l2cap_can_send_fixed_channel_packet_now(HCI_CON_HANDLE_TEST_LE, L2CAP_CID_ATTRIBUTE_PROTOCOL);
    // packet buffer not reserved
    log_info("ignore error in next line (calling .. without reserving buffer first");
    l2cap_send_prepared_connectionless(HCI_CON_HANDLE_TEST_LE, L2CAP_CID_ATTRIBUTE_PROTOCOL, 5);
    // packet buffer reserved
    l2cap_reserve_packet_buffer();
    disallow_sending();
    l2cap_send_prepared_connectionless(HCI_CON_HANDLE_TEST_LE, L2CAP_CID_ATTRIBUTE_PROTOCOL, 5);
    CHECK(!hci_is_packet_buffer_reserved());
    //
    l2cap_send_connectionless(HCI_CON_HANDLE_TEST_LE, L2CAP_CID_ATTRIBUTE_PROTOCOL, (uint8_t *) "hallo", 5);
}

#ifdef ENABLE_CLASSIC
TEST(L2CAP_CHANNELS, classic_prepared_send_invalid_cid_releases_buffer){
    hci_setup_test_connections_fuzz();
    l2cap_reserve_packet_buffer();
    CHECK_EQUAL(L2CAP_LOCAL_CID_DOES_NOT_EXIST,
                l2cap_send_prepared(0xffffu, 5));
    CHECK(!hci_is_packet_buffer_reserved());
    l2cap_reserve_packet_buffer();
    l2cap_release_packet_buffer();
}
#endif

TEST(L2CAP_CHANNELS, fixed_channel_rejects_oversized_payload){
    hci_setup_test_connections_fuzz();
    uint16_t oversized_length = HCI_ACL_PAYLOAD_SIZE - L2CAP_HEADER_SIZE + 1u;

    CHECK_EQUAL(ERROR_CODE_INVALID_HCI_COMMAND_PARAMETERS,
                l2cap_send_connectionless(HCI_CON_HANDLE_TEST_LE, L2CAP_CID_ATTRIBUTE_PROTOCOL,
                                          data_channel_buffer, oversized_length));

    l2cap_reserve_packet_buffer();
    CHECK_EQUAL(ERROR_CODE_INVALID_HCI_COMMAND_PARAMETERS,
                l2cap_send_prepared_connectionless(HCI_CON_HANDLE_TEST_LE, L2CAP_CID_ATTRIBUTE_PROTOCOL,
                                                    oversized_length));
    // prepared-send consumes the reservation on error as well
    CHECK(!hci_is_packet_buffer_reserved());
}

TEST(L2CAP_CHANNELS, some_functions){
    hci_setup_test_connections_fuzz();
    l2cap_reserve_packet_buffer();
    (void) l2cap_get_outgoing_buffer();
    l2cap_release_packet_buffer();
    CHECK(l2cap_max_le_mtu() == HCI_ACL_PAYLOAD_SIZE - L2CAP_HEADER_SIZE);
    l2cap_set_max_le_mtu(30);
    CHECK(l2cap_max_le_mtu() == 30);
    l2cap_set_max_le_mtu(HCI_ACL_PAYLOAD_SIZE - L2CAP_HEADER_SIZE + 1);
    CHECK(l2cap_max_le_mtu() == 30);
    l2cap_cbm_unregister_service(TEST_PSM);
    l2cap_cbm_accept_connection(0X01, NULL, 0, 0);
    l2cap_cbm_decline_connection(0x01, L2CAP_CBM_CONNECTION_RESULT_NO_RESOURCES_AVAILABLE);
    l2cap_cbm_available_credits(0x01);
    l2cap_disconnect(0x01);

    uint16_t credits = 10;
    uint16_t mtu = 23;
    uint8_t  buffer[10];
    uint16_t out_local_cid;

    btstack_memory_simulate_malloc_failure(true);
    l2cap_le_register_service(&l2cap_channel_packet_handler, TEST_PSM, LEVEL_2);
    btstack_memory_simulate_malloc_failure(false);
    l2cap_le_register_service(&l2cap_channel_packet_handler, TEST_PSM, LEVEL_2);
    l2cap_le_register_service(&l2cap_channel_packet_handler, TEST_PSM, LEVEL_2);
    l2cap_le_unregister_service(TEST_PSM);
    l2cap_le_accept_connection(0X01, buffer, mtu, credits);
    l2cap_le_decline_connection(0X01);
    l2cap_le_create_channel(&l2cap_channel_packet_handler, HCI_CON_HANDLE_TEST_LE, TEST_PSM, buffer, mtu, credits, LEVEL_2, &out_local_cid);
    l2cap_get_remote_mtu_for_local_cid(out_local_cid);
    l2cap_le_provide_credits(0X01, credits);
    l2cap_cbm_available_credits(out_local_cid);
    l2cap_le_can_send_now(0X01);
    l2cap_le_request_can_send_now_event(0X01);
    l2cap_le_send_data(0X01, (const uint8_t * )buffer, sizeof(buffer));
    l2cap_le_disconnect(0X01);
}

TEST(L2CAP_CHANNELS, outgoing_no_connection){
    l2cap_cbm_create_channel(&l2cap_channel_packet_handler, HCI_CON_HANDLE_TEST_LE, TEST_PSM, data_channel_buffer,
                            sizeof(data_channel_buffer), L2CAP_LE_AUTOMATIC_CREDITS, LEVEL_0, &l2cap_cid);
}

TEST(L2CAP_CHANNELS, outgoing_rejects_invalid_receive_buffer){
    hci_setup_test_connections_fuzz();
    uint8_t status = l2cap_cbm_create_channel(&l2cap_channel_packet_handler, HCI_CON_HANDLE_TEST_LE, TEST_PSM, NULL,
                                              sizeof(data_channel_buffer), L2CAP_LE_AUTOMATIC_CREDITS, LEVEL_0, &l2cap_cid);
    CHECK_EQUAL(ERROR_CODE_INVALID_HCI_COMMAND_PARAMETERS, status);

    status = l2cap_cbm_create_channel(&l2cap_channel_packet_handler, HCI_CON_HANDLE_TEST_LE, TEST_PSM, data_channel_buffer,
                                       L2CAP_LE_DEFAULT_MTU - 1, L2CAP_LE_AUTOMATIC_CREDITS, LEVEL_0, &l2cap_cid);
    CHECK_EQUAL(ERROR_CODE_INVALID_HCI_COMMAND_PARAMETERS, status);
}

TEST(L2CAP_CHANNELS, max_le_mtu_rejects_sub_minimum_value){
    uint16_t max_le_mtu = l2cap_max_le_mtu();
    l2cap_set_max_le_mtu(L2CAP_LE_DEFAULT_MTU - 1u);
    CHECK_EQUAL(max_le_mtu, l2cap_max_le_mtu());
}

TEST(L2CAP_CHANNELS, outgoing_security_1){
    hci_setup_test_connections_fuzz();
    l2cap_cbm_create_channel(&l2cap_channel_packet_handler, HCI_CON_HANDLE_TEST_LE, TEST_PSM, data_channel_buffer,
                            sizeof(data_channel_buffer), L2CAP_LE_AUTOMATIC_CREDITS, LEVEL_2, NULL);
    l2cap_cbm_create_channel(&l2cap_channel_packet_handler, HCI_CON_HANDLE_TEST_LE, TEST_PSM, data_channel_buffer,
                            sizeof(data_channel_buffer), L2CAP_LE_AUTOMATIC_CREDITS, LEVEL_2, &l2cap_cid);
}

TEST(L2CAP_CHANNELS, outgoing_1){
    hci_setup_test_connections_fuzz();
    l2cap_cbm_create_channel(&l2cap_channel_packet_handler, HCI_CON_HANDLE_TEST_LE, TEST_PSM, data_channel_buffer,
                            sizeof(data_channel_buffer), L2CAP_LE_AUTOMATIC_CREDITS, LEVEL_0, &l2cap_cid);
    // fix_boundary_flags(mock_hci_transport_outgoing_packet_buffer, mock_hci_transport_outgoing_packet_size);
    // print_acl("le_data_channel_conn_request_1", mock_hci_transport_outgoing_packet_buffer, mock_hci_transport_outgoing_packet_size);
    // simulate conn response
    mock_hci_transport_receive_packet(HCI_ACL_DATA_PACKET, le_data_channel_conn_response_1, sizeof(le_data_channel_conn_response_1));
    CHECK(l2cap_channel_opened);
    CHECK(hci_number_free_acl_slots_for_handle(HCI_CON_HANDLE_TEST_LE) > 0);
    bool can_send_now = l2cap_can_send_packet_now(l2cap_cid);
    CHECK(can_send_now);
    l2cap_request_can_send_now_event(l2cap_cid);
    CHECK(hci_number_free_acl_slots_for_handle(HCI_CON_HANDLE_TEST_LE) > 0);
    l2cap_send(l2cap_cid, (uint8_t *) "hallo", 5);
    // CHECK(hci_number_free_acl_slots_for_handle(HCI_CON_HANDLE_TEST) > 0);
    // fix_boundary_flags(mock_hci_transport_outgoing_packet_buffer, mock_hci_transport_outgoing_packet_size);
    // print_acl("le_data_channel_data_1", mock_hci_transport_outgoing_packet_buffer, mock_hci_transport_outgoing_packet_size);
    // simulate data
    mock_hci_transport_receive_packet(HCI_ACL_DATA_PACKET, le_data_channel_data_1, sizeof(le_data_channel_data_1));
    l2cap_disconnect(l2cap_cid);
}

TEST(L2CAP_CHANNELS, outgoing_rejects_null_send_buffer){
    hci_setup_test_connections_fuzz();
    uint8_t status = l2cap_cbm_create_channel(&l2cap_channel_packet_handler, HCI_CON_HANDLE_TEST_LE, TEST_PSM,
                                              data_channel_buffer, sizeof(data_channel_buffer),
                                              L2CAP_LE_AUTOMATIC_CREDITS, LEVEL_0, &l2cap_cid);
    CHECK_EQUAL(ERROR_CODE_SUCCESS, status);
    mock_hci_transport_receive_packet(HCI_ACL_DATA_PACKET, le_data_channel_conn_response_1,
                                      sizeof(le_data_channel_conn_response_1));
    CHECK(l2cap_channel_opened);

    status = l2cap_send(l2cap_cid, NULL, 1);
    CHECK_EQUAL(ERROR_CODE_INVALID_HCI_COMMAND_PARAMETERS, status);
}

TEST(L2CAP_CHANNELS, outgoing_rejects_unrepresentable_sdu_length){
    hci_setup_test_connections_fuzz();
    uint8_t status = l2cap_cbm_create_channel(&l2cap_channel_packet_handler, HCI_CON_HANDLE_TEST_LE, TEST_PSM,
                                              data_channel_buffer, sizeof(data_channel_buffer),
                                              L2CAP_LE_AUTOMATIC_CREDITS, LEVEL_0, &l2cap_cid);
    CHECK_EQUAL(ERROR_CODE_SUCCESS, status);
    uint8_t packet[sizeof(le_data_channel_conn_response_1)];
    memcpy(packet, le_data_channel_conn_response_1, sizeof(packet));
    little_endian_store_16(packet, 14, UINT16_MAX);
    little_endian_store_16(packet, 16, UINT16_MAX);
    mock_hci_transport_receive_packet(HCI_ACL_DATA_PACKET, packet, sizeof(packet));
    CHECK(l2cap_channel_opened);

    status = l2cap_send(l2cap_cid, (const uint8_t *) 1, UINT16_MAX);
    CHECK_EQUAL(L2CAP_DATA_LEN_EXCEEDS_REMOTE_MTU, status);
}

TEST(L2CAP_CHANNELS, outgoing_rejects_credit_overflow){
    hci_setup_test_connections_fuzz();
    uint8_t status = l2cap_cbm_create_channel(&l2cap_channel_packet_handler, HCI_CON_HANDLE_TEST_LE, TEST_PSM,
                                              data_channel_buffer, sizeof(data_channel_buffer), 0xfffeu, LEVEL_0,
                                              &l2cap_cid);
    CHECK_EQUAL(ERROR_CODE_SUCCESS, status);
    mock_hci_transport_receive_packet(HCI_ACL_DATA_PACKET, le_data_channel_conn_response_1,
                                      sizeof(le_data_channel_conn_response_1));
    CHECK(l2cap_channel_opened);

    status = l2cap_cbm_provide_credits(l2cap_cid, 2);
    CHECK_EQUAL(ERROR_CODE_INVALID_HCI_COMMAND_PARAMETERS, status);
}

TEST(L2CAP_CHANNELS, outgoing_response_failure){
    hci_setup_test_connections_fuzz();
    uint8_t status = l2cap_cbm_create_channel(&l2cap_channel_packet_handler, HCI_CON_HANDLE_TEST_LE, TEST_PSM,
                                              data_channel_buffer, sizeof(data_channel_buffer),
                                              L2CAP_LE_AUTOMATIC_CREDITS, LEVEL_0, &l2cap_cid);
    CHECK_EQUAL(ERROR_CODE_SUCCESS, status);

    uint8_t packet[sizeof(le_data_channel_conn_response_1)];
    memcpy(packet, le_data_channel_conn_response_1, sizeof(packet));
    little_endian_store_16(packet, 20, L2CAP_CBM_CONNECTION_RESULT_NO_RESOURCES_AVAILABLE);
    mock_hci_transport_receive_packet(HCI_ACL_DATA_PACKET, packet, sizeof(packet));
    CHECK(l2cap_channel_opened);
    CHECK_EQUAL(L2CAP_CONNECTION_RESPONSE_RESULT_REFUSED_RESOURCES, l2cap_channel_open_status);
}

TEST(L2CAP_CHANNELS, outgoing_response_with_invalid_mps_is_rejected){
    hci_setup_test_connections_fuzz();
    uint8_t status = l2cap_cbm_create_channel(&l2cap_channel_packet_handler, HCI_CON_HANDLE_TEST_LE, TEST_PSM,
                                              data_channel_buffer, sizeof(data_channel_buffer),
                                              L2CAP_LE_AUTOMATIC_CREDITS, LEVEL_0, &l2cap_cid);
    CHECK_EQUAL(ERROR_CODE_SUCCESS, status);

    uint8_t packet[sizeof(le_data_channel_conn_response_1)];
    memcpy(packet, le_data_channel_conn_response_1, sizeof(packet));
    little_endian_store_16(packet, 16, L2CAP_LE_DEFAULT_MTU - 1u);
    mock_hci_transport_receive_packet(HCI_ACL_DATA_PACKET, packet, sizeof(packet));

    CHECK(l2cap_channel_opened);
    CHECK_EQUAL(L2CAP_CONNECTION_RESPONSE_UNKNOWN_ERROR, l2cap_channel_open_status);
}

TEST(L2CAP_CHANNELS, outgoing_response_with_oversized_mps_is_accepted){
    hci_setup_test_connections_fuzz();
    uint8_t status = l2cap_cbm_create_channel(&l2cap_channel_packet_handler, HCI_CON_HANDLE_TEST_LE, TEST_PSM,
                                              data_channel_buffer, sizeof(data_channel_buffer),
                                              L2CAP_LE_AUTOMATIC_CREDITS, LEVEL_0, &l2cap_cid);
    CHECK_EQUAL(ERROR_CODE_SUCCESS, status);

    uint8_t packet[sizeof(le_data_channel_conn_response_1)];
    memcpy(packet, le_data_channel_conn_response_1, sizeof(packet));
    little_endian_store_16(packet, 14, l2cap_max_le_mtu());
    little_endian_store_16(packet, 16, l2cap_max_le_mtu() + 1u);
    mock_hci_transport_receive_packet(HCI_ACL_DATA_PACKET, packet, sizeof(packet));

    CHECK(l2cap_channel_opened);
    CHECK_EQUAL(ERROR_CODE_SUCCESS, l2cap_channel_open_status);
}

TEST(L2CAP_CHANNELS, outgoing_response_too_short){
    hci_setup_test_connections_fuzz();
    uint8_t status = l2cap_cbm_create_channel(&l2cap_channel_packet_handler, HCI_CON_HANDLE_TEST_LE, TEST_PSM,
                                              data_channel_buffer, sizeof(data_channel_buffer),
                                              L2CAP_LE_AUTOMATIC_CREDITS, LEVEL_0, &l2cap_cid);
    CHECK_EQUAL(ERROR_CODE_SUCCESS, status);

    uint8_t packet[sizeof(le_data_channel_conn_response_1)];
    memcpy(packet, le_data_channel_conn_response_1, sizeof(packet));
    packet[10] = 0x09;
    packet[11] = 0x00;
    little_endian_store_16(packet, 2, 17);
    little_endian_store_16(packet, 4, 13);
    mock_hci_transport_receive_packet(HCI_ACL_DATA_PACKET, packet, sizeof(packet) - 1);
    CHECK_FALSE(l2cap_channel_opened);
}

TEST(L2CAP_CHANNELS, incoming_1){
    hci_setup_test_connections_fuzz();
    l2cap_cbm_register_service(&l2cap_channel_packet_handler, TEST_PSM, LEVEL_0);
    // simulate conn request
    l2cap_channel_accept_incoming = true;
    btstack_memory_simulate_malloc_failure(true);
    mock_hci_transport_receive_packet(HCI_ACL_DATA_PACKET, le_data_channel_conn_request_1, sizeof(le_data_channel_conn_request_1));
    // fix_boundary_flags(mock_hci_transport_outgoing_packet_buffer, mock_hci_transport_outgoing_packet_size);
    // print_acl("le_data_channel_conn_response_1", mock_hci_transport_outgoing_packet_buffer, mock_hci_transport_outgoing_packet_size);
    // TODO: verify data
    l2cap_cbm_unregister_service(TEST_PSM);
}

TEST(L2CAP_CHANNELS, incoming_2){
    hci_setup_test_connections_fuzz();
    l2cap_cbm_register_service(&l2cap_channel_packet_handler, TEST_PSM, LEVEL_2);
    // simulate conn request
    l2cap_channel_accept_incoming = true;
    mock_hci_transport_receive_packet(HCI_ACL_DATA_PACKET, le_data_channel_conn_request_1, sizeof(le_data_channel_conn_request_1));
}

TEST(L2CAP_CHANNELS, incoming_3){
    hci_setup_test_connections_fuzz();
    l2cap_cbm_register_service(&l2cap_channel_packet_handler, TEST_PSM, LEVEL_0);
    // simulate conn request
    l2cap_channel_accept_incoming = true;
    mock_hci_transport_receive_packet(HCI_ACL_DATA_PACKET, le_data_channel_invalid_pdu, sizeof(le_data_channel_invalid_pdu));
}

TEST(L2CAP_CHANNELS, incoming_invalid_source_cid){
    hci_setup_test_connections_fuzz();
    l2cap_cbm_register_service(&l2cap_channel_packet_handler, TEST_PSM, LEVEL_0);

    uint8_t packet[sizeof(le_data_channel_conn_request_1)];
    memcpy(packet, le_data_channel_conn_request_1, sizeof(packet));
    little_endian_store_16(packet, 14, 0x003f);
    mock_hci_transport_outgoing_packet_size = 0;
    mock_hci_transport_receive_packet(HCI_ACL_DATA_PACKET, packet, sizeof(packet));
    CHECK_FALSE(l2cap_channel_opened);
    CHECK(mock_hci_transport_outgoing_packet_size > 0);
}

TEST(L2CAP_CHANNELS, incoming_duplicate_source_cid){
    hci_setup_test_connections_fuzz();
    l2cap_cbm_register_service(&l2cap_channel_packet_handler, TEST_PSM, LEVEL_0);
    l2cap_channel_accept_incoming = true;
    mock_hci_transport_receive_packet(HCI_ACL_DATA_PACKET, le_data_channel_conn_request_1, sizeof(le_data_channel_conn_request_1));
    CHECK(l2cap_channel_opened);

    mock_hci_transport_outgoing_packet_size = 0;
    mock_hci_transport_receive_packet(HCI_ACL_DATA_PACKET, le_data_channel_conn_request_1, sizeof(le_data_channel_conn_request_1));
}

TEST(L2CAP_CHANNELS, incoming_decline){
    hci_setup_test_connections_fuzz();
    l2cap_cbm_register_service(&l2cap_channel_packet_handler, TEST_PSM, LEVEL_0);
    // simulate conn request
    l2cap_channel_accept_incoming = false;
    mock_hci_transport_receive_packet(HCI_ACL_DATA_PACKET, le_data_channel_conn_request_1, sizeof(le_data_channel_conn_request_1));
    // fix_boundary_flags(mock_hci_transport_outgoing_packet_buffer, mock_hci_transport_outgoing_packet_size);
    // print_acl("le_data_channel_conn_response_1", mock_hci_transport_outgoing_packet_buffer, mock_hci_transport_outgoing_packet_size);
    // TODO: verify data
}

TEST(L2CAP_CHANNELS, le_signaling_command_too_short){
    hci_setup_test_connections_fuzz();
    uint8_t packet[sizeof(le_data_channel_conn_request_1)];
    memcpy(packet, le_data_channel_conn_request_1, sizeof(packet));

    // Signal header says LE Credit Based Connection Request, but payload is shorter than 10 bytes.
    packet[10] = 0x09;
    packet[11] = 0x00;
    little_endian_store_16(packet, 2, 17);
    little_endian_store_16(packet, 4, 13);
    mock_hci_transport_outgoing_packet_size = 0;
    mock_hci_transport_receive_packet(HCI_ACL_DATA_PACKET, packet, sizeof(packet) - 1);
    CHECK_EQUAL(0, l2cap_channel_opened);
    CHECK(mock_hci_transport_outgoing_packet_size > 0);
}

TEST(L2CAP_CHANNELS, le_signaling_command_incomplete){
    hci_setup_test_connections_fuzz();
    uint8_t packet[sizeof(le_data_channel_conn_request_1)];
    memcpy(packet, le_data_channel_conn_request_1, sizeof(packet));

    // L2CAP PDU is complete, but the signaling command length extends beyond it.
    packet[10] = 0xff;
    packet[11] = 0x00;
    mock_hci_transport_outgoing_packet_size = 0;
    mock_hci_transport_receive_packet(HCI_ACL_DATA_PACKET, packet, sizeof(packet));
    CHECK_EQUAL(0, l2cap_channel_opened);
    CHECK_EQUAL(0, mock_hci_transport_outgoing_packet_size);
}

TEST(L2CAP_CHANNELS, le_signaling_unknown_command_rejected){
    hci_setup_test_connections_fuzz();
    uint8_t packet[sizeof(le_data_channel_conn_request_1)];
    memcpy(packet, le_data_channel_conn_request_1, sizeof(packet));

    packet[8] = 0xff;
    mock_hci_transport_outgoing_packet_size = 0;
    mock_hci_transport_receive_packet(HCI_ACL_DATA_PACKET, packet, sizeof(packet));
    CHECK_EQUAL(0, l2cap_channel_opened);
    CHECK(mock_hci_transport_outgoing_packet_size > 0);
}

TEST(L2CAP_CHANNELS, le_credit_indication_too_short){
    hci_setup_test_connections_fuzz();
    uint8_t packet[] = {
        0x05, 0x20, 0x0b, 0x00,
        0x07, 0x00, 0x05, 0x00,
        L2CAP_FLOW_CONTROL_CREDIT_INDICATION, 0x01, 0x03, 0x00,
        0x41, 0x00, 0x05
    };

    mock_hci_transport_outgoing_packet_size = 0;
    mock_hci_transport_receive_packet(HCI_ACL_DATA_PACKET, packet, sizeof(packet));
    CHECK(mock_hci_transport_outgoing_packet_size > 0);
}

TEST(L2CAP_CHANNELS, le_credit_indication_unknown_cid){
    hci_setup_test_connections_fuzz();
    uint8_t packet[] = {
        0x05, 0x20, 0x0c, 0x00,
        0x08, 0x00, 0x05, 0x00,
        L2CAP_FLOW_CONTROL_CREDIT_INDICATION, 0x01, 0x04, 0x00,
        0x41, 0x00, 0x05, 0x00
    };

    mock_hci_transport_outgoing_packet_size = 0;
    mock_hci_transport_receive_packet(HCI_ACL_DATA_PACKET, packet, sizeof(packet));
    CHECK_EQUAL(0, mock_hci_transport_outgoing_packet_size);
}
TEST(L2CAP_CHANNELS, fuzz) {
    l2cap_setup_test_channels_fuzz();
    l2cap_channel_t * channel = l2cap_get_dynamic_channel_fuzz();
    CHECK(channel != NULL);
    l2cap_free_channels_fuzz();
    CHECK(l2cap_get_dynamic_channel_fuzz() == NULL);
}

int main (int argc, const char * argv[]){
    return CommandLineTestRunner::RunAllTests(argc, argv);
}
