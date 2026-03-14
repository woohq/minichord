#include "voice_pool.h"
#include "audio_graph.h"
#include "music_theory.h"
#include <Audio.h>

// Waveform lookup table (same as original)
static const int8_t waveform_lut[12] = {
    0,  // WAVEFORM_SINE
    1,  // WAVEFORM_SAWTOOTH
    2,  // WAVEFORM_SQUARE
    3,  // WAVEFORM_TRIANGLE
    12, // WAVEFORM_BANDLIMIT_PULSE
    5,  // WAVEFORM_PULSE
    6,  // WAVEFORM_SAWTOOTH_REVERSE
    7,  // WAVEFORM_SAMPLE_HOLD
    8,  // WAVEFORM_TRIANGLE_VARIABLE
    9,  // WAVEFORM_BANDLIMIT_SAWTOOTH
    10, // WAVEFORM_BANDLIMIT_SAWTOOTH_REVERSE
    11  // WAVEFORM_BANDLIMIT_SQUARE
};

void VoicePool::init() {
    audio_graph_init_voices();

    // Set mixer tree gains to unity — voices are mixed at full level.
    // Volume control happens at the effects chain (chords_gain), not the mixer tree.
    // Original firmware used chord_voice_mixer.gain(N, ~1.0) per voice.
    for (uint8_t i = 0; i < SUB_MIX_COUNT; i++) {
        for (uint8_t ch = 0; ch < 4; ch++) {
            pool_sub_mix[i].gain(ch, 1.0f);
        }
    }
    for (uint8_t i = 0; i < MID_MIX_COUNT; i++) {
        for (uint8_t ch = 0; ch < 4; ch++) {
            pool_mid_mix[i].gain(ch, 1.0f);
        }
    }
    pool_final_mix.gain(0, 1.0f);
    pool_final_mix.gain(1, 1.0f);

    // Initialize per-voice defaults
    for (uint8_t i = 0; i < POOL_VOICE_COUNT; i++) {
        // Default osc_mixer gains: osc1/2/3 at 1.0, noise at 0
        pool_osc_mixer[i].gain(0, 1.0f);
        pool_osc_mixer[i].gain(1, 1.0f);
        pool_osc_mixer[i].gain(2, 1.0f);
        pool_osc_mixer[i].gain(3, 0.0f); // noise off by default

        // Noise amplitude
        pool_noise[i].amplitude(0.5f);

        // Frequency modulation depth for oscillators
        pool_osc1[i].frequencyModulation(2);
        pool_osc2[i].frequencyModulation(2);
        pool_osc3[i].frequencyModulation(2);

        // Vibrato mixer gains
        // Channel 0: vibrato LFO (enveloped) — overwritten by param 175
        // Channel 1: vibrato DC (pitch bend) — set to 0.5, overwritten by param 175
        // Channel 2: freq DC (glide) — must stay at 1.0 (AudioMixer4 default)
        //   Original firmware never set channel 2; it relied on the 1.0 default.
        //   Setting it to 0 breaks glide mode (freq_dc signal gets zeroed out).
        pool_vibrato_mixer[i].gain(0, 0.0f); // LFO
        pool_vibrato_mixer[i].gain(1, 0.5f); // DC pitch bend
        // channel 2 left at AudioMixer4 default (1.0) — required for glide

        // DC envelope sustain = 0 for pitch bend behavior
        pool_vib_dc_env[i].sustain(0);
    }
}

int8_t VoicePool::find_free() {
    for (uint8_t i = 0; i < POOL_VOICE_COUNT; i++) {
        if (!voices[i].active) {
            return (int8_t)i;
        }
    }
    return -1;
}

int8_t VoicePool::steal_oldest() {
    uint32_t oldest_time = UINT32_MAX;
    int8_t oldest_idx = -1;

    // First: try to find a voice in release phase
    for (uint8_t i = 0; i < POOL_VOICE_COUNT; i++) {
        if (voices[i].active && !pool_amp_env[i].isSustain()) {
            if (voices[i].start_time_ms < oldest_time) {
                oldest_time = voices[i].start_time_ms;
                oldest_idx = (int8_t)i;
            }
        }
    }
    if (oldest_idx >= 0) return oldest_idx;

    // Second: steal the oldest active voice overall
    oldest_time = UINT32_MAX;
    for (uint8_t i = 0; i < POOL_VOICE_COUNT; i++) {
        if (voices[i].active && voices[i].start_time_ms < oldest_time) {
            oldest_time = voices[i].start_time_ms;
            oldest_idx = (int8_t)i;
        }
    }
    return oldest_idx;
}

int8_t VoicePool::allocate(Mode mode, uint8_t layer_id) {
    int8_t idx = find_free();
    if (idx < 0) {
        idx = steal_oldest();
        if (idx >= 0) {
            // Force release the stolen voice
            note_off(idx);
            // TODO: LED flash for voice stealing via led_controller
        }
    }
    if (idx >= 0) {
        voices[idx].mode = mode;
        voices[idx].layer_id = layer_id;
        voices[idx].start_time_ms = millis();
        voices[idx].active = true;
    }
    return idx;
}

void VoicePool::release(uint8_t voice_index) {
    if (voice_index >= POOL_VOICE_COUNT) return;
    voices[voice_index].active = false;
    voices[voice_index].midi_note = 0;
    voices[voice_index].velocity = 0;
    // Reset submix gain to unity so the next user of this slot gets clean gain
    pool_sub_mix[voice_index / 4].gain(voice_index % 4, 1.0f);
}

void VoicePool::release_layer(uint8_t layer_id) {
    for (uint8_t i = 0; i < POOL_VOICE_COUNT; i++) {
        if (voices[i].active && voices[i].layer_id == layer_id) {
            note_off(i);
            release(i);
        }
    }
}

void VoicePool::configure_voice(uint8_t idx, const int16_t* p) {
    if (idx >= POOL_VOICE_COUNT || !p) return;

    // Map sysex parameter addresses (120-199 range) to voice audio objects.
    // This matches the original sysex_handler.h cases for chord voices.

    // Oscillator waveforms and amplitudes
    // 121: osc1 amplitude, 122: osc1 waveform, 123: osc1 freq multiplier
    pool_osc1[idx].amplitude(p[121] / 100.0f);
    pool_osc1[idx].begin(waveform_lut[p[122]]);

    // 124: osc2 amplitude, 125: osc2 waveform, 126: osc2 freq multiplier
    pool_osc2[idx].amplitude(p[124] / 100.0f);
    pool_osc2[idx].begin(waveform_lut[p[125]]);

    // 127: osc3 amplitude, 128: osc3 waveform, 129: osc3 freq multiplier
    pool_osc3[idx].amplitude(p[127] / 100.0f);
    pool_osc3[idx].begin(waveform_lut[p[128]]);

    // 130: noise gain in osc_mixer
    pool_osc_mixer[idx].gain(3, p[130] / 100.0f);

    // Amplitude envelope (137-142)
    pool_amp_env[idx].attack(p[137]);
    pool_amp_env[idx].hold(p[138]);
    pool_amp_env[idx].decay(p[139]);
    pool_amp_env[idx].sustain(p[140] / 100.0f);
    pool_amp_env[idx].release(p[141]);
    pool_amp_env[idx].releaseNoteOn(p[142]);

    // Filter params (143-155)
    pool_filter[idx].resonance(p[145] / 100.0f);
    pool_filter[idx].octaveControl(p[155] / 100.0f);

    // Filter envelope (146-151)
    pool_filter_env[idx].attack(p[146]);
    pool_filter_env[idx].hold(p[147]);
    pool_filter_env[idx].decay(p[148]);
    pool_filter_env[idx].sustain(p[149] / 100.0f);
    pool_filter_env[idx].release(p[150]);
    pool_filter_env[idx].releaseNoteOn(p[151]);

    // Vibrato LFO envelope (164-169)
    pool_vib_lfo_env[idx].attack(p[164]);
    pool_vib_lfo_env[idx].hold(p[165]);
    pool_vib_lfo_env[idx].decay(p[166]);
    pool_vib_lfo_env[idx].sustain(p[167] / 100.0f);
    pool_vib_lfo_env[idx].release(p[168]);
    pool_vib_lfo_env[idx].releaseNoteOn(p[169]);

    // Vibrato DC envelope (171-174)
    pool_vib_dc_env[idx].attack(p[171]);
    pool_vib_dc_env[idx].hold(p[172]);
    pool_vib_dc_env[idx].decay(p[173]);
    pool_vib_dc_env[idx].sustain(0); // always 0 for pitch bend
    pool_vib_dc_env[idx].releaseNoteOn(p[174]);

    // Vibrato mixer gains (175)
    pool_vibrato_mixer[idx].gain(0, p[175] / 100.0f / 4.0f);
    pool_vibrato_mixer[idx].gain(1, p[175] / 100.0f / 4.0f);
}

void VoicePool::note_on(uint8_t idx, float freq, uint8_t midi_note, uint8_t vel) {
    if (idx >= POOL_VOICE_COUNT) return;

    voices[idx].midi_note = midi_note;
    voices[idx].velocity = vel;
    voices[idx].start_time_ms = millis();
    voices[idx].active = true;

    AudioNoInterrupts();
    // Set oscillator frequencies (using per-voice freq multipliers from preset)
    // For now use direct frequency; configure_voice sets the waveforms
    pool_osc1[idx].frequency(freq);
    pool_osc2[idx].frequency(freq);
    pool_osc3[idx].frequency(freq);
    pool_freq_dc[idx].amplitude(0, 0);

    // Trigger envelopes
    pool_vib_lfo_env[idx].noteOn();
    pool_vib_dc_env[idx].noteOn();
    pool_amp_env[idx].noteOn();
    pool_filter_env[idx].noteOn();
    AudioInterrupts();
}

void VoicePool::note_off(uint8_t idx) {
    if (idx >= POOL_VOICE_COUNT) return;

    AudioNoInterrupts();
    pool_vib_lfo_env[idx].noteOff();
    pool_vib_dc_env[idx].noteOff();
    pool_amp_env[idx].noteOff();
    pool_filter_env[idx].noteOff();
    AudioInterrupts();
}

uint8_t VoicePool::active_count() const {
    uint8_t count = 0;
    for (uint8_t i = 0; i < POOL_VOICE_COUNT; i++) {
        if (voices[i].active) count++;
    }
    return count;
}

Voice& VoicePool::get_voice(uint8_t idx) {
    return voices[idx];
}

const Voice& VoicePool::get_voice(uint8_t idx) const {
    return voices[idx];
}
