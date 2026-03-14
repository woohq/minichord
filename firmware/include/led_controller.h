#ifndef LED_CONTROLLER_H
#define LED_CONTROLLER_H

#include <Arduino.h>
#include "config.h"

// ─── Pin aliases (map to config.h definitions) ─────────────────────────────────
constexpr uint8_t RGB_RED_PIN   = R_LED_PIN;
constexpr uint8_t RGB_GREEN_PIN = G_LED_PIN;
constexpr uint8_t RGB_BLUE_PIN  = B_LED_PIN;
constexpr uint8_t RHYTHM_LED    = RYTHM_LED_PIN;
constexpr uint8_t BATT_LBO      = BATT_LBO_PIN;

// ─── Color type ─────────────────────────────────────────────────────────────────
struct RGB {
    uint8_t r;
    uint8_t g;
    uint8_t b;
};

// ─── Gradient anchor colors per mode ────────────────────────────────────────────
// Index 0 = start, Index 1 = end.  Red is NEVER used in gradients.
constexpr uint8_t GRADIENT_MODE_COUNT = 5;  // 4 instrument modes + LOOP_MGMT

struct GradientPair {
    RGB start;
    RGB end;
};

constexpr GradientPair MODE_GRADIENTS[GRADIENT_MODE_COUNT] = {
    // SYNTH  — warm gold → amber
    { {255, 180,   0}, {255, 120,   0} },
    // DRUM   — cyan → blue
    { {  0, 255, 255}, {  0, 100, 255} },
    // BASS   — green → teal
    { {  0, 255,  50}, {  0, 200, 150} },
    // LEAD   — purple → magenta
    { {180,   0, 255}, {255,   0, 180} },
    // LOOP_MGMT — white → yellow
    { {255, 255, 255}, {255, 255,   0} },
};

// ─── LEDController ──────────────────────────────────────────────────────────────
class LEDController {
public:
    void init();
    void update();  // call every loop()

    // ── Color / state ──────────────────────────────────────────────────────────
    void set_mode(Mode mode, uint8_t preset_index);   // compute gradient color
    void set_state(AppState state);                    // controls pulse behavior

    // ── Overlay triggers ───────────────────────────────────────────────────────
    void flash_steal();                     // brief red 50ms
    void flash_beat();                      // beat-synced brightness boost 50ms
    void blink_layer_count(uint8_t n);      // blink N times (200ms on / 200ms off)
    void flash_pattern_armed();             // rapid blink (100ms toggle, continuous)
    void stop_pattern_armed();              // stop the rapid blink
    void flash_near_limit();                // slow warning overlay
    void stop_near_limit();                 // stop warning overlay
    void flash_error();                     // brief orange 100ms

    // ── Persistent overlays ────────────────────────────────────────────────────
    void show_undo_warning(bool active);    // solid RED while active
    void show_clear_warning(bool active);   // solid DARK RED while active

    // ── Battery ────────────────────────────────────────────────────────────────
    void set_battery_low(bool low);         // blink pattern

    // ── Rhythm LED (pin 12) ────────────────────────────────────────────────────
    void set_rhythm_led(bool on);           // direct control
    void pulse_rhythm_led(uint16_t ms);     // one-shot pulse

private:
    // ── Hardware output (INVERTED for RGB, direct for rhythm) ──────────────────
    void apply_color(uint8_t r, uint8_t g, uint8_t b);
    void apply_color(const RGB& c);

    // ── Gradient interpolation ─────────────────────────────────────────────────
    RGB compute_gradient(uint8_t gradient_index, uint8_t preset_index) const;

    // ── Pulse brightness multiplier ────────────────────────────────────────────
    float compute_pulse_brightness() const;

    // ── Battery modulation ──────────────────────────────────────────────────────
    RGB apply_battery_modulation(const RGB& color, uint32_t now) const;

    // ── State ──────────────────────────────────────────────────────────────────
    Mode     current_mode_        = Mode::SYNTH;
    AppState current_state_       = AppState::NORMAL;
    uint8_t  current_preset_      = 0;
    RGB      base_color_          = {255, 180, 0};  // default synth start

    // ── Overlay state ──────────────────────────────────────────────────────────
    // Timed (one-shot) overlays
    bool     steal_flash_active_  = false;
    uint32_t steal_flash_start_   = 0;
    static constexpr uint32_t STEAL_FLASH_DURATION = 50;

    bool     error_flash_active_  = false;
    uint32_t error_flash_start_   = 0;
    static constexpr uint32_t ERROR_FLASH_DURATION = 100;

    bool     beat_flash_active_   = false;
    uint32_t beat_flash_start_    = 0;
    static constexpr uint32_t BEAT_FLASH_DURATION = 50;

    // Layer count blink
    bool     layer_blink_active_  = false;
    uint8_t  layer_blink_total_   = 0;
    uint8_t  layer_blink_count_   = 0;   // completed blinks so far
    bool     layer_blink_on_      = false;
    uint32_t layer_blink_start_   = 0;
    static constexpr uint32_t LAYER_BLINK_ON_MS  = 200;
    static constexpr uint32_t LAYER_BLINK_OFF_MS = 200;

    // Pattern armed blink (continuous)
    bool     pattern_blink_active_ = false;
    uint32_t pattern_blink_start_  = 0;
    static constexpr uint32_t PATTERN_BLINK_PERIOD = 100;

    // Near-limit warning
    bool     near_limit_active_    = false;
    uint32_t near_limit_start_     = 0;

    // Persistent overlays
    bool     undo_warning_active_  = false;
    bool     clear_warning_active_ = false;

    // Battery
    bool     battery_low_          = false;
    uint32_t battery_blink_start_  = 0;
    static constexpr uint32_t BATTERY_BLINK_PERIOD = 1000;

    // Rhythm LED one-shot pulse
    bool     rhythm_pulse_active_  = false;
    uint32_t rhythm_pulse_start_   = 0;
    uint16_t rhythm_pulse_dur_     = 0;

    // ── Timing constants ───────────────────────────────────────────────────────
    static constexpr uint32_t PULSE_SLOW_PERIOD_MS = 1000;  // REC_STANDBY
    static constexpr uint32_t PULSE_FAST_PERIOD_MS = 300;   // RECORDING
    static constexpr float    PULSE_MIN_BRIGHTNESS = 0.3f;
    static constexpr float    PULSE_RANGE          = 0.7f;  // 0.3 + 0.7 = 1.0

    // Near-limit red tinge pulse period
    static constexpr uint32_t NEAR_LIMIT_PERIOD_MS = 2000;
};

#endif // LED_CONTROLLER_H
