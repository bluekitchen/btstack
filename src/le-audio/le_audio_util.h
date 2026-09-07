/*
 * Copyright (C) 2022 BlueKitchen GmbH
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
 * @title LE Audio Util
 * 
 */

#ifndef LE_AUDIO_UTIL_H
#define LE_AUDIO_UTIL_H

#include <stdint.h>
#include "le_audio.h"
#include "btstack_lc3.h"

#if defined __cplusplus
extern "C" {
#endif

// max size of le_audio_util_metadata_serialize
#define LE_AUDIO_METADATA_SERIALIZE_MAX_SIZE (18  + \
    + LE_AUDIO_PROGRAM_INFO_MAX_LENGTH \
    + LE_CCIDS_MAX_NUM \
    + LE_AUDIO_PROGRAM_INFO_URI_MAX_LENGTH \
    + LE_AUDIO_EXTENDED_METADATA_MAX_LENGHT \
    + LE_AUDIO_VENDOR_SPECIFIC_METADATA_MAX_LENGTH)

/**
 * @brief Copy the portion of a virtual field that overlaps an output buffer.
 * @note Pass NULL for buffer to obtain the complete field length without copying.
 * @param field_data complete source field
 * @param field_len complete source-field length
 * @param field_offset virtual offset of the field
 * @param buffer output buffer, or NULL to calculate length only
 * @param buffer_size output-buffer size
 * @param buffer_offset virtual offset of the requested output range
 * @return number of bytes copied, or field_len when buffer is NULL
 */
uint16_t le_audio_util_virtual_memcpy_helper(
    const uint8_t * field_data, uint16_t field_len, uint16_t field_offset,
    uint8_t * buffer, uint16_t buffer_size, uint16_t buffer_offset);

/**
 * @brief Serialize metadata into a virtual record.
 * @note Pass NULL for buffer to calculate the serialized length. A nonzero metadata_length must match the metadata enabled by its mask.
 * @param metadata metadata fields to serialize
 * @param metadata_length encoded LTV metadata length, excluding its length byte
 * @param records_offset virtual record offset, updated by the serialized length
 * @param buffer output buffer, or NULL to calculate length only
 * @param buffer_size output-buffer size
 * @param buffer_offset virtual offset of the requested output range
 * @return number of bytes copied; returns zero when metadata is invalid or no bytes overlap the requested output range
 */
uint16_t le_audio_util_metadata_virtual_memcpy(const le_audio_metadata_t * metadata, uint8_t metadata_length, uint16_t * records_offset, uint8_t * buffer, uint16_t buffer_size, uint16_t buffer_offset);

/**
 * @brief Validate metadata encoded using its metadata mask.
 * @param metadata metadata fields to validate
 * @param metadata_length expected LTV metadata length, excluding its length byte
 * @return true if the mask is supported, enabled field lengths fit their backing arrays, and the encoded length matches
 */
bool le_audio_util_metadata_using_mask_in_valid_range(const le_audio_metadata_t * metadata, uint8_t metadata_length);

/**
 * @brief Parse length-prefixed LE Audio metadata LTV structures.
 * @param buffer encoded metadata, including the metadata length byte
 * @param buffer_size number of available input bytes
 * @param metadata output metadata structure
 * @return number of consumed bytes, or zero for malformed input
 */
uint16_t le_audio_util_metadata_parse(const uint8_t *buffer, uint16_t buffer_size, le_audio_metadata_t * metadata);

/**
 * @brief Serialize Metadata
 * @note max size: LE_AUDIO_METADATA_SERIALIZE_MAX_SIZE
 * @param metadata
 * @param event
 * @param event_size
 * @return length or zero if complete metadata doesn't fit into buffer
 */
uint16_t le_audio_util_metadata_serialize(const le_audio_metadata_t *metadata, uint8_t * event, uint16_t event_size);

/**
 * @brief Serialize metadata fields selected by metadata_mask as LTV structures.
 * @param metadata metadata fields to serialize
 * @param tlv_buffer output LTV buffer
 * @param tlv_buffer_size output-buffer size
 * @return number of serialized bytes, or zero for invalid metadata or an empty result
 */
uint16_t le_audio_util_metadata_serialize_using_mask(const le_audio_metadata_t *metadata, uint8_t * tlv_buffer, uint16_t tlv_buffer_size);

/**
 * @brief Convert an LE Audio frame-duration index to the BTstack LC3 duration enum.
 * @param frame_duration_index LE Audio frame-duration index
 * @return corresponding BTstack LC3 frame duration
 */
btstack_lc3_frame_duration_t le_audio_util_get_btstack_lc3_frame_duration(le_audio_codec_frame_duration_index_t frame_duration_index);

/**
 * @brief Convert an LE Audio frame-duration index to microseconds.
 * @param frame_duration_index LE Audio frame-duration index
 * @return 7500 or 10000, or zero for an unsupported index
 */
uint16_t le_audio_get_frame_duration_us(le_audio_codec_frame_duration_index_t frame_duration_index);

/**
 * @brief Convert a frame duration in microseconds to an LE Audio index.
 * @param frame_duration_us frame duration in microseconds
 * @return matching index, or LE_AUDIO_CODEC_FRAME_DURATION_INDEX_RFU for an unsupported duration
 */
le_audio_codec_frame_duration_index_t le_audio_get_frame_duration_index(uint16_t frame_duration_us);

/**
 * @brief Convert an LE Audio sampling-frequency index to Hertz.
 * @param sampling_frequency_index LE Audio sampling-frequency index
 * @return sampling frequency in Hertz, or LE_AUDIO_CODEC_SAMPLING_FREQUENCY_INDEX_INVALID for an unsupported index
 */
uint32_t le_audio_get_sampling_frequency_hz(le_audio_codec_sampling_frequency_index_t sampling_frequency_index);

/**
 * @brief Convert a sampling frequency in Hertz to an LE Audio index.
 * @param sampling_frequency_hz sampling frequency in Hertz
 * @return matching index, or LE_AUDIO_CODEC_SAMPLING_FREQUENCY_INDEX_INVALID for an unsupported frequency
 */
le_audio_codec_sampling_frequency_index_t le_audio_get_sampling_frequency_index(uint32_t sampling_frequency_hz);

/**
 * @brief Look up the codec configuration for a standard LE Audio setting.
 * @param sampling_frequency_index sampling-frequency index
 * @param frame_duration_index frame-duration index
 * @param audio_quality target audio quality
 * @return codec configuration for the requested setting
 */
const le_audio_codec_configuration_t * le_audio_util_get_codec_setting(
    le_audio_codec_sampling_frequency_index_t sampling_frequency_index, 
    le_audio_codec_frame_duration_index_t frame_duration_index, 
    le_audio_quality_t audio_quality);

/**
 * @brief Look up the QoS configuration for a standard LE Audio setting.
 * @param sampling_frequency_index sampling-frequency index
 * @param frame_duration_index frame-duration index
 * @param audio_quality target audio quality
 * @param num_channels number of audio channels (one or two)
 * @return QoS configuration for the requested setting
 */
const le_audio_qos_configuration_t * le_audio_util_get_qos_setting(
    le_audio_codec_sampling_frequency_index_t sampling_frequency_index, 
    le_audio_codec_frame_duration_index_t frame_duration_index, 
    le_audio_quality_t audio_quality, uint8_t num_channels);

#if defined __cplusplus
}
#endif

#endif
