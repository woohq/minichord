#include "preset_manager.h"
#include <Audio.h>

// ---- Factory default presets (from original main.cpp) ----
// TODO: Move to PROGMEM for RAM savings
static const int16_t default_bank_sysex_parameters[PRESET_NUMBER][PARAMETER_SIZE] = {
  {0,0,50,50,512,512,512,0,0,0,192,100,49,100,184,100,157,100,0,0,0,0,0,0,43,0,50,37,38,67,0,0,0,0,0,0,0,0,0,0,0,16,0,8,8,12,42,1171,1,423,20,70,3,35,83,59,2658,1,0,0,0,0,0,0,0,1,1,1,100,1,1,0,1,1,1,1,14,0,0,70,0,0,0,100,0,6,0,0,755,195,23,61,29,0,0,0,0,162,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,13,8,100,16,0,200,0,0,50,0,50,18,32,50,0,0,10,66,353,65,995,1,569,16,141,32,83,28,48,54,1,0,0,0,56,0,389,0,20,0,0,0,0,1,1,1,0,1,1,0,1,1,1,1,0,0,0,70,0,0,0,100,0,64,0,0,80,16,4,94,753,474,70,5,100,100,100,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,16,0,6,6,32,0,6,0,16,0,6,6,32,0,6,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0},
  {0,0,50,50,512,512,512,0,0,0,194,100,85,100,60,100,61,100,0,0,10,1,0,0,0,0,0,0,0,100,0,0,0,0,0,0,0,0,0,0,4,25,8,3,29,18,65,488,3,159,25,70,5,18,4,26,6,1,77,0,587,32,0,390,0,76,1,1,100,1,1,68,17,14,22,20,0,340,1682,70,48,0,0,100,18,54,0,0,800,70,57,100,100,0,0,0,0,199,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,4,7,0,100,0,0,100,6,8,200,2,50,36,75,50,28,0,3,1,1,80,1218,2,1659,38,114,19,8,32,80,1,1,0,30,0,0,0,0,0,0,0,24,0,3,1,1,1,100,1,1,100,1,1,1,1,31,0,0,70,0,0,0,100,0,33,2,1,162,16,4,100,100,1436,118,100,50,32,107,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,7,0,0,0,13,0,4,0,7,0,0,2,13,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0},
  {0,0,50,50,512,512,512,0,0,0,192,100,49,100,184,100,157,100,0,0,30,0,1,1,87,33,62,12,80,67,0,0,0,0,0,0,0,0,0,0,0,6,3,8,8,12,42,1855,1,42,20,217,3,35,83,59,2658,1,185,0,282,14,0,247,11,1,1,1,100,1,1,0,1,1,1,1,14,0,0,70,0,0,0,100,0,23,0,0,755,195,82,61,29,0,0,0,0,162,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,13,0,100,23,8,200,0,0,50,0,50,18,32,50,0,0,10,66,353,44,1452,1,569,16,141,32,83,28,48,54,1,0,698,82,56,0,579,0,28,0,0,0,0,1,1,1,0,1,1,100,1,1,1,1,0,0,0,70,0,0,0,100,0,100,0,0,80,16,4,94,753,474,70,5,100,100,100,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,16,0,6,6,32,0,6,0,16,0,6,6,32,0,6,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0},
  {0,0,50,50,512,512,512,0,0,0,196,76,92,100,184,100,85,100,0,0,60,0,1,0,14,0,0,0,42,46,0,0,0,0,0,0,0,0,0,0,3,10,8,11,42,30,61,2137,1,106,22,140,4,35,83,24,1956,1,139,0,282,0,0,247,10,1,1,1,100,1,1,0,1,1,1,1,0,0,0,70,0,0,0,100,0,57,0,1,858,70,66,100,100,0,0,0,0,127,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,17,8,200,11,0,134,10,0,100,7,50,59,15,50,0,15,10,10,45,61,1489,1,652,16,84,32,21,15,33,19,1,0,490,0,109,0,252,0,8,0,244,1,49,1,1,1,15,1,1,100,1,1,1,1,26,479,1931,70,0,50,0,100,40,78,21,0,162,16,4,100,1000,639,140,100,47,100,85,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,65,0,12,0,0,12,0,0,65,0,6,0,0,6,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0},
  {0,0,50,50,512,512,512,0,0,0,146,100,76,100,85,79,184,100,0,0,110,0,0,0,57,0,0,0,67,58,0,0,0,0,0,0,0,0,0,0,0,6,8,8,65,12,38,1855,5,57,24,152,3,35,83,59,2658,6,137,0,640,8,0,247,11,1,1,1,100,1,1,131,4,116,3,1,11,424,1360,70,46,0,0,100,60,85,0,0,996,125,82,61,71,0,0,0,0,90,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,20,0,100,23,0,200,15,8,100,0,50,0,18,50,0,0,2,293,17,44,1012,1,10,33,141,32,83,28,67,239,1,0,0,0,287,0,579,0,0,0,366,0,35,5,52,12,0,1,1,100,1,1,1,1,16,0,0,70,0,0,0,100,0,50,0,0,184,16,4,100,100,657,70,86,100,100,95,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,7,0,0,2,4,2,15,0,2,2,6,2,6,15,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0},
  {0,0,50,50,512,512,512,0,0,0,192,60,47,56,159,100,157,100,0,0,138,1,0,0,0,0,0,0,27,74,0,0,0,0,0,0,0,0,0,0,4,14,11,3,29,18,65,1102,3,302,11,70,5,18,4,26,6,1,38,0,516,16,0,0,0,76,1,1,100,1,1,68,17,14,22,20,0,340,1682,70,48,0,0,100,18,58,0,0,800,70,43,100,100,0,0,0,0,200,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,4,10,11,100,9,0,200,4,8,200,0,50,36,75,50,0,0,3,1,1,80,1855,2,769,15,114,19,8,32,80,1,1,0,30,0,11,0,467,0,35,0,24,0,3,1,1,1,100,1,1,100,1,1,1,1,0,341,2164,70,54,0,0,100,36,42,0,1,80,16,4,100,20,2101,70,100,6,22,55,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,2,4,8,17,0,12,0,1,2,4,8,16,6,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0},
  {0,0,50,50,512,512,512,0,0,0,192,100,61,100,130,100,83,100,0,0,175,0,0,0,0,0,0,0,0,35,0,0,0,0,0,0,0,0,0,0,0,12,9,11,1,1,70,2141,1,383,17,302,101,103,34,30,1,12,0,0,367,17,0,363,5,1,1,1,86,1,1,0,1,1,1,1,8,0,0,70,0,0,0,100,0,33,50,0,5000,70,100,0,0,0,0,0,0,90,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,5,9,9,200,13,6,99,6,0,50,27,50,50,50,50,0,0,345,1,1,80,800,32,2200,0,70,1,1,1,100,1,1,0,30,0,0,0,166,0,6,0,0,0,0,1,1,1,0,1,1,100,1,1,1,1,0,0,0,70,0,0,0,100,0,59,100,0,80,16,4,100,100,2366,70,100,40,23,57,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,0,4,4,16,16,12,0,1,6,8,6,0,6,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0},
  {0,0,50,50,512,512,512,0,0,0,146,100,76,100,85,79,184,100,0,0,220,0,0,0,0,0,0,86,55,63,0,0,0,0,0,0,0,0,0,0,0,6,8,8,65,12,38,1855,5,57,24,152,3,35,83,59,2658,6,137,0,640,8,0,247,11,1,1,1,100,1,1,131,4,116,3,1,11,424,1360,70,46,0,0,100,60,84,0,0,996,125,82,61,71,0,0,0,0,90,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,20,0,100,23,0,200,15,8,100,0,50,0,18,50,0,0,2,293,17,44,1012,1,10,33,141,32,83,28,67,239,1,0,0,0,287,0,579,0,0,0,366,0,35,5,52,12,0,1,1,100,1,1,1,1,16,0,0,70,0,0,0,100,0,50,0,0,184,16,4,100,100,657,70,86,100,100,95,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,7,0,0,2,4,2,15,0,2,2,6,2,6,15,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0},
  {0,0,50,50,512,512,512,0,0,0,196,100,47,56,159,100,157,100,0,0,253,1,0,0,0,0,0,0,0,59,0,0,0,0,0,0,0,0,0,0,4,15,11,3,29,18,65,1102,3,302,11,70,5,18,4,26,6,1,38,0,516,16,0,0,12,76,1,22,100,1,1,68,17,14,22,20,0,340,1682,70,48,0,0,100,18,58,0,0,800,70,43,100,100,0,0,0,0,158,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,4,10,0,100,9,0,200,4,8,200,0,50,36,75,50,0,0,3,1,1,80,1855,2,769,15,114,19,8,32,80,1,1,0,30,0,11,0,467,0,22,0,24,0,3,1,1,1,100,1,1,100,1,1,1,1,0,341,2164,70,54,0,0,100,36,42,0,1,80,16,4,100,20,532,70,100,6,82,96,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,2,4,8,17,0,12,0,1,2,4,8,16,6,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0},
  {0,0,50,50,512,512,512,0,0,0,149,69,76,100,85,79,184,100,0,0,266,0,0,0,0,0,0,0,65,70,0,0,0,0,0,0,0,0,0,0,0,5,0,8,65,12,38,1855,5,57,24,152,3,35,83,59,2658,6,137,0,640,8,0,247,11,1,1,1,100,1,1,131,4,116,3,1,0,424,1360,70,46,0,0,100,60,81,0,0,996,125,82,61,71,0,0,0,0,108,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,20,12,100,23,0,200,15,8,100,0,50,45,17,0,0,0,2,293,17,44,1012,1,10,33,141,32,83,28,67,239,1,0,0,0,287,0,579,0,0,0,366,0,35,5,52,12,0,1,1,100,1,1,1,1,16,0,0,70,0,0,0,100,0,50,0,0,184,16,4,100,100,857,70,42,100,100,158,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,7,0,0,2,4,2,15,0,2,2,6,2,6,15,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0},
  {0,0,50,50,512,512,512,0,0,0,192,55,61,100,184,100,85,100,0,0,310,0,0,0,86,0,56,87,37,60,0,0,0,0,0,0,0,0,0,0,4,15,12,36,42,30,59,1410,1,30,33,140,4,35,83,24,615,1,94,0,282,15,0,247,0,1,1,1,100,1,1,0,1,1,1,1,0,0,0,70,0,0,0,100,0,40,0,1,858,70,46,100,82,0,0,0,0,124,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,16,8,200,18,0,134,21,0,200,2,50,59,15,50,18,15,10,66,43,35,711,1,271,16,84,32,83,733,31,54,1,0,698,0,220,0,252,0,8,0,244,1,49,1,1,1,15,1,1,100,1,1,1,1,26,479,1931,70,0,50,0,100,34,75,0,0,162,16,4,100,1000,1889,116,49,100,42,129,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,65,0,12,0,0,12,0,0,65,0,6,0,0,6,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0},
  {0,0,50,50,512,512,512,0,0,0,194,100,85,100,60,100,61,100,0,0,340,1,0,0,0,0,0,0,0,62,0,0,0,0,0,0,0,0,0,0,4,25,3,3,29,18,65,488,3,159,25,70,5,18,4,26,40,1,77,0,587,32,0,715,11,76,1,1,100,1,1,68,17,14,22,20,17,340,1682,70,48,0,0,100,18,54,0,0,800,70,57,100,100,0,0,0,0,199,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,3,1,100,0,0,100,6,8,200,2,50,36,75,50,28,0,3,1,1,80,1218,2,706,38,114,19,8,32,80,1,1,0,30,0,0,0,0,0,0,0,24,0,3,1,1,1,100,1,1,100,1,1,1,1,31,0,0,70,0,0,0,100,0,33,2,1,162,16,4,100,100,678,118,100,50,32,168,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,7,0,0,0,13,0,4,0,7,0,0,2,13,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0}
};

// Legacy file names
const char* const PresetManager::legacy_bank_names_[PRESET_NUMBER] = {
    "a.txt", "b.txt", "c.txt", "d.txt", "e.txt", "f.txt",
    "g.txt", "h.txt", "i.txt", "j.txt", "k.txt", "l.txt"
};

void PresetManager::init() {
    Serial.println("Initialising filesystem");
    if (!fs_.begin(1024 * 1024)) {
        Serial.printf("Error starting Program flash DISK\n");
        // Caller should handle this (e.g., red LED)
    }
    // Initialize with first default
    memcpy(current_sysex_parameters_, default_bank_sysex_parameters[0], sizeof(current_sysex_parameters_));
    current_sysex_parameters_[7] = VERSION_ID;
}

String PresetManager::serialize(int16_t data_array[], uint16_t array_size) {
    String dataString = "0,";
    dataString += String(current_bank_number_);
    dataString += ",";
    for (uint16_t i = 2; i < array_size; i++) {
        dataString += String(data_array[i]);
        dataString += ",";
    }
    return dataString;
}

void PresetManager::deserialize(String input, int16_t data_array[]) {
    int len = input.length() + 1;
    char string[len];
    char *p;
    input.toCharArray(string, len);
    p = strtok(string, ",");
    int i = 0;
    while (p && i < PARAMETER_SIZE) {
        data_array[i] = atoi(p);
        p = strtok(NULL, ",");
        i++;
    }
}

void PresetManager::save_config(int bank_number, bool default_save) {
    if (bank_number < 0 || bank_number >= PRESET_NUMBER) {
        Serial.printf("Error: Invalid bank_number %d in save_config\n", bank_number);
        return;
    }
    digitalWrite(_MUTE_PIN, LOW);
    current_bank_number_ = bank_number;
    AudioNoInterrupts();

    fs_.remove(legacy_bank_names_[bank_number]);
    File dataFile = fs_.open(legacy_bank_names_[bank_number], FILE_WRITE);

    if (default_save) {
        Serial.println("Writing the default file");
        int16_t temp[PARAMETER_SIZE];
        memcpy(temp, default_bank_sysex_parameters[bank_number], sizeof(temp));
        String return_data = serialize(temp, PARAMETER_SIZE);
        dataFile.println(return_data);
    } else {
        Serial.println("Saving current settings");
        dataFile.println(serialize(current_sysex_parameters_, PARAMETER_SIZE));
    }
    Serial.print("Saved preset: ");
    Serial.println(dataFile.name());
    dataFile.close();

    load_config(current_bank_number_);

    AudioInterrupts();
    digitalWrite(_MUTE_PIN, HIGH);
}

void PresetManager::load_config(int bank_number) {
    if (bank_number < 0 || bank_number >= PRESET_NUMBER) {
        Serial.printf("Error: Invalid bank_number %d in load_config\n", bank_number);
        return;
    }
    current_bank_number_ = bank_number;

    File entry = fs_.open(legacy_bank_names_[bank_number]);
    if (entry) {
        String data_string = "";
        while (entry.available()) {
            data_string += char(entry.read());
        }
        deserialize(data_string, current_sysex_parameters_);
        Serial.print("Loaded preset: ");
        Serial.println(entry.name());
        entry.close();
    } else {
        if (entry) entry.close();
        Serial.print("No preset, writing factory default");
        save_config(bank_number, true);
        return; // save_config calls load_config again
    }

    // Apply all parameters via callback
    if (apply_callback_) {
        for (int i = 1; i < PARAMETER_SIZE; i++) {
            apply_callback_(i, current_sysex_parameters_[i]);
        }
    }
}

int16_t* PresetManager::get_current_params() {
    return current_sysex_parameters_;
}

const int16_t* PresetManager::get_current_params() const {
    return current_sysex_parameters_;
}

int16_t PresetManager::get_param(uint16_t address) const {
    if (address >= PARAMETER_SIZE) return 0;
    return current_sysex_parameters_[address];
}

void PresetManager::set_param(uint16_t address, int16_t value) {
    if (address >= PARAMETER_SIZE) return;
    current_sysex_parameters_[address] = value;
}

int8_t PresetManager::get_current_bank() const {
    return current_bank_number_;
}

void PresetManager::set_current_bank(int8_t bank) {
    current_bank_number_ = bank;
}

void PresetManager::set_apply_callback(void (*callback)(int, int)) {
    apply_callback_ = callback;
}

const int16_t* PresetManager::get_default_preset(uint8_t index) {
    if (index >= PRESET_NUMBER) return nullptr;
    return default_bank_sysex_parameters[index];
}

// ===========================================================================
// Per-mode preset support
// ===========================================================================
// File naming convention:
//   Synth: a.txt - l.txt (legacy, unchanged)
//   Drum:  d00.dat - d11.dat
//   Bass:  b00.dat - b11.dat
//   Lead:  l00.dat - l11.dat

void PresetManager::get_mode_preset_filename(Mode mode, uint8_t index, char* buf, uint8_t buf_size) {
    if (index >= PRESET_NUMBER || buf_size < 9) {
        buf[0] = '\0';
        return;
    }
    char prefix;
    switch (mode) {
        case Mode::DRUM: prefix = 'd'; break;
        case Mode::BASS: prefix = 'b'; break;
        case Mode::LEAD: prefix = 'l'; break;
        case Mode::SYNTH:
            // Synth uses legacy naming — caller should use load_config/save_config instead
            prefix = 's';
            break;
        default:
            buf[0] = '\0';
            return;
    }
    snprintf(buf, buf_size, "%c%02d.dat", prefix, index);
}

void PresetManager::save_mode_preset(Mode mode, uint8_t index, const int16_t* params) {
    if (index >= PRESET_NUMBER || !params) return;

    // For synth mode, use legacy save_config
    if (mode == Mode::SYNTH) {
        memcpy(current_sysex_parameters_, params, PARAMETER_SIZE * sizeof(int16_t));
        save_config(index, false);
        return;
    }

    char filename[12];
    get_mode_preset_filename(mode, index, filename, sizeof(filename));
    if (filename[0] == '\0') return;

    digitalWrite(_MUTE_PIN, LOW);
    AudioNoInterrupts();

    fs_.remove(filename);
    File dataFile = fs_.open(filename, FILE_WRITE);
    if (dataFile) {
        // Write as binary for efficiency (new mode presets use binary format)
        dataFile.write((const uint8_t*)params, PARAMETER_SIZE * sizeof(int16_t));
        Serial.print("Saved mode preset: ");
        Serial.println(filename);
        dataFile.close();
    } else {
        Serial.print("Error saving mode preset: ");
        Serial.println(filename);
    }

    mode_bank_numbers_[static_cast<uint8_t>(mode)] = index;

    AudioInterrupts();
    digitalWrite(_MUTE_PIN, HIGH);
}

bool PresetManager::load_mode_preset(Mode mode, uint8_t index, int16_t* params_out) {
    if (index >= PRESET_NUMBER || !params_out) return false;

    // For synth mode, use legacy load_config
    if (mode == Mode::SYNTH) {
        load_config(index);
        memcpy(params_out, current_sysex_parameters_, PARAMETER_SIZE * sizeof(int16_t));
        return true;
    }

    char filename[12];
    get_mode_preset_filename(mode, index, filename, sizeof(filename));
    if (filename[0] == '\0') return false;

    File entry = fs_.open(filename);
    if (entry) {
        size_t bytes_read = entry.read((uint8_t*)params_out, PARAMETER_SIZE * sizeof(int16_t));
        Serial.print("Loaded mode preset: ");
        Serial.println(filename);
        entry.close();

        if (bytes_read == PARAMETER_SIZE * sizeof(int16_t)) {
            mode_bank_numbers_[static_cast<uint8_t>(mode)] = index;
            return true;
        }
        // File was truncated or corrupt — fall through to factory default
        Serial.println("Warning: preset file size mismatch, using factory default");
    }

    // No saved preset found — load factory defaults if available
    // Factory defaults for each mode are provided by the respective engine modules
    // via extern PROGMEM arrays. Return false to let the caller load their own defaults.
    Serial.print("No saved preset for ");
    Serial.println(filename);
    return false;
}

int8_t PresetManager::get_mode_bank(Mode mode) const {
    uint8_t idx = static_cast<uint8_t>(mode);
    if (idx >= MODE_COUNT) return 0;
    if (mode == Mode::SYNTH) return current_bank_number_;
    return mode_bank_numbers_[idx];
}

void PresetManager::set_mode_bank(Mode mode, int8_t bank) {
    uint8_t idx = static_cast<uint8_t>(mode);
    if (idx >= MODE_COUNT) return;
    if (mode == Mode::SYNTH) {
        current_bank_number_ = bank;
    } else {
        mode_bank_numbers_[idx] = bank;
    }
}
