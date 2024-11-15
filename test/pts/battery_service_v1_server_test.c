/*
 * Copyright (C) 2014 BlueKitchen GmbH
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

#define BTSTACK_FILE__ "battery_service_v1_server_test.c"

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <inttypes.h>

#include "battery_service_v1_server_test.h"
#include "btstack.h"

#define ATT_SERVICE_GATT_SERVICE_START_HANDLE 0x000c
#define ATT_SERVICE_GATT_SERVICE_END_HANDLE 0x000e

#define BATTERY_SERVICE_MAX_NUM 2
#define BATTERY_SERVICE_SERVER_CONNECTION_MAX_NUM  3

#define BROADCAST_ROUND_ROBIN
/*
#define BATTERY_LEVEL_POWER_STATE_BITMASK_EXTERNAL_BATTERY_PRESENT                 0x0001    // 0 = No, 1 = Yes
#define BATTERY_LEVEL_POWER_STATE_BITMASK_WIRED_EXTERNAL_POWER_SOURCE_CONNECTED    0x0004    // 0 = No, 1 = Yes, 2 = Unknown, 3 = RFU
#define BATTERY_LEVEL_POWER_STATE_BITMASK_WIRELESS_EXTERNAL_POWER_SOURCE_CONNECTED 0x0010    // 0 = No, 1 = Yes, 2 = Unknown, 3 = RFU
#define BATTERY_LEVEL_POWER_STATE_BITMASK_BATTERY_CHARGE_STATE                     0x0040    // 0 = Unknown, 1 = Charging, 2 = Discharging-Active 3 = Discharging-Inactive
#define BATTERY_LEVEL_POWER_STATE_BITMASK_BATTERY_CHARGE_LEVEL                     0x0100    // 0 = Unknown, 1 = Good, 2 = Low, 3 = Critical
#define BATTERY_LEVEL_POWER_STATE_BITMASK_CHARGING_TYPE                            0x0400    // 0 = Unknown or Not Charging 1 = Constant Current, 2 = Constant Voltage, 3 = Trickle, 4 = Float, 5–7 = RFU
#define BATTERY_LEVEL_POWER_STATE_BITMASK_CHARGING_FAULT_REASON                    0x2000    // Bit 12: Battery, Bit 13: External Power source, Bit 14: Other
001 [000 0][1 10 0][0 00 0]
 */

static uint8_t battery_level[] = {70, 70};
static battery_level_status_t battery_level_status[] = {
        {(uint8_t) ~BATTERY_LEVEL_STATUS_BITMASK_RFU, 0x10C0, 0x0106, 70, 0},
        {(uint8_t) ~BATTERY_LEVEL_STATUS_BITMASK_RFU, 0x10C0, 0x0108, 70, 0}
};
static uint32_t estimated_service_date_days[] = {100, 100};
static uint8_t critical_status_flags[] = {0, 0};
static battery_energy_status_t energy_status[] = {
        {(uint8_t) ~BATTERY_ENERGY_STATUS_BITMASK_RFU, 40, 40, 40, 40, 40, 40},
        {(uint8_t) ~BATTERY_ENERGY_STATUS_BITMASK_RFU, 40, 40, 40, 40, 40, 40}
};
static battery_health_status_t health_status[] = {
        {(uint8_t) ~BATTERY_HEALTH_STATUS_BITMASK_RFU, 50, 50, 10, 200},
        {(uint8_t) ~BATTERY_HEALTH_STATUS_BITMASK_RFU, 50, 50, 10, 200}
};
static battery_time_status_t   time_status[] = {
        {(uint8_t) ~BATTERY_TIME_STATUS_BITMASK_RFU, 300, 300, 300},
        {(uint8_t) ~BATTERY_TIME_STATUS_BITMASK_RFU, 300, 300, 300}
};
static battery_health_information_t health_information[] = {
        {(uint8_t) ~BATTERY_HEALTH_INFORMATION_BITMASK_RFU, 500, -10, 60},
        {(uint8_t) ~BATTERY_HEALTH_INFORMATION_BITMASK_RFU, 500, -10, 60}
};
static battery_information_t information[] = {
        {(uint16_t) ~BATTERY_INFORMATION_BITMASK_RFU, (uint8_t) ~BATTERY_INFROMATION_FEATURE_BITMASK_RFU, 70, 70, 70,
         0x17, 0x05, BATTERY_CHEMISTRY_UNKNOWN, 10, 0},
        {(uint16_t) ~BATTERY_INFORMATION_BITMASK_RFU, (uint8_t) ~BATTERY_INFROMATION_FEATURE_BITMASK_RFU, 70, 70, 70,
         0x17, 0x05, BATTERY_CHEMISTRY_UNKNOWN, 10, 0}
};
static const char * manufacturer_name[] = {"manufacturer_name 1", "manufacturer_name 2"};
static const char * model_number[] = {"model_number 1", "model_number 2"};
static const char * serial_number[] = {"serial_number 1", "serial_number 2"};
static uint8_t active_battery_service_index = 0;

static void packet_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size);
static uint16_t att_read_callback(hci_con_handle_t con_handle, uint16_t att_handle, uint16_t offset, uint8_t * buffer, uint16_t buffer_size);
static int att_write_callback(hci_con_handle_t con_handle, uint16_t att_handle, uint16_t transaction_mode, uint16_t offset, uint8_t *buffer, uint16_t buffer_size);

static btstack_packet_callback_registration_t hci_event_callback_registration;
static btstack_packet_callback_registration_t sm_event_callback_registration;


static battery_service_v1_t battery_service[BATTERY_SERVICE_MAX_NUM];
static uint16_t battery_service_ids[BATTERY_SERVICE_MAX_NUM];
static battery_service_v1_server_connection_t battery_service_connections[BATTERY_SERVICE_SERVER_CONNECTION_MAX_NUM * BATTERY_SERVICE_MAX_NUM];

static uint8_t battery = 100;
static bool accept_next_pairing = true;

#ifdef ENABLE_GATT_OVER_CLASSIC
#include "classic/gatt_sdp.h"
#include "classic/sdp_util.h"
static uint8_t gatt_service_buffer[70];
#endif

static const uint8_t adv_data[] = {
    // Flags general discoverable, BR/EDR not supported
    0x02, 0x01, 0x06, 
    // Name
    0x0b, 0x09, 'B', 'a', 't', 't', 'e', 'r', 'y', ' ', 'V', '1', 
};
static const uint8_t adv_data_len = sizeof(adv_data);

// #define BROADCAST_ROUND_ROBIN

static uint8_t adv_broadcast[31];
static uint8_t adv_broadcast_len;
static uint16_t adv_broadcast_interval = 0x100;

#ifdef BROADCAST_ROUND_ROBIN
static uint8_t broadcast_index;
static btstack_timer_source_t broadcast_round_robin;
#endif

static void update_broadcast(btstack_timer_source_t * ts){
    UNUSED(ts);

#ifdef BROADCAST_ROUND_ROBIN
    btstack_run_loop_remove_timer(&broadcast_round_robin);

    broadcast_index = (broadcast_index + 1) % MAX_NUM_BATTERY_SERVICES;

    adv_broadcast_len = battery_service_v1_server_get_broadcast_advertisement_single(&battery_service[broadcast_index], adv_broadcast_interval, adv_broadcast,
                                                                              sizeof(adv_broadcast));

#else
    adv_broadcast_len = battery_service_v1_server_get_broadcast_advertisement(adv_broadcast_interval, adv_broadcast,
                                                                              sizeof(adv_broadcast));
#endif
    if (adv_broadcast_len > 0){
        printf("Broadcast (%2u):", adv_broadcast_len);
        printf_hexdump(adv_broadcast, adv_broadcast_len);
        bd_addr_t null_addr;
        memset(null_addr, 0, 6);
        gap_advertisements_set_params(adv_broadcast_interval, adv_broadcast_interval, 0x03, 0, null_addr, 0x07, 0x00);
        gap_advertisements_set_data(adv_broadcast_len, (uint8_t*) adv_broadcast);
        gap_advertisements_enable(1);
    } else {
        gap_advertisements_enable(0);
    }
#ifdef BROADCAST_ROUND_ROBIN
    btstack_run_loop_set_timer_handler(&broadcast_round_robin, &update_broadcast);
    btstack_run_loop_set_timer(&broadcast_round_robin, 1000);
    btstack_run_loop_add_timer(&broadcast_round_robin);
#endif
}


/* LISTING_START(packetHandler): Packet Handler */
static void packet_handler (uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    UNUSED(channel);
    UNUSED(size);

    if (packet_type != HCI_EVENT_PACKET) return;
    
    switch (hci_event_packet_get_type(packet)) {
        case HCI_EVENT_DISCONNECTION_COMPLETE:
            break;
        case ATT_EVENT_CAN_SEND_NOW:
            // att_server_notify(con_handle, ATT_CHARACTERISTIC_0000FF11_0000_1000_8000_00805F9B34FB_01_VALUE_HANDLE, (uint8_t*) counter_string, counter_string_len);
            break;
        case SM_EVENT_JUST_WORKS_REQUEST:
            if (accept_next_pairing){
                accept_next_pairing = false;
                printf("Accept Just Works\n");
                sm_just_works_confirm(sm_event_just_works_request_get_handle(packet));
            } else {
                printf("Reject Just Works\n");
                sm_bonding_decline(sm_event_just_works_request_get_handle(packet));
            }
            break;
        case SM_EVENT_NUMERIC_COMPARISON_REQUEST:
            printf("Confirming numeric comparison: %"PRIu32"\n", sm_event_numeric_comparison_request_get_passkey(packet));
            sm_numeric_comparison_confirm(sm_event_passkey_display_number_get_handle(packet));
            break;
        case HCI_EVENT_GATTSERVICE_META:
            switch (hci_event_gattservice_meta_get_subevent_code(packet)){
                case GATTSERVICE_SUBEVENT_BATTERY_SERVICE_LEVEL_BROADCAST_START:
                    printf("Start Broadcast for Service #%u\n",
                           gattservice_subevent_battery_service_level_broadcast_start_get_service_id(packet));
                    update_broadcast(NULL);
                    break;
                case GATTSERVICE_SUBEVENT_BATTERY_SERVICE_LEVEL_BROADCAST_STOP:
                    printf("Stop Broadcast for Service #%u\n",
                           gattservice_subevent_battery_service_level_broadcast_stop_get_service_id(packet));
                    update_broadcast(NULL);
                    break;
                default:
                    break;
            }
            break;
        default:
            break;
    }
}

// ATT Client Read Callback for Dynamic Data
// - if buffer == NULL, don't copy data, just return size of value
// - if buffer != NULL, copy data and return number bytes copied
// @param offset defines start of attribute value
static uint16_t att_read_callback(hci_con_handle_t connection_handle, uint16_t att_handle, uint16_t offset, uint8_t * buffer, uint16_t buffer_size){
    UNUSED(connection_handle);
    UNUSED(att_handle);
    UNUSED(offset);
    UNUSED(buffer);
    UNUSED(buffer_size);

    // if (att_handle == ATT_CHARACTERISTIC_0000FF11_0000_1000_8000_00805F9B34FB_01_VALUE_HANDLE){
    //     return att_read_callback_handle_blob((const uint8_t *)counter_string, buffer_size, offset, buffer, buffer_size);
    // }
    return 0;
}
/* LISTING_END */


/*
 * @section ATT Write
 *
 * @text The only valid ATT write in this example is to the Client Characteristic Configuration, which configures notification
 * and indication. If the ATT handle matches the client configuration handle, the new configuration value is stored and used
 * in the heartbeat handler to decide if a new value should be sent. See Listing attWrite.
 */

/* LISTING_START(attWrite): ATT Write */
static int att_write_callback(hci_con_handle_t connection_handle, uint16_t att_handle, uint16_t transaction_mode, uint16_t offset, uint8_t *buffer, uint16_t buffer_size){
    UNUSED(connection_handle);
    UNUSED(att_handle);
    UNUSED(transaction_mode);
    UNUSED(offset);
    UNUSED(buffer);
    UNUSED(buffer_size);
    // if (att_handle != ATT_CHARACTERISTIC_0000FF11_0000_1000_8000_00805F9B34FB_01_CLIENT_CONFIGURATION_HANDLE) return 0;
    // le_notification_enabled = little_endian_read_16(buffer, 0) == GATT_CLIENT_CHARACTERISTICS_CONFIGURATION_NOTIFICATION;
    // con_handle = connection_handle;
    return 0;
}
/* LISTING_END */

static void show_usage(void){

    printf("## BS\n");
    printf("a - send 50%% Battery level\n");
}

static void stdin_process(char c){
    uint8_t status = ERROR_CODE_SUCCESS;
    uint8_t index = active_battery_service_index;

    switch (c){
        case 'a':
            battery_level[index] += 2;
            printf("BS: Sending %2u %% battery level\n", battery_level[index]);
            battery_service_v1_server_set_battery_level(&battery_service[index], battery_level[index]);

            battery_level_status[index].battery_level = battery_level[index];
            battery_service_v1_server_set_battery_level_status(&battery_service[index], &battery_level_status[index]);
            break;

        case '1':
            printf("External Power Source not present\n");
            energy_status[index].flags &= ~BATTERY_ENERGY_STATUS_BITMASK_EXTERNAL_SOURCE_POWER_PRESENT;
            status = battery_service_v1_server_set_energy_status(&battery_service[index], &energy_status[index]);
            break;
        
        case '2':
            printf("Battery not present\n");
            battery_level_status[index].flags &= ~BATTERY_LEVEL_STATUS_BITMASK_BATTERY_LEVEL_PRESENT;
            
            // Battery Present set to No, 
            // Battery Charge State set to Unknown, Battery Charge Level set to Unknown, Charging Type set to Unknown or Not Charging
            
            battery_level_status[index].power_state_flags &= ~BATTERY_LEVEL_POWER_STATE_BITMASK_BATTERY_CHARGE_STATE;
            battery_level_status[index].power_state_flags &= ~BATTERY_LEVEL_POWER_STATE_BITMASK_BATTERY_CHARGE_LEVEL;
            // Charging Type set to Unknown (or Not Charging)
            battery_level_status[index].power_state_flags &= ~BATTERY_LEVEL_POWER_STATE_BITMASK_CHARGING_TYPE;
            battery_level_status[index].power_state_flags &= ~BATTERY_LEVEL_POWER_STATE_BITMASK_CHARGING_FAULT_REASON_BATTERY;
            battery_level_status[index].power_state_flags &= ~BATTERY_LEVEL_POWER_STATE_BITMASK_CHARGING_FAULT_REASON_EXTERNAL_POWER;
            battery_level_status[index].power_state_flags &= ~BATTERY_LEVEL_POWER_STATE_BITMASK_CHARGING_FAULT_REASON_OTHER;
            battery_service_v1_server_set_battery_level_status(&battery_service[index], &battery_level_status[index]);

            battery_level[index] = 0;
            battery_service_v1_server_set_battery_level(&battery_service[index], battery_level[index]);

            manufacturer_name[index] = "";
            battery_service_v1_server_set_manufacturer_name(&battery_service[index], manufacturer_name[index]);
            model_number[index] = "";
            battery_service_v1_server_set_model_number(&battery_service[index], model_number[index]);
            serial_number[index] = "";
            battery_service_v1_server_set_serial_number(&battery_service[index], serial_number[index]);

            // If the battery is not present, then the Present Voltage, Available Energy, Available Battery Capacity,
            // Charge Rate, and Available Energy at Last Change fields have no meaning and shall not be present.
            energy_status[index].flags &= ~BATTERY_ENERGY_STATUS_BITMASK_PRESENT_VOLTAGE_PRESENT;
            energy_status[index].flags &= ~BATTERY_ENERGY_STATUS_BITMASK_AVAILABLE_ENERGY_PRESENT;
            energy_status[index].flags &= ~BATTERY_ENERGY_STATUS_BITMASK_AVAILABLE_BATTERY_CAPACITY_PRESENT;
            energy_status[index].flags &= ~BATTERY_ENERGY_STATUS_BITMASK_CHARGE_RATE_PRESENT;
            energy_status[index].flags &= ~BATTERY_ENERGY_STATUS_BITMASK_AVAILABLE_ENERGY_AT_LAST_CHARGE_PRESENT;

            battery_service_v1_server_set_energy_status(&battery_service[index], &energy_status[index]);
            break;

        case '3':
            printf("Set Charge level CRITICAL\n");
            battery_level_status[index].power_state_flags = 0x11C0;
            status = battery_service_v1_server_set_battery_level_status(&battery_service[index], &battery_level_status[index]);
            break;

        case '4':
            printf("Battery Service not Required\n");
            battery_level_status[index].power_state_flags = 0x10C0;
            battery_level_status[index].additional_status_flags &= ~BATTERY_LEVEL_ADDITIONAL_STATUS_BITMASK_SERVICE_REQUIRED;
            battery_service_v1_server_set_battery_level_status(&battery_service[index], &battery_level_status[index]);

            critical_status_flags[index] &= ~BATTERY_CRITCAL_STATUS_BITMASK_IMMEDIATE_SERVICE_REQUIRED;
            status = battery_service_v1_server_set_critcal_status_flags(&battery_service[index], critical_status_flags[index]);
            break;

        case '5':
            printf("Battery Service Required\n");
            battery_level_status[index].power_state_flags = 0x10C0;
            battery_level_status[index].additional_status_flags &= ~BATTERY_LEVEL_ADDITIONAL_STATUS_BITMASK_SERVICE_REQUIRED;
            battery_level_status[index].additional_status_flags |= (1 << 0);
            status = battery_service_v1_server_set_battery_level_status(&battery_service[index], &battery_level_status[index]);
            if (status != ERROR_CODE_SUCCESS){
                break;
            }
            critical_status_flags[index] |= BATTERY_CRITCAL_STATUS_BITMASK_IMMEDIATE_SERVICE_REQUIRED;
            status = battery_service_v1_server_set_critcal_status_flags(&battery_service[index], critical_status_flags[index]);
            break;

        case '7':
            index = 1;
            // Battery Energy Status characteristic
            printf("Set Available Energy field to 40 (above Battery Low Energy of Battery Information Chr), Charge level GOOD\n");
            energy_status[index].available_energy_medfloat16 += 10;
            status = battery_service_v1_server_set_energy_status(&battery_service[index], &energy_status[index]);
            if (status != ERROR_CODE_SUCCESS){
                break;
            }
            // CHARGE_LEVEL good
            battery_level_status[index].power_state_flags = 0x10C0;
            status = battery_service_v1_server_set_battery_level_status(&battery_service[index], &battery_level_status[index]);
            if (status != ERROR_CODE_SUCCESS){
                break;
            }
            critical_status_flags[index] &= ~BATTERY_CRITCAL_STATUS_BITMASK_CRITICAL_POWER_STATE;
            status = battery_service_v1_server_set_critcal_status_flags(&battery_service[index], critical_status_flags[index]);
            break;

        case '8':
            printf("Battery present\n");
            battery_level_status[index].flags |= BATTERY_LEVEL_STATUS_BITMASK_BATTERY_LEVEL_PRESENT;
            
            // Battery Present set to No, 
            // Battery Charge State set to Unknown, Battery Charge Level set to Unknown, Charging Type set to Unknown or Not Charging

            battery_level_status[index].power_state_flags |= BATTERY_LEVEL_POWER_STATE_BITMASK_EXTERNAL_BATTERY_PRESENT;
            battery_level_status[index].power_state_flags |= BATTERY_LEVEL_POWER_STATE_BITMASK_BATTERY_CHARGE_STATE;
            battery_level_status[index].power_state_flags |= BATTERY_LEVEL_POWER_STATE_BITMASK_BATTERY_CHARGE_LEVEL;
            // Charging Type set to Unknown (or Not Charging)
            battery_level_status[index].power_state_flags |= BATTERY_LEVEL_POWER_STATE_BITMASK_CHARGING_TYPE;
            battery_level_status[index].power_state_flags |= BATTERY_LEVEL_POWER_STATE_BITMASK_CHARGING_FAULT_REASON_BATTERY;
            battery_level_status[index].power_state_flags |= BATTERY_LEVEL_POWER_STATE_BITMASK_CHARGING_FAULT_REASON_EXTERNAL_POWER;
            battery_level_status[index].power_state_flags |= BATTERY_LEVEL_POWER_STATE_BITMASK_CHARGING_FAULT_REASON_OTHER;
            battery_service_v1_server_set_battery_level_status(&battery_service[index], &battery_level_status[index]);

            battery_level[index] = 70;
            battery_service_v1_server_set_battery_level(&battery_service[index], battery_level[index]);

            manufacturer_name[index] = "manufacturer_name 1";
            battery_service_v1_server_set_manufacturer_name(&battery_service[index], manufacturer_name[index]);
            model_number[index] = "model_number 1";
            battery_service_v1_server_set_model_number(&battery_service[index], model_number[index]);
            serial_number[index] = "serial_number 1";
            battery_service_v1_server_set_serial_number(&battery_service[index], serial_number[index]);

            // If the battery is not present, then the Present Voltage, Available Energy, Available Battery Capacity,
            // Charge Rate, and Available Energy at Last Change fields have no meaning and shall not be present.
            energy_status[index].flags |= BATTERY_ENERGY_STATUS_BITMASK_PRESENT_VOLTAGE_PRESENT;
            energy_status[index].flags |= BATTERY_ENERGY_STATUS_BITMASK_AVAILABLE_ENERGY_PRESENT;
            energy_status[index].flags |= BATTERY_ENERGY_STATUS_BITMASK_AVAILABLE_BATTERY_CAPACITY_PRESENT;
            energy_status[index].flags |= BATTERY_ENERGY_STATUS_BITMASK_CHARGE_RATE_PRESENT;
            energy_status[index].flags |= BATTERY_ENERGY_STATUS_BITMASK_AVAILABLE_ENERGY_AT_LAST_CHARGE_PRESENT;
            energy_status[index].available_energy_medfloat16 += 10;
            battery_service_v1_server_set_energy_status(&battery_service[index], &energy_status[index]);
            break;

       case 'c':
            // Battery Energy Status characteristic
            printf("Set Available Energy field to 40 (above Battery Low Energy of Battery Information Chr), Charge level GOOD\n");
            energy_status[index].available_energy_medfloat16 += 10;
            status = battery_service_v1_server_set_energy_status(&battery_service[index], &energy_status[index]);
            if (status != ERROR_CODE_SUCCESS){
                break;
            }
            // CHARGE_LEVEL good
            battery_level_status[index].power_state_flags = 0x10C0;
            status = battery_service_v1_server_set_battery_level_status(&battery_service[index], &battery_level_status[index]);
            if (status != ERROR_CODE_SUCCESS){
                break;
            }
            critical_status_flags[index] &= ~BATTERY_CRITCAL_STATUS_BITMASK_CRITICAL_POWER_STATE;
            status = battery_service_v1_server_set_critcal_status_flags(&battery_service[index], critical_status_flags[index]);
            break;

        case 'C':
            //  Battery Energy Status characteristic
            printf("Set Available Energy to 10 (between Battery Low and Critical Energy of Battery Information Chr), Charge level LOW\n");
            energy_status[index].available_energy_medfloat16 = 10;
            energy_status[index].available_battery_capacity_medfloat16 -= 10;
            status = battery_service_v1_server_set_energy_status(&battery_service[index], &energy_status[index]);
            if (status != ERROR_CODE_SUCCESS){
                break;
            }
            // CHARGE_LEVEL low
            battery_level_status[index].power_state_flags = 0x1140;
            status = battery_service_v1_server_set_battery_level_status(&battery_service[index], &battery_level_status[index]);
            if (status != ERROR_CODE_SUCCESS){
                break;
            }
            critical_status_flags[index] &= ~BATTERY_CRITCAL_STATUS_BITMASK_CRITICAL_POWER_STATE;
            status = battery_service_v1_server_set_critcal_status_flags(&battery_service[index], critical_status_flags[index]);
            break;

        case 'd':
            //  Battery Energy Status characteristic
            printf("Set Available Energy field to 3 (below Battery Critical Energy of Battery Information Chr), Charge level CRITICAL\n");
            energy_status[index].available_energy_medfloat16 = 3;
            status = battery_service_v1_server_set_energy_status(&battery_service[index], &energy_status[index]);
            if (status != ERROR_CODE_SUCCESS){
                break;
            }
            // CHARGE_LEVEL critical
            battery_level_status[index].power_state_flags = 0x11C0;
            status = battery_service_v1_server_set_battery_level_status(&battery_service[index], &battery_level_status[index]);
            if (status != ERROR_CODE_SUCCESS){
                break;
            }
            critical_status_flags[index] |= BATTERY_CRITCAL_STATUS_BITMASK_CRITICAL_POWER_STATE;
            status = battery_service_v1_server_set_critcal_status_flags(&battery_service[index], critical_status_flags[index]);
            break;

        case 'D':
            // Battery Energy Status characteristic
            printf("Set Available Energy field to 40 (above Battery Low Energy of Battery Information Chr), Charge level UNKNOWN\n");
            energy_status[index].available_energy_medfloat16 = 40;
            status = battery_service_v1_server_set_energy_status(&battery_service[index], &energy_status[index]);
            if (status != ERROR_CODE_SUCCESS){
                break;
            }
            // CHARGE_LEVEL unknown
            battery_level_status[index].power_state_flags = 0x1040;
            status = battery_service_v1_server_set_battery_level_status(&battery_service[index], &battery_level_status[index]);
            break;
        case 'e':
            estimated_service_date_days[index] += 10;
            battery_service_v1_server_set_estimated_service_date_days(&battery_service[index], estimated_service_date_days[index]);
            break;
        case 'E':
            time_status[index].flags &= ~BATTERY_TIME_STATUS_BITMASK_TIME_UNTIL_RECHARGED_PRESENT;
            time_status[index].flags |= BATTERY_TIME_STATUS_BITMASK_TIME_UNTIL_DISCHARGED_ON_STANDBY_PRESENT;
            time_status[index].time_until_discharged_minutes -= 10;
            time_status[index].time_until_discharged_on_standby_minutes -= 10;
            battery_service_v1_server_set_time_status(&battery_service[index], &time_status[index]);

            health_status[index].summary += 10;
            health_status[index].cycle_count += 10;
            health_status[index].current_temperature_degree_celsius += 10;
            health_status[index].deep_discharge_count += 10;
            battery_service_v1_server_set_health_status(&battery_service[index], &health_status[index]);

            energy_status[index].available_energy_medfloat16 += 10;
            energy_status[index].available_battery_capacity_medfloat16 += 10;
            energy_status[index].external_source_power_medfloat16 += 10;
            energy_status[index].available_energy_at_last_charge_medfloat16 += 10;
            energy_status[index].charge_rate_medfloat16 += 10;
            energy_status[index].present_voltage_medfloat16 += 10;
            battery_service_v1_server_set_energy_status(&battery_service[index], &energy_status[index]);
            break;
        case 'f':
            time_status[index].flags |= BATTERY_TIME_STATUS_BITMASK_TIME_UNTIL_RECHARGED_PRESENT;
            time_status[index].time_until_recharged_minutes -= 10;
            battery_service_v1_server_set_time_status(&battery_service[index], &time_status[index]);
            break;
        case '\n':
        case '\r':
            break;
        default:
            show_usage();
            break;
    }
    if (status != ERROR_CODE_SUCCESS){
        printf("Command filed with status code 0x%02x\n", status);
    }
}

static void register_battery_service(uint8_t battery_service_index) {
    battery_service_v1_server_register(&battery_service[battery_service_index],
                                       &battery_service_connections[battery_service_index * BATTERY_SERVICE_SERVER_CONNECTION_MAX_NUM],
                                       BATTERY_SERVICE_SERVER_CONNECTION_MAX_NUM,
                                       &battery_service_ids[battery_service_index]);
    uint8_t status;
    status = battery_service_v1_server_set_battery_level(&battery_service[battery_service_index], battery_level[battery_service_index]);
    if (status != ERROR_CODE_SUCCESS){
        printf("Set failed 1\n");
    }
    status = battery_service_v1_server_set_battery_level_status(&battery_service[battery_service_index], &battery_level_status[battery_service_index]);
    if (status != ERROR_CODE_SUCCESS){
        printf("Set failed 2\n");
    }
    status = battery_service_v1_server_set_estimated_service_date_days(&battery_service[battery_service_index], estimated_service_date_days[battery_service_index]);
    if (status != ERROR_CODE_SUCCESS){
        printf("Set failed 3\n");
    }
    status = battery_service_v1_server_set_critcal_status_flags(&battery_service[battery_service_index], critical_status_flags[battery_service_index]);
    if (status != ERROR_CODE_SUCCESS){
        printf("Set failed 4\n");
    }
    status = battery_service_v1_server_set_energy_status(&battery_service[battery_service_index], &energy_status[battery_service_index]);
    if (status != ERROR_CODE_SUCCESS){
        printf("Set failed 5\n");
    }
    status = battery_service_v1_server_set_time_status(&battery_service[battery_service_index], &time_status[battery_service_index]);
    if (status != ERROR_CODE_SUCCESS){
        printf("Set failed 6\n");
    }
    status = battery_service_v1_server_set_health_status(&battery_service[battery_service_index], &health_status[battery_service_index]);
    if (status != ERROR_CODE_SUCCESS){
        printf("Set failed 7\n");
    }
    status = battery_service_v1_server_set_health_information(&battery_service[battery_service_index], &health_information[battery_service_index]);
    if (status != ERROR_CODE_SUCCESS){
        printf("Set failed 8\n");
    }
    status = battery_service_v1_server_set_information(&battery_service[battery_service_index], &information[battery_service_index]);
    if (status != ERROR_CODE_SUCCESS){
        printf("Set failed 9\n");
    }
    status = battery_service_v1_server_set_manufacturer_name(&battery_service[battery_service_index], manufacturer_name[battery_service_index]);
    if (status != ERROR_CODE_SUCCESS){
        printf("Set failed 10\n");
    }
    status = battery_service_v1_server_set_model_number(&battery_service[battery_service_index], model_number[battery_service_index]);
    if (status != ERROR_CODE_SUCCESS){
        printf("Set failed 11\n");
    }
    status = battery_service_v1_server_set_serial_number(&battery_service[battery_service_index], serial_number[battery_service_index]);
    if (status != ERROR_CODE_SUCCESS){
        printf("Set failed 12\n");
    }
}


int btstack_main(void);

int btstack_main(void){
    // register for HCI events
    hci_event_callback_registration.callback = &packet_handler;
    hci_add_event_handler(&hci_event_callback_registration);
    gap_set_max_number_peripheral_connections(2);

    l2cap_init();

    // setup le device db
    le_device_db_init();

    // setup SM: Display only
    sm_init();
    // register for SM events
    sm_event_callback_registration.callback = &packet_handler;
    sm_add_event_handler(&sm_event_callback_registration);
    sm_set_authentication_requirements(SM_AUTHREQ_BONDING);
    sm_allow_ltk_reconstruction_without_le_device_db_entry(0);
    // setup ATT server
    att_server_init(profile_data, att_read_callback, att_write_callback);    
    att_server_register_packet_handler(packet_handler);

#ifdef ENABLE_GATT_OVER_CLASSIC
    // init SDP, create record for GATT and register with SDP
    sdp_init();
    memset(gatt_service_buffer, 0, sizeof(gatt_service_buffer));
    // TODO: ATT_SERVICE_GATT_SERVICE_START_HANDLE and ATT_SERVICE_GATT_SERVICE_END_HANDLE used from gatt_server_test and propably not correct
    gatt_create_sdp_record(gatt_service_buffer, 0x10001, ATT_SERVICE_GATT_SERVICE_START_HANDLE, ATT_SERVICE_GATT_SERVICE_END_HANDLE);
    sdp_register_service(gatt_service_buffer);
    printf("SDP service record size: %u\n", de_get_len(gatt_service_buffer));
#endif

    // setup battery service
    battery_service_v1_server_init();
    battery_service_v1_server_set_packet_handler(&packet_handler);
    register_battery_service(0);
    register_battery_service(1);

    // setup advertisements
    uint16_t adv_int_min = 0x0030;
    uint16_t adv_int_max = 0x0030;
    uint8_t adv_type = 0;
    bd_addr_t null_addr;
    memset(null_addr, 0, 6);
    gap_advertisements_set_params(adv_int_min, adv_int_max, adv_type, 0, null_addr, 0x07, 0x00);
    gap_advertisements_set_data(adv_data_len, (uint8_t*) adv_data);
    gap_advertisements_enable(1);

    btstack_stdin_setup(stdin_process);

    // turn on!
	hci_power_control(HCI_POWER_ON);
	    
    return 0;
}

/* EXAMPLE_END */
