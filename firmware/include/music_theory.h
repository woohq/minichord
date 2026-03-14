#ifndef MUSIC_THEORY_H
#define MUSIC_THEORY_H

#include <stdint.h>
#include "config.h"

// ---- Chord definitions ----
extern uint8_t major_chord[7];
extern uint8_t minor_chord[7];
extern uint8_t maj_sixth_chord[7];
extern uint8_t min_sixth_chord[7];
extern uint8_t seventh_chord[7];
extern uint8_t maj_seventh_chord[7];
extern uint8_t min_seventh_chord[7];
extern uint8_t aug_chord[7];
extern uint8_t dim_chord[7];
extern uint8_t full_dim_chord[7];

// ---- Key signature data ----
extern const int8_t base_notes[7];
extern const int8_t key_offsets[12];
extern const int8_t key_signatures[12];
extern const int8_t sharp_notes[6][6];
extern const int8_t flat_notes[6][6];

// ---- Shuffling arrays ----
extern int8_t chord_shuffling_array[6][7];
extern int8_t harp_shuffling_array[7][12];

// ---- Waveform lookup ----
extern const int8_t waveform_array[12];

// ---- Base frequency ----
constexpr float C_FREQUENCY = 130.81f; // C3

// ---- Functions ----
int8_t get_root_button(uint8_t key, uint8_t shift, uint8_t button);

uint8_t calculate_note_chord(uint8_t voice, bool slashed, bool sharp,
                             uint8_t chord_shuffling_selection,
                             uint8_t key_sig, uint8_t frame_shift,
                             uint8_t fundamental, uint8_t slash_value,
                             uint8_t note_slash_level, bool flat_modifier,
                             uint8_t (*current_chord)[7]);

uint8_t calculate_note_harp(uint8_t string, bool slashed, bool sharp,
                            uint8_t harp_shuffling_selection,
                            uint8_t key_sig, uint8_t frame_shift,
                            uint8_t fundamental, uint8_t slash_value,
                            uint8_t note_slash_level, bool flat_modifier,
                            uint8_t (*current_chord)[7],
                            bool chromatic_mode);

void calculate_ws_array(float* wave_shape, int ws_sin_param);

float note_to_freq(uint8_t note, uint8_t octave_change, uint8_t transpose);
float harp_note_to_freq(uint8_t note, uint8_t octave_change, uint8_t transpose);
float harp_transient_freq(uint8_t note, uint8_t transpose, int8_t transient_level);

// Bass / Lead mode: compute a MIDI note number for a single button press.
//   column      — 0-6 (hardware order: B, E, A, D, G, C, F)
//   row         — 0-2 (low, mid, high octave)
//   key         — key signature index (KeySig enum)
//   sharp       — true if sharp modifier button held
//   octave_offset — signed offset from the default synth octave (e.g. -2 for bass)
uint8_t calculate_note_bass_lead(uint8_t column, uint8_t row, uint8_t key,
                                  bool sharp, int8_t octave_offset);

#endif // MUSIC_THEORY_H
