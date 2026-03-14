#ifndef MIDI_OUTPUT_H
#define MIDI_OUTPUT_H

#include <Arduino.h>
#include "config.h"
#include "types.h"

namespace midi_output {

constexpr uint8_t MAX_QUEUE_SIZE = 64;

// ---- USB MIDI cable assignments ----
// Cables 0-7: loop layer slots (assigned as recorded, silent if empty)
// Cable 8: live playing (current mode, current preset)
constexpr uint8_t CABLE_LIVE = 8;
constexpr uint8_t NUM_CABLES = 9;

void init();

// Queue note events with explicit port (USB MIDI cable number 0-8)
void queue_note_on(uint8_t port, uint8_t channel, uint8_t note, uint8_t velocity);
void queue_note_off(uint8_t port, uint8_t channel, uint8_t note, uint8_t velocity);

// Queue note events with layer_id routing:
//   layer_id 0-7 → cables 0-7 (loop layers)
//   layer_id LAYER_LIVE (0xFF) → cable 8 (live playing)
void queue_layer_note_on(uint8_t layer_id, uint8_t channel, uint8_t note, uint8_t velocity);
void queue_layer_note_off(uint8_t layer_id, uint8_t channel, uint8_t note, uint8_t velocity);

void flush();  // Called in loop(), sends all queued events via usbMIDI

} // namespace midi_output

#endif // MIDI_OUTPUT_H
