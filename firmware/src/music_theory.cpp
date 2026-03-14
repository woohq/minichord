#include "music_theory.h"
#include <math.h>

// ---- Chord definitions ----
// For each chord: 4 notes of the chord, then 3 decorations for arpeggiator
uint8_t major_chord[7]       = {0, 4, 7, 12, 2, 5, 9};
uint8_t minor_chord[7]       = {0, 3, 7, 12, 1, 5, 8};
uint8_t maj_sixth_chord[7]   = {0, 4, 7, 9, 2, 5, 12};
uint8_t min_sixth_chord[7]   = {0, 3, 7, 9, 1, 5, 12};
uint8_t seventh_chord[7]     = {0, 4, 10, 7, 2, 5, 9};
uint8_t maj_seventh_chord[7] = {0, 4, 11, 7, 2, 5, 9};
uint8_t min_seventh_chord[7] = {0, 3, 10, 7, 1, 5, 8};
uint8_t aug_chord[7]         = {0, 4, 8, 12, 2, 5, 9};
uint8_t dim_chord[7]         = {0, 3, 6, 12, 2, 5, 9};
uint8_t full_dim_chord[7]    = {0, 3, 6, 9, 2, 5, 12};

// ---- Key signature data ----
const int8_t base_notes[7] = {11, 4, 9, 2, 7, 0, 5}; // B, E, A, D, G, C, F in hardware order

const int8_t key_offsets[12] = {0, 7, 2, 9, 4, 11, 5, 10, 3, 8, 1, 6};

const int8_t key_signatures[12] = {0, 1, 2, 3, 4, 5, 1, 2, 3, 4, 5, 6};

const int8_t sharp_notes[6][6] = {
    {BTN_F, 0, 0, 0, 0, 0},
    {BTN_F, BTN_C, 0, 0, 0, 0},
    {BTN_F, BTN_C, BTN_G, 0, 0, 0},
    {BTN_F, BTN_C, BTN_G, BTN_D, 0, 0},
    {BTN_F, BTN_C, BTN_G, BTN_D, BTN_A, 0},
    {BTN_F, BTN_C, BTN_G, BTN_D, BTN_A, BTN_E}
};

const int8_t flat_notes[6][6] = {
    {BTN_B, 0, 0, 0, 0, 0},
    {BTN_B, BTN_E, 0, 0, 0, 0},
    {BTN_B, BTN_E, BTN_A, 0, 0, 0},
    {BTN_B, BTN_E, BTN_A, BTN_D, 0, 0},
    {BTN_B, BTN_E, BTN_A, BTN_D, BTN_G, 0},
    {BTN_B, BTN_E, BTN_A, BTN_D, BTN_G, BTN_C}
};

// ---- Shuffling arrays ----
int8_t chord_shuffling_array[6][7] = {
    {0, 1, 2, 3, 4, 5, 6},         // normal
    {10, 11, 12, 13, 14, 15, 16},   // one octave up with chromatics
    {10, 11, 12, 13, 0, 2, 3},      // one octave up with low chord notes
    {10, 11, 12, 13, 2, 5, 6},      // one octave up with low fifth and low chromatics
    {10, 11, 12, 13, 2, 15, 16},    // one octave up with low fifth and high chromatics
    {20, 21, 22, 23, 24, 25, 26}    // two octave up
};

int8_t harp_shuffling_array[7][12] = {
    {0, 1, 2, 10, 11, 12, 20, 21, 22, 30, 31, 32},
    {4, 1, 0, 2, 14, 11, 10, 12, 24, 21, 20, 22},   // add the seconds
    {5, 2, 0, 1, 15, 12, 10, 11, 25, 22, 20, 21},   // add the fourth
    {6, 2, 0, 1, 16, 12, 10, 11, 26, 22, 20, 21},   // add the sixth
    {0, 1, 2, 3, 10, 11, 12, 13, 20, 21, 22, 23},   // barry harris
    {0, 4, 1, 5, 2, 6, 10, 14, 11, 15, 12, 16},     // chromatic
    {0, 10, 20, 1, 11, 21, 2, 12, 22, 3, 13, 23}    // special barry harris combo
};

// ---- Waveform lookup ----
const int8_t waveform_array[12] = {
    0,  // WAVEFORM_SINE
    1,  // WAVEFORM_SAWTOOTH
    2,  // WAVEFORM_SQUARE
    3,  // WAVEFORM_TRIANGLE
    12, // WAVEFORM_BANDLIMIT_PULSE
    5,  // WAVEFORM_PULSE
    6,  // WAVEFORM_SAWTOOTH_REVERSE
    7,  // WAVEFORM_SAMPLE_HOLD
    8,  // WAVEFORM_TRIANGLE_VARIABLE
    9,  // WAVEFORM_BANDLIMIT_SAWTOOTH
    10, // WAVEFORM_BANDLIMIT_SAWTOOTH_REVERSE
    11  // WAVEFORM_BANDLIMIT_SQUARE
};

// ---- Functions ----

int8_t get_root_button(uint8_t key, uint8_t shift, uint8_t button) {
    int8_t note = base_notes[button];

    // Map button to musical note index (C=0, D=1, E=2, F=3, G=4, A=5, B=6)
    int8_t musical_index;
    switch (button) {
        case BTN_B: musical_index = 6; break;
        case BTN_E: musical_index = 2; break;
        case BTN_A: musical_index = 5; break;
        case BTN_D: musical_index = 1; break;
        case BTN_G: musical_index = 4; break;
        case BTN_C: musical_index = 0; break;
        case BTN_F: musical_index = 3; break;
        default: musical_index = 0;
    }
    if (musical_index < (int8_t)shift) {
        note += 12; // Move up one octave if shifted "on top"
    }

    int8_t num_accidentals = key_signatures[key];
    if (key <= KEY_SIG_B) {
        // Sharp keys
        for (int i = 0; i < num_accidentals; i++) {
            if ((int8_t)button == sharp_notes[num_accidentals - 1][i]) {
                note += 1;
            }
        }
    } else {
        // Flat keys
        for (int i = 0; i < num_accidentals; i++) {
            if ((int8_t)button == flat_notes[num_accidentals - 1][i]) {
                note -= 1;
            }
        }
    }

    return note;
}

uint8_t calculate_note_chord(uint8_t voice, bool slashed, bool sharp,
                             uint8_t chord_shuf_sel,
                             uint8_t key_sig, uint8_t frame_shift,
                             uint8_t fund, uint8_t slash_val,
                             uint8_t note_slash_lvl, bool flat_mod,
                             uint8_t (*current_chord)[7]) {
    uint8_t note = 0;
    uint8_t level = chord_shuffling_array[chord_shuf_sel][voice];
    if (slashed && (level % 10) == note_slash_lvl) {
        if (!flat_mod) {
            note = (12 * (level / 10) + get_root_button(key_sig, frame_shift, slash_val) + sharp * 1);
        } else {
            note = (12 * (level / 10) + get_root_button(key_sig, frame_shift, slash_val) - sharp * 1);
        }
    } else {
        if (!flat_mod) {
            note = (12 * (level / 10) + get_root_button(key_sig, frame_shift, fund) + sharp * 1 + (*current_chord)[level % 10]);
        } else {
            note = (12 * (level / 10) + get_root_button(key_sig, frame_shift, fund) - sharp * 1 + (*current_chord)[level % 10]);
        }
    }
    return note;
}

uint8_t calculate_note_harp(uint8_t string, bool slashed, bool sharp,
                            uint8_t harp_shuf_sel,
                            uint8_t key_sig, uint8_t frame_shift,
                            uint8_t fund, uint8_t slash_val,
                            uint8_t note_slash_lvl, bool flat_mod,
                            uint8_t (*current_chord)[7],
                            bool chromatic_mode) {
    if (chromatic_mode) {
        return string + 24;
    }
    uint8_t note = 0;
    uint8_t level = harp_shuffling_array[harp_shuf_sel][string];
    if (slashed && (level % 10) == note_slash_lvl) {
        if (!flat_mod) {
            note = (12 * (level / 10) + get_root_button(key_sig, frame_shift, slash_val) + sharp * 1);
        } else {
            note = (12 * (level / 10) + get_root_button(key_sig, frame_shift, slash_val) - sharp * 1);
        }
    } else {
        if (!flat_mod) {
            note = (12 * (level / 10) + get_root_button(key_sig, frame_shift, fund) + sharp * 1 + (*current_chord)[level % 10]);
        } else {
            note = (12 * (level / 10) + get_root_button(key_sig, frame_shift, fund) - sharp * 1 + (*current_chord)[level % 10]);
        }
    }
    return note;
}

void calculate_ws_array(float* wave_shape, int ws_sin_param) {
    for (int i = 0; i < 257; i++) {
        float current_x = (i / 256.0f - 0.5f) * 2.0f * PI;
        wave_shape[i] = sinf(current_x);
        for (int j = 0; j < ws_sin_param; j++) {
            wave_shape[i] = sinf(wave_shape[i] * PI);
        }
    }
}

float note_to_freq(uint8_t note, uint8_t octave_change, uint8_t transpose) {
    return powf(2, octave_change) * C_FREQUENCY / 8.0f * powf(2, (note + transpose) / 12.0f);
}

float harp_note_to_freq(uint8_t note, uint8_t octave_change, uint8_t transpose) {
    return powf(2, octave_change) * C_FREQUENCY / 4.0f * powf(2, (note + transpose) / 12.0f);
}

float harp_transient_freq(uint8_t note, uint8_t transpose, int8_t transient_level) {
    return 64.0f * C_FREQUENCY / 4.0f * powf(2, ((note + transpose) % 12 + transient_level) / 12.0f);
}

// ---------------------------------------------------------------------------
// Bass / Lead mode — single-note calculation
// ---------------------------------------------------------------------------
//
// In bass/lead modes every button triggers an independent note (not a chord).
// The 21 note buttons form a 7×3 grid:
//   column = (button_id - 1) / 3   → 0-6  (B, E, A, D, G, C, F — circle of 5ths)
//   row    = (button_id - 1) % 3   → 0 (low), 1 (mid), 2 (high)
//
// Steps:
//   1. Look up the semitone value for this column from base_notes[].
//   2. Apply key-signature sharps/flats (same logic as get_root_button).
//   3. Place the note in the correct octave: row gives +0/+1/+2 octaves
//      relative to a reference octave.
//   4. Apply the sharp modifier (+1 semitone if held).
//   5. Apply octave_offset (negative for bass, positive for lead).
//   6. Return a MIDI note number (clamped 0-127).
//
uint8_t calculate_note_bass_lead(uint8_t column, uint8_t row, uint8_t key,
                                  bool sharp, int8_t octave_offset) {
    // --- 1. Base semitone for this column (relative to C) ---
    int8_t semitone = base_notes[column];  // 0-11

    // --- 2. Apply key signature accidentals ---
    int8_t num_accidentals = key_signatures[key];
    if (key <= KEY_SIG_B) {
        // Sharp key
        for (int i = 0; i < num_accidentals; i++) {
            if (static_cast<int8_t>(column) == sharp_notes[num_accidentals - 1][i]) {
                semitone += 1;
            }
        }
    } else {
        // Flat key
        for (int i = 0; i < num_accidentals; i++) {
            if (static_cast<int8_t>(column) == flat_notes[num_accidentals - 1][i]) {
                semitone -= 1;
            }
        }
    }

    // --- 3. Sharp modifier ---
    if (sharp) {
        semitone += 1;
    }

    // --- 4. Octave placement ---
    // Reference octave 3 (MIDI C3 = 48) aligns with the synth default.
    // row 0 = base octave, row 1 = +1 octave, row 2 = +2 octaves.
    // octave_offset shifts the entire range (e.g. -2 for bass ≈ octave 1-3).
    int16_t midi_note = static_cast<int16_t>(semitone)
                      + 12 * (3 + row + octave_offset);

    // --- 5. Clamp to valid MIDI range ---
    if (midi_note < 0)   midi_note = 0;
    if (midi_note > 127) midi_note = 127;

    return static_cast<uint8_t>(midi_note);
}
