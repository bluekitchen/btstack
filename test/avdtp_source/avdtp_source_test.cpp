#include <stdint.h>
#include <string.h>

#include "CppUTest/TestHarness.h"
#include "CppUTest/CommandLineTestRunner.h"

#include "classic/avdtp.h"
#include "classic/avdtp_source.h"

// ---- mock state ------------------------------------------------------------
static avdtp_stream_endpoint_t * mock_stream_endpoint;
static uint16_t mock_remote_mtu;
static int mock_can_send_packet_now;
static uint8_t mock_request_can_send_now_result;
static uint16_t mock_request_can_send_now_calls;
static uint8_t mock_send_prepared_result;
static uint16_t mock_send_prepared_calls;
static uint16_t mock_send_prepared_local_cid;
static uint16_t mock_send_prepared_len;
static uint8_t mock_outgoing_buffer[512];

// ---- L2CAP mocks -----------------------------------------------------------
extern "C" uint16_t l2cap_get_remote_mtu_for_local_cid(uint16_t local_cid){
    UNUSED(local_cid);
    return mock_remote_mtu;
}
extern "C" int l2cap_can_send_packet_now(uint16_t local_cid){
    UNUSED(local_cid);
    return mock_can_send_packet_now;
}
extern "C" void l2cap_reserve_packet_buffer(void){
}
extern "C" uint8_t * l2cap_get_outgoing_buffer(void){
    return mock_outgoing_buffer;
}
extern "C" uint8_t l2cap_send_prepared(uint16_t local_cid, uint16_t len){
    mock_send_prepared_calls++;
    mock_send_prepared_local_cid = local_cid;
    mock_send_prepared_len = len;
    return mock_send_prepared_result;
}
extern "C" uint8_t l2cap_request_can_send_now_event(uint16_t local_cid){
    UNUSED(local_cid);
    mock_request_can_send_now_calls++;
    return mock_request_can_send_now_result;
}
extern "C" uint8_t l2cap_send(uint16_t local_cid, uint8_t * data, uint16_t len){
    UNUSED(local_cid);
    UNUSED(data);
    UNUSED(len);
    return ERROR_CODE_SUCCESS;
}

// ---- AVDTP core mocks (not under test) -------------------------------------
extern "C" avdtp_stream_endpoint_t * avdtp_get_stream_endpoint_for_seid(uint16_t seid){
    UNUSED(seid);
    return mock_stream_endpoint;
}
extern "C" void avdtp_init(void){
}
extern "C" void avdtp_deinit(void){
}
extern "C" void avdtp_register_source_packet_handler(btstack_packet_handler_t callback){
    UNUSED(callback);
}
extern "C" avdtp_stream_endpoint_t * avdtp_create_stream_endpoint(avdtp_sep_type_t sep_type, avdtp_media_type_t media_type){
    UNUSED(sep_type);
    UNUSED(media_type);
    return NULL;
}
extern "C" void avdtp_finalize_stream_endpoint(avdtp_stream_endpoint_t * stream_endpoint){
    UNUSED(stream_endpoint);
}
extern "C" uint8_t avdtp_connect(bd_addr_t remote, avdtp_role_t role, uint16_t * avdtp_cid){
    UNUSED(remote); UNUSED(role); UNUSED(avdtp_cid);
    return ERROR_CODE_SUCCESS;
}
extern "C" uint8_t avdtp_disconnect(uint16_t avdtp_cid){
    UNUSED(avdtp_cid);
    return ERROR_CODE_SUCCESS;
}
extern "C" uint8_t avdtp_open_stream(uint16_t avdtp_cid, uint8_t local_seid, uint8_t remote_seid){
    UNUSED(avdtp_cid); UNUSED(local_seid); UNUSED(remote_seid);
    return ERROR_CODE_SUCCESS;
}
extern "C" uint8_t avdtp_start_stream(uint16_t avdtp_cid, uint8_t local_seid){
    UNUSED(avdtp_cid); UNUSED(local_seid);
    return ERROR_CODE_SUCCESS;
}
extern "C" uint8_t avdtp_stop_stream(uint16_t avdtp_cid, uint8_t local_seid){
    UNUSED(avdtp_cid); UNUSED(local_seid);
    return ERROR_CODE_SUCCESS;
}
extern "C" uint8_t avdtp_abort_stream(uint16_t avdtp_cid, uint8_t local_seid){
    UNUSED(avdtp_cid); UNUSED(local_seid);
    return ERROR_CODE_SUCCESS;
}
extern "C" uint8_t avdtp_suspend_stream(uint16_t avdtp_cid, uint8_t local_seid){
    UNUSED(avdtp_cid); UNUSED(local_seid);
    return ERROR_CODE_SUCCESS;
}
extern "C" uint8_t avdtp_discover_stream_endpoints(uint16_t avdtp_cid){
    UNUSED(avdtp_cid);
    return ERROR_CODE_SUCCESS;
}
extern "C" uint8_t avdtp_get_capabilities(uint16_t avdtp_cid, uint8_t remote_seid){
    UNUSED(avdtp_cid); UNUSED(remote_seid);
    return ERROR_CODE_SUCCESS;
}
extern "C" uint8_t avdtp_get_all_capabilities(uint16_t avdtp_cid, uint8_t remote_seid, avdtp_role_t role){
    UNUSED(avdtp_cid); UNUSED(remote_seid); UNUSED(role);
    return ERROR_CODE_SUCCESS;
}
extern "C" uint8_t avdtp_get_configuration(uint16_t avdtp_cid, uint8_t remote_seid){
    UNUSED(avdtp_cid); UNUSED(remote_seid);
    return ERROR_CODE_SUCCESS;
}
extern "C" uint8_t avdtp_set_configuration(uint16_t avdtp_cid, uint8_t local_seid, uint8_t remote_seid, uint16_t configured_services_bitmap, avdtp_capabilities_t configuration){
    UNUSED(avdtp_cid); UNUSED(local_seid); UNUSED(remote_seid);
    UNUSED(configured_services_bitmap); UNUSED(configuration);
    return ERROR_CODE_SUCCESS;
}
extern "C" uint8_t avdtp_reconfigure(uint16_t avdtp_cid, uint8_t local_seid, uint8_t remote_seid, uint16_t configured_services_bitmap, avdtp_capabilities_t configuration){
    UNUSED(avdtp_cid); UNUSED(local_seid); UNUSED(remote_seid);
    UNUSED(configured_services_bitmap); UNUSED(configuration);
    return ERROR_CODE_SUCCESS;
}
extern "C" void avdtp_register_media_transport_category(avdtp_stream_endpoint_t * stream_endpoint){
    UNUSED(stream_endpoint);
}
extern "C" void avdtp_register_reporting_category(avdtp_stream_endpoint_t * stream_endpoint){
    UNUSED(stream_endpoint);
}
extern "C" void avdtp_register_delay_reporting_category(avdtp_stream_endpoint_t * stream_endpoint){
    UNUSED(stream_endpoint);
}
extern "C" void avdtp_register_recovery_category(avdtp_stream_endpoint_t * stream_endpoint, uint8_t maximum_recovery_window_size, uint8_t maximum_number_media_packets){
    UNUSED(stream_endpoint); UNUSED(maximum_recovery_window_size); UNUSED(maximum_number_media_packets);
}
extern "C" void avdtp_register_content_protection_category(avdtp_stream_endpoint_t * stream_endpoint, uint16_t cp_type, const uint8_t * cp_type_value, uint8_t cp_type_value_len){
    UNUSED(stream_endpoint); UNUSED(cp_type); UNUSED(cp_type_value); UNUSED(cp_type_value_len);
}
extern "C" void avdtp_register_header_compression_category(avdtp_stream_endpoint_t * stream_endpoint, uint8_t back_ch, uint8_t media, uint8_t recovery){
    UNUSED(stream_endpoint); UNUSED(back_ch); UNUSED(media); UNUSED(recovery);
}
extern "C" void avdtp_register_media_codec_category(avdtp_stream_endpoint_t * stream_endpoint, avdtp_media_type_t media_type, avdtp_media_codec_type_t media_codec_type, const uint8_t * media_codec_info, uint16_t media_codec_info_len){
    UNUSED(stream_endpoint); UNUSED(media_type); UNUSED(media_codec_type);
    UNUSED(media_codec_info); UNUSED(media_codec_info_len);
}
extern "C" void avdtp_register_multiplexing_category(avdtp_stream_endpoint_t * stream_endpoint, uint8_t fragmentation){
    UNUSED(stream_endpoint); UNUSED(fragmentation);
}

TEST_GROUP(AvdtpSource){
    avdtp_stream_endpoint_t endpoint;

    void setup(void){
        memset(&endpoint, 0, sizeof(endpoint));
        mock_stream_endpoint = &endpoint;
        mock_remote_mtu = 100;
        mock_can_send_packet_now = 1;
        mock_request_can_send_now_result = ERROR_CODE_SUCCESS;
        mock_request_can_send_now_calls = 0;
        mock_send_prepared_result = ERROR_CODE_SUCCESS;
        mock_send_prepared_calls = 0;
        mock_send_prepared_local_cid = 0;
        mock_send_prepared_len = 0;
        memset(mock_outgoing_buffer, 0, sizeof(mock_outgoing_buffer));
    }
    void teardown(void){
    }
};

TEST(AvdtpSource, media_payload_missing_endpoint_or_cid){
    uint8_t payload[4] = { 1, 2, 3, 4 };
    mock_stream_endpoint = NULL;
    CHECK_EQUAL(ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER,
        avdtp_source_stream_send_media_payload_rtp(1, 2, 0, 1000, payload, sizeof(payload)));
    mock_stream_endpoint = &endpoint;
    endpoint.l2cap_media_cid = 0;
    CHECK_EQUAL(ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER,
        avdtp_source_stream_send_media_payload_rtp(1, 2, 0, 1000, payload, sizeof(payload)));
}

TEST(AvdtpSource, media_payload_sequence_advances_only_on_success){
    uint8_t payload[10];
    memset(payload, 0x5a, sizeof(payload));
    endpoint.l2cap_media_cid = 0x0040;
    endpoint.sequence_number = 7;

    mock_send_prepared_result = ERROR_CODE_SUCCESS;
    CHECK_EQUAL(ERROR_CODE_SUCCESS,
        avdtp_source_stream_send_media_payload_rtp(1, 2, 1, 1234, payload, sizeof(payload)));
    CHECK_EQUAL(8, endpoint.sequence_number);
    CHECK_EQUAL(1, mock_send_prepared_calls);
    CHECK_EQUAL(0x0040, mock_send_prepared_local_cid);
    CHECK_EQUAL(12 + sizeof(payload), mock_send_prepared_len);

    mock_send_prepared_result = BTSTACK_ACL_BUFFERS_FULL;
    CHECK_EQUAL(BTSTACK_ACL_BUFFERS_FULL,
        avdtp_source_stream_send_media_payload_rtp(1, 2, 0, 1500, payload, sizeof(payload)));
    CHECK_EQUAL(8, endpoint.sequence_number);
    CHECK_EQUAL(2, mock_send_prepared_calls);
}

TEST(AvdtpSource, request_can_send_now_errors_and_flag){
    endpoint.l2cap_media_cid = 0x0040;
    endpoint.state = AVDTP_STREAM_ENDPOINT_OPENED;
    CHECK_EQUAL(ERROR_CODE_COMMAND_DISALLOWED,
        avdtp_source_stream_endpoint_request_can_send_now(1, 2));
    CHECK_EQUAL(0, mock_request_can_send_now_calls);
    CHECK(!endpoint.request_can_send_now);

    endpoint.state = AVDTP_STREAM_ENDPOINT_STREAMING;
    endpoint.l2cap_media_cid = 0;
    CHECK_EQUAL(ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER,
        avdtp_source_stream_endpoint_request_can_send_now(1, 2));
    CHECK_EQUAL(0, mock_request_can_send_now_calls);

    endpoint.l2cap_media_cid = 0x0040;
    mock_request_can_send_now_result = ERROR_CODE_SUCCESS;
    CHECK_EQUAL(ERROR_CODE_SUCCESS,
        avdtp_source_stream_endpoint_request_can_send_now(1, 2));
    CHECK_EQUAL(1, mock_request_can_send_now_calls);
    CHECK(endpoint.request_can_send_now);

    endpoint.request_can_send_now = false;
    mock_request_can_send_now_result = L2CAP_LOCAL_CID_DOES_NOT_EXIST;
    CHECK_EQUAL(L2CAP_LOCAL_CID_DOES_NOT_EXIST,
        avdtp_source_stream_endpoint_request_can_send_now(1, 2));
    CHECK_EQUAL(2, mock_request_can_send_now_calls);
    CHECK(!endpoint.request_can_send_now);

    mock_stream_endpoint = NULL;
    CHECK_EQUAL(ERROR_CODE_UNKNOWN_CONNECTION_IDENTIFIER,
        avdtp_source_stream_endpoint_request_can_send_now(1, 2));
}

int main(int argc, char ** argv){
    return CommandLineTestRunner::RunAllTests(argc, argv);
}
