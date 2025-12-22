/*
 * Copyright (C) 2024 BlueKitchen GmbH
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

/**
 * @title Volume Offset Control Service Util
 * 
 */

#ifndef VOLUME_OFFSET_CONTROL_SERVICE_UTIL_H
#define VOLUME_OFFSET_CONTROL_SERVICE_UTIL_H

#include <stdint.h>
#include "btstack_defines.h"
#include "bluetooth.h"
#include "btstack_linked_list.h"
#include "ble/gatt_client.h"
#include "bluetooth_gatt.h"

#if defined __cplusplus
extern "C" {
#endif

#ifndef MAX_SIZE_VOCS_AUDIO_OUTPUT_DESCRIPTION
#define MAX_SIZE_VOCS_AUDIO_OUTPUT_DESCRIPTION                   30
#endif

typedef enum {
    VOCS_CHARACTERISTIC_INDEX_OFFSET_STATE = 0,
    VOCS_CHARACTERISTIC_INDEX_AUDIO_LOCATION,
    VOCS_CHARACTERISTIC_INDEX_VOLUME_OFFSET_CONTROL_POINT,
    VOCS_CHARACTERISTIC_INDEX_AUDIO_OUTPUT_DESCRIPTION,
    VOCS_CHARACTERISTICS_NUM
} vocs_characteristic_index_t;

// list of uuids
const uint16_t vocs_uuid16s[VOCS_CHARACTERISTICS_NUM] = {
    ORG_BLUETOOTH_CHARACTERISTIC_OFFSET_STATE,
    ORG_BLUETOOTH_CHARACTERISTIC_AUDIO_LOCATION,
    ORG_BLUETOOTH_CHARACTERISTIC_VOLUME_OFFSET_CONTROL_POINT,
    ORG_BLUETOOTH_CHARACTERISTIC_AUDIO_OUTPUT_DESCRIPTION
};

#ifdef ENABLE_TESTING_SUPPORT
const char * vocs_uuid16s_str[] = {
    "OFFSET_STATE",
    "AUDIO_LOCATION",
    "VOLUME_OFFSET_CONTROL_POINT",
    "AUDIO_OUTPUT_DESCRIPTION",
    "RFU"
};
#endif

typedef enum {
    VOCS_OPCODE_START_GROUP         = 0x01,
    VOCS_OPCODE_SET_VOLUME_OFFSET   = 0x01,
    VOCS_OPCODE_RFU
} vocs_opcode_t;

#if defined __cplusplus
}
#endif

#endif
