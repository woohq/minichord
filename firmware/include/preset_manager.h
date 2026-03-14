#ifndef PRESET_MANAGER_H
#define PRESET_MANAGER_H

#include <Arduino.h>
#include <LittleFS.h>
#include "config.h"

class PresetManager {
public:
    void init();

    // ---- Synth mode presets (legacy, backwards compatible) ----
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

    // Access the filesystem (for factory reset file deletion)
    LittleFS_Program& get_fs() { return fs_; }

    // ---- Per-mode preset support (drum, bass, lead) ----
    // File naming: d00.dat-d11.dat (drum), b00.dat-b11.dat (bass), l00.dat-l11.dat (lead)
    // Synth presets still use legacy a.txt-l.txt naming for backwards compat.
    void save_mode_preset(Mode mode, uint8_t index, const int16_t* params);
    bool load_mode_preset(Mode mode, uint8_t index, int16_t* params_out);

    // Get the file name for a mode preset
    static void get_mode_preset_filename(Mode mode, uint8_t index, char* buf, uint8_t buf_size);

    // Access per-mode current bank index
    int8_t get_mode_bank(Mode mode) const;
    void set_mode_bank(Mode mode, int8_t bank);

private:
    String serialize(int16_t data_array[], uint16_t array_size);
    void deserialize(String input, int16_t data_array[]);

    LittleFS_Program fs_;
    int16_t current_sysex_parameters_[PARAMETER_SIZE];
    int8_t current_bank_number_ = 0;
    void (*apply_callback_)(int, int) = nullptr;

    // Per-mode current bank indices
    int8_t mode_bank_numbers_[MODE_COUNT] = {0, 0, 0, 0};

    // Legacy file names for backwards compat
    static const char* const legacy_bank_names_[PRESET_NUMBER];
};

#endif // PRESET_MANAGER_H
