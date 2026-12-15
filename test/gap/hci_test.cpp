#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "CppUTest/TestHarness.h"
#include "CppUTest/CommandLineTestRunner.h"
#include "CppUTestExt/MockSupport.h"

#include "hci_cmd.h"

#include "btstack_memory.h"
#include "hci.h"

#include <bluetooth_company_id.h>

#include "ble/gatt_client.h"
#include "btstack_event.h"
#include "hci_dump.h"
#include "hci_dump_posix_fs.h"
#include "btstack_debug.h"
#include "btstack_util.h"
#include "btstack_run_loop.h"
#include "btstack_run_loop_posix.h"

typedef struct {
    uint8_t type;
    uint16_t size;
    uint8_t  buffer[258];
} hci_packet_t;

#define MAX_HCI_PACKETS 10
static uint16_t transport_count_packets;
static hci_packet_t transport_packets[MAX_HCI_PACKETS];
static int can_send_now = 1;
static int transport_send_fail_countdown;
static  void (*packet_handler)(uint8_t packet_type, uint8_t *packet, uint16_t size);
static uint16_t received_hci_events;
static uint16_t received_acl_packets;
static uint16_t received_gap_inquiry_results;
static btstack_packet_callback_registration_t hci_event_callback_registration;

#ifdef ENABLE_LE_EXTENDED_ADVERTISING
static uint8_t extended_reports[2][26];
static unsigned int extended_report_count;

static void extended_report_handler(uint8_t packet_type, uint16_t channel, uint8_t * packet, uint16_t size){
    UNUSED(channel);
    if (packet_type != HCI_EVENT_PACKET || packet[0] != GAP_EVENT_EXTENDED_ADVERTISING_REPORT) return;
    if (extended_report_count >= 2 || size != sizeof(extended_reports[0])) return;
    memcpy(extended_reports[extended_report_count++], packet, size);
}
#endif

#if 0
static btstack_timer_source_t packet_sent_timer;

static const uint8_t packet_sent_event[] = { HCI_EVENT_TRANSPORT_PACKET_SENT, 0};

// sm_trigger_run allows to schedule callback from main run loop // reduces stack depth
static void hci_transport_emit_packet_sent(btstack_timer_source_t * ts){
    UNUSED(ts);
    // notify upper stack that it can send again
    can_send_now = 1;
    packet_handler(HCI_EVENT_PACKET, (uint8_t *) &packet_sent_event[0], sizeof(packet_sent_event));
}

static void hci_transport_trigger_packet_sent(void) {
    btstack_run_loop_remove_timer(&packet_sent_timer);
    btstack_run_loop_set_timer_handler(&packet_sent_timer, &hci_transport_emit_packet_sent);
    btstack_run_loop_set_timer(&packet_sent_timer, 0);
    btstack_run_loop_add_timer(&packet_sent_timer);
}

static int hci_transport_test_can_send_now(uint8_t packet_type){
    return can_send_now;
}
#endif

static int hci_transport_test_set_baudrate(uint32_t baudrate){
    UNUSED(baudrate);
    return 0;
}

static int hci_transport_test_send_packet(uint8_t packet_type, uint8_t * packet, int size){
    if (transport_send_fail_countdown > 0){
        transport_send_fail_countdown--;
        return -1;
    }
    btstack_assert(transport_count_packets < MAX_HCI_PACKETS);
    memcpy(transport_packets[transport_count_packets].buffer, packet, size);
    transport_packets[transport_count_packets].type = packet_type;
    transport_packets[transport_count_packets].size = size;
    transport_count_packets++;
    return 0;
}

static void hci_transport_test_init(const void * transport_config){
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
        /* const char * name; */                                        "TEST",
        /* void   (*init) (const void *transport_config); */            &hci_transport_test_init,
        /* int    (*open)(void); */                                     &hci_transport_test_open,
        /* int    (*close)(void); */                                    &hci_transport_test_close,
        /* void   (*register_packet_handler)(void (*handler)(...); */   &hci_transport_test_register_packet_handler,
        /* int    (*can_send_packet_now)(uint8_t packet_type); */       NULL,
        /* int    (*send_packet)(...); */                               &hci_transport_test_send_packet,
        /* int    (*set_baudrate)(uint32_t baudrate); */                &hci_transport_test_set_baudrate,
        /* void   (*reset_link)(void); */                               NULL,
        /* void   (*set_sco_config)(uint16_t voice_setting, int num_connections); */ NULL,
};

static uint16_t next_hci_packet;

void CHECK_EQUAL_ARRAY(const uint8_t * expected, const uint8_t * actual, int size){
    for (int i=0; i<size; i++){
        BYTES_EQUAL(expected[i], actual[i]);
    }
}

void CHECK_HCI_COMMAND(const hci_cmd_t * expected_hci_command){
    uint16_t actual_opcode = little_endian_read_16(transport_packets[next_hci_packet].buffer, 0);
    next_hci_packet++;
    CHECK_EQUAL(expected_hci_command->opcode, actual_opcode);
}

static void hci_test_execute_pending_callbacks(void){
    btstack_run_loop_base_execute_callbacks();
}

static void test_hci_event_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    UNUSED(channel);
    UNUSED(packet);
    UNUSED(size);
    if (packet_type == HCI_EVENT_PACKET){
        received_hci_events++;
        if (hci_event_packet_get_type(packet) == GAP_EVENT_INQUIRY_RESULT){
            received_gap_inquiry_results++;
        }
    }
}

static void test_acl_packet_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    UNUSED(channel);
    UNUSED(packet);
    UNUSED(size);
    if (packet_type == HCI_ACL_DATA_PACKET){
        received_acl_packets++;
    }
}

TEST_GROUP(HCI){
        hci_stack_t * hci_stack;

    void setup(void){
            transport_count_packets = 0;
            can_send_now = 1;
            transport_send_fail_countdown = 0;
            next_hci_packet = 0;
            hci_init(&hci_transport_test, NULL);
            hci_stack = hci_get_stack();
            hci_simulate_working_fuzz();
            hci_setup_test_connections_fuzz();
            received_hci_events = 0;
            received_acl_packets = 0;
            received_gap_inquiry_results = 0;
            memset(&hci_event_callback_registration, 0, sizeof(hci_event_callback_registration));
            // register for HCI events
            mock().expectOneCall("hci_can_send_packet_now_using_packet_buffer").andReturnValue(1);
        }
        void teardown(void){
            mock().clear();
        }
};

TEST(HCI, GetSetConnectionRange){
    le_connection_parameter_range_t range;
    gap_get_connection_parameter_range(&range);
    gap_set_connection_parameter_range(&range);
}

TEST(HCI, AdvertisingDataReplacementRestartsUpload){
    typedef uint8_t (*set_data_t)(uint8_t, uint16_t, const uint8_t *);
    const set_data_t setters[] = {
        gap_extended_advertising_set_adv_data,
        gap_extended_advertising_set_scan_response_data,
        gap_periodic_advertising_set_data,
    };
    const uint16_t opcodes[] = {
        HCI_OPCODE_HCI_LE_SET_EXTENDED_ADVERTISING_DATA,
        HCI_OPCODE_HCI_LE_SET_EXTENDED_SCAN_RESPONSE_DATA,
        HCI_OPCODE_HCI_LE_SET_PERIODIC_ADVERTISING_DATA,
    };
    const uint16_t replacement_lengths[] = { 0, 10, 251, 300 };
    uint8_t original[502];
    uint8_t replacement[300];
    memset(original, 0x11, sizeof(original));
    memset(replacement, 0x22, sizeof(replacement));
    for (unsigned type = 0; type < 3; type++){
        for (unsigned length_index = 0; length_index < 4; length_index++){
            le_advertising_set_t advertising_set = {};
            advertising_set.advertising_handle = 1;
            btstack_linked_list_add(&hci_stack->le_advertising_sets, (btstack_linked_item_t *)&advertising_set);
            hci_stack->local_supported_commands = UINT32_MAX;
            hci_stack->num_cmd_packets = 1;
            transport_count_packets = 0;
            CHECK_EQUAL(ERROR_CODE_SUCCESS, setters[type](1, sizeof(original), original));
            CHECK_EQUAL(1, transport_count_packets);
            CHECK_EQUAL(opcodes[type], little_endian_read_16(transport_packets[0].buffer, 0));
            CHECK_EQUAL(1, transport_packets[0].buffer[4]); // First fragment
            const uint16_t length = replacement_lengths[length_index];
            CHECK_EQUAL(ERROR_CODE_SUCCESS, setters[type](1, length, replacement));
            CHECK_EQUAL(1, transport_count_packets); // Old command still pending
            btstack_run_loop_base_execute_callbacks(); // Release the synchronous transport buffer

            uint8_t complete[] = { HCI_EVENT_COMMAND_COMPLETE, 4, 1, 0, 0, 0 };
            little_endian_store_16(complete, 3, opcodes[type]);
            packet_handler(HCI_EVENT_PACKET, complete, sizeof(complete));
            CHECK_EQUAL(2, transport_count_packets);
            const uint8_t * command = transport_packets[1].buffer;
            CHECK_EQUAL(opcodes[type], little_endian_read_16(command, 0));
            CHECK_EQUAL(length <= 251 ? 3 : 1, command[4]); // Complete or first fragment
            unsigned length_pos = type == 2 ? 5 : 6;
            CHECK_EQUAL(length <= 251 ? length : 251, command[length_pos]);
            CHECK_EQUAL_ARRAY(replacement, command + length_pos + 1, command[length_pos]);
            btstack_run_loop_base_execute_callbacks();
            if (length > 251){
                packet_handler(HCI_EVENT_PACKET, complete, sizeof(complete));
                CHECK_EQUAL(3, transport_count_packets);
                command = transport_packets[2].buffer;
                CHECK_EQUAL(2, command[4]); // Last fragment
                CHECK_EQUAL(length - 251, command[length_pos]);
                CHECK_EQUAL_ARRAY(replacement + 251, command + length_pos + 1, command[length_pos]);
            }
            btstack_run_loop_base_execute_callbacks();
            btstack_linked_list_remove(&hci_stack->le_advertising_sets, (btstack_linked_item_t *)&advertising_set);
        }
    }
}

TEST(HCI, ConnectionRangeValid){
    le_connection_parameter_range_t range = {
            .le_conn_interval_min = 1, 
            .le_conn_interval_max = 10,
            .le_conn_latency_min = 1, 
            .le_conn_latency_max = 10,
            .le_supervision_timeout_min = 1,
            .le_supervision_timeout_max = 10
    };
    CHECK_EQUAL( 0, gap_connection_parameter_range_included(&range, 0, 0, 0, 0));
    CHECK_EQUAL( 0, gap_connection_parameter_range_included(&range, 2, 11, 0, 0));
    CHECK_EQUAL( 0, gap_connection_parameter_range_included(&range, 2, 9, 11, 0));
    CHECK_EQUAL( 0, gap_connection_parameter_range_included(&range, 2, 0, 0, 0));
    CHECK_EQUAL( 0, gap_connection_parameter_range_included(&range, 2, 9, 0, 0));
    CHECK_EQUAL( 0, gap_connection_parameter_range_included(&range, 2, 9, 10, 0));
    CHECK_EQUAL( 0, gap_connection_parameter_range_included(&range, 2, 9, 5, 0));
    CHECK_EQUAL( 0, gap_connection_parameter_range_included(&range, 2, 9, 5, 11));
    CHECK_EQUAL( 1, gap_connection_parameter_range_included(&range, 2, 9, 5, 5));
}

TEST(HCI, other_functions){
    gap_set_scan_phys(1);
    gap_set_connection_phys(1);
    hci_enable_custom_pre_init();
    gap_whitelist_clear();
}

TEST(HCI, gap_whitelist_add_remove){
    bd_addr_type_t addr_type = BD_ADDR_TYPE_ACL;
    bd_addr_t addr = { 0 };

    uint8_t status = gap_whitelist_add(addr_type, addr);
    CHECK_EQUAL(ERROR_CODE_SUCCESS, status);
    hci_test_execute_pending_callbacks();

    status = gap_whitelist_add(addr_type, addr);
    CHECK_EQUAL(ERROR_CODE_COMMAND_DISALLOWED, status);

    status = gap_whitelist_remove(addr_type, addr);
    CHECK_EQUAL(ERROR_CODE_SUCCESS, status);
    hci_test_execute_pending_callbacks();

    status = gap_whitelist_remove(addr_type, addr);
    CHECK_EQUAL(ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER, status);

    status = gap_whitelist_remove(BD_ADDR_TYPE_SCO, addr);
    CHECK_EQUAL(ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER, status);
}

TEST(HCI, gap_connect_with_whitelist){
    uint8_t status = gap_connect_with_whitelist();
    CHECK_EQUAL(ERROR_CODE_SUCCESS, status);

    bd_addr_type_t addr_type = BD_ADDR_TYPE_LE_PUBLIC;
    bd_addr_t addr = { 0 };
    gap_auto_connection_start(addr_type, addr);

    status = gap_connect_with_whitelist();
    CHECK_EQUAL(ERROR_CODE_COMMAND_DISALLOWED, status);
}

TEST(HCI, gap_auto_connection_start_stop){
    bd_addr_type_t addr_type = BD_ADDR_TYPE_LE_PUBLIC;
    bd_addr_t addr = { 0 };

    uint8_t status = gap_auto_connection_start(addr_type, addr);
    CHECK_EQUAL(ERROR_CODE_SUCCESS, status);

    status = gap_auto_connection_stop(addr_type, addr);
    CHECK_EQUAL(ERROR_CODE_SUCCESS, status);
}

TEST(HCI, gap_auto_connection_stop_all){
    bd_addr_type_t addr_type = BD_ADDR_TYPE_LE_PUBLIC;
    bd_addr_t addr = { 0 };

    uint8_t status = gap_auto_connection_start(addr_type, addr);
    CHECK_EQUAL(ERROR_CODE_SUCCESS, status);

    status = gap_auto_connection_stop_all();
    CHECK_EQUAL(ERROR_CODE_SUCCESS, status);
}

TEST(HCI, gap_read_rssi){
    int status = gap_read_rssi(HCI_CON_HANDLE_INVALID);
    CHECK_EQUAL(0, status);

    status = gap_read_rssi(0x01);
    CHECK_EQUAL(1, status);
}

TEST(HCI, gap_le_connection_interval){
    uint16_t con_interval = gap_le_connection_interval(HCI_CON_HANDLE_INVALID);
    CHECK_EQUAL(0, con_interval);

    con_interval = gap_le_connection_interval(0x01);
    CHECK_EQUAL(0, con_interval);
}


TEST(HCI, gap_get_connection_type){
    gap_connection_type_t type = gap_get_connection_type(HCI_CON_HANDLE_INVALID);
    CHECK_EQUAL(GAP_CONNECTION_INVALID, type);

    type = gap_get_connection_type(0x01);
    CHECK_EQUAL(GAP_CONNECTION_ACL, type);
}

TEST(HCI, gap_le_set_phy){
    uint8_t status = gap_le_set_phy(HCI_CON_HANDLE_INVALID, 0, 0, 0, 0);
    CHECK_EQUAL(ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER, status);

    status = gap_le_set_phy(0x01, 0, 0, 0, 0);
    CHECK_EQUAL(ERROR_CODE_SUCCESS, status);
}

TEST(HCI, hci_connection_for_bd_addr_and_type){
    bd_addr_type_t addr_type = BD_ADDR_TYPE_ACL;
    bd_addr_t addr = { 0 };

    hci_connection_t * con = hci_connection_for_bd_addr_and_type(addr , addr_type);
    CHECK_EQUAL(NULL, con);
}

TEST(HCI, hci_number_free_acl_slots_for_handle){
    int free_acl_slots_num = hci_number_free_acl_slots_for_handle(HCI_CON_HANDLE_INVALID);
    CHECK_EQUAL(0, free_acl_slots_num);
}

TEST(HCI, hci_send_acl_packet_buffer_no_connection){
    hci_reserve_packet_buffer();
    uint8_t status = hci_send_acl_packet_buffer(16);
    CHECK_EQUAL(ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER, status);
}

TEST(HCI, hci_send_acl_packet_buffer_oversized){
    hci_reserve_packet_buffer();
    uint8_t status = hci_send_acl_packet_buffer(HCI_ACL_BUFFER_SIZE + 1u);
    CHECK_EQUAL(ERROR_CODE_INVALID_HCI_COMMAND_PARAMETERS, status);

    // The failed send must release the prepared-packet reservation.
    hci_reserve_packet_buffer();
    hci_release_packet_buffer();
}

TEST(HCI, hci_send_acl_packet_buffer){
    hci_reserve_packet_buffer();
    uint8_t * packet = hci_get_outgoing_packet_buffer();
    uint8_t flags = 0x02;
    // LE Packet
    uint16_t acl_len = 50;
    hci_stack->le_data_packets_length = acl_len - 10;;
    little_endian_store_16(packet, 0, 0x05 | (flags << 12));
    uint8_t status = hci_send_acl_packet_buffer(acl_len);
    CHECK_EQUAL(ERROR_CODE_SUCCESS, status);
    hci_stack->le_data_packets_length = 0;
}

TEST(HCI, hci_send_acl_packet_buffer_transport_error_rolls_back){
    hci_reserve_packet_buffer();
    uint8_t * packet = hci_get_outgoing_packet_buffer();
    uint8_t flags = 0x02;
    uint16_t acl_len = 50;
    hci_stack->le_data_packets_length = acl_len - 10;
    little_endian_store_16(packet, 0, 0x05 | (flags << 12));
    hci_connection_t * connection = hci_connection_for_handle(0x0005);
    CHECK(connection != NULL);
    uint8_t sent_before = connection->num_packets_sent;
    transport_send_fail_countdown = 1;
    uint8_t status = hci_send_acl_packet_buffer(acl_len);
    CHECK_EQUAL(ERROR_CODE_HARDWARE_FAILURE, status);
    CHECK_EQUAL(sent_before, connection->num_packets_sent);
    CHECK_EQUAL(0, hci_stack->acl_fragmentation_pos);
    CHECK_EQUAL(0, hci_stack->acl_fragmentation_total_size);
    CHECK(!hci_is_packet_buffer_reserved());
    hci_stack->le_data_packets_length = 0;
    // The failed send must release the prepared-packet reservation.
    hci_reserve_packet_buffer();
    hci_release_packet_buffer();
}

TEST(HCI, hci_send_cmd_packet){
    bd_addr_t addr = { 0 };

    uint8_t status = hci_send_cmd(&hci_write_loopback_mode, 1);
    CHECK_EQUAL(0, status);
    hci_test_execute_pending_callbacks();

    uint8_t i;
    for (i = 0; i < 3; i++){
        status = hci_send_cmd(&hci_le_create_connection, 
            1000,      // scan interval: 625 ms
            1000,      // scan interval: 625 ms
            i,         // don't use whitelist
            0,         // peer address type: public
            addr,      // remote bd addr
            0, // random or public
            80,        // conn interval min
            80,        // conn interval max (3200 * 0.625)
            0,         // conn latency
            2000,      // supervision timeout
            0,         // min ce length
            1000       // max ce length
        );
        CHECK_EQUAL(0, status);
        hci_test_execute_pending_callbacks();
    }
}

TEST(HCI, hci_send_cmd_va_arg){
    hci_reserve_packet_buffer();
    uint8_t status = hci_send_cmd(&hci_write_loopback_mode, 1);
    CHECK_EQUAL(ERROR_CODE_COMMAND_DISALLOWED, status);
}

TEST(HCI, hci_power_control){
    int status = hci_power_control(HCI_POWER_ON);
    CHECK_EQUAL(0, status);
}

TEST(HCI, NumPeripherals){
    gap_set_max_number_peripheral_connections(1);
}

TEST(HCI, MaxAclLen){
    hci_max_acl_data_packet_length();
}

TEST(HCI, Flushable){
    hci_non_flushable_packet_boundary_flag_supported();
}

TEST(HCI, RemovePacketHandler){
    hci_remove_event_handler(NULL);
}

static void dummy_fn(const void * config){
    UNUSED(config);
}
TEST(HCI, SetChipset){
    hci_set_chipset(NULL);
    btstack_chipset_t chipset_driver = { NULL, NULL, NULL, NULL, NULL };
    hci_set_chipset(NULL);
    chipset_driver.init = dummy_fn;
}

TEST(HCI, SetControl){
    btstack_control_t hardware_control = {};
    hardware_control.init = &dummy_fn;
    hci_set_control(&hardware_control);
}

//TEST(HCI, Close){
//    hci_close();
//}

TEST(HCI, SetPublicAddress){
    bd_addr_t addr = { 0 };
    hci_set_bd_addr(addr);
}

TEST(HCI, DisconnectSecurityBlock){
    hci_disconnect_security_block(HCI_CON_HANDLE_INVALID);
    hci_disconnect_security_block(3);
}

TEST(HCI, SetDuplicateFilter){
    gap_set_scan_duplicate_filter(true);
}

TEST(HCI, ConnectCancel){
    uint8_t status;
    status = gap_connect_with_whitelist();
    CHECK_EQUAL(ERROR_CODE_SUCCESS, status);
    gap_connect_cancel();

    bd_addr_type_t addr_type = BD_ADDR_TYPE_LE_PUBLIC;
    bd_addr_t addr = { 0 };
    gap_connect(addr, addr_type);
    gap_connect_cancel();
}

TEST(HCI, SetGapConnParams){
    gap_set_connection_parameters(0, 0, 0, 0, 0, 0, 0, 0);
}

TEST(HCI, UpdateConnParams){
    gap_update_connection_parameters(HCI_CON_HANDLE_INVALID, 0, 0, 0, 0);
    gap_update_connection_parameters(5, 0, 0, 0, 0);
}

TEST(HCI, RequestConnParamUpdate){
    gap_request_connection_parameter_update(HCI_CON_HANDLE_INVALID, 0, 0, 0, 0);
    gap_request_connection_parameter_update(5, 0, 0, 0, 0);
}

TEST(HCI, SetScanResponse){
    gap_scan_response_set_data(0, NULL);
}

TEST(HCI, SetAddrType){
    hci_le_set_own_address_type(0);
    hci_le_set_own_address_type(1);
}

TEST(HCI, AdvEnable){
    gap_advertisements_enable(0);
    gap_advertisements_enable(1);
}

TEST(HCI, SetRandomAddr){
    bd_addr_t addr = { 0 };
    hci_le_random_address_set(addr);
}

TEST(HCI, Disconnect){
    gap_disconnect(HCI_CON_HANDLE_INVALID);
    gap_disconnect(5);
}

TEST(HCI, GetRole){
    gap_get_role(HCI_CON_HANDLE_INVALID);
    gap_get_role(5);
}
TEST(HCI, hci_is_le_identity_address_type_other){
    hci_is_le_identity_address_type(BD_ADDR_TYPE_LE_PUBLIC_IDENTITY);
    hci_is_le_identity_address_type(BD_ADDR_TYPE_LE_RANDOM);
}

TEST(HCI, hci_can_send_command_packet_now){
    can_send_now = 0;
    hci_can_send_command_packet_now();
    can_send_now = 1;
    hci_can_send_command_packet_now();
}

TEST(HCI, hci_can_send_prepared_acl_packet_now){
    can_send_now = 0;
    hci_can_send_prepared_acl_packet_now(0);
    can_send_now = 1;
    hci_can_send_prepared_acl_packet_now(0);
}

TEST(HCI, hci_can_send_acl_le_packet_now) {
    can_send_now = 0;
    hci_can_send_acl_le_packet_now();
    can_send_now = 1;
    hci_can_send_acl_le_packet_now();
}
TEST(HCI, hci_number_free_acl_slots_for_connection_type) {
    CHECK_EQUAL(0, hci_number_free_acl_slots_for_connection_type(BD_ADDR_TYPE_UNKNOWN));
    CHECK_EQUAL(255, hci_number_free_acl_slots_for_connection_type(BD_ADDR_TYPE_ACL));
    CHECK_EQUAL(255, hci_number_free_acl_slots_for_connection_type(BD_ADDR_TYPE_LE_PUBLIC));
    // tweak stack
    hci_stack_t * hci_stack = hci_get_stack();
    hci_stack->le_acl_packets_total_num = 1;
    CHECK_EQUAL(1, hci_number_free_acl_slots_for_connection_type(BD_ADDR_TYPE_LE_PUBLIC));
}

// TEST(HCI, hci_close) {
//     hci_close();
// }

TEST(HCI, gap_connect) {
    bd_addr_type_t addr_type = BD_ADDR_TYPE_LE_PUBLIC;
    bd_addr_t addr = { 0 };

    uint8_t status;
    status = gap_connect(addr, addr_type);
    CHECK_EQUAL(ERROR_CODE_SUCCESS, status);
    status = gap_connect(addr, addr_type);
    CHECK_EQUAL(ERROR_CODE_COMMAND_DISALLOWED, status);
}

TEST(HCI, hci_emit_state) {
    hci_emit_state();
}

TEST(HCI, gap_request_connection_subrating) {
    int status = gap_request_connection_subrating(HCI_CON_HANDLE_INVALID, 0, 0, 0, 0, 0);
    CHECK_EQUAL(ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER, status);
    status = gap_request_connection_subrating(0x01, 0, 0, 0, 0, 0);
    CHECK_EQUAL(ERROR_CODE_SUCCESS, status);
}


TEST(HCI, hci_set_hardware_error_callback) {
    hci_set_hardware_error_callback(NULL);
}

TEST(HCI, hci_disconnect_all) {
    hci_disconnect_all();
}

TEST(HCI, hci_get_manufacturer) {
    hci_get_manufacturer();
}
TEST(HCI, gap_authorization_state) {
    gap_authorization_state(HCI_CON_HANDLE_INVALID);
}
#ifdef ENABLE_LE_PRIVACY_ADDRESS_RESOLUTION
TEST(HCI, hci_load_le_device_db_entry_into_resolving_list) {
    hci_load_le_device_db_entry_into_resolving_list(0);
}

TEST(HCI, hci_remove_le_device_db_entry_from_resolving_list) {
    hci_remove_le_device_db_entry_from_resolving_list(0);
}

TEST(HCI, gap_load_resolving_list_from_le_device_db) {
    gap_load_resolving_list_from_le_device_db();
}
#endif

TEST(HCI, gap_privacy_client) {
    gap_privacy_client_t client;
    gap_privacy_client_register(&client);
    gap_privacy_client_ready(&client);
    gap_privacy_client_unregister(&client);
}

TEST(HCI, acl_handling) {
    uint16_t con_handle = 1;
    uint8_t flags = 0;

    uint8_t packet[16];
    // no connection for invalid handle
    memset(packet, 0xff, sizeof(packet));
    packet_handler(HCI_ACL_DATA_PACKET, packet, sizeof(packet));
    // invalid length
    little_endian_store_16(packet, 0, con_handle | (flags << 12));
    packet_handler(HCI_ACL_DATA_PACKET, packet, sizeof(packet));
    // fix length
    little_endian_store_16(packet, 2, 12);
    little_endian_store_16(packet, 6, 8);

    // unexpected acl continuation
    flags = 0x01;
    little_endian_store_16(packet, 0, con_handle | (flags << 12));
    packet_handler(HCI_ACL_DATA_PACKET, packet, sizeof(packet));
    // invalid packet boundary flags
    flags = 0x03;
    little_endian_store_16(packet, 0, con_handle | (flags << 12));
    packet_handler(HCI_ACL_DATA_PACKET, packet, sizeof(packet));
    // oversized first fragment
    flags = 0x02;
    little_endian_store_16(packet, 0, con_handle | (flags << 12));
    little_endian_store_16(packet, 2, 1996);
    packet_handler(HCI_ACL_DATA_PACKET, packet, 2000);

    // 1a store first flushable fragment
    flags = 0x02;
    little_endian_store_16(packet, 0, con_handle | (flags << 12));
    little_endian_store_16(packet, 2, 12);
    little_endian_store_16(packet, 4, 20);
    packet_handler(HCI_ACL_DATA_PACKET, packet, sizeof(packet));

    // 1b another first non-flushable
    flags = 0x06;
    little_endian_store_16(packet, 0, con_handle | (flags << 12));
    packet_handler(HCI_ACL_DATA_PACKET, packet, sizeof(packet));

    // 1c another first
    packet_handler(HCI_ACL_DATA_PACKET, packet, sizeof(packet));

    // oversized continuation fragment
    flags = 0x01;
    little_endian_store_16(packet, 0, con_handle | (flags << 12));
    little_endian_store_16(packet, 2, 1996);
    packet_handler(HCI_ACL_DATA_PACKET, packet, 2000);
}

TEST(HCI, acl_first_fragment_requires_complete_l2cap_header) {
    uint8_t packet[] = {
        0x01, 0x20,
        0x01, 0x00,
        0x00,
    };

    packet_handler(HCI_ACL_DATA_PACKET, packet, sizeof(packet));
}

TEST(HCI, incoming_event_packet_bounds_check) {
    hci_event_callback_registration.callback = &test_hci_event_handler;
    hci_add_event_handler(&hci_event_callback_registration);

    uint8_t packet[] = {
        HCI_EVENT_COMMAND_COMPLETE,
        3,
        1,
        0x00,
        0x00,
    };

    packet_handler(HCI_EVENT_PACKET, packet, 1);
    CHECK_EQUAL(0, received_hci_events);

    packet_handler(HCI_EVENT_PACKET, packet, sizeof(packet) - 1);
    CHECK_EQUAL(0, received_hci_events);

    packet[1] = 2;
    packet_handler(HCI_EVENT_PACKET, packet, sizeof(packet));
    CHECK_EQUAL(0, received_hci_events);

    packet[1] = 3;
    packet_handler(HCI_EVENT_PACKET, packet, sizeof(packet));
    CHECK_EQUAL(1, received_hci_events);
}

#ifdef ENABLE_LE_EXTENDED_ADVERTISING
TEST(HCI, extended_advertising_reports_respect_packet_boundaries) {
    hci_event_callback_registration.callback = &extended_report_handler;
    hci_add_event_handler(&hci_event_callback_registration);
    hci_stack->le_scanning_enabled = true;
    extended_report_count = 0;

    // Two complete non-legacy reports, each with no advertising data.
    uint8_t packet[4 + 2 * 24] = { HCI_EVENT_LE_META, sizeof(packet) - 2,
        HCI_SUBEVENT_LE_EXTENDED_ADVERTISING_REPORT, 2 };
    packet[4 + 2] = 1;
    packet[4 + 24 + 2] = 2;
    packet_handler(HCI_EVENT_PACKET, packet, sizeof(packet));
    CHECK_EQUAL(2, extended_report_count);
    for (unsigned int i = 0; i < 2; i++) {
        BYTES_EQUAL(GAP_EVENT_EXTENDED_ADVERTISING_REPORT, extended_reports[i][0]);
        BYTES_EQUAL(24, extended_reports[i][1]);
        CHECK_EQUAL_ARRAY(&packet[4 + i * 24], &extended_reports[i][2], 24);
    }

    // The report ends exactly at the end of this stack-allocated packet.
    uint8_t single[4 + 24] = { HCI_EVENT_LE_META, sizeof(single) - 2,
        HCI_SUBEVENT_LE_EXTENDED_ADVERTISING_REPORT, 1 };
    extended_report_count = 0;
    packet_handler(HCI_EVENT_PACKET, single, sizeof(single));
    CHECK_EQUAL(1, extended_report_count);
    CHECK_EQUAL_ARRAY(&single[4], &extended_reports[0][2], 24);
}
#endif

#ifdef ENABLE_LE_ISOCHRONOUS_STREAMS
TEST(HCI, cis_established_for_unknown_handle_is_ignored) {
    // A controller can report a stale or unsolicited CIS Established event.
    // It must not be assumed to have a matching local ISO stream.
    uint8_t packet[31] = { 0 };
    packet[0] = HCI_EVENT_LE_META;
    packet[1] = sizeof(packet) - 2;
    packet[2] = HCI_SUBEVENT_LE_CIS_ESTABLISHED;
    little_endian_store_16(packet, 4, 0x0042);

    hci_stack->iso_active_operation_type = HCI_ISO_TYPE_CIS;
    packet_handler(HCI_EVENT_PACKET, packet, sizeof(packet));
}

TEST(HCI, create_big_complete_with_wrong_bis_count_is_rejected) {
    le_audio_big_t big = { 0 };
    big.big_handle = 1;
    big.num_bis = 2;
    big.state = LE_AUDIO_BIG_STATE_W4_ESTABLISHED;
    btstack_linked_list_add(&hci_stack->le_audio_bigs, (btstack_linked_item_t *) &big);

    for (uint8_t i = 0; i < big.num_bis; i++) {
        hci_iso_stream_t * stream = btstack_memory_hci_iso_stream_get();
        CHECK_TRUE(stream != NULL);
        stream->iso_type = HCI_ISO_TYPE_BIS;
        stream->group_id = big.big_handle;
        btstack_linked_list_add(&hci_stack->iso_streams, (btstack_linked_item_t *) stream);
    }

    uint8_t packet[21] = { 0 };
    packet[0] = HCI_EVENT_LE_META;
    packet[1] = sizeof(packet) - 2;
    packet[2] = HCI_SUBEVENT_LE_CREATE_BIG_COMPLETE;
    packet[4] = big.big_handle;
    packet[20] = big.num_bis - 1;

    hci_stack->iso_active_operation_type = HCI_ISO_TYPE_BIS;
    hci_stack->iso_active_operation_group_id = big.big_handle;
    packet_handler(HCI_EVENT_PACKET, packet, sizeof(packet));
    CHECK_TRUE(hci_stack->le_audio_bigs == NULL);
    CHECK_TRUE(hci_stack->iso_streams == NULL);
}

TEST(HCI, big_sync_established_failure_releases_bis_streams) {
    le_audio_big_sync_t big_sync = { 0 };
    big_sync.big_handle = 1;
    big_sync.state = LE_AUDIO_BIG_STATE_W4_ESTABLISHED;
    btstack_linked_list_add(&hci_stack->le_audio_big_syncs, (btstack_linked_item_t *) &big_sync);

    hci_iso_stream_t * stream = btstack_memory_hci_iso_stream_get();
    CHECK_TRUE(stream != NULL);
    stream->iso_type = HCI_ISO_TYPE_BIS;
    stream->group_id = big_sync.big_handle;
    btstack_linked_list_add(&hci_stack->iso_streams, (btstack_linked_item_t *) stream);

    uint8_t packet[] = {
        HCI_EVENT_LE_META, 3, HCI_SUBEVENT_LE_BIG_SYNC_ESTABLISHED,
        ERROR_CODE_COMMAND_DISALLOWED, big_sync.big_handle,
    };
    hci_stack->iso_active_operation_type = HCI_ISO_TYPE_BIS;
    hci_stack->iso_active_operation_group_id = big_sync.big_handle;
    packet_handler(HCI_EVENT_PACKET, packet, sizeof(packet));

    CHECK_TRUE(hci_stack->le_audio_big_syncs == NULL);
    CHECK_TRUE(hci_stack->iso_streams == NULL);
}

TEST(HCI, stale_big_completion_does_not_replace_bis_handles) {
    le_audio_big_t big = { 0 };
    big.big_handle = 1;
    big.num_bis = 1;
    big.bis_con_handles[0] = 0x0042;
    big.state = LE_AUDIO_BIG_STATE_ACTIVE;
    btstack_linked_list_add(&hci_stack->le_audio_bigs, (btstack_linked_item_t *) &big);

    hci_iso_stream_t * stream = btstack_memory_hci_iso_stream_get();
    CHECK_TRUE(stream != NULL);
    stream->iso_type = HCI_ISO_TYPE_BIS;
    stream->group_id = big.big_handle;
    stream->cis_handle = big.bis_con_handles[0];
    btstack_linked_list_add(&hci_stack->iso_streams, (btstack_linked_item_t *) stream);

    uint8_t packet[23] = { 0 };
    packet[0] = HCI_EVENT_LE_META;
    packet[1] = sizeof(packet) - 2;
    packet[2] = HCI_SUBEVENT_LE_CREATE_BIG_COMPLETE;
    packet[4] = big.big_handle;
    packet[20] = big.num_bis;
    little_endian_store_16(packet, 21, 0x0099);

    packet_handler(HCI_EVENT_PACKET, packet, sizeof(packet));

    CHECK_EQUAL(0x0042, big.bis_con_handles[0]);
    CHECK_EQUAL(0x0042, stream->cis_handle);
}

TEST(HCI, stale_big_sync_completion_does_not_replace_bis_handles) {
    le_audio_big_sync_t big_sync = { 0 };
    big_sync.big_handle = 1;
    big_sync.num_bis = 1;
    big_sync.bis_con_handles[0] = 0x0042;
    big_sync.state = LE_AUDIO_BIG_STATE_ACTIVE;
    btstack_linked_list_add(&hci_stack->le_audio_big_syncs, (btstack_linked_item_t *) &big_sync);

    hci_iso_stream_t * stream = btstack_memory_hci_iso_stream_get();
    CHECK_TRUE(stream != NULL);
    stream->iso_type = HCI_ISO_TYPE_BIS;
    stream->group_id = big_sync.big_handle;
    stream->cis_handle = big_sync.bis_con_handles[0];
    btstack_linked_list_add(&hci_stack->iso_streams, (btstack_linked_item_t *) stream);

    uint8_t packet[19] = { 0 };
    packet[0] = HCI_EVENT_LE_META;
    packet[1] = sizeof(packet) - 2;
    packet[2] = HCI_SUBEVENT_LE_BIG_SYNC_ESTABLISHED;
    packet[4] = big_sync.big_handle;
    packet[16] = big_sync.num_bis;
    little_endian_store_16(packet, 17, 0x0099);

    packet_handler(HCI_EVENT_PACKET, packet, sizeof(packet));

    CHECK_EQUAL(0x0042, big_sync.bis_con_handles[0]);
    CHECK_EQUAL(0x0042, stream->cis_handle);
}

TEST(HCI, cancelling_unstarted_big_releases_bis_streams) {
    le_audio_big_t big = { 0 };
    big.big_handle = 1;
    big.state = LE_AUDIO_BIG_STATE_CREATE;
    btstack_linked_list_add(&hci_stack->le_audio_bigs, (btstack_linked_item_t *) &big);

    hci_iso_stream_t * stream = btstack_memory_hci_iso_stream_get();
    CHECK_TRUE(stream != NULL);
    stream->iso_type = HCI_ISO_TYPE_BIS;
    stream->group_id = big.big_handle;
    btstack_linked_list_add(&hci_stack->iso_streams, (btstack_linked_item_t *) stream);

    CHECK_EQUAL(ERROR_CODE_SUCCESS, gap_big_terminate(big.big_handle));
    CHECK_TRUE(hci_stack->le_audio_bigs == NULL);
    CHECK_TRUE(hci_stack->iso_streams == NULL);
}

TEST(HCI, cancelling_unstarted_big_sync_releases_bis_streams) {
    le_audio_big_sync_t big_sync = { 0 };
    big_sync.big_handle = 1;
    big_sync.state = LE_AUDIO_BIG_STATE_CREATE;
    btstack_linked_list_add(&hci_stack->le_audio_big_syncs, (btstack_linked_item_t *) &big_sync);

    hci_iso_stream_t * stream = btstack_memory_hci_iso_stream_get();
    CHECK_TRUE(stream != NULL);
    stream->iso_type = HCI_ISO_TYPE_BIS;
    stream->group_id = big_sync.big_handle;
    btstack_linked_list_add(&hci_stack->iso_streams, (btstack_linked_item_t *) stream);

    CHECK_EQUAL(ERROR_CODE_SUCCESS, gap_big_sync_terminate(big_sync.big_handle));
    CHECK_TRUE(hci_stack->le_audio_big_syncs == NULL);
    CHECK_TRUE(hci_stack->iso_streams == NULL);
}

TEST(HCI, set_cig_parameters_failure_releases_cis_streams) {
    le_audio_cig_t cig = { 0 };
    cig.cig_id = 1;
    btstack_linked_list_add(&hci_stack->le_audio_cigs, (btstack_linked_item_t *) &cig);

    hci_iso_stream_t * stream = btstack_memory_hci_iso_stream_get();
    CHECK_TRUE(stream != NULL);
    stream->iso_type = HCI_ISO_TYPE_CIS;
    stream->group_id = cig.cig_id;
    btstack_linked_list_add(&hci_stack->iso_streams, (btstack_linked_item_t *) stream);

    uint8_t packet[] = {
        HCI_EVENT_COMMAND_COMPLETE, 4, 1,
        HCI_OPCODE_HCI_LE_SET_CIG_PARAMETERS & 0xff,
        HCI_OPCODE_HCI_LE_SET_CIG_PARAMETERS >> 8,
        ERROR_CODE_COMMAND_DISALLOWED,
    };
    hci_stack->iso_active_operation_type = HCI_ISO_TYPE_CIS;
    hci_stack->iso_active_operation_group_id = cig.cig_id;
    packet_handler(HCI_EVENT_PACKET, packet, sizeof(packet));

    CHECK_TRUE(hci_stack->le_audio_cigs == NULL);
    CHECK_TRUE(hci_stack->iso_streams == NULL);
}

TEST(HCI, set_cig_parameters_with_wrong_cis_count_is_rejected) {
    le_audio_cig_t cig = { 0 };
    cig.cig_id = 1;
    cig.num_cis = 2;
    cig.state = LE_AUDIO_CIG_STATE_W4_ESTABLISHED;
    btstack_linked_list_add(&hci_stack->le_audio_cigs, (btstack_linked_item_t *) &cig);

    for (uint8_t i = 0; i < cig.num_cis; i++) {
        hci_iso_stream_t * stream = btstack_memory_hci_iso_stream_get();
        CHECK_TRUE(stream != NULL);
        stream->iso_type = HCI_ISO_TYPE_CIS;
        stream->group_id = cig.cig_id;
        btstack_linked_list_add(&hci_stack->iso_streams, (btstack_linked_item_t *) stream);
    }

    uint8_t packet[12] = { 0 };
    packet[0] = HCI_EVENT_COMMAND_COMPLETE;
    packet[1] = sizeof(packet) - 2;
    packet[2] = 1;
    little_endian_store_16(packet, 3, HCI_OPCODE_HCI_LE_SET_CIG_PARAMETERS);
    packet[5] = ERROR_CODE_SUCCESS;
    packet[7] = cig.num_cis - 1;
    hci_stack->iso_active_operation_type = HCI_ISO_TYPE_CIS;
    hci_stack->iso_active_operation_group_id = cig.cig_id;
    packet_handler(HCI_EVENT_PACKET, packet, sizeof(packet));

    CHECK_TRUE(hci_stack->le_audio_cigs == NULL);
    CHECK_TRUE(hci_stack->iso_streams == NULL);
}

TEST(HCI, duplicate_cis_request_does_not_allocate_another_stream) {
    hci_iso_stream_t * stream = btstack_memory_hci_iso_stream_get();
    CHECK_TRUE(stream != NULL);
    stream->iso_type = HCI_ISO_TYPE_CIS;
    stream->cis_handle = 0x0042;
    btstack_linked_list_add(&hci_stack->iso_streams, (btstack_linked_item_t *) stream);

    uint8_t packet[9] = { 0 };
    packet[0] = HCI_EVENT_LE_META;
    packet[1] = sizeof(packet) - 2;
    packet[2] = HCI_SUBEVENT_LE_CIS_REQUEST;
    little_endian_store_16(packet, 5, stream->cis_handle);
    packet_handler(HCI_EVENT_PACKET, packet, sizeof(packet));

    CHECK_TRUE(hci_stack->iso_streams == (btstack_linked_item_t *) stream);
    hci_stack->iso_streams = NULL;
    btstack_memory_hci_iso_stream_free(stream);
}

TEST(HCI, create_cis_command_status_failure_releases_requested_streams) {
    le_audio_cig_t cig = { 0 };
    cig.cig_id = 1;
    cig.num_cis = 1;
    cig.state = LE_AUDIO_CIG_STATE_W4_CREATE_CIS;
    cig.cis_con_handles[0] = 0x0042;
    btstack_linked_list_add(&hci_stack->le_audio_cigs, (btstack_linked_item_t *) &cig);

    hci_iso_stream_t * stream = btstack_memory_hci_iso_stream_get();
    CHECK_TRUE(stream != NULL);
    stream->iso_type = HCI_ISO_TYPE_CIS;
    stream->group_id = cig.cig_id;
    stream->state = HCI_ISO_STREAM_STATE_REQUESTED;
    btstack_linked_list_add(&hci_stack->iso_streams, (btstack_linked_item_t *) stream);

    uint8_t packet[] = {
        HCI_EVENT_COMMAND_STATUS, 4, ERROR_CODE_COMMAND_DISALLOWED, 1,
        HCI_OPCODE_HCI_LE_CREATE_CIS & 0xff,
        HCI_OPCODE_HCI_LE_CREATE_CIS >> 8,
    };
    hci_stack->iso_active_operation_type = HCI_ISO_TYPE_CIS;
    hci_stack->iso_active_operation_group_id = cig.cig_id;
    packet_handler(HCI_EVENT_PACKET, packet, sizeof(packet));

    CHECK_TRUE(hci_stack->iso_streams == NULL);
}
#endif

TEST(HCI, incoming_acl_packet_bounds_check) {
    hci_register_acl_packet_handler(&test_acl_packet_handler);

    uint8_t packet[] = {
        0x01, 0x20,
        0x04, 0x00,
        0x00, 0x00, 0x00, 0x00,
    };

    packet_handler(HCI_ACL_DATA_PACKET, packet, HCI_ACL_HEADER_SIZE - 1);
    CHECK_EQUAL(0, received_acl_packets);

    packet_handler(HCI_ACL_DATA_PACKET, packet, sizeof(packet) - 1);
    CHECK_EQUAL(0, received_acl_packets);

    little_endian_store_16(packet, 2, 3);
    packet_handler(HCI_ACL_DATA_PACKET, packet, sizeof(packet));
    CHECK_EQUAL(0, received_acl_packets);

    little_endian_store_16(packet, 2, 4);
    packet_handler(HCI_ACL_DATA_PACKET, packet, sizeof(packet));
    CHECK_EQUAL(1, received_acl_packets);
}

TEST(HCI, incoming_unknown_packet_type_bounds_check) {
    uint8_t packet[] = {
        HCI_EVENT_COMMAND_COMPLETE,
        3,
        1,
        0x00,
        0x00,
    };

    packet_handler(0xff, packet, sizeof(packet));
    CHECK_EQUAL(0, received_hci_events);
}

TEST(HCI, number_completed_packets_event_bounds_check) {
    hci_connection_t * connection = hci_connection_for_handle(0x0003);
    CHECK_TRUE(connection != NULL);
    connection->num_packets_sent = 2;

    uint8_t packet[] = {
        HCI_EVENT_NUMBER_OF_COMPLETED_PACKETS,
        5,
        2,
        0x03, 0x00,
        0x01, 0x00,
    };

    packet_handler(HCI_EVENT_PACKET, packet, sizeof(packet));
    CHECK_EQUAL(2, connection->num_packets_sent);

    packet[2] = 1;
    packet_handler(HCI_EVENT_PACKET, packet, sizeof(packet));
    CHECK_EQUAL(1, connection->num_packets_sent);
}

TEST(HCI, le_read_buffer_size_command_complete_bounds_check) {
    uint8_t packet[] = {
        HCI_EVENT_COMMAND_COMPLETE,
        6,
        1,
        0x02, 0x20,
        ERROR_CODE_SUCCESS,
        0x34, 0x00,
    };

    hci_stack->le_data_packets_length = 0;
    hci_stack->le_acl_packets_total_num = 0;
    packet_handler(HCI_EVENT_PACKET, packet, sizeof(packet));
    CHECK_EQUAL(0, hci_stack->le_data_packets_length);
    CHECK_EQUAL(0, hci_stack->le_acl_packets_total_num);

    uint8_t valid_packet[] = {
        HCI_EVENT_COMMAND_COMPLETE,
        7,
        1,
        0x02, 0x20,
        ERROR_CODE_SUCCESS,
        0x34, 0x00,
        0x05,
    };
    packet_handler(HCI_EVENT_PACKET, valid_packet, sizeof(valid_packet));
    CHECK_EQUAL(0x0034, hci_stack->le_data_packets_length);
    CHECK_EQUAL(0x05, hci_stack->le_acl_packets_total_num);
}

#ifdef ENABLE_CLASSIC
TEST(HCI, inquiry_result_bounds_check) {
    hci_event_callback_registration.callback = &test_hci_event_handler;
    hci_add_event_handler(&hci_event_callback_registration);

    uint8_t packet[] = {
        HCI_EVENT_INQUIRY_RESULT,
        14,
        1,
        0x66, 0x55, 0x44, 0x33, 0x22, 0x11,
        0x01,
        0x00,
        0x00,
        0x04, 0x03, 0x02,
        0x08, 0x07,
    };

    packet_handler(HCI_EVENT_PACKET, packet, sizeof(packet));
    CHECK_EQUAL(0, received_gap_inquiry_results);

    uint8_t valid_packet[] = {
        HCI_EVENT_INQUIRY_RESULT,
        15,
        1,
        0x66, 0x55, 0x44, 0x33, 0x22, 0x11,
        0x01,
        0x00,
        0x00,
        0x04, 0x03, 0x02,
        0x08, 0x07,
    };
    packet_handler(HCI_EVENT_PACKET, valid_packet, sizeof(valid_packet));
    CHECK_EQUAL(1, received_gap_inquiry_results);
}
#endif

TEST(HCI, gap_le_get_own_address) {
    uint8_t  addr_type;
    bd_addr_t addr;
    hci_stack->le_own_addr_type = BD_ADDR_TYPE_LE_PUBLIC;
    gap_le_get_own_address(&addr_type, addr);
    hci_stack->le_own_addr_type = BD_ADDR_TYPE_LE_RANDOM;
    gap_le_get_own_address(&addr_type, addr);
}

static void simulate_hci_command_complete(uint16_t opcode, uint8_t status, uint8_t variant) {
    uint8_t packet[2 + 255];
    packet[0] = HCI_EVENT_COMMAND_COMPLETE;
    packet[1] = sizeof(packet) - 2;
    packet[2] = 1;
    little_endian_store_16(packet, 3, opcode);
    packet[5] = status;
    switch (opcode) {
        case HCI_OPCODE_HCI_LE_READ_BUFFER_SIZE:
            little_endian_store_16(packet, 6, 2000);
            break;
        case HCI_OPCODE_HCI_READ_LOCAL_VERSION_INFORMATION:
            switch (variant) {
                case 0:
                    little_endian_store_16(packet, 10, BLUETOOTH_COMPANY_ID_BROADCOM_CORPORATION);
                    break;
                case 1:
                    little_endian_store_16(packet, 10, BLUETOOTH_COMPANY_ID_INFINEON_TECHNOLOGIES_AG);
                    break;
                case 2:
                    little_endian_store_16(packet, 10, BLUETOOTH_COMPANY_ID_CYPRESS_SEMICONDUCTOR);
                    break;
            }
            break;
        default:
            break;
    }
    packet_handler(HCI_EVENT_PACKET, packet, sizeof(packet));
}

TEST(HCI, handle_command_complete_event) {
    struct {
        uint16_t opcode;
        uint8_t status;
        uint8_t variants;
    } variations[] = {
        {.opcode = HCI_OPCODE_HCI_READ_LOCAL_NAME, .status = ERROR_CODE_SUCCESS, .variants = 0},
        {.opcode = HCI_OPCODE_HCI_READ_LOCAL_NAME, .status = ERROR_CODE_UNKNOWN_HCI_COMMAND, .variants = 0},
        {.opcode = HCI_OPCODE_HCI_READ_BUFFER_SIZE, .status = ERROR_CODE_SUCCESS, .variants = 0},
        {.opcode = HCI_OPCODE_HCI_READ_RSSI, .status = ERROR_CODE_SUCCESS, .variants = 0},
        {.opcode = HCI_OPCODE_HCI_READ_RSSI, .status = ERROR_CODE_UNKNOWN_HCI_COMMAND, .variants = 0},
        {.opcode = HCI_OPCODE_HCI_LE_READ_BUFFER_SIZE, .status = ERROR_CODE_SUCCESS, .variants = 0},
        {.opcode = HCI_OPCODE_HCI_LE_READ_BUFFER_SIZE_V2, .status = ERROR_CODE_SUCCESS, .variants = 0},
        {.opcode = HCI_OPCODE_HCI_LE_READ_MAXIMUM_DATA_LENGTH, .status = ERROR_CODE_SUCCESS, .variants = 0},
        {.opcode = HCI_OPCODE_HCI_READ_LOCAL_VERSION_INFORMATION, .status = ERROR_CODE_SUCCESS, .variants = 3},
    };
    for (uint8_t i = 0; i < sizeof(variations) / sizeof(variations[0]); i++) {
        // extras
        uint16_t opcode = variations[i].opcode;
        uint8_t status = variations[i].status;
        uint8_t variants = btstack_max(1, variations[i].variants);
        switch (opcode) {
            default:
                break;
        }
        for (uint8_t j=0; j < variants; j++) {
            simulate_hci_command_complete(opcode, status, j);
        }
        switch (opcode) {
            default:
                break;
        }
    }
}

static void simulate_hci_command_status(uint16_t opcode, uint8_t status, uint8_t variant) {
    UNUSED(variant);
    uint8_t packet[2 + 255];
    packet[0] = HCI_EVENT_COMMAND_STATUS;
    packet[1] = sizeof(packet) - 2;
    packet[2] = status;
    packet[3] = 1;
    little_endian_store_16(packet, 4, opcode);
    switch (opcode) {
        default:
            break;
    }
    packet_handler(HCI_EVENT_PACKET, packet, sizeof(packet));
}

TEST(HCI, handle_command_status_event) {
    struct {
        uint16_t opcode;
        uint8_t status;
        uint8_t variants;
    } variations[] = {
        {.opcode = HCI_OPCODE_HCI_LE_CREATE_CONNECTION, .status = ERROR_CODE_COMMAND_DISALLOWED, .variants = 2},
    };

    // default address: 66:55:44:33:00:01
    bd_addr_t addr = { 0x66, 0x55, 0x44, 0x33, 0x00, 0x00};

    for (uint8_t i = 0; i < sizeof(variations) / sizeof(variations[0]); i++) {
        // extras
        uint16_t opcode = variations[i].opcode;
        uint8_t status = variations[i].status;
        uint8_t variants = btstack_max(1, variations[i].variants);
        for (uint8_t j=0; j < variants; j++) {
            switch (opcode) {
                case HCI_OPCODE_HCI_LE_CREATE_CONNECTION:
                    hci_stack->outgoing_addr_type = BD_ADDR_TYPE_LE_PUBLIC;
                    addr[5] = 0x05 + j;
                    memcpy(hci_stack->outgoing_addr, &addr, sizeof(addr));
                    break;
                default:
                    break;
            }
            simulate_hci_command_status(opcode, status, j);
            switch (opcode) {
                default:
                    break;
            }
        }
    }
}

int main (int argc, const char * argv[]){
    UNUSED(can_send_now);
    UNUSED(received_gap_inquiry_results);
    btstack_run_loop_init(btstack_run_loop_posix_get_instance());
    return CommandLineTestRunner::RunAllTests(argc, argv);
}
