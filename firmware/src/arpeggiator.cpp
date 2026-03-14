#include "arpeggiator.h"
#include <string.h>  // memcpy, memset

// ---------------------------------------------------------------------------
// Initialisation
// ---------------------------------------------------------------------------

void Arpeggiator::init() {
    note_count_ = 0;
    pattern_length_ = 0;
    current_step_ = 0;
    sustain_mode_ = false;
    notes_held_ = false;
    memset(note_set_, 0, sizeof(note_set_));
    memset(pattern_, 0, sizeof(pattern_));
}

// ---------------------------------------------------------------------------
// Note set management
// ---------------------------------------------------------------------------

void Arpeggiator::set_note_set(const uint8_t* midi_notes, uint8_t count) {
    if (count > MAX_NOTE_SET) count = MAX_NOTE_SET;
    memcpy(note_set_, midi_notes, count);
    note_count_ = count;
    notes_held_ = (count > 0);
}

void Arpeggiator::clear_note_set() {
    // If sustain_mode_ is on, keep the existing note_set_ intact so the
    // arpeggiator can keep looping after buttons are released.
    notes_held_ = false;
    if (!sustain_mode_) {
        note_count_ = 0;
    }
}

// ---------------------------------------------------------------------------
// Pattern management
// ---------------------------------------------------------------------------

void Arpeggiator::set_pattern(const ArpStep* steps, uint8_t length) {
    if (length > MAX_PATTERN) length = MAX_PATTERN;
    memcpy(pattern_, steps, length * sizeof(ArpStep));
    pattern_length_ = length;
    current_step_ = 0;
}

// ---------------------------------------------------------------------------
// Tick — advance one step, return MIDI note or -1
// ---------------------------------------------------------------------------

int16_t Arpeggiator::tick() {
    if (pattern_length_ == 0 || note_count_ == 0) {
        return -1;
    }

    const ArpStep& step = pattern_[current_step_];
    current_step_ = (current_step_ + 1) % pattern_length_;

    if (!step.active) {
        return -1;  // rest step
    }

    return compute_note(step);
}

// ---------------------------------------------------------------------------
// Control
// ---------------------------------------------------------------------------

void Arpeggiator::reset() {
    current_step_ = 0;
}

void Arpeggiator::set_sustain_mode(bool sustain) {
    sustain_mode_ = sustain;
    // If turning off sustain while no buttons are held, clear the set
    if (!sustain && !notes_held_) {
        note_count_ = 0;
    }
}

bool Arpeggiator::is_active() const {
    return (note_count_ > 0) && (pattern_length_ > 0);
}

// ---------------------------------------------------------------------------
// Internal: compute the MIDI note for an ArpStep
// ---------------------------------------------------------------------------

int16_t Arpeggiator::compute_note(const ArpStep& step) const {
    if (note_count_ == 0) return -1;

    // Wrap note_index around the available note set
    uint8_t idx = step.note_index % note_count_;
    int16_t base = static_cast<int16_t>(note_set_[idx]);

    // Apply octave offset and interval
    int16_t result = base + step.octave_offset * 12 + step.interval;

    // Clamp to valid MIDI range
    if (result < 0)   result = 0;
    if (result > 127) result = 127;

    return result;
}
