#ifndef PRESET_MANAGER_H
#define PRESET_MANAGER_H

#include <Arduino.h>
#include <LittleFS.h>
#include "config.h"

class PresetManager {
public:
    void init();

    void save_config(int bank_number, bool default_save);
    void load_config(int bank_number);

    int16_t* get_current_params();
    const int16_t* get_current_params() const;
    int16_t get_param(uint16_t address) const;
    void set_param(uint16_t address, int16_t value);

    int8_t get_current_bank() const;
    void set_current_bank(int8_t bank);

    // Callback to apply a single parameter to the audio engine
    // Set this before calling load_config()
    void set_apply_callback(void (*callback)(int, int));

    // Access default presets (for factory reset)
    static const int16_t* get_default_preset(uint8_t index);

private:
    String serialize(int16_t data_array[], uint16_t array_size);
    void deserialize(String input, int16_t data_array[]);

    LittleFS_Program fs_;
    int16_t current_sysex_parameters_[PARAMETER_SIZE];
    int8_t current_bank_number_ = 0;
    void (*apply_callback_)(int, int) = nullptr;

    // Legacy file names for backwards compat
    static const char* const legacy_bank_names_[PRESET_NUMBER];
};

#endif // PRESET_MANAGER_H
