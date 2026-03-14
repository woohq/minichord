#ifndef DRUM_ENGINE_H
#define DRUM_ENGINE_H

#include "mode_engine.h"
#include "config.h"
#include "types.h"
#include "voice_pool.h"
#include "input_handler.h"
#include "preset_manager.h"
#include "midi_output.h"

// ---- Drum types ----
enum class DrumType : uint8_t {
    HIHAT  = 0,  // row 0 (top)
    SNARE  = 1,  // row 1 (middle)
    KICK   = 2,  // row 2 (bottom)
    TOM    = 3   // strip segments
};

// ---- Strip behavior modes ----
enum class StripMode : uint8_t {
    TOMS       = 0,
    DRUM_ROLL  = 1
};

// ---- Drum synthesis parameter struct (for clean configuration) ----
struct DrumParams {
    // Kick
    int16_t kick_waveform;      // 0
    int16_t kick_freq_start;    // 1
    int16_t kick_freq_end;      // 2
    int16_t kick_decay;         // 3
    int16_t kick_filter_freq;   // 4
    int16_t kick_filter_res;    // 5
    int16_t kick_amplitude;     // 6
    int16_t kick_808_freq;      // 7  (sharp alternate)
    int16_t kick_808_decay;     // 8
    int16_t kick_808_filter;    // 9
    int16_t kick_reserved[6];   // 10-15

    // Snare
    int16_t snare_waveform;     // 16
    int16_t snare_freq;         // 17
    int16_t snare_noise_level;  // 18
    int16_t snare_decay;        // 19
    int16_t snare_filter_freq;  // 20
    int16_t snare_filter_res;   // 21
    int16_t snare_amplitude;    // 22
    int16_t snare_alt_noise;    // 23 (sharp alternate: rimshot/clap)
    int16_t snare_alt_decay;    // 24
    int16_t snare_alt_filter;   // 25
    int16_t snare_reserved[6];  // 26-31

    // Hi-hat
    int16_t hat_noise_level;    // 32
    int16_t hat_decay_closed;   // 33
    int16_t hat_decay_open;     // 34
    int16_t hat_filter_freq;    // 35
    int16_t hat_filter_res;     // 36
    int16_t hat_amplitude;      // 37
    int16_t hat_reserved[10];   // 38-47

    // Tom
    int16_t tom_waveform;       // 48
    int16_t tom_freq_base;      // 49
    int16_t tom_decay;          // 50
    int16_t tom_filter_freq;    // 51
    int16_t tom_filter_res;     // 52
    int16_t tom_amplitude;      // 53
    int16_t tom_reserved[10];   // 54-63

    // Strip configuration
    int16_t strip_mode;         // 64
    int16_t roll_speed_min;     // 65
    int16_t roll_speed_max;     // 66
    int16_t strip_reserved[13]; // 67-79

    // Effects
    int16_t delay_send;         // 80
    int16_t reverb_send;        // 81
    int16_t waveshaper_amount;  // 82
    int16_t effects_reserved[13]; // 83-95

    // Pattern steps (16 bitmasks)
    int16_t pattern[16];        // 96-111

    // Global drum params
    int16_t overall_volume;     // 112
    int16_t pitch_range;        // 113
    int16_t sharp_behavior;     // 114 (0=default alternates, 1=custom)
    int16_t led_hue;            // 115
    int16_t led_attenuation;    // 116
    int16_t global_reserved[11]; // 117-127
};

// Maximum active drum hits tracked simultaneously
constexpr uint8_t MAX_ACTIVE_DRUMS = 16;

// Active drum voice tracking
struct ActiveDrum {
    int8_t voice_index;
    uint8_t button_id;   // source button (0 = strip tom, 1-21 = buttons)
    DrumType type;
    bool active;
};

class DrumEngine : public ModeEngine {
public:
    DrumEngine(VoicePool& pool, InputHandler& input, PresetManager& preset);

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
    void apply_parameter(uint8_t offset, int16_t value);

    // LED access
    float get_led_hue() const { return led_hue_; }
    float get_led_attenuation() const { return led_attenuation_; }

private:
    // References
    VoicePool& pool_;
    InputHandler& input_;
    PresetManager& preset_;

    // Current preset parameters (local copy for drum-specific interpretation)
    int16_t params_[256];

    // Active drum tracking
    ActiveDrum active_drums_[MAX_ACTIVE_DRUMS];

    // Last hit drum type and button (for drum roll)
    DrumType last_hit_type_;
    uint8_t last_hit_column_;
    bool last_hit_sharp_;

    // Strip state
    StripMode strip_mode_;
    uint8_t strip_position_;      // 0-255 continuous position
    bool strip_active_;
    uint32_t last_roll_trigger_us_;
    uint32_t roll_interval_us_;

    // Pattern state
    bool pattern_active_;

    // LED
    float led_hue_;
    float led_attenuation_;

    // MIDI
    uint8_t drum_port_;
    uint8_t drum_channel_;

    // Music theory state (key/scale for pitched drums)
    uint8_t key_signature_;
    uint8_t transpose_;

    // ---- Internal methods ----

    // Trigger a drum hit
    void trigger_drum(DrumType type, uint8_t column, bool sharp);

    // Configure a voice for a specific drum type
    void configure_kick(uint8_t vi, uint8_t column, bool alt);
    void configure_snare(uint8_t vi, uint8_t column, bool alt);
    void configure_hihat(uint8_t vi, uint8_t column, bool open_hat);
    void configure_tom(uint8_t vi, uint8_t segment);

    // Get pitch offset for a column based on key/scale
    float get_pitched_freq(uint8_t column, float base_freq);
    float get_tom_freq(uint8_t segment);

    // Release a drum voice by button
    void release_drum_by_button(uint8_t button_id);

    // Find a free slot in active_drums_
    int8_t find_active_slot();

    // Release all active drums
    void release_all_drums();

    // Handle drum roll retrigger in update()
    void update_drum_roll();
};

// Global pointer for static callback access (only one DrumEngine instance)
extern DrumEngine* g_drum_engine_instance;

// Called by sysex_handler.cpp
void drum_engine_apply_parameter(int address, int value);

// Factory default drum presets (12 presets x 256 params, stored in flash)
extern const int16_t default_drum_presets[12][256] PROGMEM;

#endif // DRUM_ENGINE_H
