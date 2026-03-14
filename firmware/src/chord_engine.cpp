#include "chord_engine.h"
#include "audio_graph.h"
#include "music_theory.h"
#include "sysex_handler_new.h"
#include <Audio.h>

// Global pointer for static IntervalTimer callbacks
ChordEngine* g_chord_engine_instance = nullptr;

// Bridge function for sysex_handler
void chord_engine_apply_parameter(int address, int value) {
    if (g_chord_engine_instance) {
        g_chord_engine_instance->apply_parameter(address, value);
    }
}

ChordEngine::ChordEngine(VoicePool& pool, InputHandler& input, PresetManager& preset)
    : pool_(pool), input_(input), preset_(preset) {
    g_chord_engine_instance = this;
    current_chord_ = &major_chord;
    midi_base_note_transposed_ = MIDI_BASE_NOTE;
    long_timer_period_ = (uint32_t)(shuffle_ * (60.0f * 1000 * 1000) / (2 * rythm_bpm_));
    short_timer_period_ = (uint32_t)(2.0f * (60.0f * 1000 * 1000) / (2 * rythm_bpm_) - long_timer_period_);

    for (uint8_t i = 0; i < POOL_VOICE_COUNT; i++) {
        pending_notes_[i].pending = false;
    }
}

void ChordEngine::allocate_chord_voices() {
    for (int i = 0; i < 4; i++) {
        if (chord_voice_indices_[i] < 0) {
            chord_voice_indices_[i] = pool_.allocate(Mode::SYNTH, LAYER_LIVE);
            if (chord_voice_indices_[i] >= 0) {
                pool_.configure_voice(chord_voice_indices_[i], preset_.get_current_params());
                // Apply per-voice mixer gain (original cases 131-134)
                uint8_t vi = chord_voice_indices_[i];
                pool_sub_mix[vi / 4].gain(vi % 4, voice_gains_[i]);
            }
        }
    }
}

void ChordEngine::activate() {
    allocate_chord_voices();
    setup_pots();
    // Recalculate notes
    for (int i = 0; i < 12; i++) {
        current_harp_notes_[i] = calculate_note_harp(i, slash_chord_, sharp_active_,
            harp_shuffling_selection_, key_signature_selection_, chord_frame_shift_,
            fundamental_, slash_value_, note_slash_level_, flat_button_modifier_,
            current_chord_, chromatic_harp_mode_);
    }
}

void ChordEngine::deactivate() {
    stop_chord_notes();
    // Don't release voices immediately — let them decay naturally
    for (int i = 0; i < 4; i++) {
        if (chord_voice_indices_[i] >= 0) {
            pool_.note_off(chord_voice_indices_[i]);
            pool_.release(chord_voice_indices_[i]);
            chord_voice_indices_[i] = -1;
        }
    }
    if (rythm_timer_running_) {
        rythm_timer_.end();
        rythm_timer_running_ = false;
    }
}

void ChordEngine::on_button(uint8_t id, bool pressed, bool sharp) {
    // Handled in handle_chords_button via update()
    (void)id; (void)pressed; (void)sharp;
}

void ChordEngine::on_strip(uint8_t segment, bool pressed) {
    // Handled in process_harp()
    (void)segment; (void)pressed;
}

void ChordEngine::on_strip_position(uint8_t position) {
    // Could be used for vibrato depth control in future
    (void)position;
}

void ChordEngine::on_pot(uint8_t pot_id, int16_t value) {
    (void)pot_id; (void)value;
}

void ChordEngine::on_rhythm_tick(uint8_t step) {
    (void)step;
    rythm_tick_function();
}

void ChordEngine::apply_preset(const int16_t* params) {
    if (!params) return;
    for (int i = 1; i < PARAMETER_SIZE; i++) {
        apply_parameter(i, params[i]);
    }
}

void ChordEngine::setup_pots() {
    // Configure potentiometers for synth mode
    const int16_t* p = preset_.get_current_params();
    input_.get_chord_pot().setup(
        2, 100,  // chord volume, range 100%
        p[10], p[11],  // alternate address and range
        preset_.get_current_params(),
        p[4],  // alternate initial value
        apply_audio_parameter,
        4  // alternate storage address
    );
    input_.get_harp_pot().setup(
        3, 100,
        p[12], p[13],
        preset_.get_current_params(),
        p[5],
        apply_audio_parameter,
        5
    );
    input_.get_mod_pot().setup(
        p[14], p[15],
        p[16], p[17],
        preset_.get_current_params(),
        p[6],
        apply_audio_parameter,
        6
    );
}

void ChordEngine::update() {
    // Fire any pending notes (polling-based chord triggering)
    fire_pending_notes();

    // Handle rhythm mode note-off timing
    if (rythm_mode_) {
        handle_rhythm_mode_noteoff();
    }

    // Handle continuous mode logic
    if (!continuous_chord_ && !rythm_mode_) {
        handle_continuous_mode();
    }

    // Handle chord button transitions
    handle_chords_button();

    // Handle chord logic
    if (current_line_ >= 0) {
        fundamental_ = current_line_;
        detect_slash();
        bool button_maj = input_.get_button_value(1 + current_line_ * 3);
        bool button_min = input_.get_button_value(2 + current_line_ * 3);
        bool button_seventh = input_.get_button_value(3 + current_line_ * 3);
        handle_chord_type(button_maj, button_min, button_seventh);
        update_chord_notes();
        update_harp_notes();
        trigger_chord_notes();
    }

    // Handle harp
    process_harp();
}

void ChordEngine::fire_pending_notes() {
    uint32_t now = micros();
    for (uint8_t i = 0; i < 4; i++) {
        if (pending_notes_[i].pending && now >= pending_notes_[i].trigger_time_us) {
            pending_notes_[i].pending = false;
            uint8_t vi = pending_notes_[i].voice_index;

            if (vi < POOL_VOICE_COUNT) {
                set_chord_voice_frequency(i, current_applied_chord_notes_[i]);

                // Trigger envelopes on pool voice
                pool_vib_lfo_env[vi].noteOn();
                pool_vib_dc_env[vi].noteOn();
                pool_amp_env[vi].noteOn();
                pool_filter_env[vi].noteOn();

                // Queue MIDI
                if (chord_started_notes_[i] != 0) {
                    midi_output::queue_note_off(chord_port_, chord_channel_, chord_started_notes_[i], chord_release_velocity_);
                    chord_started_notes_[i] = 0;
                }
                midi_output::queue_note_on(chord_port_, chord_channel_,
                    midi_base_note_transposed_ + current_applied_chord_notes_[i], chord_attack_velocity_);
                chord_started_notes_[i] = midi_base_note_transposed_ + current_applied_chord_notes_[i];
            }
        }
    }
}

void ChordEngine::set_chord_voice_frequency(uint8_t i, uint16_t current_note) {
    if (i >= 4 || chord_voice_indices_[i] < 0) return;
    uint8_t vi = chord_voice_indices_[i];

    float note_freq = note_to_freq(current_note, chord_octave_change_, transpose_semitones_);

    if (glide_length_ > 0) {
        int note_level = 12 * chord_octave_change_ - 3 * 12 + current_note + transpose_semitones_;
        int base_octave = chord_octave_change_ - 2 + (chord_shuffling_array[chord_shuffling_selection_][i]) / 10;
        int middle_note = base_octave * 12 + transpose_semitones_;
        int note_delta = note_level - middle_note;
        float middle_freq = C_FREQUENCY * powf(2, middle_note / 12.0f);

        AudioNoInterrupts();
        chords_vibrato_lfo.frequency(chord_vibrato_base_freq_ + chord_vibrato_keytrack_ * current_chord_notes_[0]);
        chords_tremolo_lfo.frequency(chord_tremolo_base_freq_ + chord_tremolo_keytrack_ * current_chord_notes_[0]);
        pool_filter[vi].frequency(note_freq * chord_filter_keytrack_ + chord_filter_base_freq_);
        pool_osc1[vi].frequency(osc_1_freq_multiplier_ * middle_freq);
        pool_osc2[vi].frequency(osc_2_freq_multiplier_ * middle_freq);
        pool_osc3[vi].frequency(osc_3_freq_multiplier_ * middle_freq);
        pool_freq_dc[vi].amplitude(note_delta / 24.0f, glide_length_);
        AudioInterrupts();
    } else {
        AudioNoInterrupts();
        chords_vibrato_lfo.frequency(chord_vibrato_base_freq_ + chord_vibrato_keytrack_ * current_chord_notes_[0]);
        chords_tremolo_lfo.frequency(chord_tremolo_base_freq_ + chord_tremolo_keytrack_ * current_chord_notes_[0]);
        pool_filter[vi].frequency(note_freq * chord_filter_keytrack_ + chord_filter_base_freq_);
        pool_osc1[vi].frequency(osc_1_freq_multiplier_ * note_freq);
        pool_osc2[vi].frequency(osc_2_freq_multiplier_ * note_freq);
        pool_osc3[vi].frequency(osc_3_freq_multiplier_ * note_freq);
        pool_freq_dc[vi].amplitude(0, 0);
        AudioInterrupts();
    }

    // If note changed while sustaining, send MIDI pitch update
    if (chord_started_notes_[i] != 0 && chord_started_notes_[i] != midi_base_note_transposed_ + current_note) {
        midi_output::queue_note_off(chord_port_, chord_channel_, chord_started_notes_[i], chord_release_velocity_);
        chord_started_notes_[i] = 0;
        midi_output::queue_note_on(chord_port_, chord_channel_, midi_base_note_transposed_ + current_note, chord_attack_velocity_);
        chord_started_notes_[i] = midi_base_note_transposed_ + current_note;
    }
}

void ChordEngine::set_harp_voice_frequency(uint8_t i, uint16_t current_note) {
    float note_freq = harp_note_to_freq(current_note, harp_octave_change_, transpose_semitones_);
    float transient_freq = harp_transient_freq(current_note, transpose_semitones_, transient_note_level_);
    AudioNoInterrupts();
    string_waveform_array[i]->frequency(note_freq);
    string_transient_waveform_array[i]->frequency(transient_freq);
    string_filter_array[i]->frequency(string_filter_base_freq_ + note_freq * string_filter_keytrack_);
    AudioInterrupts();
}

void ChordEngine::handle_chords_button() {
    int sharp_transition = input_.get_button_transition(0);
    if (sharp_transition > 1 && current_line_ != -1) {
        button_pushed_ = true;
    }
    sharp_active_ = input_.get_button_value(0);

    for (int i = 1; i < 22; i++) {
        int value = input_.get_button_transition(i);
        if (value > 1 && !inhibit_button_) {
            button_pushed_ = true;
            if (current_line_ == -1) {
                current_line_ = (i - 1) / 3;
                if (!continuous_chord_) {
                    trigger_chord_ = true;
                }
            }
        }
    }
}

void ChordEngine::process_harp() {
    for (int i = 0; i < 12; i++) {
        int value = input_.get_harp_transition(i);
        if (value == 2) {
            set_harp_voice_frequency(i, current_harp_notes_[i]);
            AudioNoInterrupts();
            envelope_string_vibrato_lfo.noteOn();
            envelope_string_vibrato_dc.noteOn();
            string_enveloppe_filter_array[i]->noteOn();
            string_enveloppe_array[i]->noteOn();
            string_transient_envelope_array[i]->noteOn();
            AudioInterrupts();
            if (harp_started_notes_[i] != 0) {
                midi_output::queue_note_off(harp_port_, harp_channel_, harp_started_notes_[i], harp_release_velocity_);
            }
            midi_output::queue_note_on(harp_port_, harp_channel_,
                midi_base_note_transposed_ + current_harp_notes_[i], harp_attack_velocity_);
            harp_started_notes_[i] = midi_base_note_transposed_ + current_harp_notes_[i];
        } else if (value == 1) {
            AudioNoInterrupts();
            string_enveloppe_array[i]->noteOff();
            string_transient_envelope_array[i]->noteOff();
            string_enveloppe_filter_array[i]->noteOff();
            AudioInterrupts();
            if (harp_started_notes_[i] != 0) {
                midi_output::queue_note_off(harp_port_, harp_channel_, harp_started_notes_[i], harp_release_velocity_);
                harp_started_notes_[i] = 0;
            }
        }
    }
}

void ChordEngine::handle_chord_type(bool button_maj, bool button_min, bool button_seventh) {
    if (!(button_maj || button_min || button_seventh)) {
        current_line_ = -1;
        return;
    }
    if (button_maj && !button_min && !button_seventh) {
        current_chord_ = barry_harris_mode_ ? &maj_sixth_chord : &major_chord;
    } else if (!button_maj && button_min && !button_seventh) {
        current_chord_ = barry_harris_mode_ ? &min_sixth_chord : &minor_chord;
    } else if (!button_maj && !button_min && button_seventh) {
        current_chord_ = &seventh_chord;
    } else if (button_maj && !button_min && button_seventh) {
        current_chord_ = &maj_seventh_chord;
    } else if (!button_maj && button_min && button_seventh) {
        current_chord_ = &min_seventh_chord;
    } else if (button_maj && button_min && !button_seventh) {
        current_chord_ = barry_harris_mode_ ? &full_dim_chord : &dim_chord;
    } else if (button_maj && button_min && button_seventh) {
        current_chord_ = &aug_chord;
    }
}

void ChordEngine::detect_slash() {
    slash_chord_ = false;
    for (int i = 1; i < 22; i++) {
        if (input_.get_button_value(i)) {
            int slash_line = (i - 1) / 3;
            if (slash_line != current_line_) {
                slash_chord_ = true;
                slash_value_ = slash_line;
            }
        }
    }
}

void ChordEngine::update_chord_notes() {
    if (button_pushed_) {
        for (int i = 0; i < 7; i++) {
            current_chord_notes_[i] = calculate_note_chord(i, slash_chord_, sharp_active_,
                chord_shuffling_selection_, key_signature_selection_, chord_frame_shift_,
                fundamental_, slash_value_, note_slash_level_, flat_button_modifier_,
                current_chord_);
        }
        if (!rythm_mode_ && !trigger_chord_ && !retrigger_chord_) {
            for (int i = 0; i < 4; i++) {
                set_chord_voice_frequency(i, current_chord_notes_[i]);
            }
        } else {
            for (int i = 0; i < 7; i++) {
                current_applied_chord_notes_[i] = current_chord_notes_[i];
            }
        }
    }
}

void ChordEngine::update_harp_notes() {
    if (button_pushed_) {
        for (int i = 0; i < 12; i++) {
            current_harp_notes_[i] = calculate_note_harp(i, slash_chord_, sharp_active_,
                harp_shuffling_selection_, key_signature_selection_, chord_frame_shift_,
                fundamental_, slash_value_, note_slash_level_, flat_button_modifier_,
                current_chord_, chromatic_harp_mode_);
            if (change_held_strings_ && harp_started_notes_[i] != 0) {
                midi_output::queue_note_off(harp_port_, harp_channel_, harp_started_notes_[i], harp_release_velocity_);
                midi_output::queue_note_on(harp_port_, harp_channel_,
                    midi_base_note_transposed_ + current_harp_notes_[i], harp_attack_velocity_);
                harp_started_notes_[i] = midi_base_note_transposed_ + current_harp_notes_[i];
                if (string_enveloppe_array[i]->isSustain()) {
                    set_harp_voice_frequency(i, current_harp_notes_[i]);
                }
            }
        }
    }
}

void ChordEngine::stop_chord_notes() {
    AudioNoInterrupts();
    for (int i = 0; i < 4; i++) {
        if (chord_voice_indices_[i] >= 0) {
            uint8_t vi = chord_voice_indices_[i];
            if (pool_amp_env[vi].isSustain()) {
                pool_vib_lfo_env[vi].noteOff();
                pool_vib_dc_env[vi].noteOff();
                pool_amp_env[vi].noteOff();
                pool_filter_env[vi].noteOff();
                if (chord_started_notes_[i] != 0) {
                    midi_output::queue_note_off(chord_port_, chord_channel_, chord_started_notes_[i], chord_release_velocity_);
                    chord_started_notes_[i] = 0;
                }
            }
        }
    }
    AudioInterrupts();
}

void ChordEngine::trigger_chord_notes() {
    if ((trigger_chord_ || (button_pushed_ && retrigger_chord_)) && !rythm_mode_) {
        allocate_chord_voices();

        // Schedule notes with stagger delays using polling
        uint32_t now = micros();
        uint32_t base_delay = 10 + chord_retrigger_release_ * 1000;
        for (int i = 0; i < 4; i++) {
            if (chord_voice_indices_[i] >= 0) {
                current_applied_chord_notes_[i] = current_chord_notes_[i];
                pending_notes_[i].trigger_time_us = now + base_delay + inter_string_delay_ * i + random(random_delay_);
                pending_notes_[i].voice_index = chord_voice_indices_[i];
                pending_notes_[i].note = current_applied_chord_notes_[i];
                pending_notes_[i].pending = true;
            }
        }
        trigger_chord_ = false;
    }
    button_pushed_ = false;
}

void ChordEngine::handle_continuous_mode() {
    bool one_button_active = false;
    int line_accumulator[3] = {0, 0, 0};
    for (int i = 1; i < 22; i++) {
        bool active = input_.get_button_value(i);
        one_button_active |= active;
        if (active) {
            line_accumulator[i % 3]++;
        }
    }
    if (line_accumulator[0] > 2 || line_accumulator[1] > 2 || line_accumulator[2] > 2) {
        current_line_ = -1;
        inhibit_button_ = true;
    }
    if (!one_button_active) {
        inhibit_button_ = false;
        stop_chord_notes();
    }
}

void ChordEngine::handle_rhythm_mode_noteoff() {
    for (int i = 0; i < 4; i++) {
        if (chord_voice_indices_[i] >= 0) {
            uint8_t vi = chord_voice_indices_[i];
            if (note_off_timing_[i] > note_pushed_duration_ && pool_amp_env[vi].isSustain()) {
                pool_vib_lfo_env[vi].noteOff();
                pool_vib_dc_env[vi].noteOff();
                pool_amp_env[vi].noteOff();
                pool_filter_env[vi].noteOff();
                if (chord_started_notes_[i] != 0) {
                    midi_output::queue_note_off(chord_port_, chord_channel_, chord_started_notes_[i], chord_release_velocity_);
                    chord_started_notes_[i] = 0;
                }
            }
        }
    }
}

void ChordEngine::handle_hold_button() {
    uint8_t hold_transition = input_.get_rhythm_transition();
    if (hold_transition == 2) {
        if (!rythm_mode_) {
            continuous_chord_ = !continuous_chord_;
            analogWrite(RYTHM_LED_PIN, 255 * continuous_chord_);
            if (current_line_ == -1) {
                trigger_chord_ = true;
            }
        } else {
            if (since_last_button_push_ > 100 && since_last_button_push_ < 2000) {
                rythm_bpm_ = (rythm_bpm_ * 5.0f + 60.0f * 1000 / since_last_button_push_) / 6.0f;
                recalculate_timer();
                rythm_timer_.update(current_long_period_ ? long_timer_period_ : short_timer_period_);
            }
        }
        since_last_button_push_ = 0;
    } else if (hold_transition == 1 && since_last_button_push_ > 800) {
        rythm_mode_ = !rythm_mode_;
        continuous_chord_ = false;
        analogWrite(RYTHM_LED_PIN, 255 * continuous_chord_);
        if (rythm_mode_) {
            rythm_current_step_ = 0;
            rythm_timer_.priority(254);
            rythm_timer_.begin(rythm_tick_static, short_timer_period_);
            rythm_timer_running_ = true;
            rythm_timer_.update(long_timer_period_);
            current_long_period_ = true;
        } else {
            rythm_timer_.end();
            rythm_timer_running_ = false;
        }
    }
}

void ChordEngine::recalculate_timer() {
    long_timer_period_ = (uint32_t)(shuffle_ * (60.0f * 1000 * 1000) / (2 * rythm_bpm_));
    short_timer_period_ = (uint32_t)(2.0f * (60.0f * 1000 * 1000) / (2 * rythm_bpm_) - long_timer_period_);
}

void ChordEngine::rythm_tick_static() {
    if (g_chord_engine_instance) {
        g_chord_engine_instance->rythm_tick_function();
    }
}

void ChordEngine::led_off_static() {
    if (g_chord_engine_instance) {
        g_chord_engine_instance->led_timer_.end();
        analogWrite(RYTHM_LED_PIN, 0);
    }
}

void ChordEngine::rythm_tick_function() {
    allocate_chord_voices();

    if (rythm_current_step_ % rythm_limit_change_to_every_ == 0) {
        for (int i = 0; i < 7; i++) {
            rythm_freeze_current_chord_notes_[i] = current_applied_chord_notes_[i];
        }
    }

    // LED pattern
    uint8_t active_modulus = 1;
    uint8_t possible_pattern[2] = {3, 2};
    for (uint8_t p = 0; p < 2; p++) {
        if (rythm_loop_length_ % possible_pattern[p] == 0) {
            active_modulus = possible_pattern[p];
            break;
        }
    }
    analogWrite(RYTHM_LED_PIN, (220 * (rythm_current_step_ % rythm_limit_change_to_every_ == 0) + 15) * (rythm_current_step_ % active_modulus == 0));
    led_timer_.priority(255);
    led_timer_.begin(led_off_static, 200000);

    if (current_long_period_) {
        rythm_timer_.update(short_timer_period_);
        current_long_period_ = false;
    } else {
        rythm_timer_.update(long_timer_period_);
        current_long_period_ = true;
    }

    uint8_t result = rythm_pattern_[rythm_current_step_];
    for (int b = 6; b >= 0; b--) {
        if (result & (1 << b)) {
            int current_voice = (b < 4) ? b : b - 3;
            if (chord_voice_indices_[current_voice] >= 0) {
                uint8_t vi = chord_voice_indices_[current_voice];
                set_chord_voice_frequency(current_voice, rythm_freeze_current_chord_notes_[b]);

                // Play note with timed release
                pool_vib_lfo_env[vi].noteOn();
                pool_vib_dc_env[vi].noteOn();
                pool_amp_env[vi].noteOn();
                pool_filter_env[vi].noteOn();
                note_off_timing_[current_voice] = 0;

                if (chord_started_notes_[current_voice] != 0) {
                    midi_output::queue_note_off(chord_port_, chord_channel_, chord_started_notes_[current_voice], chord_release_velocity_);
                    chord_started_notes_[current_voice] = 0;
                }
                midi_output::queue_note_on(chord_port_, chord_channel_,
                    midi_base_note_transposed_ + rythm_freeze_current_chord_notes_[b], chord_attack_velocity_);
                chord_started_notes_[current_voice] = midi_base_note_transposed_ + rythm_freeze_current_chord_notes_[b];
            }
        }
    }
    rythm_current_step_ = (rythm_current_step_ + 1) % rythm_loop_length_;
}

void ChordEngine::process_midi_input() {
    // MIDI clock sync (called from main when MIDI message received)
    byte type = usbMIDI.getType();

    if (type == usbMIDI.Start && rythm_mode_) {
        rythm_current_step_ = 0;
        midi_clock_current_step_ = 0;
        rythm_tick_function();
        rythm_timer_.end();
    }
    if (type == usbMIDI.Stop && rythm_mode_) {
        rythm_timer_.begin(rythm_tick_static, short_timer_period_);
    }
    if (type == usbMIDI.Clock && rythm_mode_) {
        rythm_bpm_ = (rythm_bpm_ * 10 + (1000.0f * 1000 * 60 / last_midi_clock_in_) / 24) / 11.0f;
        last_midi_clock_in_ = 0;
        midi_clock_current_step_ += 1;
        recalculate_timer();
        if (midi_clock_current_step_ == 24) {
            rythm_timer_.begin(rythm_tick_static, short_timer_period_);
            rythm_tick_function();
            midi_clock_current_step_ = 0;
        }
        if (midi_clock_current_step_ > 18) {
            rythm_timer_.end();
        }
    }
}

// ---- Parameter Application ----
void ChordEngine::apply_parameter(int address, int value) {
    const int16_t* p = preset_.get_current_params();

    switch (address) {
        case 20: bank_led_hue_ = value; break;
        case 32: led_attenuation_ = value / 100.0f; break;
        case 21: retrigger_chord_ = value; break;
        case 22: change_held_strings_ = value; break;
        case 23: note_slash_level_ = value; break;
        case 30:
            transpose_semitones_ = value;
            midi_base_note_transposed_ = MIDI_BASE_NOTE + transpose_semitones_;
            break;
        case 31: flat_button_modifier_ = value; break;
        case 33: barry_harris_mode_ = value; break;
        case 34: chord_frame_shift_ = value; break;
        case 35: key_signature_selection_ = value; break;
        case 106: chord_channel_ = max(value, 1); break;
        case 107: harp_channel_ = max(value, 1); break;
        case 108: harp_port_ = 1 - value; break;
        case 29:
            pan_ = value / 100.0f;
            // Recalculate stereo gains
            apply_parameter(85, p[85]);
            apply_parameter(184, p[184]);
            break;
        case 2:
            harp_attack_velocity_ = value / 100.0f * 127;
            break;
        case 3:
            chord_attack_velocity_ = value / 100.0f * 127;
            break;
        case 98: chromatic_harp_mode_ = value; break;
        case 99:
            harp_octave_change_ = value;
            for (int i = 0; i < 12; i++) {
                current_harp_notes_[i] = calculate_note_harp(i, slash_chord_, sharp_active_,
                    harp_shuffling_selection_, key_signature_selection_, chord_frame_shift_,
                    fundamental_, slash_value_, note_slash_level_, flat_button_modifier_,
                    current_chord_, chromatic_harp_mode_);
            }
            break;
        case 40:
            harp_shuffling_selection_ = value;
            for (int i = 0; i < 12; i++) {
                current_harp_notes_[i] = calculate_note_harp(i, slash_chord_, sharp_active_,
                    harp_shuffling_selection_, key_signature_selection_, chord_frame_shift_,
                    fundamental_, slash_value_, note_slash_level_, flat_button_modifier_,
                    current_chord_, chromatic_harp_mode_);
            }
            break;

        // ---- Harp synthesis params ----
        case 41: for (int i = 0; i < 12; i++) string_waveform_array[i]->amplitude(value / 100.0f); break;
        case 42: for (int i = 0; i < 12; i++) string_waveform_array[i]->begin(waveform_array[value]); break;
        case 43: for (int i = 0; i < 12; i++) string_enveloppe_array[i]->attack(value); break;
        case 44: for (int i = 0; i < 12; i++) string_enveloppe_array[i]->hold(value); break;
        case 45: for (int i = 0; i < 12; i++) string_enveloppe_array[i]->decay(value); break;
        case 46: for (int i = 0; i < 12; i++) string_enveloppe_array[i]->sustain(value / 100.0f); break;
        case 47: for (int i = 0; i < 12; i++) string_enveloppe_array[i]->release(value); break;
        case 48: for (int i = 0; i < 12; i++) string_enveloppe_array[i]->releaseNoteOn(value); break;
        case 49: string_filter_base_freq_ = value; break;
        case 50: string_filter_keytrack_ = value / 100.0f; break;
        case 51: for (int i = 0; i < 12; i++) string_filter_array[i]->resonance(value / 100.0f); break;
        case 52: for (int i = 0; i < 12; i++) string_enveloppe_filter_array[i]->attack(value); break;
        case 53: for (int i = 0; i < 12; i++) string_enveloppe_filter_array[i]->hold(value); break;
        case 54: for (int i = 0; i < 12; i++) string_enveloppe_filter_array[i]->decay(value); break;
        case 55: for (int i = 0; i < 12; i++) string_enveloppe_filter_array[i]->sustain(value / 100.0f); break;
        case 56: for (int i = 0; i < 12; i++) string_enveloppe_filter_array[i]->release(value); break;
        case 57: for (int i = 0; i < 12; i++) string_enveloppe_filter_array[i]->releaseNoteOn(value); break;
        case 58: for (int i = 0; i < 12; i++) string_filter_array[i]->octaveControl(value / 100.0f); break;

        // ---- Harp transients ----
        case 100: for (int i = 0; i < 12; i++) string_transient_waveform_array[i]->begin(waveform_array[value]); break;
        case 101: for (int i = 0; i < 12; i++) string_transient_waveform_array[i]->amplitude(value / 100.0f); break;
        case 102: for (int i = 0; i < 12; i++) string_transient_envelope_array[i]->attack(value); break;
        case 103: for (int i = 0; i < 12; i++) string_transient_envelope_array[i]->hold(value); break;
        case 104: for (int i = 0; i < 12; i++) { string_transient_envelope_array[i]->decay(value); string_transient_envelope_array[i]->release(value); } break;
        case 105: transient_note_level_ = value; break;

        // ---- Harp effects ----
        case 59: string_tremolo_lfo.begin(waveform_array[value]); break;
        case 60: string_tremolo_lfo.frequency(value / 100.0f); break;
        case 61: string_tremolo_lfo.amplitude(0.01f + value / 100.0f); string_tremolo_lfo.offset(1 - value / 100.0f); break;
        case 62: string_vibrato_lfo.begin(waveform_array[value]); break;
        case 63: string_vibrato_lfo.frequency(value / 100.0f); break;
        case 64: string_vibrato_lfo.amplitude(0.01f + value / 100.0f); break;
        case 65: envelope_string_vibrato_lfo.attack(value); break;
        case 66: envelope_string_vibrato_lfo.hold(value); break;
        case 67: envelope_string_vibrato_lfo.decay(value); break;
        case 68: envelope_string_vibrato_lfo.sustain(value / 100.0f); break;
        case 69: envelope_string_vibrato_lfo.release(value); break;
        case 70: envelope_string_vibrato_lfo.releaseNoteOn(value); break;
        case 71: string_vibrato_dc.amplitude(value / 100.0f - 1); break;
        case 72: envelope_string_vibrato_dc.attack(value); break;
        case 73: envelope_string_vibrato_dc.hold(value); break;
        case 74: envelope_string_vibrato_dc.decay(value); break;
        case 75: envelope_string_vibrato_dc.releaseNoteOn(value); break;
        case 76: for (int i = 0; i < 12; i++) string_waveform_array[i]->frequencyModulation(value / 100.0f); break;
        case 77: delay_strings.delay(0, value); break;
        case 78: filter_delay_strings.frequency(value); break;
        case 79: filter_delay_strings.resonance(value / 100.0f); break;
        case 80: string_delay_mix.gain(1, value / 100.0f); break;
        case 81: string_delay_mix.gain(2, value / 100.0f); break;
        case 82: string_delay_mix.gain(3, value / 100.0f); break;
        case 83: strings_effect_mix.gain(0, value / 100.0f); break;
        case 84: strings_effect_mix.gain(1, value / 100.0f); break;
        case 85:
            reverb_mixer.gain(0, value / 100.0f);
            string_r_stereo_gain.amplitude((1 - reverb_dry_proportion_ * value / 100.0f) * pan_, 100);
            string_l_stereo_gain.amplitude(1 - reverb_dry_proportion_ * value / 100.0f, 100);
            break;
        case 86:
            string_waveshaper_mix.gain(0, 1 - value / 100.0f);
            string_waveshaper_mix.gain(1, value / 100.0f);
            break;
        case 87:
            ws_sin_param_ = value;
            calculate_ws_array(wave_shape_, (int)ws_sin_param_);
            string_waveshape.shape(wave_shape_, 257);
            break;
        case 88: string_filter.frequency(value); break;
        case 89: string_filter.resonance(value / 100.0f); break;
        case 90: string_filter_mixer.gain(0, value / 100.0f); break;
        case 91: string_filter_mixer.gain(1, value / 100.0f); break;
        case 92: string_filter_mixer.gain(2, value / 100.0f); break;
        case 93: string_filter_lfo.begin(waveform_array[value]); break;
        case 94: string_filter_lfo.frequency(value / 100.0f); break;
        case 95: string_filter_lfo.amplitude(value / 100.0f); break;
        case 96: string_filter.octaveControl(value / 100.0f); break;
        case 97: string_amplifier.gain(value / 100.0f); break;

        // ---- Chord/Synth params (120-199) ----
        case 120:
            chord_shuffling_selection_ = value;
            for (int i = 0; i < 7; i++) {
                current_chord_notes_[i] = calculate_note_chord(i, slash_chord_, sharp_active_,
                    chord_shuffling_selection_, key_signature_selection_, chord_frame_shift_,
                    fundamental_, slash_value_, note_slash_level_, flat_button_modifier_,
                    current_chord_);
            }
            break;
        case 198:
            chord_octave_change_ = value;
            for (int i = 0; i < 4; i++) {
                current_chord_notes_[i] = calculate_note_chord(i, slash_chord_, sharp_active_,
                    chord_shuffling_selection_, key_signature_selection_, chord_frame_shift_,
                    fundamental_, slash_value_, note_slash_level_, flat_button_modifier_,
                    current_chord_);
            }
            break;
        case 199: glide_length_ = value; break;
        case 121:
            for (int i = 0; i < 4; i++) { if (chord_voice_indices_[i] >= 0) pool_osc1[chord_voice_indices_[i]].amplitude(value / 100.0f); }
            break;
        case 122:
            for (int i = 0; i < 4; i++) { if (chord_voice_indices_[i] >= 0) pool_osc1[chord_voice_indices_[i]].begin(waveform_array[value]); }
            break;
        case 123: osc_1_freq_multiplier_ = value / 100.0f; break;
        case 124:
            for (int i = 0; i < 4; i++) { if (chord_voice_indices_[i] >= 0) pool_osc2[chord_voice_indices_[i]].amplitude(value / 100.0f); }
            break;
        case 125:
            for (int i = 0; i < 4; i++) { if (chord_voice_indices_[i] >= 0) pool_osc2[chord_voice_indices_[i]].begin(waveform_array[value]); }
            break;
        case 126: osc_2_freq_multiplier_ = value / 100.0f; break;
        case 127:
            for (int i = 0; i < 4; i++) { if (chord_voice_indices_[i] >= 0) pool_osc3[chord_voice_indices_[i]].amplitude(value / 100.0f); }
            break;
        case 128:
            for (int i = 0; i < 4; i++) { if (chord_voice_indices_[i] >= 0) pool_osc3[chord_voice_indices_[i]].begin(waveform_array[value]); }
            break;
        case 129: osc_3_freq_multiplier_ = value / 100.0f; break;
        case 130:
            for (int i = 0; i < 4; i++) { if (chord_voice_indices_[i] >= 0) pool_osc_mixer[chord_voice_indices_[i]].gain(3, value / 100.0f); }
            break;
        case 131:
            voice_gains_[0] = value / 100.0f;
            if (chord_voice_indices_[0] >= 0) {
                uint8_t vi = chord_voice_indices_[0];
                pool_sub_mix[vi / 4].gain(vi % 4, voice_gains_[0]);
            }
            break;
        case 132:
            voice_gains_[1] = value / 100.0f;
            if (chord_voice_indices_[1] >= 0) {
                uint8_t vi = chord_voice_indices_[1];
                pool_sub_mix[vi / 4].gain(vi % 4, voice_gains_[1]);
            }
            break;
        case 133:
            voice_gains_[2] = value / 100.0f;
            if (chord_voice_indices_[2] >= 0) {
                uint8_t vi = chord_voice_indices_[2];
                pool_sub_mix[vi / 4].gain(vi % 4, voice_gains_[2]);
            }
            break;
        case 134:
            voice_gains_[3] = value / 100.0f;
            if (chord_voice_indices_[3] >= 0) {
                uint8_t vi = chord_voice_indices_[3];
                pool_sub_mix[vi / 4].gain(vi % 4, voice_gains_[3]);
            }
            break;
        case 135: inter_string_delay_ = value * 1000; break;
        case 136: random_delay_ = value * 1000; break;
        case 137:
            for (int i = 0; i < 4; i++) { if (chord_voice_indices_[i] >= 0) pool_amp_env[chord_voice_indices_[i]].attack(value); }
            break;
        case 138:
            for (int i = 0; i < 4; i++) { if (chord_voice_indices_[i] >= 0) pool_amp_env[chord_voice_indices_[i]].hold(value); }
            break;
        case 139:
            for (int i = 0; i < 4; i++) { if (chord_voice_indices_[i] >= 0) pool_amp_env[chord_voice_indices_[i]].decay(value); }
            break;
        case 140:
            for (int i = 0; i < 4; i++) { if (chord_voice_indices_[i] >= 0) pool_amp_env[chord_voice_indices_[i]].sustain(value / 100.0f); }
            break;
        case 141:
            for (int i = 0; i < 4; i++) { if (chord_voice_indices_[i] >= 0) pool_amp_env[chord_voice_indices_[i]].release(value); }
            break;
        case 142:
            chord_retrigger_release_ = value;
            for (int i = 0; i < 4; i++) { if (chord_voice_indices_[i] >= 0) pool_amp_env[chord_voice_indices_[i]].releaseNoteOn(value); }
            break;
        case 143: chord_filter_base_freq_ = value; break;
        case 144: chord_filter_keytrack_ = value / 100.0f; break;
        case 145:
            for (int i = 0; i < 4; i++) { if (chord_voice_indices_[i] >= 0) pool_filter[chord_voice_indices_[i]].resonance(value / 100.0f); }
            break;
        case 146:
            for (int i = 0; i < 4; i++) { if (chord_voice_indices_[i] >= 0) pool_filter_env[chord_voice_indices_[i]].attack(value); }
            break;
        case 147:
            for (int i = 0; i < 4; i++) { if (chord_voice_indices_[i] >= 0) pool_filter_env[chord_voice_indices_[i]].hold(value); }
            break;
        case 148:
            for (int i = 0; i < 4; i++) { if (chord_voice_indices_[i] >= 0) pool_filter_env[chord_voice_indices_[i]].decay(value); }
            break;
        case 149:
            for (int i = 0; i < 4; i++) { if (chord_voice_indices_[i] >= 0) pool_filter_env[chord_voice_indices_[i]].sustain(value / 100.0f); }
            break;
        case 150:
            for (int i = 0; i < 4; i++) { if (chord_voice_indices_[i] >= 0) pool_filter_env[chord_voice_indices_[i]].release(value); }
            break;
        case 151:
            for (int i = 0; i < 4; i++) { if (chord_voice_indices_[i] >= 0) pool_filter_env[chord_voice_indices_[i]].releaseNoteOn(value); }
            break;
        case 152: chords_filter_lfo.begin(waveform_array[value]); break;
        case 153: chords_filter_lfo.frequency(value / 100.0f); break;
        case 154: chords_filter_lfo.amplitude(0.01f + value / 100.0f); chords_filter_lfo.offset(1 - value / 100.0f); break;
        case 155:
            for (int i = 0; i < 4; i++) { if (chord_voice_indices_[i] >= 0) pool_filter[chord_voice_indices_[i]].octaveControl(value / 100.0f); }
            break;
        case 156: chords_tremolo_lfo.begin(waveform_array[value]); break;
        case 157: chord_tremolo_base_freq_ = value / 100.0f; break;
        case 158: chord_tremolo_keytrack_ = value / 100.0f; break;
        case 159: chords_tremolo_lfo.amplitude(0.01f + value / 100.0f); chords_tremolo_lfo.offset(1 - value / 100.0f); break;
        case 160: chords_vibrato_lfo.begin(waveform_array[value]); break;
        case 161: chord_vibrato_base_freq_ = value / 100.0f; break;
        case 162: chord_vibrato_keytrack_ = value / 100.0f; break;
        case 163: chords_vibrato_lfo.amplitude(0.01f + value / 100.0f); break;
        case 164:
            for (int i = 0; i < 4; i++) { if (chord_voice_indices_[i] >= 0) pool_vib_lfo_env[chord_voice_indices_[i]].attack(value); }
            break;
        case 165:
            for (int i = 0; i < 4; i++) { if (chord_voice_indices_[i] >= 0) pool_vib_lfo_env[chord_voice_indices_[i]].hold(value); }
            break;
        case 166:
            for (int i = 0; i < 4; i++) { if (chord_voice_indices_[i] >= 0) pool_vib_lfo_env[chord_voice_indices_[i]].decay(value); }
            break;
        case 167:
            for (int i = 0; i < 4; i++) { if (chord_voice_indices_[i] >= 0) pool_vib_lfo_env[chord_voice_indices_[i]].sustain(value / 100.0f); }
            break;
        case 168:
            for (int i = 0; i < 4; i++) { if (chord_voice_indices_[i] >= 0) pool_vib_lfo_env[chord_voice_indices_[i]].release(value); }
            break;
        case 169:
            for (int i = 0; i < 4; i++) { if (chord_voice_indices_[i] >= 0) pool_vib_lfo_env[chord_voice_indices_[i]].releaseNoteOn(value); }
            break;
        case 170: chords_vibrato_dc.amplitude(value / 100.0f - 1); break;
        case 171:
            for (int i = 0; i < 4; i++) { if (chord_voice_indices_[i] >= 0) pool_vib_dc_env[chord_voice_indices_[i]].attack(value); }
            break;
        case 172:
            for (int i = 0; i < 4; i++) { if (chord_voice_indices_[i] >= 0) pool_vib_dc_env[chord_voice_indices_[i]].hold(value); }
            break;
        case 173:
            for (int i = 0; i < 4; i++) { if (chord_voice_indices_[i] >= 0) pool_vib_dc_env[chord_voice_indices_[i]].decay(value); }
            break;
        case 174:
            for (int i = 0; i < 4; i++) { if (chord_voice_indices_[i] >= 0) pool_vib_dc_env[chord_voice_indices_[i]].releaseNoteOn(value); }
            break;
        case 175:
            for (int i = 0; i < 4; i++) {
                if (chord_voice_indices_[i] >= 0) {
                    pool_vibrato_mixer[chord_voice_indices_[i]].gain(0, value / 100.0f / 4.0f);
                    pool_vibrato_mixer[chord_voice_indices_[i]].gain(1, value / 100.0f / 4.0f);
                }
            }
            break;

        // ---- Chord effects chain ----
        case 176: delay_chords.delay(0, value); break;
        case 177: filter_delay_chords.frequency(value); break;
        case 178: filter_delay_chords.resonance(value / 100.0f); break;
        case 179: chord_delay_mix.gain(1, value / 100.0f); break;
        case 180: chord_delay_mix.gain(2, value / 100.0f); break;
        case 181: chord_delay_mix.gain(3, value / 100.0f); break;
        case 182: chords_effect_mix.gain(0, value / 100.0f); break;
        case 183: chords_effect_mix.gain(1, value / 100.0f); break;
        case 184:
            reverb_mixer.gain(1, value / 100.0f);
            chords_r_stereo_gain.amplitude(1.0f - reverb_dry_proportion_ * value / 100.0f, 100);
            chords_l_stereo_gain.amplitude((1.0f - reverb_dry_proportion_ * value / 100.0f) * pan_, 100);
            break;
        case 185:
            chord_waveshaper_mix.gain(0, 1 - value / 100.0f);
            chord_waveshaper_mix.gain(1, value / 100.0f);
            break;
        case 186:
            ws_sin_param_ = value;
            calculate_ws_array(wave_shape_, (int)ws_sin_param_);
            chord_waveshape.shape(wave_shape_, 257);
            break;

        // ---- Rhythm params ----
        case 187: rythm_bpm_ = value; recalculate_timer(); break;
        case 188: rythm_loop_length_ = value; break;
        case 189: rythm_limit_change_to_every_ = value; break;
        case 190: shuffle_ = value / 100.0f; recalculate_timer(); break;
        case 191: note_pushed_duration_ = value; break;

        // ---- Chord main filter ----
        case 192: chords_main_filter.frequency(value); break;
        case 193: chords_main_filter.resonance(value / 100.0f); break;
        case 194: chords_main_filter_mixer.gain(0, value / 100.0f); break;
        case 195: chords_main_filter_mixer.gain(1, value / 100.0f); break;
        case 196: chords_main_filter_mixer.gain(2, value / 100.0f); break;
        case 197: chords_amplifier.gain(value / 100.0f); break;

        // ---- Rhythm patterns (220-235) ----
        case 220: case 221: case 222: case 223:
        case 224: case 225: case 226: case 227:
        case 228: case 229: case 230: case 231:
        case 232: case 233: case 234: case 235:
            rythm_pattern_[address - 220] = value;
            break;

        default:
            break;
    }
}
