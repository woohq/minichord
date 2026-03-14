#include "mode_manager.h"

// ===========================================================================
// Lifecycle
// ===========================================================================

void ModeManager::init() {
    current_mode_   = Mode::SYNTH;
    state_          = AppState::NORMAL;
    has_layers_     = false;
    rhythm_phase_   = RhythmPhase::IDLE;
    tap_count_      = 0;
    undo_ready_     = false;
    clear_ready_    = false;
    up_down_simultaneous_ = false;
    up_down_hold_fired_   = false;
    loop_mgmt_save_fired_ = false;
    prev_up_held_   = false;
    prev_down_held_ = false;
    prev_up_down_held_ = false;
    sharp_held_now_  = false;
    prev_sharp_held_ = false;
    rhythm_long_press_done_ = false;

    for (uint8_t i = 0; i < MODE_COUNT; ++i) preset_indices_[i] = 0;
    for (uint8_t i = 0; i < TAP_TEMPO_HISTORY; ++i) tap_times_[i] = 0;
}

// ===========================================================================
// State machine transition
// ===========================================================================

void ModeManager::transition(AppState new_state) {
    if (new_state == state_) return;
    AppState old = state_;
    state_ = new_state;
    if (cb_state_change_) cb_state_change_(old, new_state);
}

// ===========================================================================
// Mode cycling
// ===========================================================================

void ModeManager::cycle_mode() {
    uint8_t next = (static_cast<uint8_t>(current_mode_) + 1) % MODE_COUNT;
    set_mode(static_cast<Mode>(next));
}

void ModeManager::set_mode(Mode m) {
    if (m == current_mode_) return;
    current_mode_ = m;
    if (cb_mode_change_) cb_mode_change_(m);
}

// ===========================================================================
// Preset management
// ===========================================================================

void ModeManager::next_preset() {
    uint8_t& idx = preset_indices_[static_cast<uint8_t>(current_mode_)];
    idx = (idx + 1) % MAX_PRESETS_PER_MODE;
}

void ModeManager::prev_preset() {
    uint8_t& idx = preset_indices_[static_cast<uint8_t>(current_mode_)];
    idx = (idx == 0) ? (MAX_PRESETS_PER_MODE - 1) : (idx - 1);
}

void ModeManager::set_preset_index(uint8_t idx) {
    if (idx >= MAX_PRESETS_PER_MODE) idx = 0;
    preset_indices_[static_cast<uint8_t>(current_mode_)] = idx;
}

// ===========================================================================
// External notification: auto-stop from loop recorder
// ===========================================================================

void ModeManager::notify_auto_stop() {
    if (state_ == AppState::RECORDING) {
        if (cb_stop_recording_) cb_stop_recording_();
        transition(AppState::PLAYBACK);
    }
}

// ===========================================================================
// Tap tempo
// ===========================================================================

void ModeManager::record_tap() {
    uint32_t now = millis();

    // Shift history
    if (tap_count_ < TAP_TEMPO_HISTORY) {
        tap_times_[tap_count_] = now;
        ++tap_count_;
    } else {
        for (uint8_t i = 1; i < TAP_TEMPO_HISTORY; ++i)
            tap_times_[i - 1] = tap_times_[i];
        tap_times_[TAP_TEMPO_HISTORY - 1] = now;
    }

    // Need at least 2 taps to compute BPM
    if (tap_count_ < 2) return;

    // Average the intervals we have
    uint8_t intervals = tap_count_ - 1;
    uint32_t total_interval = tap_times_[tap_count_ - 1] - tap_times_[0];
    uint32_t avg_ms = total_interval / intervals;

    if (avg_ms < TAP_TEMPO_MIN_MS || avg_ms > TAP_TEMPO_MAX_MS) return;

    uint16_t bpm = static_cast<uint16_t>(60000UL / avg_ms);
    if (bpm < 30) bpm = 30;
    if (bpm > 600) bpm = 600;

    if (cb_tap_tempo_) cb_tap_tempo_(bpm);
}

// ===========================================================================
// Rhythm button — single tap action (state-dependent)
// ===========================================================================

void ModeManager::handle_rhythm_single_tap() {
    switch (state_) {
        case AppState::NORMAL:
        case AppState::PLAYBACK:
        case AppState::REC_STANDBY:
            record_tap();
            break;

        case AppState::RECORDING:
            // Save layer -> PLAYBACK
            if (cb_stop_recording_) cb_stop_recording_();
            transition(AppState::PLAYBACK);
            break;

        case AppState::LOOP_MGMT:
            // Load selected slot -> PLAYBACK
            if (cb_load_loop_slot_) cb_load_loop_slot_();
            transition(AppState::PLAYBACK);
            break;
    }
}

// ===========================================================================
// Rhythm button — double tap (metronome toggle, STANDBY only)
// ===========================================================================

void ModeManager::handle_rhythm_double_tap() {
    if (state_ == AppState::REC_STANDBY) {
        if (cb_metronome_toggle_) cb_metronome_toggle_();
    }
    // Ignored in all other states
}

// ===========================================================================
// Rhythm button — long press (arp/pattern toggle, ALL states)
// ===========================================================================

void ModeManager::handle_rhythm_long_press() {
    if (cb_pattern_toggle_) cb_pattern_toggle_();
}

// ===========================================================================
// Sharp + tap rhythm (state-dependent combo)
// ===========================================================================

void ModeManager::handle_sharp_rhythm_tap() {
    switch (state_) {
        case AppState::NORMAL:
            // Enter standby
            transition(AppState::REC_STANDBY);
            break;

        case AppState::PLAYBACK:
            // Pause playback -> standby
            transition(AppState::REC_STANDBY);
            break;

        case AppState::REC_STANDBY:
            // Exit standby
            if (has_layers_) {
                transition(AppState::PLAYBACK);
            } else {
                transition(AppState::NORMAL);
            }
            break;

        case AppState::RECORDING:
            // Discard current layer
            if (cb_discard_recording_) cb_discard_recording_();
            if (has_layers_) {
                transition(AppState::PLAYBACK);
            } else {
                transition(AppState::NORMAL);
            }
            break;

        case AppState::LOOP_MGMT:
            // No action for sharp+tap rhythm in loop mgmt
            break;
    }
}

// ===========================================================================
// Sharp + hold Up+Down (enter/exit loop management)
// ===========================================================================

void ModeManager::handle_sharp_up_down() {
    switch (state_) {
        case AppState::NORMAL:
        case AppState::PLAYBACK:
            pre_loop_mgmt_state_ = state_;
            if (cb_enter_loop_mgmt_) cb_enter_loop_mgmt_();
            transition(AppState::LOOP_MGMT);
            break;

        case AppState::LOOP_MGMT:
            if (cb_exit_loop_mgmt_) cb_exit_loop_mgmt_();
            transition(pre_loop_mgmt_state_);
            break;

        default:
            // Not available from STANDBY or RECORDING
            break;
    }
}

// ===========================================================================
// Main input processing — called every loop() iteration
// ===========================================================================

void ModeManager::process_inputs(bool rhythm_pressed, bool rhythm_was_pressed,
                                  bool sharp_held,
                                  bool up_held, bool down_held, bool up_down_held,
                                  bool any_note_played) {
    uint32_t now = millis();

    // -----------------------------------------------------------------------
    // 1. Detect Up/Down press edges for simultaneous-hold detection
    // -----------------------------------------------------------------------
    bool up_rising   = up_held   && !prev_up_held_;
    bool down_rising = down_held && !prev_down_held_;
    bool up_falling  = !up_held  && prev_up_held_;
    bool down_falling = !down_held && prev_down_held_;

    if (up_rising) {
        up_press_time_  = now;
        up_became_held_ = true;
    }
    if (down_rising) {
        down_press_time_ = now;
        down_became_held_ = true;
    }

    // Determine if both buttons are held simultaneously
    // (both pressed within UP_DOWN_SIMUL_MS of each other)
    if (up_held && down_held) {
        uint32_t delta = (up_press_time_ > down_press_time_)
                         ? (up_press_time_ - down_press_time_)
                         : (down_press_time_ - up_press_time_);
        if (delta <= UP_DOWN_SIMUL_MS) {
            if (!up_down_simultaneous_) {
                up_down_simultaneous_ = true;
                // Reset the hold-fire flag when entering simultaneous state
                up_down_hold_fired_ = false;
                loop_mgmt_save_fired_ = false;
            }
        }
    }

    // When either releases, clear simultaneous state
    if (!up_held || !down_held) {
        up_down_simultaneous_ = false;
        up_down_hold_fired_   = false;
        loop_mgmt_save_fired_ = false;
    }

    // -----------------------------------------------------------------------
    // 2. Sharp + hold Up+Down → enter/exit loop management
    //    Must be checked BEFORE the bare Up+Down hold (mode cycle)
    // -----------------------------------------------------------------------
    if (sharp_held && up_down_simultaneous_ && !up_down_hold_fired_) {
        // Require the hold to have been sustained for the threshold
        uint32_t earliest = (up_press_time_ < down_press_time_) ? up_press_time_ : down_press_time_;
        if ((now - earliest) >= UP_DOWN_HOLD_MS) {
            up_down_hold_fired_ = true;
            handle_sharp_up_down();
        }
    }

    // -----------------------------------------------------------------------
    // 3. Hold Up+Down (without Sharp) → mode cycle
    //    In LOOP_MGMT: long-press Up+Down → save loop slot
    // -----------------------------------------------------------------------
    if (!sharp_held && up_down_simultaneous_ && !up_down_hold_fired_) {
        uint32_t earliest = (up_press_time_ < down_press_time_) ? up_press_time_ : down_press_time_;
        if ((now - earliest) >= UP_DOWN_HOLD_MS) {
            up_down_hold_fired_ = true;
            if (state_ == AppState::LOOP_MGMT) {
                // Long-press Up+Down in LOOP_MGMT = save loop
                if (cb_save_loop_slot_) cb_save_loop_slot_();
            } else {
                // Mode cycle in all other states
                cycle_mode();
            }
        }
    }

    // -----------------------------------------------------------------------
    // 4. Undo / Clear ready states (PLAYBACK only)
    //    Hold Down alone (not simultaneous with Up) → undo-ready
    //    Hold Up alone (not simultaneous with Down) → clear-ready
    // -----------------------------------------------------------------------
    if (state_ == AppState::PLAYBACK) {
        // -- Undo ready: Down held alone --
        bool down_only = down_held && !up_held && !up_down_simultaneous_;
        if (down_only && !undo_ready_) {
            undo_ready_ = true;
            if (cb_show_undo_warning_) cb_show_undo_warning_(true);
        } else if (!down_only && undo_ready_) {
            undo_ready_ = false;
            if (cb_show_undo_warning_) cb_show_undo_warning_(false);
        }

        // -- Clear ready: Up held alone --
        bool up_only = up_held && !down_held && !up_down_simultaneous_;
        if (up_only && !clear_ready_) {
            clear_ready_ = true;
            if (cb_show_clear_warning_) cb_show_clear_warning_(true);
        } else if (!up_only && clear_ready_) {
            clear_ready_ = false;
            if (cb_show_clear_warning_) cb_show_clear_warning_(false);
        }

        // -- Sharp tap while undo/clear ready --
        bool sharp_rising = sharp_held && !prev_sharp_held_;
        if (sharp_rising) {
            if (undo_ready_) {
                if (cb_undo_layer_) cb_undo_layer_();
                // After undo, the external code updates has_layers_.
                // If no layers remain, transition to NORMAL.
                if (!has_layers_) {
                    undo_ready_ = false;
                    if (cb_show_undo_warning_) cb_show_undo_warning_(false);
                    transition(AppState::NORMAL);
                }
                // else stay in PLAYBACK
            } else if (clear_ready_) {
                if (cb_clear_all_) cb_clear_all_();
                clear_ready_ = false;
                if (cb_show_clear_warning_) cb_show_clear_warning_(false);
                transition(AppState::NORMAL);
            }
        }
    } else {
        // Outside PLAYBACK, always cancel undo/clear
        if (undo_ready_) {
            undo_ready_ = false;
            if (cb_show_undo_warning_) cb_show_undo_warning_(false);
        }
        if (clear_ready_) {
            clear_ready_ = false;
            if (cb_show_clear_warning_) cb_show_clear_warning_(false);
        }
    }

    // -----------------------------------------------------------------------
    // 5. Rhythm button gesture detection (disambiguate tap / double / long)
    // -----------------------------------------------------------------------
    sharp_held_now_ = sharp_held;  // store for use in handle_rhythm_rising_edge()

    bool rhythm_rising  = rhythm_pressed && !rhythm_was_pressed;
    bool rhythm_falling = !rhythm_pressed && rhythm_was_pressed;

    switch (rhythm_phase_) {

        // -- IDLE: waiting for any press --
        case RhythmPhase::IDLE:
            if (rhythm_rising) {
                handle_rhythm_rising_edge();
            }
            break;

        // -- HELD: button is down --
        case RhythmPhase::HELD:
            if (rhythm_falling) {
                handle_rhythm_falling_edge();
            } else if (rhythm_pressed) {
                handle_rhythm_held();
            }
            break;

        // -- WAIT_DOUBLE_TAP: released, waiting to see if another press comes --
        case RhythmPhase::WAIT_DOUBLE_TAP:
            if (rhythm_rising) {
                // Second press within window → double-tap
                if ((now - rhythm_release_time_) <= DOUBLE_TAP_WINDOW_MS) {
                    handle_rhythm_double_tap();
                    // Go to HELD so that this second press also tracks
                    // long-press, but mark that we already handled the gesture
                    rhythm_phase_ = RhythmPhase::LONG_PRESS_FIRED;
                    // (We reuse LONG_PRESS_FIRED to mean "wait for release, do nothing")
                } else {
                    // Outside window — the first press was a single tap
                    handle_rhythm_single_tap();
                    // Now start tracking this new press
                    handle_rhythm_rising_edge();
                }
            } else {
                handle_rhythm_idle();
            }
            break;

        // -- LONG_PRESS_FIRED: waiting for release after long-press or double-tap --
        case RhythmPhase::LONG_PRESS_FIRED:
            if (rhythm_falling) {
                rhythm_phase_ = RhythmPhase::IDLE;
                rhythm_long_press_done_ = false;
            }
            break;
    }

    // -----------------------------------------------------------------------
    // 6. Recording trigger: in STANDBY, any note starts recording
    // -----------------------------------------------------------------------
    if (state_ == AppState::REC_STANDBY && any_note_played) {
        if (cb_start_recording_) cb_start_recording_();
        transition(AppState::RECORDING);
    }

    // -----------------------------------------------------------------------
    // 7. Save previous frame state for edge detection next frame
    // -----------------------------------------------------------------------
    prev_up_held_      = up_held;
    prev_down_held_    = down_held;
    prev_up_down_held_ = up_down_held;
    prev_sharp_held_   = sharp_held;

    // Clear per-frame edge flags
    if (up_falling)   up_became_held_  = false;
    if (down_falling) down_became_held_ = false;
}

// ===========================================================================
// Rhythm button — rising edge (button just pressed)
// ===========================================================================

void ModeManager::handle_rhythm_rising_edge() {
    uint32_t now = millis();
    rhythm_press_time_      = now;
    rhythm_long_press_done_ = false;

    // If sharp is held, this is a sharp+rhythm tap.
    // We handle it immediately on the rising edge to feel responsive.
    if (sharp_held_now_) {
        handle_sharp_rhythm_tap();
        // Skip normal tap processing — go to LONG_PRESS_FIRED to ignore release
        rhythm_phase_ = RhythmPhase::LONG_PRESS_FIRED;
        return;
    }

    rhythm_phase_ = RhythmPhase::HELD;
}

// ===========================================================================
// Rhythm button — held (still pressed, check for long-press)
// ===========================================================================

void ModeManager::handle_rhythm_held() {
    uint32_t now = millis();
    if (!rhythm_long_press_done_ && (now - rhythm_press_time_) >= LONG_PRESS_MS) {
        rhythm_long_press_done_ = true;
        handle_rhythm_long_press();
        rhythm_phase_ = RhythmPhase::LONG_PRESS_FIRED;
    }
}

// ===========================================================================
// Rhythm button — falling edge (button released)
// ===========================================================================

void ModeManager::handle_rhythm_falling_edge() {
    uint32_t now = millis();

    if (rhythm_long_press_done_) {
        // Long-press already handled — just reset
        rhythm_phase_ = RhythmPhase::IDLE;
        rhythm_long_press_done_ = false;
        return;
    }

    // Normal release after a short press — enter double-tap wait window
    rhythm_release_time_ = now;
    rhythm_phase_ = RhythmPhase::WAIT_DOUBLE_TAP;
}

// ===========================================================================
// Rhythm button — idle check (in WAIT_DOUBLE_TAP phase)
// ===========================================================================

void ModeManager::handle_rhythm_idle() {
    uint32_t now = millis();
    if ((now - rhythm_release_time_) > DOUBLE_TAP_WINDOW_MS) {
        // No second press came — confirm single tap
        handle_rhythm_single_tap();
        rhythm_phase_ = RhythmPhase::IDLE;
    }
}
