#ifndef INPUT_HANDLER_H
#define INPUT_HANDLER_H

#include <Arduino.h>
#include <button_matrix.h>
#include <debouncer.h>
#include <harp.h>
#include <potentiometer.h>
#include "config.h"

class InputHandler {
public:
    void init();
    void update();

    // Button matrix (0 = sharp, 1-21 = chord buttons)
    uint8_t get_button_transition(uint8_t id);  // 0=none, 1=released, 2=pressed
    bool get_button_value(uint8_t id);
    bool is_sharp_held();

    // Harp sensor
    uint8_t get_harp_transition(uint8_t id);    // 0=none, 1=released, 2=pressed
    bool get_harp_value(uint8_t id);

    // Hold / rhythm button
    bool is_rhythm_pressed();
    bool was_rhythm_just_pressed();     // transition == 2
    bool was_rhythm_just_released();    // transition == 1
    uint8_t get_rhythm_transition();

    // Up / Down buttons
    bool is_up_pressed();
    bool is_down_pressed();
    uint8_t get_up_transition();
    uint8_t get_down_transition();
    bool is_up_down_held();  // both simultaneously

    // Battery
    uint8_t get_lbo_transition();
    bool is_low_battery();

    // Potentiometers
    potentiometer& get_chord_pot();
    potentiometer& get_harp_pot();
    potentiometer& get_mod_pot();

private:
    harp harp_sensor_;
    button_matrix chord_matrix_{SHIFT_DATA_PIN, SHIFT_STORAGE_CLOCK_PIN, SHIFT_CLOCK_PIN,
                                READ_MATRIX_1_PIN, READ_MATRIX_2_PIN, READ_MATRIX_3_PIN};
    debouncer harp_array_[12];
    debouncer chord_matrix_array_[22];
    debouncer hold_button_;
    debouncer up_button_;
    debouncer down_button_;
    debouncer lbo_flag_;

    potentiometer chord_pot_{POT_CHORD_PIN};
    potentiometer harp_pot_{POT_HARP_PIN};
    potentiometer mod_pot_{POT_MOD_PIN};
};

#endif // INPUT_HANDLER_H
