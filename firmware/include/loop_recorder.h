#ifndef LOOP_RECORDER_H
#define LOOP_RECORDER_H

#include <Arduino.h>
#include "config.h"
#include "types.h"

// Forward declarations
class VoicePool;
class PresetManager;

// ---- Loop storage file header (for LittleFS serialization) ----
struct LoopFileHeader {
    uint8_t  layer_count;
    uint8_t  reserved;
    uint16_t total_events;
    uint32_t loop_length_us;
};

struct LoopLayerHeader {
    Mode     primary_mode;
    uint8_t  preset_indices[MODE_COUNT];
    uint16_t event_count;
    uint16_t reserved;
};

// ---- Per-mode loop layer limits ----
constexpr uint8_t MAX_SYNTH_LAYERS = 1;
constexpr uint8_t MAX_DRUM_LAYERS  = 2;
constexpr uint8_t MAX_BASS_LAYERS  = 2;
constexpr uint8_t MAX_LEAD_LAYERS  = 2;

// ---- Maximum events in pool ----
constexpr uint16_t MAX_LOOP_EVENTS = 2048;

// ---- Loop storage slot count ----
constexpr uint8_t LOOP_SLOT_COUNT = 8;

class LoopRecorder {
public:
    void init(VoicePool* pool, PresetManager* preset_mgr);

    // ---- Recording control ----
    void start_recording();       // called when first note played in STANDBY
    void stop_recording();        // save current layer
    void discard_recording();     // cancel current layer

    // ---- Playback ----
    void start_playback();        // resume all layers
    void pause_playback();        // pause (entering standby)
    void update();                // called every loop() -- handles playback timing

    // ---- Layer management ----
    void undo_last_layer();
    void clear_all();
    uint8_t layer_count() const { return layer_count_; }
    bool has_layers() const { return layer_count_ > 0; }
    uint8_t layers_for_mode(Mode mode) const;
    bool can_record_mode(Mode mode) const;

    // ---- Record an event (called by engines when notes play) ----
    void record_event(const LoopEvent& event);

    // ---- Loop storage (LittleFS) ----
    void save_to_slot(uint8_t slot);
    bool load_from_slot(uint8_t slot);  // returns false if slot empty
    bool is_slot_occupied(uint8_t slot) const;
    uint8_t current_slot() const { return current_mgmt_slot_; }
    void set_current_slot(uint8_t slot);
    void next_slot();
    void prev_slot();

    // ---- Auto-save recovery ----
    void save_recovery();
    bool load_recovery();

    // ---- State queries ----
    bool is_recording() const { return recording_; }
    bool is_playing() const { return playing_; }
    uint32_t loop_length_us() const { return loop_length_us_; }

    // ---- Preset snapshot ----
    // Called at recording start to capture all mode presets into the current layer
    void snapshot_presets();

    // ---- Set recording mode (called when mode changes during recording) ----
    void set_recording_mode(Mode mode) { recording_mode_ = mode; }

    // ---- MIDI export — return layer data for transfer ----
    const LoopLayer* get_layer(uint8_t index) const;
    const LoopEvent* get_events() const { return event_pool_; }

private:
    // ---- Layer storage (in DMAMEM/OCRAM to save DTCM) ----
    // Actual storage declared as DMAMEM in loop_recorder.cpp
    LoopLayer* layers_;
    uint8_t layer_count_ = 0;

    // ---- Event buffer — shared across all layers (in DMAMEM/OCRAM) ----
    LoopEvent* event_pool_;
    uint16_t next_free_event_ = 0;

    // ---- Recording state ----
    bool recording_ = false;
    uint32_t record_start_us_ = 0;
    uint16_t record_event_start_ = 0;
    Mode recording_mode_ = Mode::SYNTH;

    // ---- Playback state ----
    bool playing_ = false;
    uint32_t playback_start_us_ = 0;
    uint32_t loop_length_us_ = 0;
    uint16_t playback_cursors_[MAX_LOOP_LAYERS];

    // ---- Loop management ----
    uint8_t current_mgmt_slot_ = 0;

    // ---- External references ----
    VoicePool* voice_pool_ = nullptr;
    PresetManager* preset_mgr_ = nullptr;

    // ---- Playback helpers ----
    void play_event(const LoopEvent& event, uint8_t layer_id);
    void reset_playback_cursors();

    // ---- File helpers ----
    static void get_slot_filename(uint8_t slot, char* buf, uint8_t buf_size);
};

#endif // LOOP_RECORDER_H
