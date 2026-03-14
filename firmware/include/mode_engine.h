#ifndef MODE_ENGINE_H
#define MODE_ENGINE_H

#include <stdint.h>

class ModeEngine {
public:
    virtual void activate() = 0;
    virtual void deactivate() = 0;
    virtual void on_button(uint8_t id, bool pressed, bool sharp) = 0;
    virtual void on_strip(uint8_t segment, bool pressed) = 0;
    virtual void on_strip_position(uint8_t position) = 0;
    virtual void on_pot(uint8_t pot_id, int16_t value) = 0;
    virtual void on_rhythm_tick(uint8_t step) = 0;
    virtual void apply_preset(const int16_t* params) = 0;
    virtual void setup_pots() = 0;
    virtual void update() = 0;
    virtual ~ModeEngine() = default;
};

#endif // MODE_ENGINE_H
