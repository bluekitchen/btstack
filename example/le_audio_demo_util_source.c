/*
 * Copyright (C) {copyright_year} BlueKitchen GmbH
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

#define BTSTACK_FILE__ "le_audio_demo_util_source.c"

#include "le_audio_demo_util_source.h"

#include <stdio.h>
#include <inttypes.h>
#include <math.h>

#include "btstack_config.h"
#include "btstack_bool.h"
#include "btstack_debug.h"
#include "btstack_ring_buffer.h"

#include "hci.h"

// live recording
#define RECORDING_PREBUFFER__MS          20
#define RECORDING_BUFFER_MS              40

// SOURCE
#define NUM_SINE_FREQUENCIES 5
static const float sine_frequencies[NUM_SINE_FREQUENCIES] = {
    261.63, // C-4
    311.13, // Es-4
    369.99, // G-4
    493.88, // B-4
    587.33, // D-5
};
#if LE_AUDIO_DEMO_SOURCE_MAX_CHANNELS > NUM_SINE_FREQUENCIES
#error "More LE_AUDIO_DEMO_SOURCE_MAX_CHANNELS than prepared sine tones"
#endif

//  48000 / 261.6 = 183.46
#define PI 3.14159265358979323846

static uint8_t le_audio_demo_source_num_channels;

// recording / portaudio
#define SAMPLES_PER_CHANNEL_RECORDING (MAX_SAMPLES_PER_10MS_FRAME * RECORDING_BUFFER_MS / 10)
static uint8_t recording_storage[LE_AUDIO_DEMO_SOURCE_MAX_CHANNELS * 2 * SAMPLES_PER_CHANNEL_RECORDING];
static btstack_ring_buffer_t le_audio_demo_source_recording_buffer;
static uint16_t le_audio_demo_source_recording_stored_samples;
static uint16_t le_audio_demo_source_recording_prebuffer_samples;
static bool le_audio_demo_source_recording_streaming;

// recording callback has channels interleaved, collect per channel
static void le_audio_util_source_recording_callback(const int16_t * buffer, uint16_t num_samples, const btstack_audio_context_t * time_us){
    UNUSED(time_us);
    log_info("store %u samples per channel", num_samples);
    uint32_t bytes_to_store = le_audio_demo_source_num_channels * num_samples * 2;
    if (bytes_to_store < btstack_ring_buffer_bytes_free(&le_audio_demo_source_recording_buffer)){
        btstack_ring_buffer_write(&le_audio_demo_source_recording_buffer, (uint8_t *)buffer, bytes_to_store);
        le_audio_demo_source_recording_stored_samples += num_samples;
    }
}

void le_audio_demo_util_source_init(le_audio_demo_source_generator_t *me) {
    me->audio_source = btstack_audio_source_get_instance();
}

static bool le_audio_demo_util_source_recording_start(le_audio_demo_source_generator_t *me){
    bool ok = false;
    if (me->audio_source != NULL){
        int init_ok = me->audio_source->init(me->num_channels, me->sampling_frequency_hz,
                                         &le_audio_util_source_recording_callback);
        log_info("recording initialized, ok %u", init_ok);
        if (init_ok){
            btstack_ring_buffer_init(&le_audio_demo_source_recording_buffer, recording_storage, sizeof(recording_storage));
            le_audio_demo_source_recording_prebuffer_samples = me->num_channels * me->sampling_frequency_hz * RECORDING_PREBUFFER__MS / 1000;
            le_audio_demo_source_recording_streaming = false;
            le_audio_demo_source_recording_stored_samples = 0;
            me->audio_source->start_stream();
            log_info("recording start, %u prebuffer samples per channel", le_audio_demo_source_recording_prebuffer_samples / me->num_channels);
            ok = true;
        }
    }
    return ok;
}

static void le_audio_demo_util_source_recording_stop(le_audio_demo_source_generator_t *me) {
    me->audio_source->stop_stream();
}

static void le_audio_demo_source_setup_lc3_encoder(le_audio_demo_source_generator_t *gen){
    lc3_codec_t *me = &gen->codec;
    uint8_t channel;
    for (channel = 0 ; channel < gen->num_channels ; channel++){
        btstack_lc3_encoder_google_t * context = &me->contexts[channel];
        me->encoder = btstack_lc3_encoder_google_init_instance(context);
        me->encoder->configure(context, gen->sampling_frequency_hz, gen->frame_duration, gen->octets_per_frame);
    }

    printf("LC3 Encoder config: %" PRIu32 " hz, frame duration %s ms, num samples %u, num octets %u\n",
           gen->sampling_frequency_hz, gen->frame_duration == BTSTACK_LC3_FRAME_DURATION_7500US ? "7.5" : "10",
           gen->num_samples_per_frame, gen->octets_per_frame);
}

static void le_audio_demo_source_setup_mod_player(le_audio_demo_source_generator_t *gen){
    mod_generator_t *me = &gen->mod;
    if (!me->initialized) {
        me->initialized = hxcmod_init(&me->context);
        btstack_assert(me->initialized != 0);
    }
    hxcmod_unload(&me->context);
    hxcmod_setcfg(&me->context, gen->sampling_frequency_hz, 1, 1);
    hxcmod_load(&me->context, (void*)mod_titles[MOD_TITLE_DEFAULT].data, mod_titles[MOD_TITLE_DEFAULT].len);
}

void le_audio_demo_source_mod_player_load(le_audio_demo_source_generator_t *gen, mod_title_t *title){
    mod_generator_t *me = &gen->mod;
    if (!me->initialized) {
        me->initialized = hxcmod_init(&me->context);
        btstack_assert(me->initialized != 0);
    }
    hxcmod_unload(&me->context);
    hxcmod_setcfg(&me->context, gen->sampling_frequency_hz, 1, 1);
    hxcmod_load(&me->context, (void *)title->data, title->len);
}

static void le_audio_demo_source_setup_sine_generator(le_audio_demo_source_generator_t *gen){
    sine_generator_t *me = &gen->sine;
    // pre-compute sine for all channels
    uint8_t channel;
    for (channel = 0; channel < LE_AUDIO_DEMO_SOURCE_MAX_CHANNELS ; channel++){
        float frequency_hz =  (float) sine_frequencies[channel];
        float samplerate_hz = (float) gen->sampling_frequency_hz;
        float period_samples =samplerate_hz / frequency_hz;
        me->samples[channel] = (uint16_t) period_samples;
        me->phases[channel] = 0;
        uint16_t i;
        for (i=0;i<me->samples[channel] ;i++){
            float sine_value = sin(2 * PI * i / period_samples);
            me->table[channel*DEMO_SINE_MAX_SAMPLES_AT_48KHZ + i] = (int16_t)(sine_value * 32767);
        }
    }
}

void le_audio_demo_util_source_configure(le_audio_demo_source_generator_t* me, uint8_t num_streams, uint8_t num_channels_per_stream, uint32_t sampling_frequency_hz,
                                         btstack_lc3_frame_duration_t frame_duration, uint16_t octets_per_frame) {
    me->sampling_frequency_hz = sampling_frequency_hz;
    me->frame_duration = frame_duration;
    me->octets_per_frame = octets_per_frame;
    me->num_streams = num_streams;
    me->num_channels_per_stream = num_channels_per_stream;

    me->num_channels = num_streams * num_channels_per_stream;
    le_audio_demo_source_num_channels = me->num_channels;
    btstack_assert((me->num_channels > 0) || (me->num_channels <= LE_AUDIO_DEMO_SOURCE_MAX_CHANNELS));

    me->num_samples_per_frame = btstack_lc3_samples_per_frame(sampling_frequency_hz, frame_duration);
    btstack_assert(me->num_samples_per_frame <= MAX_SAMPLES_PER_10MS_FRAME);

    // setup encoder
    le_audio_demo_source_setup_lc3_encoder(me);

    // setup sine generator
    le_audio_demo_source_setup_sine_generator(me);

    // setup mod player
    le_audio_demo_source_setup_mod_player(me);
}

void le_audio_demo_util_source_generate_iso_frame(le_audio_demo_source_generator_t *me, le_audio_demo_source_type_e gen_type) {
    btstack_assert(me->octets_per_frame != 0);
    uint16_t sample;
    bool encode_pcm = true;
    int16_t *pcm = me->pcm;
    const uint8_t num_channels = me->num_channels;
    const uint16_t num_samples_per_frame = me->num_samples_per_frame;
    sine_generator_t *sine = &me->sine;
    mod_generator_t *mod = &me->mod;
    lc3_codec_t *codec = &me->codec;

    // lazy init of btstack_audio, fallback to sine
    if ((gen_type == AUDIO_SOURCE_RECORDING) && (me->type != AUDIO_SOURCE_RECORDING)){
        bool ok = le_audio_demo_util_source_recording_start(me);
        if (ok) {
            me->type = gen_type;
        } else {
            gen_type = AUDIO_SOURCE_SINE;
        }
    }

    // stop recording
    if ((gen_type != AUDIO_SOURCE_RECORDING) && (me->type == AUDIO_SOURCE_RECORDING)) {
        le_audio_demo_util_source_recording_stop(me);
    }

    switch (gen_type){
        case AUDIO_SOURCE_COUNTER:
            encode_pcm = false;
            memset(me->iso_payload, me->iso_frame_counter++, sizeof(me->iso_payload));
            break;
        case AUDIO_SOURCE_SILENCE:
            for (sample = 0 ; sample < num_samples_per_frame ; sample++){
                uint8_t i;
                for (i = 0; i < num_channels; i++) {
                    pcm[sample * num_channels + i] = 0;
                }
            }
            break;
        case AUDIO_SOURCE_SINE:
            // use pre-computed sine for all channels
            for (sample = 0 ; sample < num_samples_per_frame ; sample++){
                uint8_t i;
                for (i = 0; i < num_channels; i++) {
                    int16_t value = sine->table[i*DEMO_SINE_MAX_SAMPLES_AT_48KHZ + sine->phases[i]];
                    pcm[sample * num_channels + i] = value;
                    sine->phases[i] += 1;
                    if (sine->phases[i] >= sine->samples[i]) {
                        sine->phases[i] = 0;
                    }
                }
            }
            break;
        case AUDIO_SOURCE_MODPLAYER:
            // mod player configured for stereo
            hxcmod_fillbuffer(&mod->context, pcm, num_samples_per_frame, &mod->trkbuf);
            // stereo -> mono
            if (num_channels == 1) {
                uint16_t i;
                for (i=0;i<num_samples_per_frame;i++){
                    pcm[i] = (pcm[2*i] / 2) + (pcm[2*i+1] / 2);
                }
            }
            // duplicate stereo channels
            if (num_channels > 2) {
                int16_t i;
                for (i = num_samples_per_frame - 1; i >= 0; i--) {
                    uint16_t channel_dst;
                    for (channel_dst=0; channel_dst < num_channels; channel_dst++){
                        uint16_t channel_src = channel_dst & 1;
                        pcm[i * num_channels + channel_dst] =
                                pcm[i * 2 + channel_src];
                    }
                }
            }
            break;
        case AUDIO_SOURCE_RECORDING:
            if (le_audio_demo_source_recording_streaming == false){
                if (le_audio_demo_source_recording_stored_samples >= le_audio_demo_source_recording_prebuffer_samples){
                    // start streaming audio
                    le_audio_demo_source_recording_streaming = true;
                    log_info("Streaming started");

                }
            }
            if (le_audio_demo_source_recording_streaming){
                uint32_t bytes_needed = num_channels * num_samples_per_frame * 2;
                if (btstack_ring_buffer_bytes_available(&le_audio_demo_source_recording_buffer) >= bytes_needed){
                    uint32_t bytes_read;
                    btstack_ring_buffer_read(&le_audio_demo_source_recording_buffer, (uint8_t*) pcm, bytes_needed, &bytes_read);
                    btstack_assert(bytes_needed == bytes_needed);
                    log_info("Read %u samples per channel", num_samples_per_frame);
                    le_audio_demo_source_recording_stored_samples -= num_samples_per_frame;
                } else {
                    le_audio_demo_source_recording_streaming = false;
                    log_info("Streaming underrun");
                }
            } else {
                memset(pcm, 0, sizeof(me->pcm));
            }
            break;
        default:
            btstack_unreachable();
            break;
    }

    if (encode_pcm){
        uint8_t i;
        for (i=0;i<num_channels;i++){
            codec->encoder->encode_signed_16(&codec->contexts[i], &pcm[i], num_channels, &me->iso_payload[i * MAX_LC3_FRAME_BYTES]);
        }
    }

    me->type = gen_type;
}

void le_audio_demo_util_source_send(le_audio_demo_source_generator_t *me, uint8_t stream_index, hci_con_handle_t con_handle){

    uint16_t octets_per_frame = me->octets_per_frame;
    uint8_t num_channels_per_stream = me->num_channels_per_stream;
    uint16_t *packet_sequence_numbers = me->packet_sequence_numbers;
    btstack_assert(octets_per_frame != 0);

    hci_reserve_packet_buffer();
    uint8_t * buffer = hci_get_outgoing_packet_buffer();
    // complete SDU, no TimeStamp
    little_endian_store_16(buffer, 0, ((uint16_t) con_handle) | (2 << 12));
    // len
    little_endian_store_16(buffer, 2, 0 + 4 + num_channels_per_stream * octets_per_frame);
    // TimeStamp if TS flag is set
    // packet seq nr
    little_endian_store_16(buffer, 4, packet_sequence_numbers[stream_index]);
    // iso sdu len
    little_endian_store_16(buffer, 6, num_channels_per_stream * octets_per_frame);
    uint16_t offset = 8;
    // copy encoded payload
    uint8_t i;
    for (i=0; i<num_channels_per_stream;i++) {
        uint8_t effective_channel = (stream_index * num_channels_per_stream) + i;
        memcpy(&buffer[offset], &me->iso_payload[effective_channel * MAX_LC3_FRAME_BYTES], octets_per_frame);
        offset += octets_per_frame;
    }
    // send
    hci_send_iso_packet_buffer(offset);

    packet_sequence_numbers[stream_index]++;
}

void le_audio_demo_util_source_close(le_audio_demo_source_generator_t *me){
    if (me->audio_source != NULL){
        me->audio_source->close();
    }
}
