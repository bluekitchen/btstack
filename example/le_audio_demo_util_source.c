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

#ifdef ENABLE_VORBIS
#undef STB_VORBIS_HEADER_ONLY
#include "stb_vorbis.c"
#endif

#include "btstack_config.h"
#include "btstack_bool.h"
#include "btstack_debug.h"
#include "btstack_ring_buffer.h"
#include "btstack_hsm.h"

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

// HSM
enum {
    PLAY_COUNTER_SIG = BTSTACK_HSM_USER_SIG,
    PLAY_FILE_SIG,
    PLAY_LOOPBACK_SIG,
    PLAY_MOD_SIG,
    PLAY_SILENCE_SIG,
    PLAY_SINE_SIG,
    PROCESS_SIG,
    RECORD_SIG,
};

#define HSM_DEBUG

#ifdef HSM_DEBUG

#define HSM_PRINTF(...) printf(__VA_ARGS__)
#define SIG_TO_TEXT(s) [s] = #s
static const char *sig_to_name[] = {
// internal signals
        SIG_TO_TEXT(BTSTACK_HSM_EMPTY_SIG),
        SIG_TO_TEXT(BTSTACK_HSM_INIT_SIG),
        SIG_TO_TEXT(BTSTACK_HSM_ENTRY_SIG),
        SIG_TO_TEXT(BTSTACK_HSM_EXIT_SIG),
// user signals
        SIG_TO_TEXT(PLAY_COUNTER_SIG),
        SIG_TO_TEXT(PLAY_FILE_SIG),
        SIG_TO_TEXT(PLAY_LOOPBACK_SIG),
        SIG_TO_TEXT(PLAY_MOD_SIG),
        SIG_TO_TEXT(PLAY_SILENCE_SIG),
        SIG_TO_TEXT(PLAY_SINE_SIG),
        SIG_TO_TEXT(PROCESS_SIG),
        SIG_TO_TEXT(RECORD_SIG),
};

#else
#define HSM_PRINTF(...)
#endif

static int type_to_sig[] = {
        [AUDIO_SOURCE_COUNTER]   = PLAY_COUNTER_SIG,
        [AUDIO_SOURCE_FILE]      = PLAY_FILE_SIG,
        [AUDIO_SOURCE_LOOPBACK]  = PLAY_LOOPBACK_SIG,
        [AUDIO_SOURCE_MODPLAYER] = PLAY_MOD_SIG,
        [AUDIO_SOURCE_RECORDING] = RECORD_SIG,
        [AUDIO_SOURCE_SILENCE]   = PLAY_SILENCE_SIG,
        [AUDIO_SOURCE_SINE]      = PLAY_SINE_SIG,
};

static void player_state_constructor( le_audio_demo_source_generator_t *me );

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
    le_audio_demo_source_mod_player_load(gen, &mod_titles[MOD_TITLE_DEFAULT]);
}

void le_audio_demo_source_mod_player_load(le_audio_demo_source_generator_t *gen, const mod_title_t *title){
    mod_generator_t *me = &gen->mod;
    if (!me->initialized) {
        me->initialized = hxcmod_init(&me->context);
        btstack_assert(me->initialized != 0);
    }
    hxcmod_unload(&me->context);
    hxcmod_setcfg(&me->context, gen->sampling_frequency_hz, 1, 1);
    hxcmod_load(&me->context, (void *)title->data, title->len);
}

void le_audio_demo_source_file_player_load(le_audio_demo_source_generator_t *gen, const char *filename){
    btstack_hsm_event_t e = {.sig = PLAY_FILE_SIG};
    gen->filename = filename;
    btstack_hsm_dispatch(&gen->super, &e);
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

    player_state_constructor(me);
    btstack_hsm_init(&me->super, NULL);
}

void le_audio_demo_util_source_generate_iso_frame(le_audio_demo_source_generator_t *me, le_audio_demo_source_type_e gen_type) {
    btstack_assert(me->octets_per_frame != 0);

    btstack_hsm_event_t e;
    if( me->type != gen_type ) {
        e.sig = type_to_sig[gen_type];
        btstack_hsm_dispatch(&me->super, &e);
    }

    e.sig = PROCESS_SIG;
    btstack_hsm_dispatch(&me->super, &e);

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

// HSM
#define TRAN( target ) btstack_hsm_transit( &me->super, (btstack_hsm_state_handler_t)target )
#define SUPER( target ) btstack_hsm_super( &me->super, (btstack_hsm_state_handler_t)target )

#define PLAYER_STATE_DEPTH (3)
static btstack_hsm_state_handler_t path[PLAYER_STATE_DEPTH];

static btstack_hsm_state_t player_state_any(le_audio_demo_source_generator_t * const me, btstack_hsm_event_t const * const e);
static btstack_hsm_state_t player_state_encoder(le_audio_demo_source_generator_t * const me, btstack_hsm_event_t const * const e);
static btstack_hsm_state_t player_state_mod(le_audio_demo_source_generator_t * const me, btstack_hsm_event_t const * const e);
static btstack_hsm_state_t player_state_sine(le_audio_demo_source_generator_t * const me, btstack_hsm_event_t const * const e);
static btstack_hsm_state_t player_state_recorder(le_audio_demo_source_generator_t * const me, btstack_hsm_event_t const * const e);
static btstack_hsm_state_t player_state_counter(le_audio_demo_source_generator_t * const me, btstack_hsm_event_t const * const e);
static btstack_hsm_state_t player_state_silence(le_audio_demo_source_generator_t * const me, btstack_hsm_event_t const * const e);
#ifdef ENABLE_VORBIS
static btstack_hsm_state_t player_state_vorbis(le_audio_demo_source_generator_t * const me, btstack_hsm_event_t const * const e);
#endif

static btstack_hsm_state_t player_state_initial(le_audio_demo_source_generator_t * const me, btstack_hsm_event_t const * const e) {
    UNUSED(e);
    return TRAN(player_state_silence);
}

static btstack_hsm_state_t player_state_any(le_audio_demo_source_generator_t * const me, btstack_hsm_event_t const * const e) {
    btstack_hsm_state_t status;

    HSM_PRINTF("%s --> %s\n", __func__, sig_to_name[e->sig]);
    switch(e->sig) {
        case BTSTACK_HSM_ENTRY_SIG: {
            status = BTSTACK_HSM_HANDLED_STATUS;
            break;
        }
        case BTSTACK_HSM_EXIT_SIG: {
            status = BTSTACK_HSM_HANDLED_STATUS;
            break;
        }
        case PLAY_MOD_SIG: {
            status = TRAN( player_state_mod );
            break;
        }
#ifdef ENABLE_VORBIS
        case PLAY_FILE_SIG: {
            status = TRAN( player_state_vorbis );
            break;
        }
#endif
        case PLAY_SINE_SIG: {
            status = TRAN( player_state_sine );
            break;
        }
        case PLAY_COUNTER_SIG: {
            status = TRAN( player_state_counter );
            break;
        }
        case PLAY_SILENCE_SIG: {
            status = TRAN( player_state_silence );
            break;
        }
        case RECORD_SIG: {
            status = TRAN( player_state_recorder );
            break;
        }
        default: {
            status = SUPER(btstack_hsm_top);
            break;
        }
    }
    return status;
}

static btstack_hsm_state_t player_state_encoder(le_audio_demo_source_generator_t * const me, btstack_hsm_event_t const * const e) {
    btstack_hsm_state_t status;
    lc3_codec_t *codec = &me->codec;
    int16_t *pcm = me->pcm;
    const uint8_t num_channels = me->num_channels;

    HSM_PRINTF("%s --> %s\n", __func__, sig_to_name[e->sig]);
    switch(e->sig) {
        case BTSTACK_HSM_ENTRY_SIG: {
            le_audio_demo_source_setup_lc3_encoder(me);
            status = BTSTACK_HSM_HANDLED_STATUS;
            break;
        }
        case BTSTACK_HSM_EXIT_SIG: {
            status = BTSTACK_HSM_HANDLED_STATUS;
            break;
        }
        case PROCESS_SIG: {
            for (uint8_t i=0;i<num_channels;i++){
                codec->encoder->encode_signed_16(&codec->contexts[i], &pcm[i], num_channels, &me->iso_payload[i * MAX_LC3_FRAME_BYTES]);
            }
            status = BTSTACK_HSM_HANDLED_STATUS;
            break;
        }

        default: {
            status = SUPER(player_state_any);
            break;
        }
    }
    return status;
}

static btstack_hsm_state_t player_state_silence(le_audio_demo_source_generator_t * const me, btstack_hsm_event_t const * const e) {
    btstack_hsm_state_t status;
    int16_t *pcm = me->pcm;
    const uint8_t num_channels = me->num_channels;
    const uint16_t num_samples_per_frame = me->num_samples_per_frame;

    HSM_PRINTF("%s --> %s\n", __func__, sig_to_name[e->sig]);
    switch(e->sig) {
        case BTSTACK_HSM_ENTRY_SIG: {
            status = BTSTACK_HSM_HANDLED_STATUS;
            break;
        }
        case BTSTACK_HSM_EXIT_SIG: {
            status = BTSTACK_HSM_HANDLED_STATUS;
            break;
        }
        case PROCESS_SIG: {
            for (uint16_t sample = 0 ; sample < num_samples_per_frame ; sample++){
                for (uint8_t i = 0; i < num_channels; i++) {
                    pcm[sample * num_channels + i] = 0;
                }
            }
            status = BTSTACK_HSM_UNHANDLED_STATUS;
            break;
        }

        default: {
            status = SUPER(player_state_encoder);
            break;
        }
    }
    return status;
}

static btstack_hsm_state_t player_state_mod(le_audio_demo_source_generator_t * const me, btstack_hsm_event_t const * const e) {
    btstack_hsm_state_t status;
    mod_generator_t *mod = &me->mod;
    int16_t *pcm = me->pcm;
    const uint8_t num_channels = me->num_channels;
    const uint16_t num_samples_per_frame = me->num_samples_per_frame;

    HSM_PRINTF("%s --> %s\n", __func__, sig_to_name[e->sig]);
    switch(e->sig) {
        case BTSTACK_HSM_ENTRY_SIG: {
            le_audio_demo_source_setup_mod_player(me);
            status = BTSTACK_HSM_HANDLED_STATUS;
            break;
        }
        case BTSTACK_HSM_EXIT_SIG: {
            status = BTSTACK_HSM_HANDLED_STATUS;
            break;
        }
        case PROCESS_SIG: {
            // mod player configured for stereo
            hxcmod_fillbuffer(&mod->context, pcm, num_samples_per_frame, &mod->trkbuf);
            // stereo -> mono
            if (num_channels == 1) {
                for (uint16_t i=0;i<num_samples_per_frame;i++){
                    pcm[i] = (pcm[2*i] / 2) + (pcm[2*i+1] / 2);
                }
            }
            // duplicate stereo channels
            if (num_channels > 2) {
                for (int16_t i = num_samples_per_frame - 1; i >= 0; i--) {
                    for (uint16_t channel_dst=0; channel_dst < num_channels; channel_dst++){
                        uint16_t channel_src = channel_dst & 1;
                        pcm[i * num_channels + channel_dst] =
                                pcm[i * 2 + channel_src];
                    }
                }
            }
            status = BTSTACK_HSM_UNHANDLED_STATUS;
            break;
        }
        default: {
            status = SUPER(player_state_encoder);
            break;
        }
    }
    return status;
}

static btstack_hsm_state_t player_state_sine(le_audio_demo_source_generator_t * const me, btstack_hsm_event_t const * const e) {
    btstack_hsm_state_t status;
    sine_generator_t *sine = &me->sine;
    int16_t *pcm = me->pcm;
    const uint8_t num_channels = me->num_channels;
    const uint16_t num_samples_per_frame = me->num_samples_per_frame;

    HSM_PRINTF("%s --> %s\n", __func__, sig_to_name[e->sig]);
    switch(e->sig) {
        case BTSTACK_HSM_ENTRY_SIG: {
            le_audio_demo_source_setup_sine_generator(me);
            status = BTSTACK_HSM_HANDLED_STATUS;
            break;
        }
        case BTSTACK_HSM_EXIT_SIG: {
            status = BTSTACK_HSM_HANDLED_STATUS;
            break;
        }
        case PROCESS_SIG: {
            // use pre-computed sine for all channels
            for (uint16_t sample = 0 ; sample < num_samples_per_frame ; sample++){
                for (uint8_t i = 0; i < num_channels; i++) {
                    int16_t value = sine->table[i*DEMO_SINE_MAX_SAMPLES_AT_48KHZ + sine->phases[i]];
                    pcm[sample * num_channels + i] = value;
                    sine->phases[i] += 1;
                    if (sine->phases[i] >= sine->samples[i]) {
                        sine->phases[i] = 0;
                    }
                }
            }
            status = BTSTACK_HSM_UNHANDLED_STATUS;
            break;
        }

        default: {
            status = SUPER(player_state_encoder);
            break;
        }
    }
    return status;
}

static btstack_hsm_state_t player_state_counter(le_audio_demo_source_generator_t * const me, btstack_hsm_event_t const * const e) {
    btstack_hsm_state_t status;

    HSM_PRINTF("%s --> %s\n", __func__, sig_to_name[e->sig]);
    switch(e->sig) {
        case BTSTACK_HSM_ENTRY_SIG: {
            status = BTSTACK_HSM_HANDLED_STATUS;
            break;
        }
        case BTSTACK_HSM_EXIT_SIG: {
            status = BTSTACK_HSM_HANDLED_STATUS;
            break;
        }
        case PROCESS_SIG: {
            memset(me->iso_payload, me->iso_frame_counter++, sizeof(me->iso_payload));
            status = BTSTACK_HSM_HANDLED_STATUS;
            break;
        }

        default: {
            status = SUPER(player_state_any);
            break;
        }
    }
    return status;
}

static btstack_hsm_state_t player_state_recorder(le_audio_demo_source_generator_t * const me, btstack_hsm_event_t const * const e) {
    btstack_hsm_state_t status;
    int16_t *pcm = me->pcm;
    const uint8_t num_channels = me->num_channels;
    const uint16_t num_samples_per_frame = me->num_samples_per_frame;

    HSM_PRINTF("%s --> %s\n", __func__, sig_to_name[e->sig]);
    switch(e->sig) {
        case BTSTACK_HSM_ENTRY_SIG: {
            le_audio_demo_util_source_recording_start(me);
            status = BTSTACK_HSM_HANDLED_STATUS;
            break;
        }
        case BTSTACK_HSM_EXIT_SIG: {
            le_audio_demo_util_source_recording_stop(me);
            status = BTSTACK_HSM_HANDLED_STATUS;
            break;
        }
        case PROCESS_SIG: {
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

            status = BTSTACK_HSM_UNHANDLED_STATUS;
            break;
        }

        default: {
            status = SUPER(player_state_encoder);
            break;
        }
    }
    return status;
}

#ifdef ENABLE_VORBIS
static btstack_hsm_state_t player_state_vorbis(le_audio_demo_source_generator_t * const me, btstack_hsm_event_t const * const e) {
    btstack_hsm_state_t status = BTSTACK_HSM_UNHANDLED_STATUS;
    vorbis_playback_t *vorbis = &me->vorbis;
    stb_vorbis *ctx = vorbis->context;
    int16_t *pcm = me->pcm;
    const char *filename = me->filename;
    const uint8_t num_channels = me->num_channels;
    const uint16_t num_samples_per_frame = me->num_samples_per_frame;

    HSM_PRINTF("%s --> %s\n", __func__, sig_to_name[e->sig]);
    switch(e->sig) {
        case BTSTACK_HSM_ENTRY_SIG: {
            int error = 0;
            ctx = stb_vorbis_open_filename( filename, &error, NULL );
            if( ctx == NULL ) {
                printf("can't open ogg file %s\n", filename );
                break;
            }
            stb_vorbis_info info = stb_vorbis_get_info( ctx );
            btstack_assert( info.sample_rate == me->sampling_frequency_hz );
            btstack_assert( info.channels == me->num_channels );
            vorbis->context = ctx;
            status = BTSTACK_HSM_HANDLED_STATUS;
            break;
        }
        case BTSTACK_HSM_EXIT_SIG: {
            stb_vorbis_close(ctx);
            status = BTSTACK_HSM_HANDLED_STATUS;
            break;
        }
        case PROCESS_SIG: {
            stb_vorbis_get_samples_short_interleaved( ctx, num_channels, pcm, num_samples_per_frame*num_channels );
            break;
        }

        default: {
            status = SUPER(player_state_encoder);
            break;
        }
    }
    return status;
}
#endif

static void player_state_constructor( le_audio_demo_source_generator_t *me ) {
    btstack_hsm_constructor( &me->super, (btstack_hsm_state_handler_t)player_state_initial, path, PLAYER_STATE_DEPTH );
}
