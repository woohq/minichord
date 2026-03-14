#ifndef LEAD_ENGINE_H
#define LEAD_ENGINE_H

#include "mode_engine.h"
#include "config.h"
#include "types.h"
#include "voice_pool.h"
#include "arpeggiator.h"
#include "input_handler.h"
#include "preset_manager.h"

// Tracks a single note triggered by a button press.
struct ActiveLeadNote {
    uint8_t button_id;      // 1-21, the button that triggered this note
    int8_t  voice_index;    // pool voice index, or -1 if not allocated
    uint8_t midi_note;      // computed MIDI note number
    bool    active;         // currently sounding
};

class LeadEngine : public ModeEngine {
public:
    LeadEngine(VoicePool& pool, InputHandler& input, PresetManager& preset);

    // ---- ModeEngine interface ----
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

    // Called from sysex dispatcher (offset = address & 0xFF within 0x0400-0x04FF)
    void apply_parameter(uint8_t offset, int16_t value);

    // Arpeggiator access (for mode_manager to toggle)
    Arpeggiator& get_arpeggiator() { return arpeggiator_; }
    bool is_arp_enabled() const { return arp_enabled_; }
    void toggle_arp() { arp_enabled_ = !arp_enabled_; if (!arp_enabled_) release_arp_voice(); }

private:
    // ---- References ----
    VoicePool&    pool_;
    InputHandler& input_;
    PresetManager& preset_;

    // ---- Active notes ----
    static constexpr uint8_t MAX_ACTIVE_NOTES = 10;
    ActiveLeadNote active_notes_[MAX_ACTIVE_NOTES];

    // ---- State ----
    bool   sharp_active_ = false;
    uint8_t key_signature_ = 0;
    int8_t  octave_offset_ = 2;   // lead default: 2 octaves ABOVE synth
    uint8_t transpose_ = 0;

    // ---- Vibrato (from touch strip) ----
    uint8_t vibrato_depth_ = 0;
    uint8_t vibrato_lfo_waveform_ = 0;
    float   vibrato_lfo_rate_ = 5.0f;
    float   vibrato_max_depth_ = 0.5f;

    // ---- Synthesis parameters (from preset) ----
    // Oscillator
    uint8_t osc1_waveform_ = 1;  // saw (classic lead default)
    uint8_t osc2_waveform_ = 1;  // saw
    uint8_t osc3_waveform_ = 3;  // triangle
    float   osc1_amplitude_ = 0.8f;
    float   osc2_amplitude_ = 0.3f;
    float   osc3_amplitude_ = 0.0f;
    float   osc1_freq_mult_ = 1.0f;
    float   osc2_freq_mult_ = 1.005f; // slight detune for lead
    float   osc3_freq_mult_ = 1.0f;
    // Noise
    float   noise_amplitude_ = 0.0f;
    // Filter
    float   filter_cutoff_ = 3000.0f;
    float   filter_resonance_ = 0.7f;
    float   filter_keytrack_ = 0.5f;
    float   filter_env_attack_ = 0;
    float   filter_env_hold_ = 0;
    float   filter_env_decay_ = 200;
    float   filter_env_sustain_ = 0.0f;
    float   filter_env_release_ = 200;
    float   filter_octave_ctrl_ = 1.0f;
    // Amplitude envelope
    float   amp_attack_ = 5;
    float   amp_hold_ = 0;
    float   amp_decay_ = 300;
    float   amp_sustain_ = 0.8f;
    float   amp_release_ = 200;
    float   amp_release_note_on_ = 5;
    // Effects sends
    float   delay_send_ = 0.0f;
    float   reverb_send_ = 0.3f;
    float   waveshaper_amount_ = 0.0f;

    // ---- Arpeggiator ----
    Arpeggiator arpeggiator_;
    bool   arp_enabled_ = false;
    int8_t arp_voice_index_ = -1;
    uint8_t arp_last_midi_note_ = 0;
    uint32_t arp_note_off_time_ = 0;
    uint16_t arp_note_duration_ms_ = 80;  // auto note-off duration

    // ---- MIDI output ----
    uint8_t midi_port_ = 8;     // live cable
    uint8_t midi_channel_ = 4;  // lead on ch 4
    uint8_t midi_velocity_ = 110;

    // ---- Internal helpers ----
    void note_on_for_button(uint8_t button_id, bool sharp);
    void note_off_for_button(uint8_t button_id);
    void configure_voice_from_params(uint8_t voice_idx);
    void apply_vibrato_to_active_voices();
    void rebuild_arp_note_set();
    void release_arp_voice();
    void release_all_notes();
    uint8_t compute_midi_note(uint8_t column, uint8_t row, bool sharp) const;
};

// Global pointer for sysex dispatch
extern LeadEngine* g_lead_engine_instance;
void lead_engine_apply_parameter(int address, int value);

// Factory default lead presets (12 presets x 256 params, stored in flash)
extern const int16_t default_lead_presets[12][256] PROGMEM;

#endif // LEAD_ENGINE_H
