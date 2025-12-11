/*
 * Copyright (C) 2023 BlueKitchen GmbH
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
 * @title Volume Control Service Util
 * 
 */

#ifndef VOLUME_CONTROL_SERVICE_UTIL_H
#define VOLUME_CONTROL_SERVICE_UTIL_H

#include <stdint.h>
#include "btstack_defines.h"
#include "bluetooth.h"
#include "btstack_linked_list.h"
#include "ble/gatt_client.h"

#if defined __cplusplus
extern "C" {
#endif

#define VOLUME_CONTROL_INVALID_CHANGE_COUNTER 0x80
#define VOLUME_CONTROL_OPCODE_NOT_SUPPORTED   0x81

typedef enum {
    VCS_CHARACTERISTIC_INDEX_VOLUME_STATE = 0,
    VCS_CHARACTERISTIC_INDEX_VOLUME_CONTROL_POINT,
    VCS_CHARACTERISTIC_INDEX_VOLUME_FLAGS,
    VCS_CHARACTERISTICS_NUM
} vcs_characteristic_index_t;

typedef enum {
    VCS_OPCODE_START_GROUP = 0x00,
    VCS_OPCODE_RELATIVE_VOLUME_DOWN = 0x00,
    VCS_OPCODE_RELATIVE_VOLUME_UP,
    VCS_OPCODE_UNMUTE_RELATIVE_VOLUME_DOWN,
    VCS_OPCODE_UNMUTE_RELATIVE_VOLUME_UP,
    VCS_OPCODE_SET_ABSOLUTE_VOLUME,
    VCS_OPCODE_UNMUTE,
    VCS_OPCODE_MUTE,
    VCS_OPCODE_RFU
} vcs_opcode_t;

typedef enum {
    VCS_MUTE_OFF = 0,
    VCS_MUTE_ON
} vcs_mute_t;

#if defined __cplusplus
}
#endif

#endif
