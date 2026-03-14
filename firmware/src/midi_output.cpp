#include "midi_output.h"

namespace midi_output {

static MidiQueueEvent queue[MAX_QUEUE_SIZE];
static uint8_t queue_head = 0;
static uint8_t queue_count = 0;

void init() {
    queue_head = 0;
    queue_count = 0;
}

// Map layer_id to USB MIDI cable number
static uint8_t layer_to_cable(uint8_t layer_id) {
    if (layer_id == LAYER_LIVE) return CABLE_LIVE;
    if (layer_id < 8) return layer_id;
    return CABLE_LIVE;  // fallback
}

void queue_note_on(uint8_t port, uint8_t channel, uint8_t note, uint8_t velocity) {
    if (queue_count >= MAX_QUEUE_SIZE) return; // Drop if full
    uint8_t idx = (queue_head + queue_count) % MAX_QUEUE_SIZE;
    queue[idx].port = port;
    queue[idx].channel = channel;
    queue[idx].note = note;
    queue[idx].velocity = velocity;
    queue[idx].is_note_on = true;
    queue_count++;
}

void queue_note_off(uint8_t port, uint8_t channel, uint8_t note, uint8_t velocity) {
    if (queue_count >= MAX_QUEUE_SIZE) return;
    uint8_t idx = (queue_head + queue_count) % MAX_QUEUE_SIZE;
    queue[idx].port = port;
    queue[idx].channel = channel;
    queue[idx].note = note;
    queue[idx].velocity = velocity;
    queue[idx].is_note_on = false;
    queue_count++;
}

void queue_layer_note_on(uint8_t layer_id, uint8_t channel, uint8_t note, uint8_t velocity) {
    queue_note_on(layer_to_cable(layer_id), channel, note, velocity);
}

void queue_layer_note_off(uint8_t layer_id, uint8_t channel, uint8_t note, uint8_t velocity) {
    queue_note_off(layer_to_cable(layer_id), channel, note, velocity);
}

void flush() {
    while (queue_count > 0) {
        MidiQueueEvent& evt = queue[queue_head];
        if (evt.is_note_on) {
            usbMIDI.sendNoteOn(evt.note, evt.velocity, evt.channel, evt.port);
        } else {
            usbMIDI.sendNoteOff(evt.note, evt.velocity, evt.channel, evt.port);
        }
        queue_head = (queue_head + 1) % MAX_QUEUE_SIZE;
        queue_count--;
        delayMicroseconds(MIDI_BUFFER_DELAY_US);
    }
}

} // namespace midi_output
