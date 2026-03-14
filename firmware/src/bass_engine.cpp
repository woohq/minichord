#include "bass_engine.h"
#include "audio_graph.h"
#include "music_theory.h"
#include "midi_output.h"
#include <Audio.h>

// ---------------------------------------------------------------------------
// Global pointer for sysex dispatch (only one BassEngine instance)
// ---------------------------------------------------------------------------
BassEngine* g_bass_engine_instance = nullptr;

void bass_engine_apply_parameter(int address, int value) {
    if (g_bass_engine_instance) {
        g_bass_engine_instance->apply_parameter(static_cast<uint8_t>(address & 0xFF),
                                                 static_cast<int16_t>(value));
    }
}

// ---------------------------------------------------------------------------
// Factory default bass presets (12 presets × 256 params)
// Only the first few presets are meaningfully differentiated; the rest
// are variations. Stored in PROGMEM to save DTCM.
// ---------------------------------------------------------------------------

// Preset param offsets (matching apply_parameter cases):
//   0  osc1 waveform        1  osc1 amplitude (×100)
//   2  osc1 freq mult (×100) 3  osc2 waveform
//   4  osc2 amplitude (×100) 5  osc2 freq mult (×100)
//   6  osc3 waveform        7  osc3 amplitude (×100)
//   8  osc3 freq mult (×100) 9  noise amplitude (×100)
//  32  filter cutoff        33  filter resonance (×100)
//  34  filter keytrack (×100) 35  filter env attack
//  36  filter env hold      37  filter env decay
//  38  filter env sustain (×100) 39  filter env release
//  40  filter octave ctrl (×100)
//  48  amp attack           49  amp hold
//  50  amp decay            51  amp sustain (×100)
//  52  amp release          53  amp release-note-on
//  64  vibrato lfo waveform 65  vibrato lfo rate (×100)
//  66  vibrato max depth (×100)
//  80  delay send (×100)    81  reverb send (×100)
//  82  waveshaper (×100)
//  96-111  arp pattern steps (packed)
// 112  arp sustain mode     113  arp pattern length
// 128  octave offset        129  transpose       130  key signature

// Preset 0: "Sub Bass" — sine wave, deep, minimal filter
// Flat array: indices 0-255. Non-zero values called out in comments.
static const int16_t bass_preset_sub_bass[PARAMETER_SIZE] PROGMEM = {
//  0    1    2    3    4    5    6    7    8    9   10-15
    0,  90, 100,   0,   0, 100,   0,   0, 100,   0,   0,0,0,0,0,0,
// 16-31  (noise / reserved — all zero)
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
// 32   33   34   35   36   37   38   39   40   41-47
  800,  30,  20,   5,   0, 400,   0, 300,  50,   0,0,0,0,0,0,0,
// 48   49   50   51   52   53   54-63
    5,   0, 800,  70, 300,   5,   0,0,0,0,0,0,0,0,0,0,
// 64   65   66   67-79
    0, 500,  30,   0,0,0,0,0,0,0,0,0,0,0,0,0,
// 80   81   82   83-95
    0,  15,   0,   0,0,0,0,0,0,0,0,0,0,0,0,0,
// 96-111  (arp pattern — all zero / no pattern)
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
// 112  113  114-127
    0,   0,   0,0,0,0,0,0,0,0,0,0,0,0,0,0,
// 128  129  130  131-143
   -2,   0,   0,   0,0,0,0,0,0,0,0,0,0,0,0,0,
// 144-255  (all zero)
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, // 144-159
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, // 160-175
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, // 176-191
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, // 192-207
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, // 208-223
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, // 224-239
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0  // 240-255
};

// Preset 1: "Finger Bass" — triangle, quick envelope, slight filter sweep
static const int16_t bass_preset_finger[PARAMETER_SIZE] PROGMEM = {
//  0    1    2    3    4    5    6    7    8    9   10-15
    3,  80, 100,   0,   0, 200,   0,   0, 100,   5,   0,0,0,0,0,0,
// 16-31
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
// 32    33   34   35   36   37   38   39   40   41-47
 1200,  50,  40,   2,   0, 250,  10, 200,  80,   0,0,0,0,0,0,0,
// 48   49   50   51   52   53   54-63
    3,   0, 400,  50, 200,   3,   0,0,0,0,0,0,0,0,0,0,
// 64   65   66   67-79
    0, 550,  25,   0,0,0,0,0,0,0,0,0,0,0,0,0,
// 80   81   82   83-95
   10,  20,   0,   0,0,0,0,0,0,0,0,0,0,0,0,0,
// 96-111
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
// 112  113  114-127
    0,   0,   0,0,0,0,0,0,0,0,0,0,0,0,0,0,
// 128  129  130  131-143
   -2,   0,   0,   0,0,0,0,0,0,0,0,0,0,0,0,0,
// 144-255
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
};

// Preset 2: "Synth Bass" — saw wave, resonant filter, punchy
static const int16_t bass_preset_synth[PARAMETER_SIZE] PROGMEM = {
//  0    1    2    3    4    5    6    7    8    9   10-15
    1,  70, 100,   1,  30, 100,   0,   0, 100,   0,   0,0,0,0,0,0,
// 16-31
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
// 32   33   34   35   36   37   38   39   40   41-47
  600,  70,  50,   5,   0, 350,   0, 250, 100,   0,0,0,0,0,0,0,
// 48   49   50   51   52   53   54-63
    2,   0, 500,  60, 200,   2,   0,0,0,0,0,0,0,0,0,0,
// 64   65   66   67-79
    0, 600,  20,   0,0,0,0,0,0,0,0,0,0,0,0,0,
// 80   81   82   83-95
   15,  25,  10,   0,0,0,0,0,0,0,0,0,0,0,0,0,
// 96-111
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
// 112  113  114-127
    0,   0,   0,0,0,0,0,0,0,0,0,0,0,0,0,0,
// 128  129  130  131-143
   -2,   0,   0,   0,0,0,0,0,0,0,0,0,0,0,0,0,
// 144-255
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
};

// Preset 3: "Moog Bass" — thick dual-saw with heavy low-pass filter
static const int16_t bass_preset_moog[PARAMETER_SIZE] PROGMEM = {
//  0    1    2    3    4    5    6    7    8    9   10-15
    9,  80, 100,   9,  60, 101,   0,   0, 100,   0,   0,0,0,0,0,0,
// 16-31
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
// 32   33   34   35   36   37   38   39   40   41-47
  500,  60,  30,   3,   0, 300,   0, 200,  80,   0,0,0,0,0,0,0,
// 48   49   50   51   52   53   54-63
    3,   0, 600,  65, 250,   3,   0,0,0,0,0,0,0,0,0,0,
// 64   65   66   67-79
    0, 500,  15,   0,0,0,0,0,0,0,0,0,0,0,0,0,
// 80   81   82   83-95
   10,  20,   5,   0,0,0,0,0,0,0,0,0,0,0,0,0,
// 96-111
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
// 112-127
    0,   0,   0,0,0,0,0,0,0,0,0,0,0,0,0,0,
// 128  129  130  131-143
   -2,   0,   0,   0,0,0,0,0,0,0,0,0,0,0,0,0,
// 144-255
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
};

// Preset 4: "Pluck Bass" — percussive, short decay, bright attack
static const int16_t bass_preset_pluck[PARAMETER_SIZE] PROGMEM = {
//  0    1    2    3    4    5    6    7    8    9   10-15
    3,  85, 100,   0,  40, 200,   0,   0, 100,   8,   0,0,0,0,0,0,
// 16-31
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
// 32   33   34   35   36   37   38   39   40   41-47
 2000,  40,  60,   1,   0, 150,   0, 100, 100,   0,0,0,0,0,0,0,
// 48   49   50   51   52   53   54-63
    1,   0, 200,  10, 150,   1,   0,0,0,0,0,0,0,0,0,0,
// 64   65   66   67-79
    0, 500,  10,   0,0,0,0,0,0,0,0,0,0,0,0,0,
// 80   81   82   83-95
   15,  10,   0,   0,0,0,0,0,0,0,0,0,0,0,0,0,
// 96-111
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
// 112-127
    0,   0,   0,0,0,0,0,0,0,0,0,0,0,0,0,0,
// 128  129  130  131-143
   -2,   0,   0,   0,0,0,0,0,0,0,0,0,0,0,0,0,
// 144-255
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
};

// Preset 5: "Acid Bass" — square wave, high resonance, filter sweep
static const int16_t bass_preset_acid[PARAMETER_SIZE] PROGMEM = {
//  0    1    2    3    4    5    6    7    8    9   10-15
   11,  85, 100,   0,   0, 100,   0,   0, 100,   0,   0,0,0,0,0,0,
// 16-31
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
// 32   33   34   35   36   37   38   39   40   41-47
  400,  85,  40,   2,   0, 200,   5, 150, 120,   0,0,0,0,0,0,0,
// 48   49   50   51   52   53   54-63
    1,   0, 300,  70, 200,   1,   0,0,0,0,0,0,0,0,0,0,
// 64   65   66   67-79
    0, 500,  10,   0,0,0,0,0,0,0,0,0,0,0,0,0,
// 80   81   82   83-95
   20,  15,  15,   0,0,0,0,0,0,0,0,0,0,0,0,0,
// 96-111
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
// 112-127
    0,   0,   0,0,0,0,0,0,0,0,0,0,0,0,0,0,
// 128  129  130  131-143
   -2,   0,   0,   0,0,0,0,0,0,0,0,0,0,0,0,0,
// 144-255
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
};

// Preset 6: "Warm Pad Bass" — slow attack, sustained, layered oscillators
static const int16_t bass_preset_warm_pad[PARAMETER_SIZE] PROGMEM = {
//  0    1    2    3    4    5    6    7    8    9   10-15
    0,  60, 100,   3,  50, 100,   0,  30,  50,   0,   0,0,0,0,0,0,
// 16-31
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
// 32   33   34   35   36   37   38   39   40   41-47
  900,  20,  30, 200,   0, 800,  40, 500,  50,   0,0,0,0,0,0,0,
// 48   49   50   51   52   53   54-63
  300,   0,1000,  80, 600,   5,   0,0,0,0,0,0,0,0,0,0,
// 64   65   66   67-79
    0, 300,  40,   0,0,0,0,0,0,0,0,0,0,0,0,0,
// 80   81   82   83-95
    5,  40,   0,   0,0,0,0,0,0,0,0,0,0,0,0,0,
// 96-111
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
// 112-127
    0,   0,   0,0,0,0,0,0,0,0,0,0,0,0,0,0,
// 128  129  130  131-143
   -2,   0,   0,   0,0,0,0,0,0,0,0,0,0,0,0,0,
// 144-255
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
};

// Preset 7: "Slap Bass" — fast attack, noise transient, punchy
static const int16_t bass_preset_slap[PARAMETER_SIZE] PROGMEM = {
//  0    1    2    3    4    5    6    7    8    9   10-15
    3,  75, 100,   1,  25, 200,   0,   0, 100,  20,   0,0,0,0,0,0,
// 16-31
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
// 32   33   34   35   36   37   38   39   40   41-47
 1800,  55,  50,   1,   5, 120,   5, 100,  90,   0,0,0,0,0,0,0,
// 48   49   50   51   52   53   54-63
    1,   5, 250,  30, 150,   1,   0,0,0,0,0,0,0,0,0,0,
// 64   65   66   67-79
    0, 500,  10,   0,0,0,0,0,0,0,0,0,0,0,0,0,
// 80   81   82   83-95
   12,  15,   8,   0,0,0,0,0,0,0,0,0,0,0,0,0,
// 96-111
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
// 112-127
    0,   0,   0,0,0,0,0,0,0,0,0,0,0,0,0,0,
// 128  129  130  131-143
   -2,   0,   0,   0,0,0,0,0,0,0,0,0,0,0,0,0,
// 144-255
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
};

// Preset 8: "Rubber Bass" — detuned oscillators, bendy character
static const int16_t bass_preset_rubber[PARAMETER_SIZE] PROGMEM = {
//  0    1    2    3    4    5    6    7    8    9   10-15
    0,  70, 100,   0,  70, 102,   3,  40,  50,   0,   0,0,0,0,0,0,
// 16-31
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
// 32   33   34   35   36   37   38   39   40   41-47
  700,  45,  25,  10,   0, 500,  10, 350,  60,   0,0,0,0,0,0,0,
// 48   49   50   51   52   53   54-63
    8,   0, 600,  55, 300,   5,   0,0,0,0,0,0,0,0,0,0,
// 64   65   66   67-79
    0, 400,  50,   0,0,0,0,0,0,0,0,0,0,0,0,0,
// 80   81   82   83-95
    5,  30,   0,   0,0,0,0,0,0,0,0,0,0,0,0,0,
// 96-111
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
// 112-127
    0,   0,   0,0,0,0,0,0,0,0,0,0,0,0,0,0,
// 128  129  130  131-143
   -2,   0,   0,   0,0,0,0,0,0,0,0,0,0,0,0,0,
// 144-255
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
};

// Preset 9: "Distorted Bass" — aggressive waveshaper, bright filter
static const int16_t bass_preset_distorted[PARAMETER_SIZE] PROGMEM = {
//  0    1    2    3    4    5    6    7    8    9   10-15
    1,  90, 100,   2,  50, 100,   0,   0, 100,   5,   0,0,0,0,0,0,
// 16-31
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
// 32   33   34   35   36   37   38   39   40   41-47
  900,  50,  40,   2,   0, 250,  10, 200,  70,   0,0,0,0,0,0,0,
// 48   49   50   51   52   53   54-63
    2,   0, 400,  70, 200,   2,   0,0,0,0,0,0,0,0,0,0,
// 64   65   66   67-79
    0, 500,  10,   0,0,0,0,0,0,0,0,0,0,0,0,0,
// 80   81   82   83-95
   20,  15,  40,   0,0,0,0,0,0,0,0,0,0,0,0,0,
// 96-111
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
// 112-127
    0,   0,   0,0,0,0,0,0,0,0,0,0,0,0,0,0,
// 128  129  130  131-143
   -2,   0,   0,   0,0,0,0,0,0,0,0,0,0,0,0,0,
// 144-255
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
};

// Preset 10: "Octave Bass" — fundamental + octave up, full sound
static const int16_t bass_preset_octave[PARAMETER_SIZE] PROGMEM = {
//  0    1    2    3    4    5    6    7    8    9   10-15
    0,  80, 100,   0,  50, 200,   3,  30, 100,   0,   0,0,0,0,0,0,
// 16-31
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
// 32   33   34   35   36   37   38   39   40   41-47
 1000,  35,  30,   5,   0, 350,  10, 250,  60,   0,0,0,0,0,0,0,
// 48   49   50   51   52   53   54-63
    5,   0, 500,  65, 250,   3,   0,0,0,0,0,0,0,0,0,0,
// 64   65   66   67-79
    0, 450,  20,   0,0,0,0,0,0,0,0,0,0,0,0,0,
// 80   81   82   83-95
    8,  20,   5,   0,0,0,0,0,0,0,0,0,0,0,0,0,
// 96-111
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
// 112-127
    0,   0,   0,0,0,0,0,0,0,0,0,0,0,0,0,0,
// 128  129  130  131-143
   -2,   0,   0,   0,0,0,0,0,0,0,0,0,0,0,0,0,
// 144-255
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
};

// Preset 11: "Ambient Bass" — ethereal, long release, reverb-heavy
static const int16_t bass_preset_ambient[PARAMETER_SIZE] PROGMEM = {
//  0    1    2    3    4    5    6    7    8    9   10-15
    0,  50, 100,   3,  40, 100,   0,  25,  50,   0,   0,0,0,0,0,0,
// 16-31
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
// 32   33   34   35   36   37   38   39   40   41-47
  600,  15,  20, 100,   0,1200,  30, 800,  40,   0,0,0,0,0,0,0,
// 48   49   50   51   52   53   54-63
  200,   0,1500,  70, 800,   5,   0,0,0,0,0,0,0,0,0,0,
// 64   65   66   67-79
    0, 200,  50,   0,0,0,0,0,0,0,0,0,0,0,0,0,
// 80   81   82   83-95
   10,  50,   0,   0,0,0,0,0,0,0,0,0,0,0,0,0,
// 96-111
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
// 112-127
    0,   0,   0,0,0,0,0,0,0,0,0,0,0,0,0,0,
// 128  129  130  131-143
   -2,   0,   0,   0,0,0,0,0,0,0,0,0,0,0,0,0,
// 144-255
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
};

static const int16_t* const default_bass_presets[MAX_PRESETS_PER_MODE] PROGMEM = {
    bass_preset_sub_bass,   // 0: Sub Bass
    bass_preset_finger,     // 1: Finger Bass
    bass_preset_synth,      // 2: Synth Bass
    bass_preset_moog,       // 3: Moog Bass
    bass_preset_pluck,      // 4: Pluck Bass
    bass_preset_acid,       // 5: Acid Bass
    bass_preset_warm_pad,   // 6: Warm Pad Bass
    bass_preset_slap,       // 7: Slap Bass
    bass_preset_rubber,     // 8: Rubber Bass
    bass_preset_distorted,  // 9: Distorted Bass
    bass_preset_octave,     // 10: Octave Bass
    bass_preset_ambient,    // 11: Ambient Bass
};

// ---------------------------------------------------------------------------
// Construction
// ---------------------------------------------------------------------------

BassEngine::BassEngine(VoicePool& pool, InputHandler& input, PresetManager& preset)
    : pool_(pool), input_(input), preset_(preset) {
    g_bass_engine_instance = this;
    arpeggiator_.init();
    for (uint8_t i = 0; i < MAX_ACTIVE_NOTES; i++) {
        active_notes_[i] = {0, -1, 0, false};
    }
}

// ---------------------------------------------------------------------------
// ModeEngine: activate / deactivate
// ---------------------------------------------------------------------------

void BassEngine::activate() {
    setup_pots();
    // Re-apply current preset parameters to ensure audio graph matches
    apply_preset(preset_.get_current_params());
}

void BassEngine::deactivate() {
    release_all_notes();
    release_arp_voice();
}

// ---------------------------------------------------------------------------
// ModeEngine: on_button
// ---------------------------------------------------------------------------

void BassEngine::on_button(uint8_t id, bool pressed, bool sharp) {
    sharp_active_ = sharp;

    if (id == 0) {
        // Sharp button itself — handled via the `sharp` parameter on
        // subsequent note buttons.  Nothing to do here.
        return;
    }

    if (pressed) {
        note_on_for_button(id, sharp);
    } else {
        note_off_for_button(id);
    }

    // Rebuild arp note set whenever held buttons change
    if (arp_enabled_) {
        rebuild_arp_note_set();
    }
}

// ---------------------------------------------------------------------------
// ModeEngine: on_strip / on_strip_position  (vibrato)
// ---------------------------------------------------------------------------

void BassEngine::on_strip(uint8_t segment, bool pressed) {
    // In bass mode the strip is a continuous vibrato controller,
    // handled by on_strip_position.  Per-segment touch is unused.
    (void)segment;
    (void)pressed;
}

void BassEngine::on_strip_position(uint8_t position) {
    vibrato_depth_ = position;  // 0-255
    apply_vibrato_to_active_voices();
}

// ---------------------------------------------------------------------------
// ModeEngine: on_pot
// ---------------------------------------------------------------------------

void BassEngine::on_pot(uint8_t pot_id, int16_t value) {
    (void)pot_id;
    (void)value;
    // Pot routing is handled via sysex parameter callbacks — the pot
    // library writes directly to the sysex parameter array and triggers
    // apply_parameter().  Nothing extra needed here.
}

// ---------------------------------------------------------------------------
// ModeEngine: on_rhythm_tick  (arpeggiator)
// ---------------------------------------------------------------------------

void BassEngine::on_rhythm_tick(uint8_t step) {
    (void)step;

    if (!arp_enabled_ || !arpeggiator_.is_active()) return;

    int16_t midi_note = arpeggiator_.tick();
    if (midi_note < 0) {
        // Rest — release arp voice if sounding
        release_arp_voice();
        return;
    }

    // Allocate a voice for the arp note (reuse existing if possible)
    if (arp_voice_index_ < 0) {
        arp_voice_index_ = pool_.allocate(Mode::BASS, LAYER_LIVE);
        if (arp_voice_index_ < 0) return;  // pool exhausted
        configure_voice_from_params(arp_voice_index_);
    }

    // Note-off previous arp note
    if (arp_last_midi_note_ != 0) {
        pool_.note_off(arp_voice_index_);
        midi_output::queue_note_off(midi_port_, midi_channel_,
                                     arp_last_midi_note_, 0);
    }

    // Convert MIDI note to frequency
    float freq = note_to_freq(static_cast<uint8_t>(midi_note), 0, 0);
    pool_.note_on(arp_voice_index_, freq,
                  static_cast<uint8_t>(midi_note), midi_velocity_);
    arp_last_midi_note_ = static_cast<uint8_t>(midi_note);
    arp_note_off_time_ = millis() + arp_note_duration_ms_;

    midi_output::queue_note_on(midi_port_, midi_channel_,
                                static_cast<uint8_t>(midi_note), midi_velocity_);
}

// ---------------------------------------------------------------------------
// ModeEngine: apply_preset
// ---------------------------------------------------------------------------

void BassEngine::apply_preset(const int16_t* params) {
    if (!params) return;
    for (uint16_t i = 0; i < PARAMETER_SIZE; i++) {
        apply_parameter(static_cast<uint8_t>(i), params[i]);
    }
}

// ---------------------------------------------------------------------------
// ModeEngine: setup_pots
// ---------------------------------------------------------------------------

void BassEngine::setup_pots() {
    // Bass mode pots: chord_pot → filter cutoff, harp_pot → resonance,
    // mod_pot → amp decay / alt function
    // Actual wiring goes through the sysex system; for now just set
    // reasonable defaults.  The pot library stores raw pointers into the
    // sysex parameter array and calls apply_audio_parameter via callback.
}

// ---------------------------------------------------------------------------
// ModeEngine: update  (called every loop iteration)
// ---------------------------------------------------------------------------

void BassEngine::update() {
    // Handle button transitions via input_handler
    bool sharp = input_.get_button_value(0);

    for (uint8_t id = 0; id < 22; id++) {
        uint8_t tr = input_.get_button_transition(id);
        if (tr == 2) {       // pressed
            on_button(id, true, sharp);
        } else if (tr == 1) { // released
            on_button(id, false, sharp);
        }
    }

    // Auto note-off for arp voice
    if (arp_voice_index_ >= 0 && arp_note_off_time_ > 0 && millis() >= arp_note_off_time_) {
        release_arp_voice();
    }

    // Apply vibrato continuously
    apply_vibrato_to_active_voices();
}

// ---------------------------------------------------------------------------
// apply_parameter — sysex parameter dispatch for bass mode
// ---------------------------------------------------------------------------

void BassEngine::apply_parameter(uint8_t offset, int16_t value) {
    switch (offset) {
        // ---- Oscillator params (0-15) ----
        case 0: osc1_waveform_ = value; break;
        case 1: osc1_amplitude_ = value / 100.0f; break;
        case 2: osc1_freq_mult_ = value / 100.0f; break;
        case 3: osc2_waveform_ = value; break;
        case 4: osc2_amplitude_ = value / 100.0f; break;
        case 5: osc2_freq_mult_ = value / 100.0f; break;
        case 6: osc3_waveform_ = value; break;
        case 7: osc3_amplitude_ = value / 100.0f; break;
        case 8: osc3_freq_mult_ = value / 100.0f; break;

        // ---- Noise (16-31) ----
        case 9: noise_amplitude_ = value / 100.0f; break;

        // ---- Filter (32-47) ----
        case 32: filter_cutoff_ = static_cast<float>(value); break;
        case 33: filter_resonance_ = value / 100.0f; break;
        case 34: filter_keytrack_ = value / 100.0f; break;
        case 35: filter_env_attack_ = value; break;
        case 36: filter_env_hold_ = value; break;
        case 37: filter_env_decay_ = value; break;
        case 38: filter_env_sustain_ = value / 100.0f; break;
        case 39: filter_env_release_ = value; break;
        case 40: filter_octave_ctrl_ = value / 100.0f; break;

        // ---- Amplitude envelope (48-63) ----
        case 48: amp_attack_ = value; break;
        case 49: amp_hold_ = value; break;
        case 50: amp_decay_ = value; break;
        case 51: amp_sustain_ = value / 100.0f; break;
        case 52: amp_release_ = value; break;
        case 53: amp_release_note_on_ = value; break;

        // ---- Vibrato (64-79) ----
        case 64: vibrato_lfo_waveform_ = value; break;
        case 65: vibrato_lfo_rate_ = value / 100.0f; break;
        case 66: vibrato_max_depth_ = value / 100.0f; break;

        // ---- Effects (80-95) ----
        case 80: delay_send_ = value / 100.0f; break;
        case 81: reverb_send_ = value / 100.0f; break;
        case 82: waveshaper_amount_ = value / 100.0f; break;

        // ---- Arpeggiator pattern (96-111) ----
        // Each step is encoded as two consecutive params:
        //   param[96 + i*2]     = note_index | (active << 7)
        //   param[96 + i*2 + 1] = octave_offset (signed, high byte) | interval (low byte)
        // Decoded when pattern length is set.
        case 96: case 97: case 98: case 99:
        case 100: case 101: case 102: case 103:
        case 104: case 105: case 106: case 107:
        case 108: case 109: case 110: case 111:
            // Stored in preset param array; pattern is rebuilt when
            // param 113 (pattern length) is set.
            break;

        // ---- Arpeggiator config (112-127) ----
        case 112:
            arpeggiator_.set_sustain_mode(value != 0);
            break;
        case 113: {
            // Pattern length — rebuild the ArpStep array from params
            uint8_t len = static_cast<uint8_t>(value);
            if (len > 8) len = 8;  // max 8 steps from packed encoding (16 param slots / 2)
            const int16_t* p = preset_.get_current_params();
            ArpStep steps[8];
            for (uint8_t i = 0; i < len; i++) {
                int16_t p0 = p[96 + i * 2];
                int16_t p1 = p[96 + i * 2 + 1];
                steps[i].note_index    = p0 & 0x7F;
                steps[i].active        = (p0 >> 7) & 1;
                steps[i].octave_offset = static_cast<int8_t>((p1 >> 8) & 0xFF);
                steps[i].interval      = static_cast<int8_t>(p1 & 0xFF);
            }
            arpeggiator_.set_pattern(steps, len);
            break;
        }
        case 114:
            arp_note_duration_ms_ = static_cast<uint16_t>(value);
            break;

        // ---- Voice config (128-143) ----
        case 128:
            octave_offset_ = static_cast<int8_t>(value);
            break;
        case 129:
            transpose_ = static_cast<uint8_t>(value);
            break;
        case 130:
            key_signature_ = static_cast<uint8_t>(value);
            break;

        default:
            break;
    }
}

// ===========================================================================
// Internal helpers
// ===========================================================================

// ---------------------------------------------------------------------------
// Note on/off for a specific button
// ---------------------------------------------------------------------------

void BassEngine::note_on_for_button(uint8_t button_id, bool sharp) {
    if (button_id == 0 || button_id > 21) return;

    uint8_t column = (button_id - 1) / 3;  // 0-6
    uint8_t row    = (button_id - 1) % 3;  // 0-2

    uint8_t midi_note = compute_midi_note(column, row, sharp);

    // Find a free slot in active_notes_
    int8_t slot = -1;
    for (uint8_t i = 0; i < MAX_ACTIVE_NOTES; i++) {
        if (!active_notes_[i].active) {
            slot = i;
            break;
        }
    }
    if (slot < 0) return;  // all slots busy — ignore

    // Allocate pool voice
    int8_t vi = pool_.allocate(Mode::BASS, LAYER_LIVE);
    if (vi < 0) return;  // pool exhausted

    configure_voice_from_params(vi);

    // Compute frequency and trigger
    float freq = note_to_freq(midi_note, 0, 0);
    pool_.note_on(vi, freq, midi_note, midi_velocity_);

    active_notes_[slot] = {button_id, vi, midi_note, true};

    // MIDI output
    midi_output::queue_note_on(midi_port_, midi_channel_, midi_note, midi_velocity_);
}

void BassEngine::note_off_for_button(uint8_t button_id) {
    for (uint8_t i = 0; i < MAX_ACTIVE_NOTES; i++) {
        if (active_notes_[i].active && active_notes_[i].button_id == button_id) {
            if (active_notes_[i].voice_index >= 0) {
                pool_.note_off(active_notes_[i].voice_index);
                pool_.release(active_notes_[i].voice_index);
            }
            midi_output::queue_note_off(midi_port_, midi_channel_,
                                         active_notes_[i].midi_note, 0);
            active_notes_[i].active = false;
            active_notes_[i].voice_index = -1;
            break;  // one voice per button
        }
    }
}

// ---------------------------------------------------------------------------
// Compute MIDI note from button position
// ---------------------------------------------------------------------------

uint8_t BassEngine::compute_midi_note(uint8_t column, uint8_t row, bool sharp) const {
    return calculate_note_bass_lead(column, row, key_signature_, sharp, octave_offset_);
}

// ---------------------------------------------------------------------------
// Configure a pool voice with the current bass synthesis parameters
// ---------------------------------------------------------------------------

void BassEngine::configure_voice_from_params(uint8_t vi) {
    extern const int8_t waveform_array[12];

    AudioNoInterrupts();

    // Oscillators
    pool_osc1[vi].begin(waveform_array[osc1_waveform_]);
    pool_osc1[vi].amplitude(osc1_amplitude_);
    pool_osc2[vi].begin(waveform_array[osc2_waveform_]);
    pool_osc2[vi].amplitude(osc2_amplitude_);
    pool_osc3[vi].begin(waveform_array[osc3_waveform_]);
    pool_osc3[vi].amplitude(osc3_amplitude_);

    // Noise
    pool_osc_mixer[vi].gain(3, noise_amplitude_);

    // Filter
    pool_filter[vi].frequency(filter_cutoff_);
    pool_filter[vi].resonance(filter_resonance_);
    pool_filter[vi].octaveControl(filter_octave_ctrl_);

    // Filter envelope
    pool_filter_env[vi].attack(filter_env_attack_);
    pool_filter_env[vi].hold(filter_env_hold_);
    pool_filter_env[vi].decay(filter_env_decay_);
    pool_filter_env[vi].sustain(filter_env_sustain_);
    pool_filter_env[vi].release(filter_env_release_);

    // Amplitude envelope
    pool_amp_env[vi].attack(amp_attack_);
    pool_amp_env[vi].hold(amp_hold_);
    pool_amp_env[vi].decay(amp_decay_);
    pool_amp_env[vi].sustain(amp_sustain_);
    pool_amp_env[vi].release(amp_release_);
    pool_amp_env[vi].releaseNoteOn(amp_release_note_on_);

    // Vibrato — start with zero depth; strip controls it live
    pool_vibrato_mixer[vi].gain(0, 0.0f);
    pool_vibrato_mixer[vi].gain(1, 0.0f);

    // Freq DC — no glide for bass
    pool_freq_dc[vi].amplitude(0, 0);

    AudioInterrupts();
}

// ---------------------------------------------------------------------------
// Apply vibrato to all currently sounding voices
// ---------------------------------------------------------------------------

void BassEngine::apply_vibrato_to_active_voices() {
    // Map vibrato_depth_ (0-255) to actual modulation depth
    float depth = (vibrato_depth_ / 255.0f) * vibrato_max_depth_;

    for (uint8_t i = 0; i < MAX_ACTIVE_NOTES; i++) {
        if (active_notes_[i].active && active_notes_[i].voice_index >= 0) {
            uint8_t vi = active_notes_[i].voice_index;
            AudioNoInterrupts();
            // Set the vibrato mixer gains to introduce pitch modulation
            // Channel 0 = LFO input, Channel 1 = DC input
            pool_vibrato_mixer[vi].gain(0, depth / 4.0f);
            pool_vibrato_mixer[vi].gain(1, depth / 4.0f);
            AudioInterrupts();
        }
    }

    // Also apply to arp voice if active
    if (arp_voice_index_ >= 0) {
        AudioNoInterrupts();
        pool_vibrato_mixer[arp_voice_index_].gain(0, depth / 4.0f);
        pool_vibrato_mixer[arp_voice_index_].gain(1, depth / 4.0f);
        AudioInterrupts();
    }
}

// ---------------------------------------------------------------------------
// Arpeggiator helpers
// ---------------------------------------------------------------------------

void BassEngine::rebuild_arp_note_set() {
    uint8_t notes[MAX_ACTIVE_NOTES];
    uint8_t count = 0;

    for (uint8_t i = 0; i < MAX_ACTIVE_NOTES; i++) {
        if (active_notes_[i].active) {
            notes[count++] = active_notes_[i].midi_note;
        }
    }

    if (count > 0) {
        arpeggiator_.set_note_set(notes, count);
    } else {
        arpeggiator_.clear_note_set();
    }
}

void BassEngine::release_arp_voice() {
    if (arp_voice_index_ >= 0) {
        pool_.note_off(arp_voice_index_);
        pool_.release(arp_voice_index_);
        if (arp_last_midi_note_ != 0) {
            midi_output::queue_note_off(midi_port_, midi_channel_,
                                         arp_last_midi_note_, 0);
            arp_last_midi_note_ = 0;
        }
        arp_voice_index_ = -1;
        arp_note_off_time_ = 0;
    }
}

void BassEngine::release_all_notes() {
    for (uint8_t i = 0; i < MAX_ACTIVE_NOTES; i++) {
        if (active_notes_[i].active) {
            if (active_notes_[i].voice_index >= 0) {
                pool_.note_off(active_notes_[i].voice_index);
                pool_.release(active_notes_[i].voice_index);
            }
            midi_output::queue_note_off(midi_port_, midi_channel_,
                                         active_notes_[i].midi_note, 0);
            active_notes_[i].active = false;
            active_notes_[i].voice_index = -1;
        }
    }
    arpeggiator_.clear_note_set();
}
