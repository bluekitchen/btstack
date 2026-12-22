#include <assert.h>
#include <string.h>

// Exercise the actual SDP event parser and its query context.
#include "../../src/classic/avrcp.c"

uint8_t sdp_client_register_query_callback(btstack_context_callback_registration_t * registration){
    assert(registration->callback != NULL);
    return ERROR_CODE_SUCCESS;
}

// The registration stays pending in this test; no transport operation should occur.
avrcp_connection_t * btstack_memory_avrcp_connection_get(void){ assert(false); return NULL; }
void btstack_memory_avrcp_connection_free(avrcp_connection_t * connection){ (void) connection; assert(false); }
uint16_t l2cap_max_mtu(void){ assert(false); return 0; }
uint8_t l2cap_create_channel(btstack_packet_handler_t handler, bd_addr_t address, uint16_t psm, uint16_t mtu, uint16_t * cid){
    (void) handler; (void) address; (void) psm; (void) mtu; (void) cid; assert(false); return 0;
}
void l2cap_accept_connection(uint16_t cid){ (void) cid; assert(false); }
void l2cap_decline_connection(uint16_t cid){ (void) cid; assert(false); }
uint8_t l2cap_request_can_send_now_event(uint16_t cid){ (void) cid; assert(false); return 0; }
uint8_t sdp_client_query_uuid16(btstack_packet_handler_t callback, bd_addr_t remote, uint16_t uuid){
    (void) callback; (void) remote; (void) uuid; assert(false); return 0;
}

static void feed_attribute(uint16_t attribute_id, const uint8_t * data, uint16_t length){
    uint8_t event[11] = {0};
    little_endian_store_16(event, 2, 1);
    little_endian_store_16(event, 4, attribute_id);
    little_endian_store_16(event, 6, length);
    for (uint16_t i = 0; i < length; i++){
        little_endian_store_16(event, 8, i);
        event[10] = data[i];
        avrcp_handle_sdp_client_query_attribute_value(event);
    }
}

static void begin_record(void){
    static const uint8_t service_class[] = { 0x35, 0x03, 0x19, 0x11, 0x0c };
    memset(&avrcp_sdp_query_context, 0, sizeof(avrcp_sdp_query_context));
    feed_attribute(BLUETOOTH_ATTRIBUTE_SERVICE_CLASS_ID_LIST, service_class, sizeof(service_class));
}

static void check_additional_lists(const uint8_t * data, uint16_t length, uint16_t browsing, uint16_t version, uint16_t cover_art){
    begin_record();
    feed_attribute(BLUETOOTH_ATTRIBUTE_ADDITIONAL_PROTOCOL_DESCRIPTOR_LISTS, data, length);
    assert(avrcp_sdp_query_context.browsing_l2cap_psm == browsing);
    assert(avrcp_sdp_query_context.browsing_version == version);
    assert(avrcp_sdp_query_context.cover_art_l2cap_psm == cover_art);
}

static void check_next_query_clears_results(void){
    avrcp_connection_t next_peer = {0};
    next_peer.avrcp_cid = 42;
    next_peer.trigger_sdp_query = true;
    avrcp_connections = (btstack_linked_item_t *) &next_peer;
    avrcp_sdp_query_context.avrcp_cid = 0;
    assert(avrcp_sdp_query_context.cover_art_l2cap_psm == 0x1001);
    avrcp_sdp_query_context.browsing_l2cap_psm = 0x001b;
    avrcp_sdp_query_context.browsing_version = 0x0104;
    avrcp_start_next_sdp_query();
    assert(avrcp_sdp_query_context.avrcp_cid == 42);
    assert(avrcp_sdp_query_context.browsing_l2cap_psm == 0);
    assert(avrcp_sdp_query_context.browsing_version == 0);
    assert(avrcp_sdp_query_context.cover_art_l2cap_psm == 0);
    avrcp_connections = NULL;
}

int main(void){
    // Each inner list describes L2CAP followed by its upper-layer protocol.
    static const uint8_t browsing_then_cover[] = {
        0x35, 0x21,
          0x35, 0x10, 0x35, 0x06, 0x19, 0x01, 0x00, 0x09, 0x00, 0x1b, 0x35, 0x06, 0x19, 0x00, 0x17, 0x09, 0x01, 0x04,
          0x35, 0x0d, 0x35, 0x06, 0x19, 0x01, 0x00, 0x09, 0x10, 0x01, 0x35, 0x03, 0x19, 0x00, 0x08
    };
    static const uint8_t cover_then_browsing[] = {
        0x35, 0x21,
          0x35, 0x0d, 0x35, 0x06, 0x19, 0x01, 0x00, 0x09, 0x10, 0x01, 0x35, 0x03, 0x19, 0x00, 0x08,
          0x35, 0x10, 0x35, 0x06, 0x19, 0x01, 0x00, 0x09, 0x00, 0x1b, 0x35, 0x06, 0x19, 0x00, 0x17, 0x09, 0x01, 0x04
    };
    static const uint8_t cover_only[] = {
        0x35, 0x0f, 0x35, 0x0d, 0x35, 0x06, 0x19, 0x01, 0x00, 0x09, 0x10, 0x01, 0x35, 0x03, 0x19, 0x00, 0x08
    };
    check_additional_lists(browsing_then_cover, sizeof(browsing_then_cover), 0x001b, 0x0104, 0x1001);
    check_additional_lists(cover_then_browsing, sizeof(cover_then_browsing), 0x001b, 0x0104, 0x1001);
    check_additional_lists(cover_only, sizeof(cover_only), 0, 0, 0x1001);
    check_next_query_clears_results();
    return 0;
}
