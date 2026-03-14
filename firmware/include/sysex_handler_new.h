#ifndef SYSEX_HANDLER_NEW_H
#define SYSEX_HANDLER_NEW_H

#include <stdint.h>

// Forward declarations
class ChordEngine;
class PresetManager;
class InputHandler;

// Dispatch-based parameter application
// Section 0x00 = global, 0x01 = synth, etc.
// Backwards compat: addresses < 256 still work (legacy mapping)
void apply_audio_parameter(int address, int value);

// Initialize the sysex handler with pointers to subsystems
void sysex_handler_init(ChordEngine* chord, PresetManager* preset, InputHandler* input);

// Process control commands (save, load, wipe, report)
void control_command(uint8_t command, uint8_t parameter);

#endif // SYSEX_HANDLER_NEW_H
