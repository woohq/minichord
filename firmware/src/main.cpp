// Minichord Firmware — Modular Architecture
// main.cpp: Setup + main loop + dispatch.

#include <Arduino.h>
#include <Audio.h>
#include <Wire.h>
#include <SPI.h>

#include "config.h"
#include "types.h"
#include "audio_graph.h"
#include "voice_pool.h"
#include "chord_engine.h"
#include "drum_engine.h"
#include "bass_engine.h"
#include "lead_engine.h"
#include "arpeggiator.h"
#include "input_handler.h"
#include "preset_manager.h"
#include "sysex_handler_new.h"
#include "midi_output.h"
#include "music_theory.h"
#include "mode_manager.h"
#include "led_controller.h"
#include "loop_recorder.h"
#include "metronome.h"

// ---- Global Instances ----
InputHandler input_handler;
PresetManager preset_manager;
VoicePool voice_pool;
ChordEngine chord_engine(voice_pool, input_handler, preset_manager);
DrumEngine drum_engine(voice_pool, input_handler, preset_manager);
BassEngine bass_engine(voice_pool, input_handler, preset_manager);
LeadEngine lead_engine(voice_pool, input_handler, preset_manager);
ModeManager mode_manager;
LEDController led_controller;
LoopRecorder loop_recorder;
Metronome metronome;

// ---- Active Engine Tracking ----
ModeEngine* current_engine = &chord_engine;

// Helper to get the engine pointer for a given mode
static ModeEngine* engine_for_mode(Mode m) {
    switch (m) {
        case Mode::SYNTH: return &chord_engine;
        case Mode::DRUM:  return &drum_engine;
        case Mode::BASS:  return &bass_engine;
        case Mode::LEAD:  return &lead_engine;
        default:          return &chord_engine;
    }
}

// ---- State ----
bool sysex_controller_connected = false;
bool flag_save_needed = false;
float color_led_blink_val = 1.0f;
bool led_blinking_flag = false;

// ---- LED Helper ----
void set_led_color(float h, float s, float v) {
    double hh, p, q, t, ff;
    long i;
    double r, g, b;
    if (s <= 0.0) {
        analogWrite(R_LED_PIN, 0);
        analogWrite(G_LED_PIN, 0);
        analogWrite(B_LED_PIN, 0);
        return;
    }
    hh = h;
    if (hh >= 360.0) hh = 0.0;
    hh /= 60.0;
    i = (long)hh;
    ff = hh - i;
    p = v * (1.0 - s);
    q = v * (1.0 - (s * ff));
    t = v * (1.0 - (s * (1.0 - ff)));
    switch (i) {
        case 0: r = v; g = t; b = p; break;
        case 1: r = q; g = v; b = p; break;
        case 2: r = p; g = v; b = t; break;
        case 3: r = p; g = q; b = v; break;
        case 4: r = t; g = p; b = v; break;
        default: r = v; g = p; b = q; break;
    }
    analogWrite(R_LED_PIN, r * 200);
    analogWrite(G_LED_PIN, g * 115);
    analogWrite(B_LED_PIN, b * 70);
}

// ---- SysEx MIDI Processing ----
void processMIDI() {
    byte type = usbMIDI.getType();

    if (type == usbMIDI.SystemExclusive && usbMIDI.getSysExArrayLength() == 6) {
        sysex_controller_connected = true;
        const byte* data = usbMIDI.getSysExArray();
        int address = data[1] + 128 * data[2];
        if (address == 0) {
            control_command(data[3], data[4]);
        } else {
            int value = data[3] + 128 * data[4];
            preset_manager.set_param(address, value);
            apply_audio_parameter(address, value);
        }
    }

    // Route MIDI clock/start/stop to metronome for BPM sync
    if (type == usbMIDI.Clock) {
        metronome.on_midi_clock();
    } else if (type == usbMIDI.Start) {
        metronome.on_midi_start();
    } else if (type == usbMIDI.Stop) {
        metronome.on_midi_stop();
    }

    // Pass MIDI clock/start/stop to chord engine (only relevant in synth mode)
    if (mode_manager.get_current_mode() == Mode::SYNTH) {
        chord_engine.process_midi_input();
    }
}

// ---- Setup ----
void setup() {
    Serial.begin(9600);
    Serial.println("Initialising audio parameters");

    // Create pool voice AudioConnections (placement new, driven by POOL_VOICE_COUNT).
    // Must happen before AudioMemory() so the audio library sees all connections.
    audio_graph_init_pool_connections();

    AudioMemory(1000);

    // Initialize subsystems
    sysex_handler_init(&chord_engine, &preset_manager, &input_handler);
    midi_output::init();
    voice_pool.init();
    input_handler.init();
    preset_manager.set_apply_callback(apply_audio_parameter);
    preset_manager.init();

    // Register mode engines with sysex handler for per-mode parameter dispatch
    register_mode_engine(Mode::DRUM, &drum_engine);
    register_mode_engine(Mode::BASS, &bass_engine);
    register_mode_engine(Mode::LEAD, &lead_engine);

    // Initialize loop recorder and metronome
    loop_recorder.init(&voice_pool, &preset_manager);
    metronome.init();

    // Initialize mode manager and LED controller
    mode_manager.init();
    led_controller.init();

    // Wire ModeManager callbacks
    mode_manager.on_mode_change([](Mode m) {
        // Deactivate the old engine
        current_engine->deactivate();

        // Switch to the new engine
        current_engine = engine_for_mode(m);

        // Load the new engine's preset from flash (or factory default)
        uint8_t bank = preset_manager.get_mode_bank(m);
        if (m == Mode::SYNTH) {
            preset_manager.load_config(bank);
        } else {
            int16_t params[PARAMETER_SIZE];
            if (preset_manager.load_mode_preset(m, bank, params)) {
                current_engine->apply_preset(params);
            }
            // If load failed, engine uses its compiled-in defaults
        }

        // Activate the new engine
        current_engine->activate();

        // Update LEDs
        led_controller.set_mode(m, mode_manager.get_preset_index());
    });
    mode_manager.on_state_change([](AppState old_state, AppState new_state) {
        led_controller.set_state(new_state);
    });
    mode_manager.on_pattern_toggle([]() {
        // Each engine handles rhythm/pattern toggle differently.
        // ChordEngine: toggle rhythm mode via handle_hold_button()
        // DrumEngine: toggle pattern playback
        // BassEngine/LeadEngine: toggle arpeggiator
        Mode m = mode_manager.get_current_mode();
        switch (m) {
            case Mode::SYNTH:
                chord_engine.handle_hold_button();
                break;
            case Mode::DRUM:
                // DrumEngine handles pattern toggle via on_rhythm_tick
                // For now, call the same interface — the engine decides behavior
                break;
            case Mode::BASS:
                bass_engine.toggle_arp();
                break;
            case Mode::LEAD:
                lead_engine.toggle_arp();
                break;
        }
    });
    mode_manager.on_tap_tempo([](uint16_t bpm) {
        metronome.set_bpm(bpm);
    });
    mode_manager.on_metronome_toggle([]() {
        metronome.toggle();
    });
    mode_manager.on_start_recording([]() {
        loop_recorder.set_recording_mode(mode_manager.get_current_mode());
        loop_recorder.start_recording();
    });
    mode_manager.on_stop_recording([]() {
        loop_recorder.stop_recording();
    });
    mode_manager.on_discard_recording([]() {
        loop_recorder.discard_recording();
    });
    mode_manager.on_undo_layer([]() {
        loop_recorder.undo_last_layer();
        mode_manager.set_has_layers(loop_recorder.has_layers());
    });
    mode_manager.on_clear_all([]() {
        loop_recorder.clear_all();
        mode_manager.set_has_layers(false);
    });
    mode_manager.on_enter_loop_mgmt([]() {
        // Nothing extra needed — state machine handles the transition
    });
    mode_manager.on_exit_loop_mgmt([]() {
        // Nothing extra needed — state machine handles the transition
    });
    mode_manager.on_load_loop_slot([]() {
        uint8_t slot = loop_recorder.current_slot();
        if (loop_recorder.load_from_slot(slot)) {
            mode_manager.set_has_layers(loop_recorder.has_layers());
            loop_recorder.start_playback();
        }
    });
    mode_manager.on_save_loop_slot([]() {
        loop_recorder.save_to_slot(loop_recorder.current_slot());
    });
    mode_manager.on_show_undo_warning([](bool active) {
        led_controller.show_undo_warning(active);
    });
    mode_manager.on_show_clear_warning([](bool active) {
        led_controller.show_clear_warning(active);
    });

    // Static audio setup
    float ws[257];
    calculate_ws_array(ws, 1);
    chord_waveshape.shape(ws, 257);
    string_waveshape.shape(ws, 257);
    filter_dc.amplitude(1);
    string_delay_mix.gain(0, 1);
    chord_delay_mix.gain(0, 1);
    string_vibrato_mixer.gain(0, 0.5f);
    string_vibrato_mixer.gain(1, 0.5f);
    envelope_string_vibrato_dc.sustain(0);

    for (int i = 0; i < 3; i++) {
        string_mixer_array[i]->gain(0, 1); string_mixer_array[i]->gain(1, 1);
        string_mixer_array[i]->gain(2, 1); string_mixer_array[i]->gain(3, 1);
        transient_mixer_array[i]->gain(0, 1); transient_mixer_array[i]->gain(1, 1);
        transient_mixer_array[i]->gain(2, 1); transient_mixer_array[i]->gain(3, 1);
    }
    for (int i = 0; i < 4; i++) {
        transient_full_mix.gain(i, 1);
        all_string_mix.gain(i, 1);
    }
    for (int i = 0; i < 12; i++) {
        string_transient_envelope_array[i]->sustain(0);
    }
    all_string_mix.gain(3, 0.02f);

    // Metronome defaults
    metronome_osc.begin(WAVEFORM_SINE);
    metronome_osc.frequency(1000);
    metronome_osc.amplitude(0.0f);
    metronome_env.attack(1);
    metronome_env.decay(50);
    metronome_env.sustain(0);
    metronome_env.release(50);
    stereo_l_mixer.gain(3, 0.05f); // metronome low volume
    stereo_r_mixer.gain(3, 0.05f);

    // Load preset
    Serial.println("Loading the preset");
    preset_manager.load_config(0);

    // Activate synth mode
    chord_engine.activate();

    // Init harp notes
    // (chord_engine.activate() already does this)

    // Battery check
    if (input_handler.is_low_battery()) {
        led_blinking_flag = true;
        led_controller.set_battery_low(true);
    }

    // Set LED color from preset (legacy HSV) and sync LED controller
    set_led_color(chord_engine.get_led_hue(), 1.0f, 1.0f - chord_engine.get_led_attenuation());
    led_controller.set_mode(mode_manager.get_current_mode(), mode_manager.get_preset_index());
    led_controller.set_state(mode_manager.get_state());

    Serial.println("Initialisation complete");
    digitalWrite(_MUTE_PIN, HIGH);
}

// ---- Main Loop ----
void loop() {
    // Process incoming MIDI
    if (usbMIDI.read()) {
        processMIDI();
    }

    // Check sysex controller disconnect
    if (sysex_controller_connected && (USB1_PORTSC1, 7)) {
        sysex_controller_connected = false;
    }

    // Update all inputs
    input_handler.update();

    // Handle low battery LED
    uint8_t lbo = input_handler.get_lbo_transition();
    if (lbo == 1) {
        led_blinking_flag = true;
        led_controller.set_battery_low(true);
    } else if (lbo == 2) {
        led_blinking_flag = false;
        led_controller.set_battery_low(false);
        set_led_color(chord_engine.get_led_hue(), 1.0f, 1.0f - chord_engine.get_led_attenuation());
    }
    if (led_blinking_flag) {
        set_led_color(chord_engine.get_led_hue(), 1.0f, 0.6f + 0.4f * sinf(color_led_blink_val));
        color_led_blink_val += 0.005f;
    }

    // Feed inputs to mode manager for gesture detection & state machine
    {
        static bool prev_rhythm = false;
        bool rhythm_pressed = input_handler.is_rhythm_pressed();
        bool rhythm_was_pressed = prev_rhythm;
        bool sharp_held    = input_handler.is_sharp_held();
        bool up_held       = input_handler.is_up_pressed();
        bool down_held     = input_handler.is_down_pressed();
        bool up_down_held  = input_handler.is_up_down_held();
        // Detect if any note button or harp segment was just pressed this frame
        bool any_note = false;
        for (uint8_t i = 1; i <= 21; i++) {
            if (input_handler.get_button_transition(i) == 2) { any_note = true; break; }
        }
        if (!any_note) {
            for (uint8_t i = 0; i < 12; i++) {
                if (input_handler.get_harp_transition(i) == 2) { any_note = true; break; }
            }
        }

        mode_manager.process_inputs(rhythm_pressed, rhythm_was_pressed,
                                    sharp_held,
                                    up_held, down_held, up_down_held,
                                    any_note);
        prev_rhythm = rhythm_pressed;
    }

    // NOTE: chord_engine.handle_hold_button() is NOT called here.
    // The mode_manager handles the rhythm button gestures (long-press = arp/pattern toggle,
    // sharp+tap = standby, etc.) and fires callbacks. The on_pattern_toggle callback
    // at line 181 calls chord_engine.handle_hold_button() for synth mode.

    // Handle preset changes
    {
        Mode cur_mode = mode_manager.get_current_mode();

        if (input_handler.get_up_transition() > 1) {
            if (!sysex_controller_connected && flag_save_needed) {
                if (cur_mode == Mode::SYNTH) {
                    preset_manager.save_config(preset_manager.get_current_bank(), false);
                }
                // TODO: save per-mode presets for drum/bass/lead when dirty
            }

            int8_t cur_bank = preset_manager.get_mode_bank(cur_mode);
            int8_t next = (cur_bank + 1) % 12;

            if (cur_mode == Mode::SYNTH) {
                preset_manager.load_config(next);
                chord_engine.activate();
                set_led_color(chord_engine.get_led_hue(), 1.0f, 1.0f - chord_engine.get_led_attenuation());
            } else {
                preset_manager.set_mode_bank(cur_mode, next);
                int16_t params[PARAMETER_SIZE];
                if (preset_manager.load_mode_preset(cur_mode, next, params)) {
                    current_engine->apply_preset(params);
                }
                current_engine->activate();
            }
            flag_save_needed = false;
            led_controller.set_mode(cur_mode, next);
        }
        if (input_handler.get_down_transition() > 1) {
            if (!sysex_controller_connected && flag_save_needed) {
                if (cur_mode == Mode::SYNTH) {
                    preset_manager.save_config(preset_manager.get_current_bank(), false);
                }
            }

            int8_t cur_bank = preset_manager.get_mode_bank(cur_mode);
            int8_t prev = cur_bank - 1;
            if (prev < 0) prev = 11;

            if (cur_mode == Mode::SYNTH) {
                preset_manager.load_config(prev);
                chord_engine.activate();
                set_led_color(chord_engine.get_led_hue(), 1.0f, 1.0f - chord_engine.get_led_attenuation());
            } else {
                preset_manager.set_mode_bank(cur_mode, prev);
                int16_t params[PARAMETER_SIZE];
                if (preset_manager.load_mode_preset(cur_mode, prev, params)) {
                    current_engine->apply_preset(params);
                }
                current_engine->activate();
            }
            flag_save_needed = false;
            led_controller.set_mode(cur_mode, prev);
        }
    }

    // Handle potentiometers
    bool alternate = input_handler.is_sharp_held();
    flag_save_needed |= input_handler.get_chord_pot().update_parameter(alternate);
    flag_save_needed |= input_handler.get_harp_pot().update_parameter(alternate);
    flag_save_needed |= input_handler.get_mod_pot().update_parameter(alternate);

    // Update the currently active engine
    current_engine->update();

    // Update loop recorder (handles playback timing)
    loop_recorder.update();

    // Update metronome (handles click timing)
    metronome.update();

    // Keep mode manager in sync with loop state
    mode_manager.set_has_layers(loop_recorder.has_layers());

    // Auto-save recovery on low battery
    if (lbo == 1 && loop_recorder.has_layers()) {
        loop_recorder.save_recovery();
    }

    // Handle loop management slot navigation (Up/Down in LOOP_MGMT state)
    if (mode_manager.get_state() == AppState::LOOP_MGMT) {
        if (input_handler.get_up_transition() > 1) {
            loop_recorder.next_slot();
            led_controller.set_mode(mode_manager.get_current_mode(), loop_recorder.current_slot());
        }
        if (input_handler.get_down_transition() > 1) {
            loop_recorder.prev_slot();
            led_controller.set_mode(mode_manager.get_current_mode(), loop_recorder.current_slot());
        }
    }

    // Update LED controller (computes color, overlays, pulse animations)
    led_controller.update();

    // Flush MIDI output queue
    midi_output::flush();

    // Periodic audio memory & CPU profiling
    static uint32_t last_profile = 0;
    if (millis() - last_profile > 5000) {
        Serial.print("AudioMemory max: "); Serial.println(AudioMemoryUsageMax());
        Serial.print("CPU max: "); Serial.println(AudioProcessorUsageMax());
        last_profile = millis();
    }
}
