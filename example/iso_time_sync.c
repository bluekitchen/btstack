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

#define BTSTACK_FILE__ "iso_time_sync.c"

// *****************************************************************************
/* EXAMPLE_START(gatt_counter): GATT Server - Heartbeat Counter over GATT
 *
 * @text All newer operating systems provide GATT Client functionality.
 * The LE Counter examples demonstrates how to specify a minimal GATT Database
 * with a custom GATT Service and a custom Characteristic that sends periodic
 * notifications. 
 */
 // *****************************************************************************

#include <hal_audio.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>

#include "btstack.h"

#define ISO_TIME_SYNC_PERIOD_MS 100

static bool request_time_sync;
static btstack_timer_source_t iso_time_sync_timer;
static btstack_packet_callback_registration_t hci_event_callback_registration;

// BlueKitchen Vendor Command to get Bluetooth ISO clock from Controller for a GPIO toggle
static hci_cmd_t hci_iso_time_sync = {
        HCI_OPCODE (0x3f, 0x200), "1"
};

// try send HCI ISO Time Sync command, clear flag if successful
static void try_send_time_sync(void) {
    const uint8_t flags = 0;
    if (hci_can_send_command_packet_now()) {
        request_time_sync = false;
        hci_send_cmd(&hci_iso_time_sync, flags);
    }
}

static void iso_time_sync_handler(struct btstack_timer_source *ts){
    // restart timer
    btstack_run_loop_set_timer(ts, ISO_TIME_SYNC_PERIOD_MS);
    btstack_run_loop_add_timer(ts);

    // request time sync
    request_time_sync = true;

    // try right away
    try_send_time_sync();
}

static void packet_handler (uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){

    UNUSED(channel);
    UNUSED(size);

    if (packet_type != HCI_EVENT_PACKET) return;
    
    switch (hci_event_packet_get_type(packet)) {
        case BTSTACK_EVENT_STATE:
            // BTstack activated, get started
            if (btstack_event_state_get_state(packet) != HCI_STATE_WORKING) break;
            // set one-shot timer
            iso_time_sync_timer.process = &iso_time_sync_handler;
            btstack_run_loop_set_timer(&iso_time_sync_timer, ISO_TIME_SYNC_PERIOD_MS);
            btstack_run_loop_add_timer(&iso_time_sync_timer);
            break;
        case HCI_EVENT_COMMAND_COMPLETE:
            if (hci_event_command_complete_get_command_opcode(packet) == hci_iso_time_sync.opcode){
                uint32_t btstack_time_ms = btstack_run_loop_get_time_ms();
                uint32_t sync_time_us = little_endian_read_32(hci_event_command_complete_get_return_parameters(packet), 1);
#ifdef HAVE_HAL_AUDIO_EXTERNAL_TRIGGER
                // show offset between local and iso time in us
                uint32_t local_time_us = hal_audio_external_trigger_get_time_us();
                printf("BTstack %010"PRIu32" ms: ISO timestamp %010"PRIu32" us, local timestamp %010" PRIu32 " => offset %10" PRIi32" us\n", btstack_time_ms, sync_time_us, local_time_us, btstack_time_delta(sync_time_us, local_time_us));
#else
                static uint32_t last_sync_time_us = 0;
                // show delta to last sync in us
                printf("BTstack %010"PRIu32" ms: ISO timestamp %010"PRIu32" us, delta %10"PRIi32" us\n", btstack_time_ms, sync_time_us, sync_time_us - last_sync_time_us);
                last_sync_time_us = sync_time_us;
#endif
            }
        default:
            break;
    }

    // try to send time sync command if needed
    if (request_time_sync) {
        try_send_time_sync();
    }
}


int btstack_main(int argc, const char * argv[]);
int btstack_main(int argc, const char * argv[])
{
    (void) argc;
    (void) argv;

    // register for HCI events
    hci_event_callback_registration.callback = &packet_handler;
    hci_add_event_handler(&hci_event_callback_registration);

#ifdef HAVE_HAL_AUDIO_EXTERNAL_TRIGGER
    hal_audio_external_trigger_init();
#endif

    // turn on!
	hci_power_control(HCI_POWER_ON);
	    
    return 0;
}
/* EXAMPLE_END */
