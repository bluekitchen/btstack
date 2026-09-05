
// *****************************************************************************
//
// test battery service
//
// *****************************************************************************


#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "CppUTest/TestHarness.h"
#include "CppUTest/CommandLineTestRunner.h"
#include "CppUTestExt/MockSupport.h"

#include "hci.h"
#include "btstack_util.h"
#include "bluetooth.h"
#include "bluetooth_gatt.h"

#include "le-audio/gatt-service/microphone_control_service_server.h"
#include "le-audio/gatt-service/audio_input_control_service_server.h"
#include "le-audio/gatt-service/volume_offset_control_service_server.h"
#include "microphone_control_service_server_test.h"
#include "mock_att_server.h"

static void packet_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size);

static void packet_handler (uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    UNUSED(channel);
    UNUSED(size);
    UNUSED(packet);

    if (packet_type != HCI_EVENT_PACKET) return;
}
#define MICS_AICS_MAX_NUM_SERVICES 3
#define MICS_AICS_MAX_NUM_CONNECTIONS 2
static aics_server_service_t    mics_aics_services[MICS_AICS_MAX_NUM_SERVICES];
static aics_server_connection_t mics_aics_connections[MICS_AICS_MAX_NUM_SERVICES * MICS_AICS_MAX_NUM_CONNECTIONS];
static uint16_t mics_aics_cid[MICS_AICS_MAX_NUM_SERVICES] = {0, 0, 0};

static vocs_server_service_t vocs_service;
static vocs_server_connection_t vocs_connections[1];
static uint16_t vocs_cid;
static bool vocs_registered;


TEST_GROUP(MICROPHONE_CONTROL_SERVICE_SERVER){ 
    att_service_handler_t * service; 
    uint16_t con_handle;
    uint16_t mute_value_handle;
    uint16_t mute_value_handle_client_configuration;

    void setup(void){
        // setup database
        att_set_db(profile_data);
        mute_value_handle = gatt_server_get_value_handle_for_characteristic_with_uuid16(0, 0xffff, ORG_BLUETOOTH_CHARACTERISTIC_MUTE);
        mute_value_handle_client_configuration = gatt_server_get_client_configuration_handle_for_characteristic_with_uuid16(0, 0xffff, ORG_BLUETOOTH_CHARACTERISTIC_MUTE);

        // setup battery service
        audio_input_control_service_server_init();
        audio_input_control_service_server_register_service(&mics_aics_services[0], packet_handler, MICS_AICS_MAX_NUM_CONNECTIONS, &mics_aics_connections[0], &mics_aics_cid[0]);
        audio_input_control_service_server_register_service(&mics_aics_services[1], packet_handler, MICS_AICS_MAX_NUM_CONNECTIONS, &mics_aics_connections[MICS_AICS_MAX_NUM_CONNECTIONS], &mics_aics_cid[1]);
        audio_input_control_service_server_register_service(&mics_aics_services[2], packet_handler, MICS_AICS_MAX_NUM_CONNECTIONS, &mics_aics_connections[2*MICS_AICS_MAX_NUM_CONNECTIONS], &mics_aics_cid[2]);

        if (!vocs_registered){
            volume_offset_control_service_server_init();
            volume_offset_control_service_server_register_service(&vocs_service, packet_handler, 1, vocs_connections, &vocs_cid);
            vocs_registered = true;
        }

        microphone_control_service_server_init(GATT_MICROPHONE_CONTROL_MUTE_OFF);

        service = mock_att_server_get_service();
        con_handle = 0x00;
    }

    void teardown(){
        audio_input_control_service_server_deinit();
        mock_deinit();
    }
};

TEST(MICROPHONE_CONTROL_SERVICE_SERVER, set_mute_value_trigger_can_send_now){
    // enable notifications
    const uint8_t enable_notify[]= { 0x1, 0x0 };
    mock_att_service_write_callback(con_handle, mute_value_handle_client_configuration, ATT_TRANSACTION_MODE_NONE, 0, enable_notify, sizeof(enable_notify));

    // set battery to trigger notification
    mock().expectOneCall("att_server_register_can_send_now_callback");
    microphone_control_service_server_set_mute(GATT_MICROPHONE_CONTROL_MUTE_ON);
    mock().checkExpectations();
    mock().expectOneCall("att_server_notify");
    mock_att_service_trigger_can_send_now();
    mock().checkExpectations();
}

TEST(MICROPHONE_CONTROL_SERVICE_SERVER, lookup_attribute_handles){
    CHECK(mute_value_handle != 0);
    CHECK(mute_value_handle_client_configuration != 0);
}

TEST(MICROPHONE_CONTROL_SERVICE_SERVER, set_mute_value){
    // mute_value_handle_client_configuration not set
    mock().expectNCalls(con_handle, "att_server_register_can_send_now_callback");
    microphone_control_service_server_set_mute(GATT_MICROPHONE_CONTROL_MUTE_ON);
    mock().checkExpectations();

    // mute_value_handle_client_configuration set
    mock().expectOneCall("att_server_register_can_send_now_callback");
    const uint8_t enable_notify[]= { 0x1, 0x0 };
    mock_att_service_write_callback(con_handle, mute_value_handle_client_configuration, ATT_TRANSACTION_MODE_NONE, 0, enable_notify, sizeof(enable_notify));
    microphone_control_service_server_set_mute(GATT_MICROPHONE_CONTROL_MUTE_OFF);
    mock().checkExpectations();
}

TEST(MICROPHONE_CONTROL_SERVICE_SERVER, set_wrong_handle_mute_value){
    // mute_value_handle_client_configuration not set
    mock().expectNCalls(con_handle, "att_server_register_can_send_now_callback");
    microphone_control_service_server_set_mute(GATT_MICROPHONE_CONTROL_MUTE_ON);
    mock().checkExpectations();

    // // mute_value_handle_client_configuration set
    mock().expectNoCall("att_server_register_can_send_now_callback");
    const uint8_t enable_notify[]= { 0x1, 0x0 };
    mock_att_service_write_callback(con_handle, mute_value_handle_client_configuration + 10, ATT_TRANSACTION_MODE_NONE, 0, enable_notify, sizeof(enable_notify));
    microphone_control_service_server_set_mute(GATT_MICROPHONE_CONTROL_MUTE_OFF);
    mock().checkExpectations();
}


TEST(MICROPHONE_CONTROL_SERVICE_SERVER, read_mute_value){
    uint8_t response[2];
    uint16_t response_len;

    // invalid attribute handle
    response_len = mock_att_service_read_callback(con_handle, 0xffff, 0xffff, response, sizeof(response));
    CHECK_EQUAL(0, response_len);

    response_len = mock_att_service_read_callback(con_handle, mute_value_handle, 0, response, sizeof(response));
    CHECK_EQUAL(1, response_len);

    response_len = mock_att_service_read_callback(con_handle, mute_value_handle_client_configuration, 0, response, sizeof(response));
    CHECK_EQUAL(2, response_len);
}

TEST(MICROPHONE_CONTROL_SERVICE_SERVER, set_audio_output_description_uses_destination_capacity){
    memset(vocs_service.audio_output_description, 'A', sizeof(vocs_service.audio_output_description));
    vocs_service.audio_output_description_len = 0;

    CHECK_EQUAL(ERROR_CODE_SUCCESS, volume_offset_control_service_server_set_audio_output_description(vocs_cid, "Output"));
    CHECK_EQUAL(6, vocs_service.audio_output_description_len);
    STRCMP_EQUAL("Output", vocs_service.audio_output_description);
}

TEST(MICROPHONE_CONTROL_SERVICE_SERVER, set_volume_offset_schedules_offset_notification){
    const uint8_t set_volume_offset[] = { VOCS_OPCODE_SET_VOLUME_OFFSET, 0, 0, 0 };
    vocs_connections[0].con_handle = con_handle;
    vocs_connections[0].service = &vocs_service;
    vocs_connections[0].configurations[VOCS_CHARACTERISTIC_INDEX_OFFSET_STATE] = 1;
    vocs_connections[0].scheduled_tasks = 0;

    mock().expectOneCall("att_server_register_can_send_now_callback");
    CHECK_EQUAL(0, vocs_service.service_handler.write_callback(con_handle,
            vocs_service.characteristics[VOCS_CHARACTERISTIC_INDEX_VOLUME_OFFSET_CONTROL_POINT].value_handle,
            ATT_TRANSACTION_MODE_NONE, 0, (uint8_t *)set_volume_offset, sizeof(set_volume_offset)));
    mock().checkExpectations();
    CHECK_EQUAL(1, vocs_connections[0].scheduled_tasks);
}


int main (int argc, const char * argv[]){
    return CommandLineTestRunner::RunAllTests(argc, argv);
}
