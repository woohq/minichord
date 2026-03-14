#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// ---- Software Version ----
constexpr int VERSION_ID = 8;

// ---- Audio Hardware ----
#define _MUTE_PIN 3

// ---- LEDs ----
#define R_LED_PIN 0
#define G_LED_PIN 1
#define B_LED_PIN 2
#define RYTHM_LED_PIN 12

// ---- Shift Register ----
#define SHIFT_DATA_PIN 13
#define SHIFT_STORAGE_CLOCK_PIN 14
#define SHIFT_CLOCK_PIN 15

// ---- Buttons ----
#define READ_MATRIX_1_PIN 6
#define READ_MATRIX_2_PIN 5
#define READ_MATRIX_3_PIN 4
#define DOWN_PGM_PIN 8
#define UP_PGM_PIN 9
#define HOLD_BUTTON_PIN 11

// ---- Potentiometers ----
#define POT_CHORD_PIN 16
#define POT_HARP_PIN 17
#define POT_MOD_PIN 22

// ---- Battery Management ----
#define BATT_LBO_PIN 10

// ---- Capacitive Touch ----
#define CAP_SDA_PIN 18
#define CAP_SDL_PIN 19

// ---- Voice Pool & Architecture Constants ----
constexpr uint8_t POOL_VOICE_COUNT = 24;  // reduced from 32 to fit DTCM; scale up after optimizing
constexpr uint8_t HARP_VOICE_COUNT = 12;
constexpr uint8_t MAX_LOOP_LAYERS = 8;
constexpr uint8_t MAX_PRESETS_PER_MODE = 12;
constexpr uint8_t MODE_COUNT = 4;
constexpr uint8_t LAYER_LIVE = 0xFF;

// ---- Parameter Constants ----
constexpr uint16_t PARAMETER_SIZE = 256;
constexpr uint8_t PRESET_NUMBER = 12;

// ---- Enums ----
enum class Mode : uint8_t { SYNTH = 0, DRUM = 1, BASS = 2, LEAD = 3 };
enum class AppState : uint8_t { NORMAL, REC_STANDBY, RECORDING, PLAYBACK, LOOP_MGMT };

// ---- MIDI Constants ----
constexpr uint8_t MIDI_BASE_NOTE = 48; // C3
constexpr uint16_t MIDI_BUFFER_DELAY_US = 100;

// ---- Button Enums (hardware order: B, E, A, D, G, C, F) ----
enum Button : uint8_t {
    BTN_B = 0, BTN_E = 1, BTN_A = 2, BTN_D = 3,
    BTN_G = 4, BTN_C = 5, BTN_F = 6
};

// ---- Key Signature Enums ----
enum KeySig : uint8_t {
    KEY_SIG_C = 0, KEY_SIG_G, KEY_SIG_D, KEY_SIG_A, KEY_SIG_E, KEY_SIG_B,
    KEY_SIG_F, KEY_SIG_Bb, KEY_SIG_Eb, KEY_SIG_Ab, KEY_SIG_Db, KEY_SIG_Gb
};

// ---- Frame Shift Enums ----
enum FrameShift : uint8_t {
    FRAMESHIFT_0 = 0, FRAMESHIFT_1, FRAMESHIFT_2, FRAMESHIFT_3,
    FRAMESHIFT_4, FRAMESHIFT_5, FRAMESHIFT_6
};

#endif // CONFIG_H
