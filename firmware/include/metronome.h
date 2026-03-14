#ifndef METRONOME_H
#define METRONOME_H

#include <Arduino.h>
#include "config.h"

class Metronome {
public:
    void init();
    void update();        // called every loop()

    void toggle();        // on/off
    bool is_active() const { return active_; }

    // ---- Tap-tempo ----
    void tap();           // tap-tempo (average last 4 intervals)
    void set_bpm(uint16_t bpm);
    uint16_t get_bpm() const { return bpm_; }

    // ---- MIDI clock sync ----
    void on_midi_clock();   // called on MIDI clock message (24 per quarter note)
    void on_midi_start();
    void on_midi_stop();
    bool is_midi_synced() const { return midi_synced_; }

    // ---- Beat callback (for LED sync etc.) ----
    using BeatCallback = void(*)();
    void set_beat_callback(BeatCallback cb) { beat_callback_ = cb; }

private:
    bool active_ = false;
    uint16_t bpm_ = 120;
    uint32_t beat_interval_us_ = 500000;  // 120 BPM default
    uint32_t last_beat_us_ = 0;

    // ---- Tap-tempo ----
    static constexpr uint8_t TAP_HISTORY = 4;
    uint32_t tap_times_[TAP_HISTORY] = {0};
    uint8_t tap_index_ = 0;
    uint8_t tap_count_ = 0;

    // ---- MIDI clock ----
    uint32_t midi_clock_count_ = 0;
    uint32_t midi_clock_first_us_ = 0;
    bool midi_synced_ = false;

    // ---- Click sound ----
    void trigger_click();

    // ---- Beat callback ----
    BeatCallback beat_callback_ = nullptr;

    // ---- Helpers ----
    void recalculate_interval();
};

#endif // METRONOME_H
