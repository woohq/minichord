#include "metronome.h"
#include "audio_graph.h"
#include <Audio.h>

void Metronome::init() {
    active_ = false;
    bpm_ = 120;
    recalculate_interval();

    tap_count_ = 0;
    tap_index_ = 0;
    midi_clock_count_ = 0;
    midi_synced_ = false;

    // Metronome audio objects are configured in main.cpp setup()
    // (metronome_osc and metronome_env are dedicated, outside the pool)
}

void Metronome::update() {
    if (!active_) return;

    uint32_t now = micros();
    if (now - last_beat_us_ >= beat_interval_us_) {
        last_beat_us_ = now;
        trigger_click();

        if (beat_callback_) {
            beat_callback_();
        }
    }
}

void Metronome::toggle() {
    active_ = !active_;
    if (active_) {
        last_beat_us_ = micros();
        // Trigger first click immediately
        trigger_click();
        if (beat_callback_) {
            beat_callback_();
        }
    } else {
        // Silence the metronome oscillator
        metronome_osc.amplitude(0.0f);
    }
}

void Metronome::tap() {
    uint32_t now = millis();

    // Store tap time
    tap_times_[tap_index_] = now;
    tap_index_ = (tap_index_ + 1) % TAP_HISTORY;
    if (tap_count_ < TAP_HISTORY) {
        tap_count_++;
    }

    // Need at least 2 taps to calculate BPM
    if (tap_count_ < 2) return;

    // Average the intervals between consecutive taps
    uint32_t total_interval = 0;
    uint8_t interval_count = 0;

    // Walk backwards through tap history
    for (uint8_t i = 1; i < tap_count_; i++) {
        uint8_t curr = (tap_index_ - i + TAP_HISTORY) % TAP_HISTORY;
        uint8_t prev = (tap_index_ - i - 1 + TAP_HISTORY) % TAP_HISTORY;
        uint32_t interval = tap_times_[curr] - tap_times_[prev];

        // Filter out unreasonable intervals (< 100ms or > 2000ms)
        if (interval >= 100 && interval <= 2000) {
            total_interval += interval;
            interval_count++;
        }
    }

    if (interval_count > 0) {
        uint32_t avg_interval = total_interval / interval_count;
        uint16_t new_bpm = 60000 / avg_interval;

        // Clamp BPM to reasonable range
        if (new_bpm < 30) new_bpm = 30;
        if (new_bpm > 300) new_bpm = 300;

        bpm_ = new_bpm;
        recalculate_interval();

        // If metronome is active, re-sync the beat
        if (active_) {
            last_beat_us_ = micros();
        }
    }
}

void Metronome::set_bpm(uint16_t bpm) {
    if (bpm < 30) bpm = 30;
    if (bpm > 300) bpm = 300;

    bpm_ = bpm;
    recalculate_interval();

    // Reset tap history when BPM is set externally
    tap_count_ = 0;
    tap_index_ = 0;
}

void Metronome::recalculate_interval() {
    // beat_interval_us = 60,000,000 / bpm
    beat_interval_us_ = 60000000UL / bpm_;
}

// ---- MIDI clock sync ----

void Metronome::on_midi_clock() {
    // MIDI clock: 24 messages per quarter note
    uint32_t now = micros();

    if (midi_clock_count_ == 0) {
        midi_clock_first_us_ = now;
    }

    midi_clock_count_++;

    // After 24 clocks, we have one quarter note interval
    if (midi_clock_count_ >= 24) {
        uint32_t quarter_note_us = now - midi_clock_first_us_;
        if (quarter_note_us > 0) {
            // Weighted average with current BPM for smoothing
            uint32_t clock_bpm = 60000000UL / quarter_note_us;
            bpm_ = (bpm_ * 3 + clock_bpm) / 4;
            recalculate_interval();
            midi_synced_ = true;
        }
        midi_clock_count_ = 0;
        midi_clock_first_us_ = now;
    }
}

void Metronome::on_midi_start() {
    midi_clock_count_ = 0;
    midi_synced_ = true;

    // Sync metronome beat to MIDI start
    if (active_) {
        last_beat_us_ = micros();
        trigger_click();
    }
}

void Metronome::on_midi_stop() {
    midi_synced_ = false;
    midi_clock_count_ = 0;
}

// ---- Click sound ----

void Metronome::trigger_click() {
    // Use the dedicated metronome audio objects:
    // metronome_osc (AudioSynthWaveform) and metronome_env (AudioEffectEnvelope)
    // These are configured in main.cpp setup() with:
    //   1000Hz sine, 1ms attack, 50ms decay, 0 sustain, 50ms release
    //   Mixed into stereo output at low volume (gain 0.05)

    AudioNoInterrupts();
    metronome_osc.amplitude(0.8f);
    metronome_env.noteOn();
    AudioInterrupts();

    // The envelope will naturally silence the click.
    // The osc amplitude will be reset on next click.
}
