#ifndef MODE_MANAGER_H
#define MODE_MANAGER_H

#include <Arduino.h>
#include <functional>
#include "config.h"

// ---------------------------------------------------------------------------
// Timing constants for gesture detection
// ---------------------------------------------------------------------------
constexpr uint32_t LONG_PRESS_MS          = 800;
constexpr uint32_t DOUBLE_TAP_WINDOW_MS   = 300;
constexpr uint32_t UP_DOWN_SIMUL_MS       = 100;   // both within this = simultaneous
constexpr uint32_t UP_DOWN_HOLD_MS        = 500;   // hold duration before mode cycle fires
constexpr uint32_t TAP_TEMPO_MIN_MS       = 100;
constexpr uint32_t TAP_TEMPO_MAX_MS       = 2000;
constexpr uint8_t  TAP_TEMPO_HISTORY      = 4;

// ---------------------------------------------------------------------------
// ModeManager — handles mode cycling, app state machine, gesture detection
// ---------------------------------------------------------------------------

class ModeManager {
public:
    // -- Lifecycle ----------------------------------------------------------
    void init();

    // -- Main update — call every loop() iteration --------------------------
    // All booleans reflect the CURRENT frame's raw input state.
    //   rhythm_pressed       : rhythm button is currently held down
    //   rhythm_was_pressed    : rhythm button was held down last frame
    //   sharp_held            : sharp button is currently held down
    //   up_held               : Up button is currently held
    //   down_held             : Down button is currently held
    //   up_down_held          : both Up + Down held (caller pre-computes)
    //   any_note_played       : any note-triggering input active this frame
    void process_inputs(bool rhythm_pressed, bool rhythm_was_pressed,
                        bool sharp_held,
                        bool up_held, bool down_held, bool up_down_held,
                        bool any_note_played);

    // -- Mode ---------------------------------------------------------------
    void     cycle_mode();
    Mode     get_current_mode()  const { return current_mode_; }
    void     set_mode(Mode m);

    // -- State --------------------------------------------------------------
    AppState get_state()         const { return state_; }

    // -- Preset management --------------------------------------------------
    uint8_t  get_preset_index()  const { return preset_indices_[static_cast<uint8_t>(current_mode_)]; }
    void     next_preset();
    void     prev_preset();
    void     set_preset_index(uint8_t idx);

    // -- External notifications (called by other subsystems) ----------------
    void     notify_auto_stop();          // loop recorder signals overdub end
    void     set_has_layers(bool v)       { has_layers_ = v; }
    bool     get_has_layers() const       { return has_layers_; }

    // -- LED warning helpers (read by LED controller) -----------------------
    bool     is_undo_warning()   const    { return undo_ready_; }
    bool     is_clear_warning()  const    { return clear_ready_; }

    // -- Callback registration ----------------------------------------------
    void on_mode_change(std::function<void(Mode)> cb)                             { cb_mode_change_ = cb; }
    void on_state_change(std::function<void(AppState, AppState)> cb)              { cb_state_change_ = cb; }
    void on_metronome_toggle(std::function<void()> cb)                            { cb_metronome_toggle_ = cb; }
    void on_pattern_toggle(std::function<void()> cb)                              { cb_pattern_toggle_ = cb; }
    void on_undo_layer(std::function<void()> cb)                                  { cb_undo_layer_ = cb; }
    void on_clear_all(std::function<void()> cb)                                   { cb_clear_all_ = cb; }
    void on_start_recording(std::function<void()> cb)                             { cb_start_recording_ = cb; }
    void on_stop_recording(std::function<void()> cb)                              { cb_stop_recording_ = cb; }
    void on_discard_recording(std::function<void()> cb)                           { cb_discard_recording_ = cb; }
    void on_enter_loop_mgmt(std::function<void()> cb)                             { cb_enter_loop_mgmt_ = cb; }
    void on_exit_loop_mgmt(std::function<void()> cb)                              { cb_exit_loop_mgmt_ = cb; }
    void on_load_loop_slot(std::function<void()> cb)                              { cb_load_loop_slot_ = cb; }
    void on_save_loop_slot(std::function<void()> cb)                              { cb_save_loop_slot_ = cb; }
    void on_tap_tempo(std::function<void(uint16_t)> cb)                           { cb_tap_tempo_ = cb; }
    // LED warning hooks — called with (bool active)
    void on_show_undo_warning(std::function<void(bool)> cb)                       { cb_show_undo_warning_ = cb; }
    void on_show_clear_warning(std::function<void(bool)> cb)                      { cb_show_clear_warning_ = cb; }

private:
    // -- State machine helpers ----------------------------------------------
    void transition(AppState new_state);

    // -- Rhythm button disambiguation ---------------------------------------
    void handle_rhythm_rising_edge();
    void handle_rhythm_held();
    void handle_rhythm_falling_edge();
    void handle_rhythm_idle();            // check double-tap timeout
    void handle_rhythm_single_tap();
    void handle_rhythm_double_tap();
    void handle_rhythm_long_press();

    // -- Tap tempo ----------------------------------------------------------
    void record_tap();

    // -- Combo gestures -----------------------------------------------------
    void handle_sharp_rhythm_tap();       // sharp+tap rhythm
    void handle_up_down_hold();           // simultaneous Up+Down hold
    void handle_sharp_up_down();          // sharp + hold Up+Down

    // -- Core state ---------------------------------------------------------
    Mode     current_mode_     = Mode::SYNTH;
    AppState state_            = AppState::NORMAL;
    AppState pre_loop_mgmt_state_ = AppState::NORMAL;   // state to return to after LOOP_MGMT
    bool     has_layers_       = false;

    // Per-mode preset indices
    uint8_t  preset_indices_[MODE_COUNT] = {0, 0, 0, 0};

    // -- Rhythm button state machine ----------------------------------------
    enum class RhythmPhase : uint8_t {
        IDLE,               // no activity
        HELD,               // button physically held
        WAIT_DOUBLE_TAP,    // released after a tap, waiting for second press
        LONG_PRESS_FIRED    // long-press already dispatched, waiting for release
    };
    RhythmPhase rhythm_phase_        = RhythmPhase::IDLE;
    uint32_t    rhythm_press_time_   = 0;   // millis() of last press
    uint32_t    rhythm_release_time_ = 0;   // millis() of last release
    bool        rhythm_long_press_done_ = false;

    // -- Tap tempo history --------------------------------------------------
    uint32_t tap_times_[TAP_TEMPO_HISTORY] = {};
    uint8_t  tap_count_     = 0;

    // -- Up / Down hold tracking --------------------------------------------
    bool     up_became_held_   = false;
    bool     down_became_held_ = false;
    uint32_t up_press_time_    = 0;
    uint32_t down_press_time_  = 0;
    bool     up_down_simultaneous_ = false;  // both pressed within UP_DOWN_SIMUL_MS
    bool     up_down_hold_fired_   = false;  // already fired the hold action this press
    bool     prev_up_held_     = false;
    bool     prev_down_held_   = false;
    bool     prev_up_down_held_ = false;

    // -- Undo / Clear ready -------------------------------------------------
    bool     undo_ready_       = false;
    bool     clear_ready_      = false;

    // -- Sharp state tracking -----------------------------------------------
    bool     sharp_held_now_   = false;  // current frame's sharp state (set before rhythm processing)
    bool     prev_sharp_held_  = false;

    // -- Loop mgmt save gesture (long-press Up+Down in LOOP_MGMT) ----------
    bool     loop_mgmt_save_fired_ = false;

    // -- Callbacks ----------------------------------------------------------
    std::function<void(Mode)>                cb_mode_change_;
    std::function<void(AppState, AppState)>  cb_state_change_;
    std::function<void()>                    cb_metronome_toggle_;
    std::function<void()>                    cb_pattern_toggle_;
    std::function<void()>                    cb_undo_layer_;
    std::function<void()>                    cb_clear_all_;
    std::function<void()>                    cb_start_recording_;
    std::function<void()>                    cb_stop_recording_;
    std::function<void()>                    cb_discard_recording_;
    std::function<void()>                    cb_enter_loop_mgmt_;
    std::function<void()>                    cb_exit_loop_mgmt_;
    std::function<void()>                    cb_load_loop_slot_;
    std::function<void()>                    cb_save_loop_slot_;
    std::function<void(uint16_t)>            cb_tap_tempo_;
    std::function<void(bool)>                cb_show_undo_warning_;
    std::function<void(bool)>                cb_show_clear_warning_;
};

#endif // MODE_MANAGER_H
