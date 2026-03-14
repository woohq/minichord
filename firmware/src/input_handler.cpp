#include "input_handler.h"

void InputHandler::init() {
    chord_matrix_.setup();
    harp_sensor_.setup();
    harp_sensor_.recalibrate();
    pinMode(BATT_LBO_PIN, INPUT);
    pinMode(DOWN_PGM_PIN, INPUT);
    pinMode(UP_PGM_PIN, INPUT);
    pinMode(HOLD_BUTTON_PIN, INPUT);

    // Initialize LBO
    lbo_flag_.set(digitalRead(BATT_LBO_PIN));
}

void InputHandler::update() {
    // Update debounced button states
    hold_button_.set(digitalRead(HOLD_BUTTON_PIN));
    up_button_.set(digitalRead(UP_PGM_PIN));
    down_button_.set(digitalRead(DOWN_PGM_PIN));
    lbo_flag_.set(digitalRead(BATT_LBO_PIN));

    // Update shift register matrix
    chord_matrix_.update(chord_matrix_array_);

    // Update harp sensor
    harp_sensor_.update(harp_array_);
}

uint8_t InputHandler::get_button_transition(uint8_t id) {
    if (id >= 22) return 0;
    return chord_matrix_array_[id].read_transition();
}

bool InputHandler::get_button_value(uint8_t id) {
    if (id >= 22) return false;
    return chord_matrix_array_[id].read_value();
}

bool InputHandler::is_sharp_held() {
    return chord_matrix_array_[0].read_value();
}

uint8_t InputHandler::get_harp_transition(uint8_t id) {
    if (id >= 12) return 0;
    return harp_array_[id].read_transition();
}

bool InputHandler::get_harp_value(uint8_t id) {
    if (id >= 12) return false;
    return harp_array_[id].read_value();
}

bool InputHandler::is_rhythm_pressed() {
    return hold_button_.read_value();
}

bool InputHandler::was_rhythm_just_pressed() {
    return hold_button_.read_transition() == 2;
}

bool InputHandler::was_rhythm_just_released() {
    return hold_button_.read_transition() == 1;
}

uint8_t InputHandler::get_rhythm_transition() {
    return hold_button_.read_transition();
}

bool InputHandler::is_up_pressed() {
    return up_button_.read_value();
}

bool InputHandler::is_down_pressed() {
    return down_button_.read_value();
}

uint8_t InputHandler::get_up_transition() {
    return up_button_.read_transition();
}

uint8_t InputHandler::get_down_transition() {
    return down_button_.read_transition();
}

bool InputHandler::is_up_down_held() {
    return up_button_.read_value() && down_button_.read_value();
}

uint8_t InputHandler::get_lbo_transition() {
    return lbo_flag_.read_transition();
}

bool InputHandler::is_low_battery() {
    return lbo_flag_.read_value() == 0;
}

potentiometer& InputHandler::get_chord_pot() {
    return chord_pot_;
}

potentiometer& InputHandler::get_harp_pot() {
    return harp_pot_;
}

potentiometer& InputHandler::get_mod_pot() {
    return mod_pot_;
}
