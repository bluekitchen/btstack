#include <assert.h>
#include <stdlib.h>

// Select the host configuration before the controller's local configuration.
#include "btstack_config.h"
#include "../../port/nrf5-cinnamon/port/ll_nrf5.c"

static uint8_t received_event[sizeof(ll_outgoing_hci_event)];
static uint16_t received_size;
static unsigned received_count;

static void packet_handler(uint8_t packet_type, uint8_t * packet, uint16_t size){
    assert(packet_type == HCI_EVENT_PACKET);
    assert(size <= sizeof(received_event));
    memcpy(received_event, packet, size);
    received_size = size;
    received_count++;
}

static void test_advertisement_lengths(void){
    const uint8_t supported_types[] = {PDU_ADV_TYPE_ADV_IND, PDU_ADV_TYPE_DIRECT_IND,
                                      PDU_ADV_TYPE_NONCONN_IND, PDU_ADV_TYPE_SCAN_RSP};
    const uint8_t event_types[] = {0, 1, 3, 3};
    ll_pdu_t * pdu = calloc(1, sizeof(*pdu));
    assert(pdu != NULL);
    for (unsigned i = 0; i < sizeof(pdu->payload); i++) pdu->payload[i] = i + 1u;
    pdu->rssi = -42;
    ll_register_packet_handler(packet_handler);

    for (unsigned type = 0; type < sizeof(supported_types); type++){
        for (unsigned address_type = 0; address_type < 2; address_type++){
            pdu->header = supported_types[type] | (address_type << 6);
            for (unsigned length = 0; length <= UINT8_MAX; length++){
                pdu->len = length;
                received_count = 0;
                memset(ll_outgoing_hci_event, 0xa5, sizeof(ll_outgoing_hci_event));
                ll_handle_adv(pdu);

                bool valid = (length >= 6u) && (length <= sizeof(pdu->payload));
                if (supported_types[type] == PDU_ADV_TYPE_DIRECT_IND) valid = length == 12u;
                if (!valid){
                    assert(received_count == 0);
                    for (unsigned i = 0; i < sizeof(ll_outgoing_hci_event); i++){
                        assert(ll_outgoing_hci_event[i] == 0xa5);
                    }
                    continue;
                }

                unsigned data_length = length - 6u;
                assert(received_count == 1);
                assert(received_size == 14u + data_length);
                assert(received_event[0] == HCI_EVENT_LE_META);
                assert(received_event[1] == received_size - 2u);
                assert(received_event[2] == HCI_SUBEVENT_LE_ADVERTISING_REPORT);
                assert(received_event[3] == 1);
                assert(received_event[4] == event_types[type]);
                assert(received_event[5] == address_type);
                assert(memcmp(&received_event[6], pdu->payload, 6) == 0);
                assert(received_event[12] == data_length);
                assert(memcmp(&received_event[13], &pdu->payload[6], data_length) == 0);
                assert(received_event[13u + data_length] == (uint8_t)pdu->rssi);
            }
        }
    }
    free(pdu);
}

static void test_unsupported_advertisement_types(void){
    ll_pdu_t pdu = {0};
    pdu.len = 12;
    for (unsigned type = 0; type < 16; type++){
        if ((type == PDU_ADV_TYPE_ADV_IND) || (type == PDU_ADV_TYPE_DIRECT_IND) ||
            (type == PDU_ADV_TYPE_NONCONN_IND) || (type == PDU_ADV_TYPE_SCAN_RSP)) continue;
        pdu.header = type;
        received_count = 0;
        ll_handle_adv(&pdu);
        assert(received_count == 0);
    }
}

int main(void){
    test_advertisement_lengths();
    test_unsupported_advertisement_types();
    return 0;
}
