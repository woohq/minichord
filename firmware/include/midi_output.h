#ifndef MIDI_OUTPUT_H
#define MIDI_OUTPUT_H

#include <Arduino.h>
#include "config.h"
#include "types.h"

namespace midi_output {

constexpr uint8_t MAX_QUEUE_SIZE = 64;

void init();
void queue_note_on(uint8_t port, uint8_t channel, uint8_t note, uint8_t velocity);
void queue_note_off(uint8_t port, uint8_t channel, uint8_t note, uint8_t velocity);
void flush();  // Called in loop(), sends all queued events via usbMIDI

} // namespace midi_output

#endif // MIDI_OUTPUT_H
