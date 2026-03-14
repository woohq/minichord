#ifndef VOICE_POOL_H
#define VOICE_POOL_H

#include "config.h"
#include "types.h"

class VoicePool {
public:
    void init();
    int8_t allocate(Mode mode, uint8_t layer_id);
    void release(uint8_t voice_index);
    void release_layer(uint8_t layer_id);
    void configure_voice(uint8_t idx, const int16_t* preset_params);
    void note_on(uint8_t idx, float freq, uint8_t midi_note, uint8_t vel);
    void note_off(uint8_t idx);
    uint8_t active_count() const;
    Voice& get_voice(uint8_t idx);
    const Voice& get_voice(uint8_t idx) const;

private:
    int8_t find_free();
    int8_t steal_oldest();
};

#endif // VOICE_POOL_H
