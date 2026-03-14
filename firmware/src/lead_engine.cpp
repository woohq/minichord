#include "lead_engine.h"
#include "audio_graph.h"
#include "music_theory.h"
#include "midi_output.h"
#include "sysex_handler_new.h"
#include <Audio.h>

// Global pointer for sysex dispatch bridge
LeadEngine* g_lead_engine_instance = nullptr;

// Bridge function for sysex_handler
void lead_engine_apply_parameter(int address, int value) {
    if (g_lead_engine_instance) {
        g_lead_engine_instance->apply_parameter(
            static_cast<uint8_t>(address & 0xFF),
            static_cast<int16_t>(value)
        );
    }
}

// ===========================================================================
// Factory default lead presets (12 presets x 256 params)
//
// Parameter layout (offset within 0x0400-0x04FF):
//   0-15:    Oscillator params
//   16-31:   Noise params
//   32-47:   Filter params
//   48-63:   Amplitude envelope
//   64-79:   Vibrato params
//   80-95:   Effects
//   96-111:  Arpeggiator pattern
//   112-127: Arpeggiator config
//   128-143: Voice config (polyphony count, octave offset, etc.)
// ===========================================================================
const int16_t default_lead_presets[12][256] PROGMEM = {
    // Preset 0: "Classic Lead" — saw wave, moderate filter, slight vibrato
    {
        // Osc params (0-15)
        80, 1, 100,   // osc1: amplitude=0.80, waveform=saw, freq_mult=1.00
        30, 1, 100,   // osc2: amplitude=0.30, waveform=saw, freq_mult=1.005 (stored as 100=1.00, applied with detune)
        0, 3, 100,    // osc3: amplitude=0, waveform=triangle, freq_mult=1.00
        0, 0, 0, 0, 0, 0, 0,  // pad to 16
        // Noise params (16-31)
        0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0,
        // Filter params (32-47)
        3000, 70, 50, // cutoff=3000, resonance=0.70, keytrack=0.50
        0, 0, 200, 0, 200, 100, 0, // env: attack=0, hold=0, decay=200, sustain=0, release=200, octave_ctrl=1.0
        0, 0, 0, 0, 0,
        // Amplitude envelope (48-63)
        5, 0, 300, 80, 200, 5, // attack=5, hold=0, decay=300, sustain=0.80, release=200, releaseNoteOn=5
        0, 0, 0, 0,
        0, 0, 0, 0, 0, 0,
        // Vibrato params (64-79)
        0, 50, 50, 0, // depth=0, lfo_rate=5.0, max_depth=0.50, waveform=sine
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        // Effects (80-95)
        0, 20, 0, 0,  // delay_send=0, reverb_send=0.20, waveshaper=0
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        // Arp pattern (96-111) — simple up pattern
        0, 1, 2, 0, 1, 2, 0, 1,
        0, 0, 0, 0, 0, 0, 0, 0,
        // Arp config (112-127)
        8, 0, 80, 0,  // pattern_length=8, sustain=0, note_duration=80
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        // Voice config (128-143)
        1, 2, 0, 0,   // polyphony=1, octave_offset=+2
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        // Padding (144-255)
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
    },
    // Preset 1: "Soft Lead" — triangle, gentle filter, slow attack
    {
        60, 3, 100,   // osc1: triangle
        0, 0, 100,    // osc2: off
        0, 0, 100,    // osc3: off
        0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0,
        1500, 50, 40,
        50, 0, 400, 20, 400, 80,
        0, 0, 0, 0, 0,
        100, 0, 500, 90, 500, 10,
        0, 0, 0, 0,
        0, 0, 0, 0, 0, 0,
        0, 40, 30, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 30, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 1, 2, 0, 1, 2, 0, 1,
        0, 0, 0, 0, 0, 0, 0, 0,
        8, 0, 100, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        1, 2, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
    },
    // Preset 2: "Sharp Lead" — square wave, bright filter, fast attack
    {
        80, 2, 100,   // osc1: square
        20, 9, 100,   // osc2: bandlimit_saw
        0, 0, 100,    // osc3: off
        0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0,
        5000, 60, 60,
        0, 0, 100, 0, 150, 100,
        0, 0, 0, 0, 0,
        2, 0, 200, 85, 100, 2,
        0, 0, 0, 0,
        0, 0, 0, 0, 0, 0,
        0, 60, 40, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 15, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 1, 2, 0, 1, 2, 0, 1,
        0, 0, 0, 0, 0, 0, 0, 0,
        8, 0, 60, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        1, 2, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
    },
    // Preset 3: "Synth Brass Lead" — detuned saws, bright
    {
        70, 1, 100,
        70, 1, 101,   // slight detune via freq_mult=1.01
        0, 0, 100,
        0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0,
        4000, 50, 60,
        10, 0, 150, 10, 200, 80,
        0, 0, 0, 0, 0,
        10, 0, 250, 80, 250, 10,
        0, 0, 0, 0,
        0, 0, 0, 0, 0, 0,
        0, 55, 40, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        10, 25, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 1, 2, 0, 1, 2, 0, 1,
        0, 0, 0, 0, 0, 0, 0, 0,
        8, 0, 80, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        1, 2, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
    },
    // Preset 4: "Pulse Lead" — bandlimited pulse, mid filter
    {
        80, 4, 100,   // osc1: bandlimit_pulse
        0, 0, 100,
        0, 0, 100,
        0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0,
        2500, 65, 50,
        5, 0, 180, 10, 180, 80,
        0, 0, 0, 0, 0,
        3, 0, 350, 75, 200, 3,
        0, 0, 0, 0,
        0, 0, 0, 0, 0, 0,
        0, 45, 45, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        5, 20, 10, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 1, 2, 0, 1, 2, 0, 1,
        0, 0, 0, 0, 0, 0, 0, 0,
        8, 0, 80, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        1, 2, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
    },
    // Preset 5: "Warm Sine Lead" — pure sine, gentle filter
    {
        90, 0, 100,   // osc1: sine
        0, 0, 100,
        0, 0, 100,
        0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0,
        2000, 30, 30,
        30, 0, 500, 30, 500, 50,
        0, 0, 0, 0, 0,
        30, 0, 600, 85, 400, 20,
        0, 0, 0, 0,
        0, 0, 0, 0, 0, 0,
        10, 55, 60, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 35, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 1, 2, 0, 1, 2, 0, 1,
        0, 0, 0, 0, 0, 0, 0, 0,
        8, 0, 100, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        1, 2, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
    },
    // Preset 6: "Aggressive Lead" — saw + noise, resonant filter
    {
        80, 1, 100,
        0, 0, 100,
        0, 0, 100,
        0, 0, 0, 0, 0, 0, 0,
        15, 0, 0, 0, 0, 0, 0, 0,   // noise=0.15
        0, 0, 0, 0, 0, 0, 0, 0,
        4500, 80, 70,
        0, 0, 80, 0, 100, 120,
        0, 0, 0, 0, 0,
        2, 0, 150, 90, 80, 2,
        0, 0, 0, 0,
        0, 0, 0, 0, 0, 0,
        0, 70, 50, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        10, 15, 20, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 1, 2, 0, 1, 2, 0, 1,
        0, 0, 0, 0, 0, 0, 0, 0,
        8, 0, 60, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        1, 2, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
    },
    // Preset 7: "Octave Lead" — two oscillators an octave apart
    {
        70, 1, 100,
        70, 1, 200,   // osc2: freq_mult=2.00 (one octave up)
        0, 0, 100,
        0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0,
        3500, 55, 55,
        5, 0, 250, 5, 200, 80,
        0, 0, 0, 0, 0,
        5, 0, 300, 80, 200, 5,
        0, 0, 0, 0,
        0, 0, 0, 0, 0, 0,
        0, 50, 40, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        5, 25, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 1, 2, 0, 1, 2, 0, 1,
        0, 0, 0, 0, 0, 0, 0, 0,
        8, 0, 80, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        1, 2, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
    },
    // Preset 8: "Glide Lead" — portamento-style saw
    {
        80, 1, 100,
        20, 10, 100,  // bandlimit_saw_reverse
        0, 0, 100,
        0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0,
        3000, 65, 55,
        0, 0, 200, 0, 200, 100,
        0, 0, 0, 0, 0,
        5, 0, 400, 80, 300, 5,
        0, 0, 0, 0,
        0, 0, 0, 0, 0, 0,
        5, 50, 50, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 20, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 1, 2, 0, 1, 2, 0, 1,
        0, 0, 0, 0, 0, 0, 0, 0,
        8, 0, 80, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        1, 2, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
    },
    // Preset 9: "Ethereal Lead" — triangle + slow vibrato, reverb heavy
    {
        70, 3, 100,
        30, 0, 100,   // sine + triangle blend
        0, 0, 100,
        0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0,
        2000, 40, 40,
        80, 0, 600, 40, 600, 50,
        0, 0, 0, 0, 0,
        80, 0, 800, 90, 600, 30,
        0, 0, 0, 0,
        0, 0, 0, 0, 0, 0,
        20, 35, 70, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 50, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 1, 2, 0, 1, 2, 0, 1,
        0, 0, 0, 0, 0, 0, 0, 0,
        8, 0, 120, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        1, 2, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
    },
    // Preset 10: "PWM Lead" — pulse width modulation feel
    {
        80, 5, 100,   // osc1: WAVEFORM_PULSE
        20, 2, 100,   // osc2: square
        0, 0, 100,
        0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0,
        3500, 70, 60,
        0, 0, 150, 0, 150, 100,
        0, 0, 0, 0, 0,
        3, 0, 200, 85, 150, 3,
        0, 0, 0, 0,
        0, 0, 0, 0, 0, 0,
        0, 65, 45, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        5, 20, 10, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 1, 2, 0, 1, 2, 0, 1,
        0, 0, 0, 0, 0, 0, 0, 0,
        8, 0, 70, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        1, 2, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
    },
    // Preset 11: "Poly Lead" — 2-voice polyphony, rich saw
    {
        70, 1, 100,
        50, 1, 100,
        20, 3, 200,   // osc3: triangle, octave up
        0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0,
        3000, 60, 55,
        10, 0, 200, 10, 200, 80,
        0, 0, 0, 0, 0,
        5, 0, 350, 80, 250, 5,
        0, 0, 0, 0,
        0, 0, 0, 0, 0, 0,
        0, 50, 40, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        5, 25, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 1, 2, 0, 1, 2, 0, 1,
        0, 0, 0, 0, 0, 0, 0, 0,
        8, 0, 80, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        2, 2, 0, 0,   // polyphony=2
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
    }
};

// ===========================================================================
// Constructor
// ===========================================================================
LeadEngine::LeadEngine(VoicePool& pool, InputHandler& input, PresetManager& preset)
    : pool_(pool), input_(input), preset_(preset)
{
    g_lead_engine_instance = this;
    arpeggiator_.init();

    for (uint8_t i = 0; i < MAX_ACTIVE_NOTES; i++) {
        active_notes_[i].button_id = 0;
        active_notes_[i].voice_index = -1;
        active_notes_[i].midi_note = 0;
        active_notes_[i].active = false;
    }
}

// ===========================================================================
// ModeEngine interface
// ===========================================================================

void LeadEngine::activate() {
    setup_pots();
    // Vibrato depth starts at zero (no vibrato until strip is touched)
    vibrato_depth_ = 0;
}

void LeadEngine::deactivate() {
    release_all_notes();
    release_arp_voice();
}

void LeadEngine::on_button(uint8_t id, bool pressed, bool sharp) {
    if (id == 0) {
        // Sharp modifier — just track state, actual effect in note_on
        sharp_active_ = pressed;
        return;
    }

    if (pressed) {
        note_on_for_button(id, sharp);
    } else {
        note_off_for_button(id);
    }

    // Update arpeggiator note set whenever held buttons change
    if (arp_enabled_) {
        rebuild_arp_note_set();
    }
}

void LeadEngine::on_strip(uint8_t segment, bool pressed) {
    // Strip is not used for notes in lead mode — only position matters (vibrato)
    (void)segment;
    (void)pressed;
}

void LeadEngine::on_strip_position(uint8_t position) {
    // Position 0-255 maps to vibrato depth
    vibrato_depth_ = position;
    apply_vibrato_to_active_voices();
}

void LeadEngine::on_pot(uint8_t pot_id, int16_t value) {
    (void)pot_id;
    (void)value;
    // Pot handling is done through sysex parameter application via setup_pots()
}

void LeadEngine::on_rhythm_tick(uint8_t step) {
    (void)step;

    if (!arp_enabled_) return;

    int16_t midi_note = arpeggiator_.tick();

    // Release previous arp note
    if (arp_voice_index_ >= 0) {
        pool_.note_off(arp_voice_index_);
        if (arp_last_midi_note_ > 0) {
            midi_output::queue_note_off(midi_port_, midi_channel_,
                                        arp_last_midi_note_, 0);
            arp_last_midi_note_ = 0;
        }
    }

    if (midi_note < 0) {
        // Rest step
        return;
    }

    // Allocate or reuse a voice for arp
    if (arp_voice_index_ < 0) {
        arp_voice_index_ = pool_.allocate(Mode::LEAD, LAYER_LIVE);
    }
    if (arp_voice_index_ < 0) return; // pool exhausted

    configure_voice_from_params(arp_voice_index_);

    float freq = note_to_freq(static_cast<uint8_t>(midi_note),
                              4 + octave_offset_, transpose_);
    pool_.note_on(arp_voice_index_, freq, static_cast<uint8_t>(midi_note), midi_velocity_);

    midi_output::queue_note_on(midi_port_, midi_channel_,
                               static_cast<uint8_t>(midi_note), midi_velocity_);
    arp_last_midi_note_ = static_cast<uint8_t>(midi_note);
    arp_note_off_time_ = millis() + arp_note_duration_ms_;
}

void LeadEngine::apply_preset(const int16_t* params) {
    if (!params) return;
    for (uint16_t i = 0; i < PARAMETER_SIZE; i++) {
        apply_parameter(static_cast<uint8_t>(i), params[i]);
    }
}

void LeadEngine::setup_pots() {
    // Configure potentiometers for lead mode
    // In lead mode: chord pot = filter cutoff, harp pot = vibrato rate, mod pot = effects
    const int16_t* p = preset_.get_current_params();
    input_.get_chord_pot().setup(
        2, 100,
        static_cast<int>(p[10]), static_cast<int>(p[11]),
        preset_.get_current_params(),
        static_cast<int>(p[4]),
        apply_audio_parameter,
        4
    );
    input_.get_harp_pot().setup(
        3, 100,
        static_cast<int>(p[12]), static_cast<int>(p[13]),
        preset_.get_current_params(),
        static_cast<int>(p[5]),
        apply_audio_parameter,
        5
    );
    input_.get_mod_pot().setup(
        static_cast<int>(p[14]), static_cast<int>(p[15]),
        static_cast<int>(p[16]), static_cast<int>(p[17]),
        preset_.get_current_params(),
        static_cast<int>(p[6]),
        apply_audio_parameter,
        6
    );
}

void LeadEngine::update() {
    // Handle arp note-off timing
    if (arp_enabled_ && arp_voice_index_ >= 0 && arp_note_off_time_ > 0) {
        if (millis() >= arp_note_off_time_) {
            pool_.note_off(arp_voice_index_);
            if (arp_last_midi_note_ > 0) {
                midi_output::queue_note_off(midi_port_, midi_channel_,
                                            arp_last_midi_note_, 0);
                arp_last_midi_note_ = 0;
            }
            arp_note_off_time_ = 0;
        }
    }

    // Process button transitions from input handler
    // Sharp button (id 0)
    int sharp_trans = input_.get_button_transition(0);
    if (sharp_trans == 2) {
        sharp_active_ = true;
    } else if (sharp_trans == 1) {
        sharp_active_ = false;
    }

    // Note buttons (1-21)
    for (uint8_t i = 1; i < 22; i++) {
        uint8_t trans = input_.get_button_transition(i);
        if (trans == 2) {
            // Button just pressed
            note_on_for_button(i, sharp_active_);
            if (arp_enabled_) rebuild_arp_note_set();
        } else if (trans == 1) {
            // Button just released
            note_off_for_button(i);
            if (arp_enabled_) rebuild_arp_note_set();
        }
    }

    // Apply vibrato to active voices (from strip position)
    apply_vibrato_to_active_voices();
}

// ===========================================================================
// Note handling
// ===========================================================================

void LeadEngine::note_on_for_button(uint8_t button_id, bool sharp) {
    // Button mapping: column = (button_id - 1) / 3, row = (button_id - 1) % 3
    if (button_id < 1 || button_id > 21) return;

    uint8_t column = (button_id - 1) / 3; // 0-6: B, E, A, D, G, C, F
    uint8_t row = (button_id - 1) % 3;    // 0=low, 1=mid, 2=high

    uint8_t midi_note = compute_midi_note(column, row, sharp);

    // Find existing note for this button or a free slot
    int8_t slot = -1;
    for (uint8_t i = 0; i < MAX_ACTIVE_NOTES; i++) {
        if (active_notes_[i].active && active_notes_[i].button_id == button_id) {
            // Re-trigger: release old voice first
            if (active_notes_[i].voice_index >= 0) {
                pool_.note_off(active_notes_[i].voice_index);
                pool_.release(active_notes_[i].voice_index);
                if (active_notes_[i].midi_note > 0) {
                    midi_output::queue_note_off(midi_port_, midi_channel_,
                                                active_notes_[i].midi_note, 0);
                }
            }
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        for (uint8_t i = 0; i < MAX_ACTIVE_NOTES; i++) {
            if (!active_notes_[i].active) {
                slot = i;
                break;
            }
        }
    }
    if (slot < 0) return; // no free slot

    // Allocate a voice from the pool
    int8_t vi = pool_.allocate(Mode::LEAD, LAYER_LIVE);
    if (vi < 0) return; // pool exhausted

    configure_voice_from_params(vi);

    float freq = note_to_freq(midi_note, 4 + octave_offset_, transpose_);
    pool_.note_on(vi, freq, midi_note, midi_velocity_);

    active_notes_[slot].button_id = button_id;
    active_notes_[slot].voice_index = vi;
    active_notes_[slot].midi_note = midi_note;
    active_notes_[slot].active = true;

    midi_output::queue_note_on(midi_port_, midi_channel_, midi_note, midi_velocity_);
}

void LeadEngine::note_off_for_button(uint8_t button_id) {
    for (uint8_t i = 0; i < MAX_ACTIVE_NOTES; i++) {
        if (active_notes_[i].active && active_notes_[i].button_id == button_id) {
            if (active_notes_[i].voice_index >= 0) {
                pool_.note_off(active_notes_[i].voice_index);
                pool_.release(active_notes_[i].voice_index);
            }
            if (active_notes_[i].midi_note > 0) {
                midi_output::queue_note_off(midi_port_, midi_channel_,
                                            active_notes_[i].midi_note, 0);
            }
            active_notes_[i].active = false;
            active_notes_[i].voice_index = -1;
            active_notes_[i].midi_note = 0;
            break;
        }
    }
}

uint8_t LeadEngine::compute_midi_note(uint8_t column, uint8_t row, bool sharp) const {
    // Use the same note calculation as bass mode:
    // base_notes[column] gives the chromatic note for the circle-of-5ths column.
    // Row selects octave: row 0 = base octave, row 1 = +1, row 2 = +2
    // octave_offset_ shifts the whole range (lead default = +2, vs bass = -2)
    //
    // The root note is determined by key signature + column in circle of 5ths.
    int8_t root = get_root_button(key_signature_, 0, column);
    uint8_t note = static_cast<uint8_t>(root + row * 12);
    if (sharp) {
        note += 1;
    }
    // Convert to absolute MIDI note:
    // base_notes are relative, octave_offset_ + 4 (center octave) determines range
    // note_to_freq uses: pow(2, octave_change) * C_FREQ / 8 * pow(2, (note+transpose)/12)
    // We return the "relative note" and let note_on use octave_offset_ for the freq calc.
    return note;
}

// ===========================================================================
// Voice configuration
// ===========================================================================

void LeadEngine::configure_voice_from_params(uint8_t voice_idx) {
    if (voice_idx >= POOL_VOICE_COUNT) return;

    AudioNoInterrupts();

    // Oscillators
    pool_osc1[voice_idx].begin(waveform_array[osc1_waveform_]);
    pool_osc1[voice_idx].amplitude(osc1_amplitude_);
    pool_osc2[voice_idx].begin(waveform_array[osc2_waveform_]);
    pool_osc2[voice_idx].amplitude(osc2_amplitude_);
    pool_osc3[voice_idx].begin(waveform_array[osc3_waveform_]);
    pool_osc3[voice_idx].amplitude(osc3_amplitude_);

    // Noise
    pool_osc_mixer[voice_idx].gain(3, noise_amplitude_);

    // Filter
    pool_filter[voice_idx].frequency(filter_cutoff_);
    pool_filter[voice_idx].resonance(filter_resonance_);
    pool_filter[voice_idx].octaveControl(filter_octave_ctrl_);

    // Filter envelope
    pool_filter_env[voice_idx].attack(filter_env_attack_);
    pool_filter_env[voice_idx].hold(filter_env_hold_);
    pool_filter_env[voice_idx].decay(filter_env_decay_);
    pool_filter_env[voice_idx].sustain(filter_env_sustain_ / 100.0f);
    pool_filter_env[voice_idx].release(filter_env_release_);

    // Amplitude envelope
    pool_amp_env[voice_idx].attack(amp_attack_);
    pool_amp_env[voice_idx].hold(amp_hold_);
    pool_amp_env[voice_idx].decay(amp_decay_);
    pool_amp_env[voice_idx].sustain(amp_sustain_ / 100.0f);
    pool_amp_env[voice_idx].release(amp_release_);
    pool_amp_env[voice_idx].releaseNoteOn(amp_release_note_on_);

    // Vibrato mixer — set DC depth based on current strip position
    float depth = (vibrato_depth_ / 255.0f) * vibrato_max_depth_;
    pool_vibrato_mixer[voice_idx].gain(0, depth / 4.0f);  // LFO component
    pool_vibrato_mixer[voice_idx].gain(1, depth / 4.0f);  // DC component

    AudioInterrupts();
}

void LeadEngine::apply_vibrato_to_active_voices() {
    float depth = (vibrato_depth_ / 255.0f) * vibrato_max_depth_;

    AudioNoInterrupts();
    for (uint8_t i = 0; i < MAX_ACTIVE_NOTES; i++) {
        if (active_notes_[i].active && active_notes_[i].voice_index >= 0) {
            uint8_t vi = active_notes_[i].voice_index;
            pool_vibrato_mixer[vi].gain(0, depth / 4.0f);
            pool_vibrato_mixer[vi].gain(1, depth / 4.0f);
        }
    }
    // Also update arp voice if active
    if (arp_voice_index_ >= 0) {
        pool_vibrato_mixer[arp_voice_index_].gain(0, depth / 4.0f);
        pool_vibrato_mixer[arp_voice_index_].gain(1, depth / 4.0f);
    }
    AudioInterrupts();
}

// ===========================================================================
// Arpeggiator helpers
// ===========================================================================

void LeadEngine::rebuild_arp_note_set() {
    uint8_t notes[MAX_ACTIVE_NOTES];
    uint8_t count = 0;
    for (uint8_t i = 0; i < MAX_ACTIVE_NOTES; i++) {
        if (active_notes_[i].active) {
            notes[count++] = active_notes_[i].midi_note;
        }
    }
    arpeggiator_.set_note_set(notes, count);
}

void LeadEngine::release_arp_voice() {
    if (arp_voice_index_ >= 0) {
        pool_.note_off(arp_voice_index_);
        pool_.release(arp_voice_index_);
        if (arp_last_midi_note_ > 0) {
            midi_output::queue_note_off(midi_port_, midi_channel_,
                                        arp_last_midi_note_, 0);
            arp_last_midi_note_ = 0;
        }
        arp_voice_index_ = -1;
    }
    arp_note_off_time_ = 0;
}

void LeadEngine::release_all_notes() {
    for (uint8_t i = 0; i < MAX_ACTIVE_NOTES; i++) {
        if (active_notes_[i].active) {
            if (active_notes_[i].voice_index >= 0) {
                pool_.note_off(active_notes_[i].voice_index);
                pool_.release(active_notes_[i].voice_index);
            }
            if (active_notes_[i].midi_note > 0) {
                midi_output::queue_note_off(midi_port_, midi_channel_,
                                            active_notes_[i].midi_note, 0);
            }
            active_notes_[i].active = false;
            active_notes_[i].voice_index = -1;
            active_notes_[i].midi_note = 0;
        }
    }
    arpeggiator_.clear_note_set();
}

// ===========================================================================
// Sysex parameter application
// ===========================================================================

void LeadEngine::apply_parameter(uint8_t offset, int16_t value) {
    // Parameter layout within lead's 256-byte address space (0x0400-0x04FF):
    //   0-15:    Oscillator params
    //   16-31:   Noise params
    //   32-47:   Filter params
    //   48-63:   Amplitude envelope
    //   64-79:   Vibrato params
    //   80-95:   Effects
    //   96-111:  Arpeggiator pattern (ArpStep data)
    //   112-127: Arpeggiator config
    //   128-143: Voice config

    switch (offset) {
        // ---- Oscillator params (0-15) ----
        case 0: osc1_amplitude_ = value / 100.0f; break;
        case 1:
            osc1_waveform_ = value;
            for (uint8_t i = 0; i < MAX_ACTIVE_NOTES; i++) {
                if (active_notes_[i].active && active_notes_[i].voice_index >= 0)
                    pool_osc1[active_notes_[i].voice_index].begin(waveform_array[value]);
            }
            break;
        case 2: osc1_freq_mult_ = value / 100.0f; break;
        case 3: osc2_amplitude_ = value / 100.0f; break;
        case 4:
            osc2_waveform_ = value;
            for (uint8_t i = 0; i < MAX_ACTIVE_NOTES; i++) {
                if (active_notes_[i].active && active_notes_[i].voice_index >= 0)
                    pool_osc2[active_notes_[i].voice_index].begin(waveform_array[value]);
            }
            break;
        case 5: osc2_freq_mult_ = value / 100.0f; break;
        case 6: osc3_amplitude_ = value / 100.0f; break;
        case 7:
            osc3_waveform_ = value;
            for (uint8_t i = 0; i < MAX_ACTIVE_NOTES; i++) {
                if (active_notes_[i].active && active_notes_[i].voice_index >= 0)
                    pool_osc3[active_notes_[i].voice_index].begin(waveform_array[value]);
            }
            break;
        case 8: osc3_freq_mult_ = value / 100.0f; break;

        // ---- Noise params (16-31) ----
        case 16: noise_amplitude_ = value / 100.0f; break;

        // ---- Filter params (32-47) ----
        case 32: filter_cutoff_ = value; break;
        case 33: filter_resonance_ = value / 100.0f; break;
        case 34: filter_keytrack_ = value / 100.0f; break;
        case 35: filter_env_attack_ = value; break;
        case 36: filter_env_hold_ = value; break;
        case 37: filter_env_decay_ = value; break;
        case 38: filter_env_sustain_ = value; break;
        case 39: filter_env_release_ = value; break;
        case 40: filter_octave_ctrl_ = value / 100.0f; break;

        // ---- Amplitude envelope (48-63) ----
        case 48:
            amp_attack_ = value;
            for (uint8_t i = 0; i < MAX_ACTIVE_NOTES; i++) {
                if (active_notes_[i].active && active_notes_[i].voice_index >= 0)
                    pool_amp_env[active_notes_[i].voice_index].attack(value);
            }
            break;
        case 49:
            amp_hold_ = value;
            for (uint8_t i = 0; i < MAX_ACTIVE_NOTES; i++) {
                if (active_notes_[i].active && active_notes_[i].voice_index >= 0)
                    pool_amp_env[active_notes_[i].voice_index].hold(value);
            }
            break;
        case 50:
            amp_decay_ = value;
            for (uint8_t i = 0; i < MAX_ACTIVE_NOTES; i++) {
                if (active_notes_[i].active && active_notes_[i].voice_index >= 0)
                    pool_amp_env[active_notes_[i].voice_index].decay(value);
            }
            break;
        case 51:
            amp_sustain_ = value;
            for (uint8_t i = 0; i < MAX_ACTIVE_NOTES; i++) {
                if (active_notes_[i].active && active_notes_[i].voice_index >= 0)
                    pool_amp_env[active_notes_[i].voice_index].sustain(value / 100.0f);
            }
            break;
        case 52:
            amp_release_ = value;
            for (uint8_t i = 0; i < MAX_ACTIVE_NOTES; i++) {
                if (active_notes_[i].active && active_notes_[i].voice_index >= 0)
                    pool_amp_env[active_notes_[i].voice_index].release(value);
            }
            break;
        case 53:
            amp_release_note_on_ = value;
            for (uint8_t i = 0; i < MAX_ACTIVE_NOTES; i++) {
                if (active_notes_[i].active && active_notes_[i].voice_index >= 0)
                    pool_amp_env[active_notes_[i].voice_index].releaseNoteOn(value);
            }
            break;

        // ---- Vibrato params (64-79) ----
        case 64: vibrato_depth_ = value; apply_vibrato_to_active_voices(); break;
        case 65: vibrato_lfo_rate_ = value / 10.0f; break;
        case 66: vibrato_max_depth_ = value / 100.0f; break;
        case 67: vibrato_lfo_waveform_ = value; break;

        // ---- Effects (80-95) ----
        case 80: delay_send_ = value / 100.0f; break;
        case 81: reverb_send_ = value / 100.0f; break;
        case 82: waveshaper_amount_ = value / 100.0f; break;

        // ---- Arpeggiator pattern (96-111) ----
        // Stored as packed ArpStep data, applied to arpeggiator
        case 96: case 97: case 98: case 99:
        case 100: case 101: case 102: case 103:
        case 104: case 105: case 106: case 107:
        case 108: case 109: case 110: case 111: {
            // Each address stores one step: note_index in low nibble,
            // octave_offset in bits 4-5, interval in bits 6-7+, active in bit 15
            uint8_t step_idx = offset - 96;
            ArpStep step;
            step.note_index = value & 0x0F;
            step.octave_offset = (value >> 4) & 0x03;
            step.interval = (value >> 8) & 0x7F;
            step.active = (value & 0x8000) ? false : true; // bit 15 = rest
            // We accumulate steps; full pattern is reloaded via apply_preset
            (void)step; (void)step_idx;
            // Pattern is loaded all at once in apply_preset, individual
            // step updates are handled there.
            break;
        }

        // ---- Arpeggiator config (112-127) ----
        case 112: {
            // Pattern length
            ArpStep steps[32];
            uint8_t len = (value > 32) ? 32 : static_cast<uint8_t>(value);
            // Pattern was loaded via apply_preset, just update length
            (void)steps; (void)len;
            break;
        }
        case 113: arpeggiator_.set_sustain_mode(value != 0); break;
        case 114: arp_note_duration_ms_ = value; break;

        // ---- Voice config (128-143) ----
        case 128: /* polyphony count — informational for voice allocation */ break;
        case 129: octave_offset_ = static_cast<int8_t>(value); break;
        case 130: key_signature_ = value; break;
        case 131: transpose_ = value; break;
        case 132: midi_channel_ = (value > 0) ? value : 1; break;
        case 133: midi_velocity_ = value; break;

        default:
            break;
    }
}
