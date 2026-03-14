#ifndef ARPEGGIATOR_H
#define ARPEGGIATOR_H

#include <stdint.h>

// A single step in an arpeggiator pattern
struct ArpStep {
    uint8_t note_index;     // which held note (0-based index into note set)
    int8_t octave_offset;   // +/- octaves from the held note
    int8_t interval;        // semitone offset (0=root, 4=3rd, 7=5th, 12=octave)
    bool active;            // whether this step plays or is a rest
};

// Programmable step-sequencer arpeggiator.
// Shared by BassEngine and LeadEngine.
//
// Usage:
//   1. Load a pattern via set_pattern() (from a preset).
//   2. When held buttons change, call set_note_set() with the MIDI notes.
//   3. On every rhythm tick, call tick() — it returns the MIDI note to play
//      or -1 for a rest / inactive step.
class Arpeggiator {
public:
    void init();

    // ---- Note set management ----
    // Called when held buttons change. midi_notes must remain valid only
    // for the duration of this call (data is copied internally).
    void set_note_set(const uint8_t* midi_notes, uint8_t count);
    void clear_note_set();

    // ---- Pattern management ----
    // Load a pattern from preset data. Steps are copied internally.
    void set_pattern(const ArpStep* steps, uint8_t length);

    // ---- Tick ----
    // Advance one step and return the MIDI note to play, or -1 for rest.
    int16_t tick();

    // ---- Control ----
    void reset();
    void set_sustain_mode(bool sustain);
    bool is_active() const;

private:
    static constexpr uint8_t MAX_NOTE_SET = 21;   // all 21 note buttons
    static constexpr uint8_t MAX_PATTERN  = 32;

    uint8_t  note_set_[MAX_NOTE_SET];
    uint8_t  note_count_ = 0;

    ArpStep  pattern_[MAX_PATTERN];
    uint8_t  pattern_length_ = 0;
    uint8_t  current_step_ = 0;

    bool     sustain_mode_ = false;
    bool     notes_held_ = false;   // are buttons currently held?

    int16_t compute_note(const ArpStep& step) const;
};

#endif // ARPEGGIATOR_H
