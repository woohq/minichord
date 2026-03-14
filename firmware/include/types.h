#ifndef TYPES_H
#define TYPES_H

#include <Audio.h>
#include "config.h"

// ---- Voice struct: maps to pool audio objects ----
struct Voice {
    AudioSynthWaveformModulated* osc[3];
    AudioSynthNoiseWhite* noise;
    AudioSynthWaveformDc* freq_dc;
    AudioMixer4* osc_mixer;
    AudioMixer4* vibrato_mixer;
    AudioFilterStateVariable* filter;
    AudioEffectEnvelope* amp_envelope;
    AudioEffectEnvelope* filter_envelope;
    AudioEffectEnvelope* vib_lfo_env;
    AudioEffectEnvelope* vib_dc_env;
    AudioEffectMultiply* tremolo_mult;
    // State
    uint8_t midi_note = 0;
    uint8_t velocity = 0;
    Mode mode = Mode::SYNTH;
    uint8_t layer_id = LAYER_LIVE;
    uint32_t start_time_ms = 0;
    bool active = false;
};

// ---- Loop Event Types ----
enum class LoopEventType : uint8_t {
    NOTE_ON = 0,
    NOTE_OFF = 1,
    MODE_SWITCH = 2,
    PRESET_CHANGE = 3
};

// ---- Loop Event Source ----
enum class LoopEventSource : uint8_t {
    BUTTON = 0,
    HARP = 1,
    STRIP = 2,
    PATTERN = 3
};

// ---- LoopEvent ----
struct LoopEvent {
    uint32_t timestamp_us;   // microseconds from loop start
    uint8_t type;            // LoopEventType
    uint8_t note;
    uint8_t velocity;
    Mode mode;
    uint8_t source;          // LoopEventSource
};

// ---- LoopLayer ----
struct LoopLayer {
    LoopEvent* events;
    uint16_t event_count;
    uint16_t max_events;
    Mode primary_mode;
    uint8_t preset_indices[MODE_COUNT];
    int16_t preset_snapshots[MODE_COUNT][PARAMETER_SIZE];
};

// ---- MIDI Queue Event ----
struct MidiQueueEvent {
    uint8_t port;
    uint8_t channel;
    uint8_t note;
    uint8_t velocity;
    bool is_note_on;
};

// ---- Pending Note (for polling-based chord triggering) ----
struct PendingNote {
    uint32_t trigger_time_us;
    uint8_t voice_index;
    uint8_t note;
    bool pending;
};

#endif // TYPES_H
