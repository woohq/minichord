#ifndef SYSEX_HANDLER_NEW_H
#define SYSEX_HANDLER_NEW_H

#include <stdint.h>
#include "config.h"

// Forward declarations
class ChordEngine;
class ModeEngine;
class PresetManager;
class InputHandler;

// Dispatch-based parameter application
// Address space:
//   0x0000-0x00FF: Global (shared: reverb, key, transpose, LED, pots)
//   0x0100-0x01FF: Synth mode params (chord engine)
//   0x0200-0x02FF: Drum mode params
//   0x0300-0x03FF: Bass mode params
//   0x0400-0x04FF: Lead mode params
// Backwards compat: addresses < 256 still work (legacy mapping)
void apply_audio_parameter(int address, int value);

// Initialize the sysex handler with pointers to subsystems
void sysex_handler_init(ChordEngine* chord, PresetManager* preset, InputHandler* input);

// Register a mode engine for per-mode parameter dispatch.
// Modes: DRUM (section 0x02), BASS (section 0x03), LEAD (section 0x04).
// Synth/chord is registered via sysex_handler_init().
void register_mode_engine(Mode mode, ModeEngine* engine);

// Process control commands (save, load, wipe, report)
void control_command(uint8_t command, uint8_t parameter);

#endif // SYSEX_HANDLER_NEW_H
