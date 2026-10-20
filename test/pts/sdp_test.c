/*
 * Copyright (C) 2026 BlueKitchen GmbH
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#define BTSTACK_FILE__ "sdp_test.c"

#include "btstack_config.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "btstack_event.h"
#include "btstack_stdin.h"
#include "bluetooth_sdp.h"
#include "classic/sdp_client.h"
#include "classic/sdp_server.h"
#include "classic/sdp_util.h"
#include "classic/spp_server.h"
#include "gap.h"
#include "hci.h"
#include "l2cap.h"
#include "pts_addr.h"

#define RFCOMM_SERVER_CHANNEL 1

static bd_addr_t pts_addr;
static uint32_t spp_service_buffer[150/4];
static uint32_t dummy_service_buffer[500/4];
static uint8_t dummy_uuid128[] = { 1,1,1,1, 1,1,1,1, 1,1,1,1, 1,1,1,1, 1,1,1,1};
static const char * dummy_service_url = "https://bluekitchen-gmbh.com";
static const char * dummy_service_description = "A Dummy Service";
static const char * dummy_service_provider_name = "A BlueKitchen GmbH Service";
static uint32_t service_record_handle;

static uint8_t attribute_value[1000];
static uint16_t attribute_value_size;

static const uint8_t all_attributes[] = {
    0x35, 0x05,                         // Data Element Sequence, 5 bytes
    0x0a, 0x00, 0x00, 0xff, 0xff,       // Attribute ID range 0x0000 - 0xffff
};

static btstack_packet_callback_registration_t hci_event_callback_registration;

static void show_usage(void){
    printf("\n--- SDP Test Console ---\n");
    printf("a - send Service Search Attribute Request to PTS\n");
    printf("s - send Service Search Request to PTS\n");
    printf("r - send Service Attribute Request for the first record returned by Service Search\n");
    printf("S - enable SDP single-record response\n");
    printf("h - show this help\n");
    printf("Ctrl-c - exit\n");
}

static void handle_sdp_client_query_result(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    UNUSED(channel);
    UNUSED(size);

    if (packet_type != HCI_EVENT_PACKET) return;

    switch (hci_event_packet_get_type(packet)){
        case SDP_EVENT_QUERY_ATTRIBUTE_VALUE:
            attribute_value_size = sdp_event_query_attribute_value_get_attribute_length(packet);
            if (attribute_value_size > sizeof(attribute_value)){
                printf("SDP attribute value too large: %u bytes\n", attribute_value_size);
                break;
            }
            memcpy(attribute_value, sdp_event_query_attribute_value_get_attribute_value(packet), attribute_value_size);
            printf("Record %u, attribute 0x%04x:\n",
                   sdp_event_query_attribute_value_get_record_id(packet),
                   sdp_event_query_attribute_value_get_attribute_id(packet));
            de_dump_data_element(attribute_value);
            break;

        case SDP_EVENT_QUERY_SERVICE_RECORD_HANDLE:
            if (service_record_handle == 0){
                service_record_handle = sdp_event_query_service_record_handle_get_record_handle(packet);
            }
            printf("Service record %u/%u: 0x%08" PRIx32 "\n",
                   sdp_event_query_service_record_handle_get_record_index(packet),
                   sdp_event_query_service_record_handle_get_total_count(packet),
                   sdp_event_query_service_record_handle_get_record_handle(packet));
            break;

        case SDP_EVENT_QUERY_COMPLETE:
            if (sdp_event_query_complete_get_status(packet)){
                printf("SDP query failed: 0x%02x\n", sdp_event_query_complete_get_status(packet));
            } else {
                printf("SDP query complete\n");
            }
            break;

        default:
            break;
    }
}

static void start_service_search_attribute_request(void){
    printf("Service Search Attribute Request to %s\n", bd_addr_to_str(pts_addr));
    (void) sdp_client_query(&handle_sdp_client_query_result, pts_addr,
                            sdp_service_search_pattern_for_uuid16(BLUETOOTH_ATTRIBUTE_PUBLIC_BROWSE_ROOT),
                            all_attributes);
}

static void start_service_search_request(void){
    service_record_handle = 0;
    printf("Service Search Request to %s\n", bd_addr_to_str(pts_addr));
    (void) sdp_client_service_search(&handle_sdp_client_query_result, pts_addr,
                                     sdp_service_search_pattern_for_uuid16(BLUETOOTH_ATTRIBUTE_PUBLIC_BROWSE_ROOT));
}

static void start_service_attribute_request(void){
    if (service_record_handle == 0){
        printf("No service record handle available; run Service Search first.\n");
        return;
    }
    printf("Service Attribute Request for 0x%08" PRIx32 " to %s\n", service_record_handle, bd_addr_to_str(pts_addr));
    (void) sdp_client_service_attribute_search(&handle_sdp_client_query_result, pts_addr,
                                               service_record_handle, all_attributes);
}

static void stdin_process(char c){
    switch (c){
        case 'a':
            start_service_search_attribute_request();
            break;
        case 's':
            start_service_search_request();
            break;
        case 'r':
            start_service_attribute_request();
            break;
        case 'S':
            printf("Enabling SDP single-record response\n");
            sdp_server_set_single_record_response(true);
            break;
        default:
            show_usage();
            break;
    }
}

static void sdp_create_dummy_service(uint8_t * service, const char * name){
    uint8_t * attribute;

    de_create_sequence(service);

    de_add_number(service, DE_UINT, DE_SIZE_16, BLUETOOTH_ATTRIBUTE_SERVICE_RECORD_HANDLE);
    de_add_number(service, DE_UINT, DE_SIZE_32, sdp_create_service_record_handle());

    de_add_number(service, DE_UINT, DE_SIZE_16, BLUETOOTH_ATTRIBUTE_SERVICE_CLASS_ID_LIST);
    attribute = de_push_sequence(service);
    de_add_uuid128(attribute, dummy_uuid128);
    de_add_number(attribute, DE_UUID, DE_SIZE_16, 0x1000);
    de_pop_sequence(service, attribute);

    de_add_number(service, DE_UINT, DE_SIZE_16, BLUETOOTH_ATTRIBUTE_SERVICE_RECORD_STATE);
    de_add_number(service, DE_UINT, DE_SIZE_32, 0);

    de_add_number(service, DE_UINT, DE_SIZE_16, BLUETOOTH_ATTRIBUTE_SERVICE_ID);
    de_add_number(service, DE_UUID, DE_SIZE_16, BLUETOOTH_PROTOCOL_L2CAP);

    de_add_number(service, DE_UINT, DE_SIZE_16, BLUETOOTH_ATTRIBUTE_PROTOCOL_DESCRIPTOR_LIST);
    attribute = de_push_sequence(service);
    {
        uint8_t * l2cap_protocol = de_push_sequence(attribute);
        de_add_number(l2cap_protocol, DE_UUID, DE_SIZE_16, BLUETOOTH_PROTOCOL_L2CAP);
        de_pop_sequence(attribute, l2cap_protocol);
    }
    de_pop_sequence(service, attribute);

    de_add_number(service, DE_UINT, DE_SIZE_16, BLUETOOTH_ATTRIBUTE_BROWSE_GROUP_LIST);
    attribute = de_push_sequence(service);
    de_add_number(attribute, DE_UUID, DE_SIZE_16, BLUETOOTH_ATTRIBUTE_PUBLIC_BROWSE_ROOT);
    de_pop_sequence(service, attribute);

    de_add_number(service, DE_UINT, DE_SIZE_16, BLUETOOTH_ATTRIBUTE_LANGUAGE_BASE_ATTRIBUTE_ID_LIST);
    attribute = de_push_sequence(service);
    de_add_number(attribute, DE_UINT, DE_SIZE_16, 0x656e);
    de_add_number(attribute, DE_UINT, DE_SIZE_16, 0x006a);
    de_add_number(attribute, DE_UINT, DE_SIZE_16, 0x0100);
    de_pop_sequence(service, attribute);

    de_add_number(service, DE_UINT, DE_SIZE_16, BLUETOOTH_ATTRIBUTE_SERVICE_INFO_TIME_TO_LIVE);
    de_add_number(service, DE_UINT, DE_SIZE_32, 1000);

    de_add_number(service, DE_UINT, DE_SIZE_16, BLUETOOTH_ATTRIBUTE_SERVICE_AVAILABILITY);
    de_add_number(service, DE_UINT, DE_SIZE_8, 0xff);

    de_add_number(service, DE_UINT, DE_SIZE_16, BLUETOOTH_ATTRIBUTE_BLUETOOTH_PROFILE_DESCRIPTOR_LIST);
    attribute = de_push_sequence(service);
    {
        uint8_t * spp_profile = de_push_sequence(attribute);
        de_add_number(spp_profile, DE_UINT, DE_SIZE_16, 0x0100);
        de_pop_sequence(attribute, spp_profile);
    }
    de_pop_sequence(service, attribute);

    de_add_number(service, DE_UINT, DE_SIZE_16, BLUETOOTH_ATTRIBUTE_DOCUMENTATION_URL);
    de_add_data(service, DE_URL, (uint16_t) strlen(dummy_service_url), (uint8_t *) dummy_service_url);

    de_add_number(service, DE_UINT, DE_SIZE_16, BLUETOOTH_ATTRIBUTE_CLIENT_EXECUTABLE_URL);
    de_add_data(service, DE_URL, (uint16_t) strlen(dummy_service_url), (uint8_t *) dummy_service_url);

    de_add_number(service, DE_UINT, DE_SIZE_16, BLUETOOTH_ATTRIBUTE_ICON_URL);
    de_add_data(service, DE_URL, (uint16_t) strlen(dummy_service_url), (uint8_t *) dummy_service_url);

    de_add_number(service, DE_UINT, DE_SIZE_16, BLUETOOTH_ATTRIBUTE_ADDITIONAL_PROTOCOL_DESCRIPTOR_LISTS);
    attribute = de_push_sequence(service);
    {
        uint8_t * spp_profile = de_push_sequence(attribute);
        de_add_number(spp_profile, DE_UINT, DE_SIZE_16, 0x0100);
        de_pop_sequence(attribute, spp_profile);
    }
    de_pop_sequence(service, attribute);

    de_add_number(service, DE_UINT, DE_SIZE_16, 0x0100);
    de_add_data(service, DE_STRING, (uint16_t) strlen(name), (uint8_t *) name);

    de_add_number(service, DE_UINT, DE_SIZE_16, 0x0101);
    de_add_data(service, DE_STRING, (uint16_t) strlen(dummy_service_description), (uint8_t *) dummy_service_description);

    de_add_number(service, DE_UINT, DE_SIZE_16, 0x0102);
    de_add_data(service, DE_STRING, (uint16_t) strlen(dummy_service_provider_name), (uint8_t *) dummy_service_provider_name);

    de_add_number(service, DE_UINT, DE_SIZE_16, BLUETOOTH_ATTRIBUTE_VERSION_NUMBER_LIST);
    attribute = de_push_sequence(service);
    de_add_number(attribute, DE_UINT, DE_SIZE_16, 0x0100);
    de_pop_sequence(service, attribute);

    de_add_number(service, DE_UINT, DE_SIZE_16, BLUETOOTH_ATTRIBUTE_SERVICE_DATABASE_STATE);
    de_add_number(service, DE_UINT, DE_SIZE_32, 0);
}

static void packet_handler(uint8_t packet_type, uint16_t channel, uint8_t * packet, uint16_t size){
    UNUSED(channel);
    UNUSED(size);

    if (packet_type != HCI_EVENT_PACKET) return;
    switch (hci_event_packet_get_type(packet)){
        case BTSTACK_EVENT_STATE:
            if (btstack_event_state_get_state(packet) == HCI_STATE_WORKING){
                show_usage();
            }
            break;
        case HCI_EVENT_USER_CONFIRMATION_REQUEST: {
            bd_addr_t event_addr;
            printf("SSP User Confirmation Request with numeric value '%06u'\n",
                   (unsigned int) hci_event_user_confirmation_request_get_numeric_value(packet));
            printf("SSP User Confirmation Auto accept\n");
            hci_event_user_confirmation_request_get_bd_addr(packet, event_addr);
            gap_ssp_confirmation_response(event_addr);
            break;
        }
        default:
            break;
    }
}

int btstack_main(int argc, const char * argv[]){
    UNUSED(argc);
    UNUSED(argv);

    l2cap_init();
    sdp_client_init();
    sdp_init();

    memset(spp_service_buffer, 0, sizeof(spp_service_buffer));
    spp_create_sdp_record((uint8_t *) spp_service_buffer, sdp_create_service_record_handle(),
                          RFCOMM_SERVER_CHANNEL, "SPP Counter");
    sdp_register_service((uint8_t *) spp_service_buffer);

    memset(dummy_service_buffer, 0, sizeof(dummy_service_buffer));
    sdp_create_dummy_service((uint8_t *) dummy_service_buffer, "UUID128 Test");
    sdp_register_service((uint8_t *) dummy_service_buffer);

    sscanf_bd_addr(pts_addr_string, pts_addr);

    gap_set_class_of_device(0x220404);
    gap_ssp_set_io_capability(IO_CAPABILITY_NO_INPUT_NO_OUTPUT);
    gap_set_bondable_mode(1);
    gap_connectable_control(1);

    hci_event_callback_registration.callback = &packet_handler;
    hci_add_event_handler(&hci_event_callback_registration);
    btstack_stdin_setup(stdin_process);
    hci_power_control(HCI_POWER_ON);
    return 0;
}
