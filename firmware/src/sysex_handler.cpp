#include "sysex_handler_new.h"
#include "audio_graph.h"
#include "config.h"
#include "music_theory.h"
#include "preset_manager.h"
#include "input_handler.h"
#include "chord_engine.h"
#include <Arduino.h>

// Module pointers (set via sysex_handler_init)
static ChordEngine* g_chord_engine = nullptr;
static PresetManager* g_preset_manager = nullptr;
static InputHandler* g_input_handler = nullptr;

void sysex_handler_init(ChordEngine* chord, PresetManager* preset, InputHandler* input) {
    g_chord_engine = chord;
    g_preset_manager = preset;
    g_input_handler = input;
}

// Forward declare the chord engine parameter application
// The chord_engine applies synth-specific params (120-219 range)
extern void chord_engine_apply_parameter(int address, int value);

void apply_audio_parameter(int address, int value) {
    if (!g_preset_manager) return;

    // For now, all addresses are in the legacy 0-255 range.
    // Future: if address >= 0x0100, route to mode-specific handlers.

    switch (address) {
        // ---- LED ----
        case 20:
            // bank_led_hue — handled by chord_engine
            if (g_chord_engine) chord_engine_apply_parameter(address, value);
            break;
        case 32:
            // led_attenuation — handled by chord_engine
            if (g_chord_engine) chord_engine_apply_parameter(address, value);
            break;

        // ---- Global switching logic ----
        case 21: // retrigger_chord
        case 22: // change_held_strings
        case 23: // note_slash_level
        case 33: // barry_harris_mode
        case 34: // chord_frame_shift
        case 35: // key_signature_selection
        case 31: // flat_button_modifier
        case 98: // chromatic_harp_mode
            if (g_chord_engine) chord_engine_apply_parameter(address, value);
            break;

        // ---- Transpose ----
        case 30:
            if (g_chord_engine) chord_engine_apply_parameter(address, value);
            break;

        // ---- MIDI channels/ports ----
        case 106: // chord_channel
        case 107: // harp_channel
        case 108: // harp_port
            if (g_chord_engine) chord_engine_apply_parameter(address, value);
            break;

        // ---- Reverb (global) ----
        case 24: main_reverb.size(value / 100.0f); break;
        case 25: main_reverb.hidamp(value / 100.0f); break;
        case 26: main_reverb.lodamp(value / 100.0f); break;
        case 27: main_reverb.lowpass(value / 100.0f); break;
        case 28: main_reverb.diffusion(value / 100.0f); break;
        case 29: {
            // Pan — need to reference current params for stereo gain recalc
            if (g_chord_engine) chord_engine_apply_parameter(address, value);
            break;
        }

        // ---- Pot configuration ----
        case 10: g_input_handler->get_chord_pot().set_alternate(value); break;
        case 11: g_input_handler->get_chord_pot().set_alternate_range(value); break;
        case 12: g_input_handler->get_harp_pot().set_alternate(value); break;
        case 13: g_input_handler->get_harp_pot().set_alternate_range(value); break;
        case 14: g_input_handler->get_mod_pot().set_main(value); break;
        case 15: g_input_handler->get_mod_pot().set_main_range(value); break;
        case 16: g_input_handler->get_mod_pot().set_alternate(value); break;
        case 17: g_input_handler->get_mod_pot().set_alternate_range(value); break;
        case 4:
            g_input_handler->get_chord_pot().set_alternate_default(value);
            g_input_handler->get_chord_pot().force_update();
            break;
        case 5:
            g_input_handler->get_harp_pot().set_alternate_default(value);
            g_input_handler->get_harp_pot().force_update();
            break;
        case 6:
            g_input_handler->get_mod_pot().set_alternate_default(value);
            g_input_handler->get_mod_pot().force_update();
            break;
        case 7:
            g_preset_manager->set_param(7, VERSION_ID);
            break;

        // ---- Harp volume ----
        case 2:
            string_gain.amplitude(value / 100.0f, 100);
            if (g_chord_engine) chord_engine_apply_parameter(address, value);
            break;

        // ---- Chord volume ----
        case 3:
            chords_gain.amplitude(value / 100.0f, 100);
            if (g_chord_engine) chord_engine_apply_parameter(address, value);
            break;

        // ---- All harp params (40-105) ----
        case 40: case 41: case 42: case 43: case 44: case 45: case 46: case 47:
        case 48: case 49: case 50: case 51: case 52: case 53: case 54: case 55:
        case 56: case 57: case 58: case 59: case 60: case 61: case 62: case 63:
        case 64: case 65: case 66: case 67: case 68: case 69: case 70: case 71:
        case 72: case 73: case 74: case 75: case 76: case 77: case 78: case 79:
        case 80: case 81: case 82: case 83: case 84: case 85: case 86: case 87:
        case 88: case 89: case 90: case 91: case 92: case 93: case 94: case 95:
        case 96: case 97: case 99: case 100: case 101: case 102: case 103:
        case 104: case 105:
            if (g_chord_engine) chord_engine_apply_parameter(address, value);
            break;

        // ---- All chord/synth params (120-235) ----
        default:
            if (address >= 120 && address <= 235) {
                if (g_chord_engine) chord_engine_apply_parameter(address, value);
            }
            break;
    }
}

void control_command(uint8_t command, uint8_t parameter) {
    if (!g_preset_manager) return;

    switch (command) {
        case 0: { // Report all data
            Serial.println("Reporting all data");
            const int16_t* params = g_preset_manager->get_current_params();
            int8_t midi_data_array[PARAMETER_SIZE * 2];
            for (int i = 0; i < PARAMETER_SIZE; i++) {
                midi_data_array[2 * i] = params[i] % 128;
                midi_data_array[2 * i + 1] = params[i] / 128;
            }
            usbMIDI.sendSysEx(PARAMETER_SIZE * 2, (const uint8_t*)midi_data_array, 0);
            break;
        }
        case 1: { // Wipe memory
            Serial.println("Wiping memory");
            // Note: caller should handle muting
            break;
        }
        case 2: { // Save bank
            Serial.print("Saving to bank: ");
            Serial.println(parameter);
            g_preset_manager->save_config(parameter, false);
            break;
        }
        case 3: { // Save bank to default
            Serial.print("Saving default to bank: ");
            Serial.println(parameter);
            g_preset_manager->set_current_bank(parameter);
            g_preset_manager->save_config(parameter, true);
            break;
        }
        default:
            break;
    }
}
