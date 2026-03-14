#ifndef CHORD_ENGINE_H
#define CHORD_ENGINE_H

#include "mode_engine.h"
#include "config.h"
#include "types.h"
#include "voice_pool.h"
#include "input_handler.h"
#include "preset_manager.h"
#include "midi_output.h"

class ChordEngine : public ModeEngine {
public:
    ChordEngine(VoicePool& pool, InputHandler& input, PresetManager& preset);

    // ModeEngine interface
    void activate() override;
    void deactivate() override;
    void on_button(uint8_t id, bool pressed, bool sharp) override;
    void on_strip(uint8_t segment, bool pressed) override;
    void on_strip_position(uint8_t position) override;
    void on_pot(uint8_t pot_id, int16_t value) override;
    void on_rhythm_tick(uint8_t step) override;
    void apply_preset(const int16_t* params) override;
    void setup_pots() override;
    void update() override;

    // Apply a single sysex parameter (called from sysex_handler dispatch)
    void apply_parameter(int address, int value);

    // Process incoming harp data (called from main loop)
    void process_harp();

    // Handle rhythm/hold button logic
    void handle_hold_button();

    // Process MIDI input (clock sync etc)
    void process_midi_input();

    // LED access
    float get_led_hue() const { return bank_led_hue_; }
    float get_led_attenuation() const { return led_attenuation_; }

    // Rhythm state
    bool is_rhythm_mode() const { return rythm_mode_; }
    bool is_continuous_mode() const { return continuous_chord_; }

private:
    // References
    VoicePool& pool_;
    InputHandler& input_;
    PresetManager& preset_;

    // Voice indices for the 4 chord voices (allocated from pool)
    int8_t chord_voice_indices_[4] = {-1, -1, -1, -1};

    // Chord state
    int8_t current_line_ = -1;
    int8_t fundamental_ = 0;
    uint8_t slash_value_ = 0;
    bool slash_chord_ = false;
    bool button_pushed_ = false;
    bool trigger_chord_ = false;
    bool sharp_active_ = false;
    bool continuous_chord_ = false;
    bool rythm_mode_ = false;
    bool inhibit_button_ = false;
    uint8_t (*current_chord_)[7];

    // Chord notes
    uint8_t current_chord_notes_[7];
    uint8_t current_applied_chord_notes_[7];
    uint8_t current_harp_notes_[12];

    // Per-voice mixer gains (cases 131-134 in original chord_voice_mixer)
    float voice_gains_[4] = {1.0f, 1.0f, 1.0f, 1.0f};

    // Synthesis parameters (from preset)
    float osc_1_freq_multiplier_ = 1.0f;
    float osc_2_freq_multiplier_ = 1.0f;
    float osc_3_freq_multiplier_ = 1.0f;
    float chord_filter_base_freq_ = 0;
    float chord_filter_keytrack_ = 0;
    float chord_vibrato_base_freq_ = 0;
    float chord_vibrato_keytrack_ = 0;
    float chord_tremolo_base_freq_ = 0;
    float chord_tremolo_keytrack_ = 0;
    float string_filter_keytrack_ = 0;
    int string_filter_base_freq_ = 0;
    int glide_length_ = 0;
    int chord_retrigger_release_ = 0;
    uint8_t chord_octave_change_ = 4;
    uint8_t harp_octave_change_ = 4;
    uint8_t chord_frame_shift_ = 0;
    uint8_t transpose_semitones_ = 0;
    uint8_t key_signature_selection_ = 0;
    uint8_t note_slash_level_ = 0;
    bool retrigger_chord_ = true;
    bool change_held_strings_ = false;
    bool chromatic_harp_mode_ = false;
    bool flat_button_modifier_ = false;
    bool barry_harris_mode_ = false;
    uint8_t chord_shuffling_selection_ = 0;
    uint8_t harp_shuffling_selection_ = 0;
    int8_t transient_note_level_ = 0;

    // Rhythm parameters
    uint8_t rythm_pattern_[16] = {};
    float rythm_bpm_ = 80;
    uint8_t rythm_current_step_ = 0;
    uint16_t note_pushed_duration_ = 30;
    float shuffle_ = 1;
    uint32_t long_timer_period_;
    uint32_t short_timer_period_;
    bool current_long_period_ = true;
    bool rythm_timer_running_ = false;
    uint8_t rythm_limit_change_to_every_ = 2;
    uint8_t rythm_loop_length_ = 16;
    uint8_t rythm_freeze_current_chord_notes_[7];
    IntervalTimer rythm_timer_;
    IntervalTimer led_timer_;

    // Inter-string delay for chord staggering
    uint32_t inter_string_delay_ = 30000;
    uint32_t random_delay_ = 10000;

    // Pending notes for polling-based chord triggering
    PendingNote pending_notes_[POOL_VOICE_COUNT];

    // MIDI
    uint8_t chord_port_ = 0;
    uint8_t chord_channel_ = 1;
    uint8_t chord_attack_velocity_ = 127;
    uint8_t chord_release_velocity_ = 20;
    uint8_t chord_started_notes_[4] = {0, 0, 0, 0};
    uint8_t harp_port_ = 1;
    uint8_t harp_channel_ = 1;
    uint8_t harp_attack_velocity_ = 127;
    uint8_t harp_release_velocity_ = 20;
    uint8_t harp_started_notes_[12] = {};
    uint8_t midi_base_note_transposed_;

    // LED
    float bank_led_hue_ = 0;
    float led_attenuation_ = 0;

    // Pan / stereo
    float pan_ = 1.0f;
    float reverb_dry_proportion_ = 0.6f;

    // Waveshaper
    float wave_shape_[257] = {};
    float ws_sin_param_ = 1;

    // Timing
    elapsedMillis note_off_timing_[4];
    elapsedMillis since_last_button_push_;
    elapsedMicros last_midi_clock_in_;
    int midi_clock_current_step_ = 0;

    // Internal methods
    void allocate_chord_voices();
    void set_chord_voice_frequency(uint8_t i, uint16_t current_note);
    void set_harp_voice_frequency(uint8_t i, uint16_t current_note);
    void trigger_chord_notes();
    void fire_pending_notes();
    void handle_chords_button();
    void handle_chord_type(bool button_maj, bool button_min, bool button_seventh);
    void detect_slash();
    void update_chord_notes();
    void update_harp_notes();
    void stop_chord_notes();
    void handle_continuous_mode();
    void handle_rhythm_mode_noteoff();
    void recalculate_timer();
    void rythm_tick_function();
    static void rythm_tick_static();
    static void led_off_static();
};

// Global pointer for static callback access (only one ChordEngine instance)
extern ChordEngine* g_chord_engine_instance;

// Called by sysex_handler.cpp
void chord_engine_apply_parameter(int address, int value);

#endif // CHORD_ENGINE_H
