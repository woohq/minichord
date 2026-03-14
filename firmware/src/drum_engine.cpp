#include "drum_engine.h"
#include "audio_graph.h"
#include "music_theory.h"
#include "sysex_handler_new.h"
#include <Audio.h>

// ---------------------------------------------------------------------------
// Global instance pointer for sysex bridge
// ---------------------------------------------------------------------------
DrumEngine* g_drum_engine_instance = nullptr;

void drum_engine_apply_parameter(int address, int value) {
    if (g_drum_engine_instance) {
        g_drum_engine_instance->apply_parameter((uint8_t)(address & 0xFF), (int16_t)value);
    }
}

// ---------------------------------------------------------------------------
// Waveform lookup (matches voice_pool.cpp / music_theory.h)
// ---------------------------------------------------------------------------
static const int8_t drum_waveform_lut[12] = {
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

// ---------------------------------------------------------------------------
// Button mapping helpers
//   button_id 1-21: column = (id-1)/3 (0-6), row = (id-1)%3 (0=hat, 1=snare, 2=kick)
//   Columns map to notes B, E, A, D, G, C, F (circle of 5ths)
// ---------------------------------------------------------------------------
static inline uint8_t button_to_column(uint8_t button_id) {
    return (button_id - 1) / 3;
}

static inline uint8_t button_to_row(uint8_t button_id) {
    return (button_id - 1) % 3;
}

static inline DrumType row_to_drum_type(uint8_t row) {
    switch (row) {
        case 0: return DrumType::HIHAT;
        case 1: return DrumType::SNARE;
        case 2: return DrumType::KICK;
        default: return DrumType::KICK;
    }
}

// Base MIDI notes for the 7 columns (circle of 5ths: B, E, A, D, G, C, F)
// These are scale degrees relative to the key. We use semitone offsets from C.
static const int8_t column_semitone_offsets[7] = {
    11, // B
    4,  // E
    9,  // A
    2,  // D
    7,  // G
    0,  // C
    5   // F
};

// ---------------------------------------------------------------------------
// Constructor
// ---------------------------------------------------------------------------
DrumEngine::DrumEngine(VoicePool& pool, InputHandler& input, PresetManager& preset)
    : pool_(pool)
    , input_(input)
    , preset_(preset)
    , last_hit_type_(DrumType::KICK)
    , last_hit_column_(3)
    , last_hit_sharp_(false)
    , strip_mode_(StripMode::TOMS)
    , strip_position_(0)
    , strip_active_(false)
    , last_roll_trigger_us_(0)
    , roll_interval_us_(100000)
    , pattern_active_(false)
    , led_hue_(120.0f)
    , led_attenuation_(0.0f)
    , drum_port_(0)
    , drum_channel_(10)  // GM drum channel
    , key_signature_(0)
    , transpose_(0)
{
    g_drum_engine_instance = this;

    memset(params_, 0, sizeof(params_));
    for (uint8_t i = 0; i < MAX_ACTIVE_DRUMS; i++) {
        active_drums_[i].voice_index = -1;
        active_drums_[i].active = false;
    }
}

// ---------------------------------------------------------------------------
// ModeEngine interface
// ---------------------------------------------------------------------------

void DrumEngine::activate() {
    setup_pots();
    // Reset strip state
    strip_active_ = false;
    last_roll_trigger_us_ = 0;
}

void DrumEngine::deactivate() {
    release_all_drums();
}

void DrumEngine::on_button(uint8_t id, bool pressed, bool sharp) {
    if (id == 0) return;  // Sharp button handled via 'sharp' parameter
    if (id > 21) return;  // Out of range

    uint8_t column = button_to_column(id);
    uint8_t row = button_to_row(id);
    DrumType type = row_to_drum_type(row);

    if (pressed) {
        trigger_drum(type, column, sharp);
        // Remember last hit for drum roll
        last_hit_type_ = type;
        last_hit_column_ = column;
        last_hit_sharp_ = sharp;
    } else {
        // Drums are percussive — envelope handles the release, no note_off needed
        // for the button release event. The voice will be reclaimed by the pool
        // when the envelope finishes or when a new allocation steals it.
        // However, we do mark the active drum slot for reuse.
        release_drum_by_button(id);
    }
}

void DrumEngine::on_strip(uint8_t segment, bool pressed) {
    StripMode mode = (StripMode)params_[64];

    if (mode == StripMode::TOMS) {
        if (pressed && segment < 12) {
            // Allocate a voice and configure as a tom
            int8_t vi = pool_.allocate(Mode::DRUM, LAYER_LIVE);
            if (vi >= 0) {
                configure_tom((uint8_t)vi, segment);

                float freq = get_tom_freq(segment);
                pool_.note_on((uint8_t)vi, freq, 60 + segment, 127);

                // Track the active drum
                int8_t slot = find_active_slot();
                if (slot >= 0) {
                    active_drums_[slot].voice_index = vi;
                    active_drums_[slot].button_id = 0;  // 0 = strip source
                    active_drums_[slot].type = DrumType::TOM;
                    active_drums_[slot].active = true;
                }

                // MIDI output
                midi_output::queue_note_on(drum_port_, drum_channel_, 60 + segment, 127);
            }
        } else if (!pressed && segment < 12) {
            // Release tom — drums are percussive, but we note_off for clean envelope release
            for (uint8_t i = 0; i < MAX_ACTIVE_DRUMS; i++) {
                if (active_drums_[i].active &&
                    active_drums_[i].type == DrumType::TOM &&
                    active_drums_[i].button_id == 0) {
                    if (active_drums_[i].voice_index >= 0) {
                        pool_.note_off((uint8_t)active_drums_[i].voice_index);
                    }
                    active_drums_[i].active = false;
                    midi_output::queue_note_off(drum_port_, drum_channel_, 60 + segment, 0);
                    break;
                }
            }
        }
    } else if (mode == StripMode::DRUM_ROLL) {
        strip_active_ = pressed;
        if (pressed) {
            // Trigger immediately on press
            last_roll_trigger_us_ = micros();
            trigger_drum(last_hit_type_, last_hit_column_, last_hit_sharp_);
        }
    }
}

void DrumEngine::on_strip_position(uint8_t position) {
    strip_position_ = position;

    if (strip_mode_ == StripMode::DRUM_ROLL && strip_active_) {
        // Map position 0-255 to roll speed
        // Position 0 = slow (200ms interval), position 255 = fast (30ms interval)
        uint32_t min_interval = (uint32_t)params_[65] * 1000;  // ms -> us
        uint32_t max_interval = (uint32_t)params_[66] * 1000;
        if (min_interval < 20000) min_interval = 20000;   // 20ms minimum
        if (max_interval < min_interval) max_interval = min_interval + 200000;

        // Invert: higher position = faster = shorter interval
        roll_interval_us_ = max_interval - (uint32_t)((max_interval - min_interval) * position / 255);
    }
}

void DrumEngine::on_pot(uint8_t pot_id, int16_t value) {
    (void)pot_id;
    (void)value;
    // Pots are handled via sysex parameter system (setup_pots configures the mapping)
}

void DrumEngine::on_rhythm_tick(uint8_t step) {
    if (!pattern_active_) return;
    if (step >= 16) return;

    int16_t bitmask = params_[96 + step];

    // Bit 0 = kick, bit 1 = snare, bit 2 = hat
    // Bits 3-6 = tom variants (mapped to strip segments 0-3)
    if (bitmask & 0x01) {
        trigger_drum(DrumType::KICK, 3, false);   // Center column (D)
    }
    if (bitmask & 0x02) {
        trigger_drum(DrumType::SNARE, 3, false);
    }
    if (bitmask & 0x04) {
        trigger_drum(DrumType::HIHAT, 3, false);
    }

    // Tom triggers from pattern
    for (uint8_t t = 0; t < 4; t++) {
        if (bitmask & (0x08 << t)) {
            int8_t vi = pool_.allocate(Mode::DRUM, LAYER_LIVE);
            if (vi >= 0) {
                configure_tom((uint8_t)vi, t * 3);  // Spread toms across segments
                float freq = get_tom_freq(t * 3);
                pool_.note_on((uint8_t)vi, freq, 60 + t * 3, 100);
                midi_output::queue_note_on(drum_port_, drum_channel_, 60 + t * 3, 100);
            }
        }
    }
}

void DrumEngine::apply_preset(const int16_t* params) {
    if (!params) return;
    memcpy(params_, params, sizeof(int16_t) * 256);

    // Apply all parameters
    for (uint16_t i = 0; i < 256; i++) {
        apply_parameter((uint8_t)i, params[i]);
    }
}

void DrumEngine::setup_pots() {
    // Configure potentiometers for drum mode:
    //   Pot 0 (chord pot): overall decay scaling
    //   Pot 1 (harp pot):  filter cutoff global offset
    //   Pot 2 (mod pot):   effects amount (delay/reverb send)
    //
    // The pot callback uses apply_audio_parameter which dispatches to
    // the drum engine section (0x0200+offset). We configure pots to
    // write to drum-specific sysex addresses.
    const int16_t* p = params_;
    input_.get_chord_pot().setup(
        112, 100,       // overall volume, range 100
        3, 100,         // alternate: kick decay, range 100
        preset_.get_current_params(),
        p[112],
        apply_audio_parameter,
        112
    );
    input_.get_harp_pot().setup(
        35, 200,        // hat filter freq, range 200 (wide)
        20, 200,        // alternate: snare filter freq
        preset_.get_current_params(),
        p[35],
        apply_audio_parameter,
        35
    );
    input_.get_mod_pot().setup(
        80, 100,        // delay send
        81, 100,        // alternate: reverb send
        preset_.get_current_params(),
        p[80],
        apply_audio_parameter,
        80
    );
}

void DrumEngine::update() {
    // Handle button input scanning
    bool sharp = input_.get_button_value(0);

    for (uint8_t i = 1; i <= 21; i++) {
        uint8_t transition = input_.get_button_transition(i);
        if (transition == 2) {
            // Pressed
            on_button(i, true, sharp);
        } else if (transition == 1) {
            // Released
            on_button(i, false, sharp);
        }
    }

    // Handle drum roll if active
    update_drum_roll();
}

// ---------------------------------------------------------------------------
// Parameter Application
// ---------------------------------------------------------------------------
void DrumEngine::apply_parameter(uint8_t offset, int16_t value) {
    if (offset >= 256) return;
    params_[offset] = value;

    switch (offset) {
        // ---- Kick (0-15) ----
        case 0: /* kick waveform - applied at trigger time */ break;
        case 1: /* kick freq start */ break;
        case 2: /* kick freq end */ break;
        case 3: /* kick decay */ break;
        case 4: /* kick filter freq */ break;
        case 5: /* kick filter res */ break;
        case 6: /* kick amplitude */ break;
        case 7: /* kick 808 freq (sharp alt) */ break;
        case 8: /* kick 808 decay */ break;
        case 9: /* kick 808 filter */ break;

        // ---- Snare (16-31) ----
        case 16: /* snare waveform */ break;
        case 17: /* snare freq */ break;
        case 18: /* snare noise level */ break;
        case 19: /* snare decay */ break;
        case 20: /* snare filter freq */ break;
        case 21: /* snare filter res */ break;
        case 22: /* snare amplitude */ break;
        case 23: /* snare alt noise */ break;
        case 24: /* snare alt decay */ break;
        case 25: /* snare alt filter */ break;

        // ---- Hi-hat (32-47) ----
        case 32: /* hat noise level */ break;
        case 33: /* hat decay closed */ break;
        case 34: /* hat decay open */ break;
        case 35: /* hat filter freq */ break;
        case 36: /* hat filter res */ break;
        case 37: /* hat amplitude */ break;

        // ---- Tom (48-63) ----
        case 48: /* tom waveform */ break;
        case 49: /* tom freq base */ break;
        case 50: /* tom decay */ break;
        case 51: /* tom filter freq */ break;
        case 52: /* tom filter res */ break;
        case 53: /* tom amplitude */ break;

        // ---- Strip config (64-79) ----
        case 64: strip_mode_ = (StripMode)value; break;
        case 65: /* roll speed min (ms) */ break;
        case 66: /* roll speed max (ms) */ break;

        // ---- Effects (80-95) ----
        case 80:
            // Delay send — adjust the shared chord delay mix for pool voices
            chord_delay_mix.gain(1, value / 100.0f);
            break;
        case 81:
            // Reverb send
            reverb_mixer.gain(1, value / 100.0f);
            break;
        case 82:
            // Waveshaper amount
            chord_waveshaper_mix.gain(0, 1.0f - value / 100.0f);
            chord_waveshaper_mix.gain(1, value / 100.0f);
            break;

        // ---- Pattern (96-111) ----
        case 96:  case 97:  case 98:  case 99:
        case 100: case 101: case 102: case 103:
        case 104: case 105: case 106: case 107:
        case 108: case 109: case 110: case 111:
            // Pattern bitmasks stored directly in params_ array
            break;

        // ---- Global drum params (112-127) ----
        case 112:
            // Overall volume — applied to the chord effects chain amplifier
            chords_amplifier.gain(value / 100.0f);
            break;
        case 113: /* pitch range */ break;
        case 114: /* sharp behavior */ break;
        case 115: led_hue_ = value; break;
        case 116: led_attenuation_ = value / 100.0f; break;

        default:
            break;
    }
}

// ---------------------------------------------------------------------------
// Trigger a drum hit
// ---------------------------------------------------------------------------
void DrumEngine::trigger_drum(DrumType type, uint8_t column, bool sharp) {
    int8_t vi = pool_.allocate(Mode::DRUM, LAYER_LIVE);
    if (vi < 0) return;

    uint8_t voice_idx = (uint8_t)vi;
    float freq = 0;

    // Configure the voice for the drum type
    switch (type) {
        case DrumType::KICK:
            configure_kick(voice_idx, column, sharp);
            freq = sharp ? (float)params_[7] : (float)params_[1];
            if (freq <= 0) freq = 200.0f;
            freq = get_pitched_freq(column, freq);
            break;

        case DrumType::SNARE:
            configure_snare(voice_idx, column, sharp);
            freq = (float)params_[17];
            if (freq <= 0) freq = 200.0f;
            freq = get_pitched_freq(column, freq);
            break;

        case DrumType::HIHAT:
            configure_hihat(voice_idx, column, sharp);
            freq = (float)params_[35];
            if (freq <= 0) freq = 8000.0f;
            // Hi-hats: pitch subtler, use the filter freq as the primary character
            freq = get_pitched_freq(column, freq);
            break;

        default:
            break;
    }

    // Trigger the voice using note_on (which triggers all envelopes)
    uint8_t midi_note = 36 + (uint8_t)type * 12 + column;  // GM-ish mapping
    pool_.note_on(voice_idx, freq, midi_note, 127);

    // Track active drum
    int8_t slot = find_active_slot();
    if (slot >= 0) {
        // Compute button_id from column and row for tracking
        uint8_t row = (uint8_t)type;  // HIHAT=0, SNARE=1, KICK=2
        uint8_t button_id = column * 3 + row + 1;
        active_drums_[slot].voice_index = vi;
        active_drums_[slot].button_id = button_id;
        active_drums_[slot].type = type;
        active_drums_[slot].active = true;
    }

    // MIDI output
    midi_output::queue_note_on(drum_port_, drum_channel_, midi_note, 127);
}

// ---------------------------------------------------------------------------
// Configure a pool voice as a kick drum
// ---------------------------------------------------------------------------
void DrumEngine::configure_kick(uint8_t vi, uint8_t column, bool alt) {
    if (vi >= POOL_VOICE_COUNT) return;

    float freq_start, freq_end, decay_ms, filter_freq, filter_res, amplitude;

    if (alt) {
        // 808-style kick: lower freq, longer decay, more sub-bass
        freq_start = params_[7] > 0 ? (float)params_[7] : 150.0f;
        freq_end   = params_[2] > 0 ? (float)params_[2] * 0.5f : 30.0f;
        decay_ms   = params_[8] > 0 ? (float)params_[8] : 500.0f;
        filter_freq = params_[9] > 0 ? (float)params_[9] : 150.0f;
        filter_res = params_[5] / 100.0f;
        amplitude  = params_[6] > 0 ? params_[6] / 100.0f : 1.0f;
    } else {
        // Standard kick
        freq_start = params_[1] > 0 ? (float)params_[1] : 200.0f;
        freq_end   = params_[2] > 0 ? (float)params_[2] : 50.0f;
        decay_ms   = params_[3] > 0 ? (float)params_[3] : 200.0f;
        filter_freq = params_[4] > 0 ? (float)params_[4] : 200.0f;
        filter_res = params_[5] / 100.0f;
        amplitude  = params_[6] > 0 ? params_[6] / 100.0f : 1.0f;
    }
    if (filter_res < 0.05f) filter_res = 0.7f;

    // Apply pitch offset for the column
    float pitch_mult = get_pitched_freq(column, 1.0f);  // ratio relative to base

    AudioNoInterrupts();

    // Osc[0]: sine wave for the body
    pool_osc1[vi].begin(drum_waveform_lut[params_[0] < 12 ? params_[0] : 0]);
    pool_osc1[vi].amplitude(amplitude);
    pool_osc1[vi].frequency(freq_start * pitch_mult);

    // Osc[1], Osc[2]: unused
    pool_osc2[vi].amplitude(0.0f);
    pool_osc3[vi].amplitude(0.0f);

    // Noise: off for kick
    pool_osc_mixer[vi].gain(0, 1.0f);  // osc1
    pool_osc_mixer[vi].gain(1, 0.0f);  // osc2
    pool_osc_mixer[vi].gain(2, 0.0f);  // osc3
    pool_osc_mixer[vi].gain(3, 0.0f);  // noise

    // Filter: lowpass
    pool_filter[vi].frequency(filter_freq);
    pool_filter[vi].resonance(filter_res);
    pool_filter[vi].octaveControl(2.0f);

    // Amp envelope: fast attack, medium decay, no sustain
    pool_amp_env[vi].attack(1);
    pool_amp_env[vi].hold(0);
    pool_amp_env[vi].decay((int)decay_ms);
    pool_amp_env[vi].sustain(0.0f);
    pool_amp_env[vi].release(50);
    pool_amp_env[vi].releaseNoteOn(0);

    // Filter envelope: creates the pitch sweep effect
    // Fast attack, fast decay — drives the filter and creates punch
    pool_filter_env[vi].attack(1);
    pool_filter_env[vi].hold(0);
    pool_filter_env[vi].decay((int)(decay_ms * 0.3f));
    pool_filter_env[vi].sustain(0.0f);
    pool_filter_env[vi].release(30);
    pool_filter_env[vi].releaseNoteOn(0);

    // Use freq_dc to create pitch envelope sweep:
    // Start high (positive amplitude), sweep to 0 via vib_dc_env
    // The DC component adds to the oscillator frequency via vibrato_mixer
    float sweep_range = (freq_start - freq_end) / freq_start;
    pool_freq_dc[vi].amplitude(sweep_range, 0);  // immediate
    pool_vibrato_mixer[vi].gain(0, 0.0f);  // LFO off
    pool_vibrato_mixer[vi].gain(1, 0.0f);  // DC vibrato off
    pool_vibrato_mixer[vi].gain(2, 1.0f);  // freq DC on

    // Vib DC envelope: fast sweep down (creates the pitch drop)
    pool_vib_dc_env[vi].attack(1);
    pool_vib_dc_env[vi].hold(0);
    pool_vib_dc_env[vi].decay((int)(decay_ms * 0.15f));
    pool_vib_dc_env[vi].sustain(0.0f);
    pool_vib_dc_env[vi].releaseNoteOn(0);

    // Disable vibrato LFO for drums
    pool_vib_lfo_env[vi].attack(0);
    pool_vib_lfo_env[vi].decay(0);
    pool_vib_lfo_env[vi].sustain(0.0f);
    pool_vib_lfo_env[vi].release(0);

    AudioInterrupts();
}

// ---------------------------------------------------------------------------
// Configure a pool voice as a snare drum
// ---------------------------------------------------------------------------
void DrumEngine::configure_snare(uint8_t vi, uint8_t column, bool alt) {
    if (vi >= POOL_VOICE_COUNT) return;

    float freq, noise_level, decay_ms, filter_freq, filter_res, amplitude;

    if (alt) {
        // Rimshot/clap: higher noise, shorter decay, higher filter
        freq        = params_[17] > 0 ? (float)params_[17] : 250.0f;
        noise_level = params_[23] > 0 ? params_[23] / 100.0f : 0.9f;
        decay_ms    = params_[24] > 0 ? (float)params_[24] : 80.0f;
        filter_freq = params_[25] > 0 ? (float)params_[25] : 4000.0f;
        filter_res  = params_[21] / 100.0f;
        amplitude   = params_[22] > 0 ? params_[22] / 100.0f : 0.8f;
    } else {
        // Standard snare
        freq        = params_[17] > 0 ? (float)params_[17] : 200.0f;
        noise_level = params_[18] > 0 ? params_[18] / 100.0f : 0.7f;
        decay_ms    = params_[19] > 0 ? (float)params_[19] : 150.0f;
        filter_freq = params_[20] > 0 ? (float)params_[20] : 2000.0f;
        filter_res  = params_[21] / 100.0f;
        amplitude   = params_[22] > 0 ? params_[22] / 100.0f : 0.8f;
    }
    if (filter_res < 0.05f) filter_res = 0.5f;

    float pitch_mult = get_pitched_freq(column, 1.0f);

    AudioNoInterrupts();

    // Osc[0]: triangle for the body
    int wf = params_[16];
    pool_osc1[vi].begin(drum_waveform_lut[(wf >= 0 && wf < 12) ? wf : 3]);
    pool_osc1[vi].amplitude(amplitude);
    pool_osc1[vi].frequency(freq * pitch_mult);

    // Osc[1], Osc[2]: unused
    pool_osc2[vi].amplitude(0.0f);
    pool_osc3[vi].amplitude(0.0f);

    // Noise: key component of snare
    pool_noise[vi].amplitude(noise_level);
    pool_osc_mixer[vi].gain(0, 1.0f);   // osc1 (body)
    pool_osc_mixer[vi].gain(1, 0.0f);   // osc2 off
    pool_osc_mixer[vi].gain(2, 0.0f);   // osc3 off
    pool_osc_mixer[vi].gain(3, noise_level);  // noise

    // Filter: bandpass — use lowpass output mixed with bandpass feel via resonance
    pool_filter[vi].frequency(filter_freq);
    pool_filter[vi].resonance(filter_res);
    pool_filter[vi].octaveControl(1.0f);

    // Amp envelope
    pool_amp_env[vi].attack(1);
    pool_amp_env[vi].hold(0);
    pool_amp_env[vi].decay((int)decay_ms);
    pool_amp_env[vi].sustain(0.0f);
    pool_amp_env[vi].release(80);
    pool_amp_env[vi].releaseNoteOn(0);

    // Filter envelope
    pool_filter_env[vi].attack(1);
    pool_filter_env[vi].hold(0);
    pool_filter_env[vi].decay((int)(decay_ms * 0.5f));
    pool_filter_env[vi].sustain(0.0f);
    pool_filter_env[vi].release(50);
    pool_filter_env[vi].releaseNoteOn(0);

    // No pitch sweep for snare
    pool_freq_dc[vi].amplitude(0.0f, 0);
    pool_vibrato_mixer[vi].gain(0, 0.0f);
    pool_vibrato_mixer[vi].gain(1, 0.0f);
    pool_vibrato_mixer[vi].gain(2, 0.0f);

    // Disable vibrato
    pool_vib_lfo_env[vi].attack(0);
    pool_vib_lfo_env[vi].decay(0);
    pool_vib_lfo_env[vi].sustain(0.0f);
    pool_vib_lfo_env[vi].release(0);
    pool_vib_dc_env[vi].attack(0);
    pool_vib_dc_env[vi].decay(0);
    pool_vib_dc_env[vi].sustain(0.0f);

    AudioInterrupts();
}

// ---------------------------------------------------------------------------
// Configure a pool voice as a hi-hat
// ---------------------------------------------------------------------------
void DrumEngine::configure_hihat(uint8_t vi, uint8_t column, bool open_hat) {
    if (vi >= POOL_VOICE_COUNT) return;

    float noise_level = params_[32] > 0 ? params_[32] / 100.0f : 1.0f;
    float decay_ms    = open_hat
                          ? (params_[34] > 0 ? (float)params_[34] : 300.0f)
                          : (params_[33] > 0 ? (float)params_[33] : 50.0f);
    float filter_freq = params_[35] > 0 ? (float)params_[35] : 8000.0f;
    float filter_res  = params_[36] / 100.0f;
    float amplitude   = params_[37] > 0 ? params_[37] / 100.0f : 0.8f;
    if (filter_res < 0.05f) filter_res = 0.3f;

    (void)column;  // Minimal pitch effect on hats

    AudioNoInterrupts();

    // All oscillators off — hi-hat is pure noise
    pool_osc1[vi].amplitude(0.0f);
    pool_osc2[vi].amplitude(0.0f);
    pool_osc3[vi].amplitude(0.0f);

    // Noise at full amplitude
    pool_noise[vi].amplitude(amplitude);
    pool_osc_mixer[vi].gain(0, 0.0f);   // osc1 off
    pool_osc_mixer[vi].gain(1, 0.0f);   // osc2 off
    pool_osc_mixer[vi].gain(2, 0.0f);   // osc3 off
    pool_osc_mixer[vi].gain(3, noise_level);  // noise

    // Filter: highpass — use the highpass output of StateVariable filter
    // The filter's highpass output is on output 2; the mixer after the filter
    // selects which output. For now we set a high cutoff to approximate highpass.
    pool_filter[vi].frequency(filter_freq);
    pool_filter[vi].resonance(filter_res);
    pool_filter[vi].octaveControl(0.0f);

    // Amp envelope: very short for closed, longer for open
    pool_amp_env[vi].attack(1);
    pool_amp_env[vi].hold(0);
    pool_amp_env[vi].decay((int)decay_ms);
    pool_amp_env[vi].sustain(0.0f);
    pool_amp_env[vi].release(30);
    pool_amp_env[vi].releaseNoteOn(0);

    // Filter envelope
    pool_filter_env[vi].attack(1);
    pool_filter_env[vi].hold(0);
    pool_filter_env[vi].decay((int)(decay_ms * 0.7f));
    pool_filter_env[vi].sustain(0.0f);
    pool_filter_env[vi].release(20);
    pool_filter_env[vi].releaseNoteOn(0);

    // No pitch modulation
    pool_freq_dc[vi].amplitude(0.0f, 0);
    pool_vibrato_mixer[vi].gain(0, 0.0f);
    pool_vibrato_mixer[vi].gain(1, 0.0f);
    pool_vibrato_mixer[vi].gain(2, 0.0f);

    // Disable vibrato
    pool_vib_lfo_env[vi].attack(0);
    pool_vib_lfo_env[vi].decay(0);
    pool_vib_lfo_env[vi].sustain(0.0f);
    pool_vib_lfo_env[vi].release(0);
    pool_vib_dc_env[vi].attack(0);
    pool_vib_dc_env[vi].decay(0);
    pool_vib_dc_env[vi].sustain(0.0f);

    AudioInterrupts();
}

// ---------------------------------------------------------------------------
// Configure a pool voice as a tom
// ---------------------------------------------------------------------------
void DrumEngine::configure_tom(uint8_t vi, uint8_t segment) {
    if (vi >= POOL_VOICE_COUNT) return;

    int wf = params_[48];
    float freq_base  = params_[49] > 0 ? (float)params_[49] : 150.0f;
    float decay_ms   = params_[50] > 0 ? (float)params_[50] : 180.0f;
    float filter_freq = params_[51] > 0 ? (float)params_[51] : 500.0f;
    float filter_res  = params_[52] / 100.0f;
    float amplitude   = params_[53] > 0 ? params_[53] / 100.0f : 0.9f;
    if (filter_res < 0.05f) filter_res = 0.6f;

    (void)segment;  // Frequency set via get_tom_freq, applied in note_on

    AudioNoInterrupts();

    // Osc[0]: sine or triangle for tom body
    pool_osc1[vi].begin(drum_waveform_lut[(wf >= 0 && wf < 12) ? wf : 0]);
    pool_osc1[vi].amplitude(amplitude);
    pool_osc1[vi].frequency(freq_base);

    // Osc[1], Osc[2]: off
    pool_osc2[vi].amplitude(0.0f);
    pool_osc3[vi].amplitude(0.0f);

    // Light noise for attack transient
    pool_noise[vi].amplitude(0.2f);
    pool_osc_mixer[vi].gain(0, 1.0f);
    pool_osc_mixer[vi].gain(1, 0.0f);
    pool_osc_mixer[vi].gain(2, 0.0f);
    pool_osc_mixer[vi].gain(3, 0.15f);

    // Filter
    pool_filter[vi].frequency(filter_freq);
    pool_filter[vi].resonance(filter_res);
    pool_filter[vi].octaveControl(1.5f);

    // Amp envelope: slightly longer than kick, shorter than snare
    pool_amp_env[vi].attack(1);
    pool_amp_env[vi].hold(0);
    pool_amp_env[vi].decay((int)decay_ms);
    pool_amp_env[vi].sustain(0.0f);
    pool_amp_env[vi].release(60);
    pool_amp_env[vi].releaseNoteOn(0);

    // Filter envelope
    pool_filter_env[vi].attack(1);
    pool_filter_env[vi].hold(0);
    pool_filter_env[vi].decay((int)(decay_ms * 0.4f));
    pool_filter_env[vi].sustain(0.0f);
    pool_filter_env[vi].release(40);
    pool_filter_env[vi].releaseNoteOn(0);

    // Slight pitch drop for tom character
    pool_freq_dc[vi].amplitude(0.15f, 0);
    pool_vibrato_mixer[vi].gain(0, 0.0f);
    pool_vibrato_mixer[vi].gain(1, 0.0f);
    pool_vibrato_mixer[vi].gain(2, 0.8f);

    pool_vib_dc_env[vi].attack(1);
    pool_vib_dc_env[vi].hold(0);
    pool_vib_dc_env[vi].decay((int)(decay_ms * 0.2f));
    pool_vib_dc_env[vi].sustain(0.0f);
    pool_vib_dc_env[vi].releaseNoteOn(0);

    pool_vib_lfo_env[vi].attack(0);
    pool_vib_lfo_env[vi].decay(0);
    pool_vib_lfo_env[vi].sustain(0.0f);
    pool_vib_lfo_env[vi].release(0);

    AudioInterrupts();
}

// ---------------------------------------------------------------------------
// Get pitched frequency for a column based on key/scale
// ---------------------------------------------------------------------------
float DrumEngine::get_pitched_freq(uint8_t column, float base_freq) {
    if (column >= 7) return base_freq;

    // The pitch range parameter controls how much pitch variation columns add
    float pitch_range = params_[113] > 0 ? params_[113] / 100.0f : 0.5f;

    // Get the semitone offset for this column
    int8_t semitone = column_semitone_offsets[column];

    // Add key signature offset
    semitone += key_offsets[key_signature_ < 12 ? key_signature_ : 0];

    // Center around column 3 (D) — so column 3 gets base_freq
    int8_t center_semitone = column_semitone_offsets[3] + key_offsets[key_signature_ < 12 ? key_signature_ : 0];
    int8_t delta = semitone - center_semitone;

    // Wrap to nearest octave
    while (delta > 6)  delta -= 12;
    while (delta < -6) delta += 12;

    // Apply pitch range scaling: delta is in semitones, scale by pitch_range
    float ratio = powf(2.0f, (delta * pitch_range) / 12.0f);

    return base_freq * ratio;
}

// ---------------------------------------------------------------------------
// Get tom frequency for a strip segment
// ---------------------------------------------------------------------------
float DrumEngine::get_tom_freq(uint8_t segment) {
    float freq_base = params_[49] > 0 ? (float)params_[49] : 150.0f;

    // 12 segments, tuned chromatically or to scale
    // Segment 0 = lowest, segment 11 = highest
    // Spread across ~1.5 octaves
    float semitones = (float)segment * 1.5f;
    float ratio = powf(2.0f, semitones / 12.0f);
    return freq_base * ratio;
}

// ---------------------------------------------------------------------------
// Release drum voice by button id
// ---------------------------------------------------------------------------
void DrumEngine::release_drum_by_button(uint8_t button_id) {
    for (uint8_t i = 0; i < MAX_ACTIVE_DRUMS; i++) {
        if (active_drums_[i].active && active_drums_[i].button_id == button_id) {
            // Drums are percussive — the envelope handles decay.
            // We don't call note_off because the envelope sustain is 0,
            // meaning it's already decaying. Just mark the slot free for reuse.
            active_drums_[i].active = false;
            break;
        }
    }
}

// ---------------------------------------------------------------------------
// Find free active drum tracking slot
// ---------------------------------------------------------------------------
int8_t DrumEngine::find_active_slot() {
    for (uint8_t i = 0; i < MAX_ACTIVE_DRUMS; i++) {
        if (!active_drums_[i].active) {
            return (int8_t)i;
        }
    }
    // If all slots full, reuse the oldest (slot 0)
    active_drums_[0].active = false;
    return 0;
}

// ---------------------------------------------------------------------------
// Release all active drum voices (for deactivate)
// ---------------------------------------------------------------------------
void DrumEngine::release_all_drums() {
    for (uint8_t i = 0; i < MAX_ACTIVE_DRUMS; i++) {
        if (active_drums_[i].active && active_drums_[i].voice_index >= 0) {
            pool_.note_off((uint8_t)active_drums_[i].voice_index);
            pool_.release((uint8_t)active_drums_[i].voice_index);
            active_drums_[i].active = false;
            active_drums_[i].voice_index = -1;
        }
    }
    strip_active_ = false;
}

// ---------------------------------------------------------------------------
// Handle drum roll retrigger (called from update())
// ---------------------------------------------------------------------------
void DrumEngine::update_drum_roll() {
    if (strip_mode_ != StripMode::DRUM_ROLL) return;
    if (!strip_active_) return;

    uint32_t now = micros();
    if ((now - last_roll_trigger_us_) >= roll_interval_us_) {
        last_roll_trigger_us_ = now;
        trigger_drum(last_hit_type_, last_hit_column_, last_hit_sharp_);
    }
}

// ===========================================================================
// FACTORY DEFAULT DRUM PRESETS (12 presets x 256 params)
// ===========================================================================
//
// Parameter layout (see DrumParams struct in header):
//   0-15:   Kick synthesis
//   16-31:  Snare synthesis
//   32-47:  Hi-hat synthesis
//   48-63:  Tom synthesis
//   64-79:  Strip configuration
//   80-95:  Effects
//   96-111: Pattern bitmasks (16 steps, bit 0=kick, 1=snare, 2=hat, 3-6=toms)
//   112-127: Global params
//   128-255: Reserved (0)
//
// Values: percentages as 0-100, frequencies in Hz, durations in ms.
//

const int16_t default_drum_presets[12][256] PROGMEM = {

    // ---- Preset 0: Classic Kit ----
    {
           0, 200,  50, 200, 200,  70,  90, 120, 500, 120,   0,   0,   0,   0,   0,   0,  // Kick 0-15
           3, 200,  70, 150,2000,  50,  80,  90,  80,4000,   0,   0,   0,   0,   0,   0,  // Snare 16-31
         100,  50, 300,8000,  30,  80,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Hi-hat 32-47
           0, 150, 180, 500,  60,  90,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Tom 48-63
           0,  30, 200,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Strip 64-79
          20,  30,  10,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Effects 80-95
           5,   4,   6,   4,   5,   4,   6,   4,   5,   4,   6,   4,   5,   4,   6,   4,  // Pattern 96-111
          80,  50,   0, 170,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Global 112-127
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Reserved 128-143
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0
    },

    // ---- Preset 1: 808 Kit ----
    {
           0, 150,  30, 400, 150,  80, 100, 100, 600, 100,   0,   0,   0,   0,   0,   0,  // Kick 0-15
           3, 250,  85, 100,3000,  40,  85,  95,  60,5000,   0,   0,   0,   0,   0,   0,  // Snare 16-31
         100,  40, 250,9000,  25,  85,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Hi-hat 32-47
           0, 120, 250, 400,  50,  90,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Tom 48-63
           0,  25, 180,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Strip 64-79
          15,  20,   5,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Effects 80-95
           5,   4,   2,   4,   5,   4,   6,   4,   1,   4,   2,   4,   5,   0,   6,   4,  // Pattern 96-111
          85,  60,   0, 180,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Global 112-127
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Reserved 128-143
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0
    },

    // ---- Preset 2: Lo-Fi Kit ----
    {
           0, 160,  45, 250, 180,  60,  65, 100, 400, 100,   0,   0,   0,   0,   0,   0,  // Kick 0-15
           3, 180,  80, 200,1500,  35,  60,  85, 120,2500,   0,   0,   0,   0,   0,   0,  // Snare 16-31
          80,  60, 350,6000,  20,  60,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Hi-hat 32-47
           3, 130, 200, 400,  50,  70,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Tom 48-63
           0,  40, 220,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Strip 64-79
          30,  50,  15,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Effects 80-95
           1,   0,   2,   0,   5,   0,   2,   0,   1,   0,   2,   4,   5,   0,   6,   0,  // Pattern 96-111
          70,  40,   0, 165,  10,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Global 112-127
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Reserved 128-143
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0
    },

    // ---- Preset 3: Jazz Kit ----
    {
           0, 180,  60, 180, 250,  50,  75, 110, 350, 150,   0,   0,   0,   0,   0,   0,  // Kick 0-15
           3, 190,  75, 180,1800,  40,  70,  80, 150,3000,   0,   0,   0,   0,   0,   0,  // Snare 16-31
          90,  80, 400,7000,  30,  70,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Hi-hat 32-47
           0, 140, 200, 450,  55,  85,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Tom 48-63
           0,  35, 200,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Strip 64-79
          25,  40,   8,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Effects 80-95
           5,   4,   0,   4,   6,   4,   0,   4,   5,   0,   4,   4,   6,   4,   0,   4,  // Pattern 96-111
          75,  45,   0, 175,   5,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Global 112-127
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Reserved 128-143
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0
    },

    // ---- Preset 4: Rock Kit ----
    {
           0, 220,  55, 160, 220,  75,  95, 130, 400, 130,   0,   0,   0,   0,   0,   0,  // Kick 0-15
           3, 220,  65, 120,2500,  55,  90,  85,  70,4500,   0,   0,   0,   0,   0,   0,  // Snare 16-31
         100,  35, 250,9000,  25,  85,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Hi-hat 32-47
           0, 160, 160, 500,  65,  90,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Tom 48-63
           0,  25, 180,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Strip 64-79
          20,  25,  15,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Effects 80-95
           5,   4,   6,   4,   5,   4,   6,   4,   5,   4,   6,   4,   5,   5,   6,   4,  // Pattern 96-111
          90,  50,   0, 172,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Global 112-127
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Reserved 128-143
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0
    },

    // ---- Preset 5: Electronic Kit ----
    {
           0, 180,  35, 300, 160,  85,  95, 110, 500, 100,   0,   0,   0,   0,   0,   0,  // Kick 0-15
           2, 240,  50, 100,3500,  45,  85,  70,  50,5000,   0,   0,   0,   0,   0,   0,  // Snare 16-31
         100,  30, 200,10000, 20,  80,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Hi-hat 32-47
           0, 140, 150, 600,  50,  85,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Tom 48-63
           1,  20, 150,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Strip 64-79
          10,  15,  20,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Effects 80-95
           5,   4,   4,   4,   7,   4,   4,   4,   5,   4,   4,   4,   7,   4,   4,   4,  // Pattern 96-111
          85,  55,   0, 185,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Global 112-127
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Reserved 128-143
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0
    },

    // ---- Preset 6: Minimal Kit ----
    {
           0, 190,  50, 150, 190,  65,  80, 110, 350, 120,   0,   0,   0,   0,   0,   0,  // Kick 0-15
           3, 210,  55, 100,2200,  50,  75,  80,  60,3500,   0,   0,   0,   0,   0,   0,  // Snare 16-31
          85,  40, 200,8500,  25,  70,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Hi-hat 32-47
           0, 155, 160, 480,  55,  80,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Tom 48-63
           0,  30, 190,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Strip 64-79
           5,  10,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Effects 80-95
           1,   0,   2,   0,   4,   0,   2,   0,   1,   0,   2,   0,   4,   0,   6,   0,  // Pattern 96-111
          75,  35,   0, 168,   5,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Global 112-127
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Reserved 128-143
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0
    },

    // ---- Preset 7: Trap Kit ----
    {
           0, 130,  25, 500, 120,  85, 100,  90, 700,  80,   0,   0,   0,   0,   0,   0,  // Kick 0-15
           3, 260,  90,  80,3500,  35,  90,  95,  50,5500,   0,   0,   0,   0,   0,   0,  // Snare 16-31
         100,  25, 350,9500,  20,  90,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Hi-hat 32-47
           0, 110, 280, 350,  60,  90,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Tom 48-63
           1,  15, 120,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Strip 64-79
          20,  25,  10,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Effects 80-95
           1,   0,   0,   4,   2,   4,   0,   4,   1,   4,   0,   0,   2,   4,   4,   4,  // Pattern 96-111
          90,  65,   0, 190,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Global 112-127
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Reserved 128-143
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0
    },

    // ---- Preset 8: Ambient Kit ----
    {
           0, 160,  40, 300, 170,  55,  60, 100, 450, 110,   0,   0,   0,   0,   0,   0,  // Kick 0-15
           3, 180,  80, 250,1400,  30,  55,  85, 180,2000,   0,   0,   0,   0,   0,   0,  // Snare 16-31
          70, 100, 500,6500,  15,  55,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Hi-hat 32-47
           3, 130, 250, 400,  65,  75,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Tom 48-63
           0,  40, 250,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Strip 64-79
          40,  70,   5,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Effects 80-95
           1,   0,   0,   0,   2,   0,   4,   0,   0,   0,   0,   4,   2,   0,   0,   0,  // Pattern 96-111
          65,  40,   0, 160,  15,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Global 112-127
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Reserved 128-143
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0
    },

    // ---- Preset 9: Funk Kit ----
    {
           0, 210,  55, 140, 210,  70,  85, 120, 300, 130,   0,   0,   0,   0,   0,   0,  // Kick 0-15
           3, 230,  60, 110,2400,  50,  85,  80,  70,4000,   0,   0,   0,   0,   0,   0,  // Snare 16-31
          95,  35, 220,8500,  30,  80,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Hi-hat 32-47
           0, 145, 170, 500,  60,  85,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Tom 48-63
           0,  25, 170,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Strip 64-79
          20,  25,  12,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Effects 80-95
           5,   0,   4,   4,   6,   4,   1,   4,   5,   4,   0,   4,   6,   4,   4,   1,  // Pattern 96-111
          85,  50,   0, 178,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Global 112-127
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Reserved 128-143
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0
    },

    // ---- Preset 10: Industrial Kit ----
    {
           1, 250,  40, 180, 250,  90, 100, 140, 350, 160,   0,   0,   0,   0,   0,   0,  // Kick 0-15
           2, 280,  90, 100,3500,  60,  95,  95,  60,6000,   0,   0,   0,   0,   0,   0,  // Snare 16-31
         100,  30, 200,10000, 35,  90,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Hi-hat 32-47
           1, 170, 140, 600,  70,  95,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Tom 48-63
           0,  20, 150,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Strip 64-79
          15,  20,  60,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Effects 80-95
           5,   0,   2,   0,   5,   4,   2,   0,   5,   0,   6,   4,   5,   0,   2,   1,  // Pattern 96-111
          95,  55,   0, 195,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Global 112-127
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Reserved 128-143
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0
    },

    // ---- Preset 11: Percussion Kit ----
    {
           0, 170,  50, 220, 200,  60,  80, 110, 380, 130,   0,   0,   0,   0,   0,   0,  // Kick 0-15
           3, 200,  40, 200,1600,  45,  75,  60, 150,2500,   0,   0,   0,   0,   0,   0,  // Snare 16-31
          75,  45, 280,7000,  20,  65,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Hi-hat 32-47
           3, 160, 220, 500,  60,  95,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Tom 48-63
           0,  35, 200,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Strip 64-79
          25,  35,   5,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Effects 80-95
           5,   0,   0,   8,   2,   0,  16,   4,   0,   0,   8,   0,   6,   0,  16,   4,  // Pattern 96-111
          80,  70,   0, 155,   5,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Global 112-127
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  // Reserved 128-143
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
           0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0
    }
};
