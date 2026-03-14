#include "led_controller.h"

// ─── Helpers ────────────────────────────────────────────────────────────────────

static inline uint8_t lerp8(uint8_t a, uint8_t b, uint8_t t, uint8_t range) {
    // Linear interpolation: a + (b - a) * t / range
    // Uses int16_t to avoid overflow / underflow with unsigned math.
    return static_cast<uint8_t>(
        static_cast<int16_t>(a) +
        (static_cast<int16_t>(b) - static_cast<int16_t>(a)) * t / range
    );
}

static inline RGB scale_rgb(const RGB& c, float brightness) {
    return {
        static_cast<uint8_t>(c.r * brightness),
        static_cast<uint8_t>(c.g * brightness),
        static_cast<uint8_t>(c.b * brightness),
    };
}

static inline RGB blend_toward_red(const RGB& base, float amount) {
    // Blend base color toward red by `amount` (0.0 = base, 1.0 = pure red).
    return {
        static_cast<uint8_t>(base.r + (255 - base.r) * amount),
        static_cast<uint8_t>(base.g * (1.0f - amount)),
        static_cast<uint8_t>(base.b * (1.0f - amount)),
    };
}

// ─── Init ───────────────────────────────────────────────────────────────────────

void LEDController::init() {
    pinMode(RGB_RED_PIN,   OUTPUT);
    pinMode(RGB_GREEN_PIN, OUTPUT);
    pinMode(RGB_BLUE_PIN,  OUTPUT);
    pinMode(RHYTHM_LED,    OUTPUT);
    pinMode(BATT_LBO,      INPUT);

    // Start with LED off (inverted: 255 = OFF)
    analogWrite(RGB_RED_PIN,   255);
    analogWrite(RGB_GREEN_PIN, 255);
    analogWrite(RGB_BLUE_PIN,  255);
    digitalWrite(RHYTHM_LED, LOW);

    // Compute initial base color
    base_color_ = compute_gradient(static_cast<uint8_t>(current_mode_), current_preset_);
}

// ─── Gradient Interpolation ─────────────────────────────────────────────────────

RGB LEDController::compute_gradient(uint8_t gradient_index, uint8_t preset_index) const {
    if (gradient_index >= GRADIENT_MODE_COUNT) {
        gradient_index = 0;
    }
    // preset_index ranges 0..11.  0 = start color, 11 = end color.
    constexpr uint8_t MAX_PRESET_INDEX = 11;
    if (preset_index > MAX_PRESET_INDEX) preset_index = MAX_PRESET_INDEX;

    const GradientPair& gp = MODE_GRADIENTS[gradient_index];
    return {
        lerp8(gp.start.r, gp.end.r, preset_index, MAX_PRESET_INDEX),
        lerp8(gp.start.g, gp.end.g, preset_index, MAX_PRESET_INDEX),
        lerp8(gp.start.b, gp.end.b, preset_index, MAX_PRESET_INDEX),
    };
}

// ─── Pulse Brightness ───────────────────────────────────────────────────────────

float LEDController::compute_pulse_brightness() const {
    uint32_t period = 0;

    switch (current_state_) {
        case AppState::REC_STANDBY:
            period = PULSE_SLOW_PERIOD_MS;
            break;
        case AppState::RECORDING:
            period = PULSE_FAST_PERIOD_MS;
            break;
        default:
            return 1.0f;  // solid — no pulse
    }

    uint32_t elapsed = millis() % period;
    float phase = (2.0f * PI * static_cast<float>(elapsed)) / static_cast<float>(period);
    // brightness oscillates PULSE_MIN_BRIGHTNESS .. 1.0
    return PULSE_MIN_BRIGHTNESS + PULSE_RANGE * (0.5f + 0.5f * sinf(phase));
}

// ─── Hardware Output ────────────────────────────────────────────────────────────

void LEDController::apply_color(uint8_t r, uint8_t g, uint8_t b) {
    // INVERTED LOGIC: 255 = OFF, 0 = FULL ON
    analogWrite(RGB_RED_PIN,   255 - r);
    analogWrite(RGB_GREEN_PIN, 255 - g);
    analogWrite(RGB_BLUE_PIN,  255 - b);
}

void LEDController::apply_color(const RGB& c) {
    apply_color(c.r, c.g, c.b);
}

// ─── Public API: Color & State ──────────────────────────────────────────────────

void LEDController::set_mode(Mode mode, uint8_t preset_index) {
    current_mode_   = mode;
    current_preset_ = preset_index;
    base_color_     = compute_gradient(static_cast<uint8_t>(mode), preset_index);
}

void LEDController::set_state(AppState state) {
    current_state_ = state;
}

// ─── Overlay Triggers ───────────────────────────────────────────────────────────

void LEDController::flash_steal() {
    steal_flash_active_ = true;
    steal_flash_start_  = millis();
}

void LEDController::flash_beat() {
    beat_flash_active_ = true;
    beat_flash_start_  = millis();
}

void LEDController::blink_layer_count(uint8_t n) {
    if (n == 0) return;
    layer_blink_active_ = true;
    layer_blink_total_  = n;
    layer_blink_count_  = 0;
    layer_blink_on_     = true;
    layer_blink_start_  = millis();
}

void LEDController::flash_pattern_armed() {
    pattern_blink_active_ = true;
    pattern_blink_start_  = millis();
}

void LEDController::stop_pattern_armed() {
    pattern_blink_active_ = false;
}

void LEDController::flash_near_limit() {
    near_limit_active_ = true;
    near_limit_start_  = millis();
}

void LEDController::stop_near_limit() {
    near_limit_active_ = false;
}

void LEDController::flash_error() {
    error_flash_active_ = true;
    error_flash_start_  = millis();
}

void LEDController::show_undo_warning(bool active) {
    undo_warning_active_ = active;
}

void LEDController::show_clear_warning(bool active) {
    clear_warning_active_ = active;
}

void LEDController::set_battery_low(bool low) {
    battery_low_ = low;
    if (low) {
        battery_blink_start_ = millis();
    }
}

// ─── Rhythm LED ─────────────────────────────────────────────────────────────────

void LEDController::set_rhythm_led(bool on) {
    digitalWrite(RHYTHM_LED, on ? HIGH : LOW);
}

void LEDController::pulse_rhythm_led(uint16_t ms) {
    rhythm_pulse_active_ = true;
    rhythm_pulse_start_  = millis();
    rhythm_pulse_dur_    = ms;
    digitalWrite(RHYTHM_LED, HIGH);
}

// ─── Battery Modulation ─────────────────────────────────────────────────────────

RGB LEDController::apply_battery_modulation(const RGB& color, uint32_t now) const {
    // Sinusoidal brightness oscillation: 60%-100% over BATTERY_BLINK_PERIOD
    uint32_t elapsed = (now - battery_blink_start_) % BATTERY_BLINK_PERIOD;
    float phase = (2.0f * PI * static_cast<float>(elapsed)) / static_cast<float>(BATTERY_BLINK_PERIOD);
    float brightness = 0.6f + 0.4f * sinf(phase);
    return scale_rgb(color, brightness);
}

// ─── Main Update Loop ──────────────────────────────────────────────────────────

void LEDController::update() {
    uint32_t now = millis();

    // ── Handle rhythm LED one-shot pulse ────────────────────────────────────
    if (rhythm_pulse_active_ && (now - rhythm_pulse_start_ >= rhythm_pulse_dur_)) {
        rhythm_pulse_active_ = false;
        digitalWrite(RHYTHM_LED, LOW);
    }

    // ── Battery low override ────────────────────────────────────────────────
    // Battery blink runs as an overall modulation on whatever color is shown.
    // We handle it after computing the final color below.

    // ── Determine the effective base color ──────────────────────────────────
    // In LOOP_MGMT state, use the LOOP_MGMT gradient (index 4) regardless of mode.
    RGB effective_base;
    if (current_state_ == AppState::LOOP_MGMT) {
        effective_base = compute_gradient(4, current_preset_);
    } else {
        effective_base = base_color_;
    }

    // ── Overlay evaluation (highest priority wins) ──────────────────────────

    // Priority 1: Undo / clear warning — completely overrides base color
    if (undo_warning_active_) {
        RGB color = {255, 0, 0};  // solid red
        if (battery_low_) color = apply_battery_modulation(color, now);
        apply_color(color);
        return;
    }
    if (clear_warning_active_) {
        RGB color = {139, 0, 0};  // solid dark red
        if (battery_low_) color = apply_battery_modulation(color, now);
        apply_color(color);
        return;
    }

    // Priority 2: Voice stealing flash (50ms red)
    if (steal_flash_active_) {
        if (now - steal_flash_start_ < STEAL_FLASH_DURATION) {
            RGB color = {255, 0, 0};
            apply_color(color);
            return;
        }
        steal_flash_active_ = false;
    }

    // Priority 3: Error flash (100ms orange)
    if (error_flash_active_) {
        if (now - error_flash_start_ < ERROR_FLASH_DURATION) {
            RGB color = {255, 140, 0};  // orange
            apply_color(color);
            return;
        }
        error_flash_active_ = false;
    }

    // Priority 4: Layer count blinks (200ms on / 200ms off, N times)
    if (layer_blink_active_) {
        uint32_t elapsed = now - layer_blink_start_;
        uint32_t phase_dur = layer_blink_on_ ? LAYER_BLINK_ON_MS : LAYER_BLINK_OFF_MS;

        if (elapsed >= phase_dur) {
            layer_blink_start_ = now;
            if (layer_blink_on_) {
                // Finished an ON phase → go OFF
                layer_blink_on_ = false;
            } else {
                // Finished an OFF phase → one blink completed
                layer_blink_count_++;
                if (layer_blink_count_ >= layer_blink_total_) {
                    layer_blink_active_ = false;
                    // Fall through to normal rendering
                } else {
                    layer_blink_on_ = true;
                }
            }
        }

        if (layer_blink_active_) {
            if (layer_blink_on_) {
                apply_color(effective_base);
            } else {
                apply_color(0, 0, 0);  // off during blink-off phase
            }
            return;
        }
    }

    // Priority 5: Pattern armed rapid blink (100ms on / 100ms off, continuous)
    if (pattern_blink_active_) {
        uint32_t elapsed = (now - pattern_blink_start_) % (PATTERN_BLINK_PERIOD * 2);
        if (elapsed < PATTERN_BLINK_PERIOD) {
            apply_color(effective_base);
        } else {
            apply_color(0, 0, 0);
        }
        return;
    }

    // Priority 6: Near limit warning (base color with red tinge pulsing)
    if (near_limit_active_) {
        uint32_t elapsed = (now - near_limit_start_) % NEAR_LIMIT_PERIOD_MS;
        float phase = (2.0f * PI * static_cast<float>(elapsed)) / static_cast<float>(NEAR_LIMIT_PERIOD_MS);
        float red_amount = 0.5f + 0.5f * sinf(phase);  // oscillates 0..1
        red_amount *= 0.5f;  // cap at 50% blend to keep base recognizable

        float pulse = compute_pulse_brightness();
        RGB pulsed = scale_rgb(effective_base, pulse);
        RGB color = blend_toward_red(pulsed, red_amount);
        if (battery_low_) color = apply_battery_modulation(color, now);
        apply_color(color);
        return;
    }

    // Priority 7: Beat flash (brief full brightness, 50ms)
    if (beat_flash_active_) {
        if (now - beat_flash_start_ < BEAT_FLASH_DURATION) {
            // Full brightness base color (no pulse attenuation)
            apply_color(effective_base);
            return;
        }
        beat_flash_active_ = false;
    }

    // Priority 8: Base color + state pulse animation
    float pulse = compute_pulse_brightness();
    RGB color = scale_rgb(effective_base, pulse);

    // ── Battery low modulation ──────────────────────────────────────────────
    if (battery_low_) {
        color = apply_battery_modulation(color, now);
    }

    apply_color(color);
}
