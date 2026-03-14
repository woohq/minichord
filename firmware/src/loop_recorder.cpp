#include "loop_recorder.h"
#include "voice_pool.h"
#include "preset_manager.h"
#include "midi_output.h"
#include "audio_graph.h"
#include <LittleFS.h>

// LittleFS instance for loop storage (shares the same flash as preset_manager)
static LittleFS_Program loop_fs;
static bool loop_fs_ready = false;

// Large buffers in DMAMEM (OCRAM/RAM2) to save DTCM
// LoopLayer: 8 layers × ~2KB snapshots each ≈ 16KB
// LoopEvent pool: 2048 × 10 bytes ≈ 20KB
// Total: ~36KB moved from RAM1 to RAM2
DMAMEM static LoopLayer dmamem_layers[MAX_LOOP_LAYERS];
DMAMEM static LoopEvent dmamem_event_pool[MAX_LOOP_EVENTS];

void LoopRecorder::init(VoicePool* pool, PresetManager* preset_mgr) {
    voice_pool_ = pool;
    preset_mgr_ = preset_mgr;

    // Point to DMAMEM-allocated storage
    layers_ = dmamem_layers;
    event_pool_ = dmamem_event_pool;

    // Initialize layer pointers
    for (uint8_t i = 0; i < MAX_LOOP_LAYERS; i++) {
        layers_[i].events = nullptr;
        layers_[i].event_count = 0;
        layers_[i].max_events = 0;
        layers_[i].primary_mode = Mode::SYNTH;
        memset(layers_[i].preset_indices, 0, sizeof(layers_[i].preset_indices));
        memset(layers_[i].preset_snapshots, 0, sizeof(layers_[i].preset_snapshots));
    }

    // Zero event pool
    memset(event_pool_, 0, MAX_LOOP_EVENTS * sizeof(LoopEvent));
    memset(playback_cursors_, 0, sizeof(playback_cursors_));

    // Mount filesystem for loop storage
    // Note: preset_manager already called fs.begin(), but LittleFS_Program
    // supports multiple instances pointing to the same flash region.
    // We use a separate instance so loop I/O doesn't interfere with preset I/O.
    if (!loop_fs.begin(1024 * 1024)) {
        Serial.println("LoopRecorder: filesystem mount failed");
    } else {
        loop_fs_ready = true;
    }
}

// ---- Recording ----

void LoopRecorder::start_recording() {
    if (recording_) return;
    if (layer_count_ >= MAX_LOOP_LAYERS) return;

    recording_ = true;
    record_start_us_ = micros();
    record_event_start_ = next_free_event_;

    // Set up the new layer
    LoopLayer& layer = layers_[layer_count_];
    layer.events = &event_pool_[record_event_start_];
    layer.event_count = 0;
    layer.max_events = MAX_LOOP_EVENTS - next_free_event_;
    layer.primary_mode = recording_mode_;

    // Snapshot presets at record start
    snapshot_presets();

    // If there are existing layers, resume playback
    if (layer_count_ > 0 && !playing_) {
        start_playback();
    }
}

void LoopRecorder::stop_recording() {
    if (!recording_) return;

    uint32_t elapsed = micros() - record_start_us_;

    // First layer sets the loop length
    if (layer_count_ == 0) {
        loop_length_us_ = elapsed;
    }

    // Finalize event count (already set incrementally in record_event)
    recording_ = false;
    layer_count_++;

    // Start playback with all layers
    start_playback();
}

void LoopRecorder::discard_recording() {
    if (!recording_) return;

    // Roll back the event pool pointer
    next_free_event_ = record_event_start_;

    // Clear the tentative layer
    LoopLayer& layer = layers_[layer_count_];
    layer.events = nullptr;
    layer.event_count = 0;
    layer.max_events = 0;

    recording_ = false;
}

void LoopRecorder::record_event(const LoopEvent& event) {
    if (!recording_) return;
    if (next_free_event_ >= MAX_LOOP_EVENTS) return;

    uint32_t elapsed = micros() - record_start_us_;

    // Auto-stop if overdub exceeds loop length (for layers after the first)
    if (layer_count_ > 0 && loop_length_us_ > 0 && elapsed >= loop_length_us_) {
        stop_recording();
        return;
    }

    // Store event with adjusted timestamp
    LoopEvent& stored = event_pool_[next_free_event_];
    stored = event;
    stored.timestamp_us = elapsed;

    next_free_event_++;
    layers_[layer_count_].event_count++;
}

// ---- Playback ----

void LoopRecorder::start_playback() {
    if (layer_count_ == 0 && !recording_) return;

    playing_ = true;
    playback_start_us_ = micros();
    reset_playback_cursors();
}

void LoopRecorder::pause_playback() {
    playing_ = false;

    // Release all playback voices
    for (uint8_t i = 0; i < layer_count_; i++) {
        if (voice_pool_) {
            voice_pool_->release_layer(i);
        }
    }
}

void LoopRecorder::update() {
    if (!playing_ || loop_length_us_ == 0) return;

    uint32_t now = micros();
    uint32_t elapsed = now - playback_start_us_;

    // Handle loop wrapping
    if (elapsed >= loop_length_us_) {
        playback_start_us_ = now;
        elapsed = 0;
        reset_playback_cursors();

        // Release all playback voices at loop boundary for clean restart
        for (uint8_t i = 0; i < layer_count_; i++) {
            if (voice_pool_) {
                voice_pool_->release_layer(i);
            }
        }
    }

    // Advance each layer's cursor and play events that are due
    for (uint8_t i = 0; i < layer_count_; i++) {
        const LoopLayer& layer = layers_[i];
        uint16_t& cursor = playback_cursors_[i];

        while (cursor < layer.event_count) {
            const LoopEvent& ev = layer.events[cursor];
            if (ev.timestamp_us <= elapsed) {
                play_event(ev, i);
                cursor++;
            } else {
                break;
            }
        }
    }

    // Also handle auto-stop for active recording (overdub)
    if (recording_ && layer_count_ > 0) {
        uint32_t rec_elapsed = now - record_start_us_;
        if (rec_elapsed >= loop_length_us_) {
            stop_recording();
        }
    }
}

void LoopRecorder::play_event(const LoopEvent& event, uint8_t layer_id) {
    if (!voice_pool_) return;

    uint8_t event_type = event.type;

    if (event_type == static_cast<uint8_t>(LoopEventType::NOTE_ON)) {
        // Allocate a voice from the pool for this layer
        int8_t vi = voice_pool_->allocate(event.mode, layer_id);
        if (vi < 0) return;

        // Configure voice with the layer's preset snapshot for the event's mode
        const LoopLayer& layer = layers_[layer_id];
        uint8_t mode_idx = static_cast<uint8_t>(event.mode);
        if (mode_idx < MODE_COUNT) {
            voice_pool_->configure_voice(vi, layer.preset_snapshots[mode_idx]);
        }

        // Calculate frequency from MIDI note and trigger
        float freq = 440.0f * powf(2.0f, (event.note - 69) / 12.0f);
        voice_pool_->note_on(vi, freq, event.note, event.velocity);

        // Queue MIDI output on layer's cable
        midi_output::queue_note_on(layer_id, 1, event.note, event.velocity);

    } else if (event_type == static_cast<uint8_t>(LoopEventType::NOTE_OFF)) {
        // Find the active voice for this note in this layer and release it
        for (uint8_t v = 0; v < POOL_VOICE_COUNT; v++) {
            const Voice& voice = voice_pool_->get_voice(v);
            if (voice.active && voice.layer_id == layer_id &&
                voice.midi_note == event.note && voice.mode == event.mode) {
                voice_pool_->note_off(v);
                // Don't call release() — let the envelope decay naturally.
                // The voice will be reclaimed when stealing is needed.
                break;
            }
        }

        // Queue MIDI output
        midi_output::queue_note_off(layer_id, 1, event.note, 0);
    }
    // MODE_SWITCH and PRESET_CHANGE events are informational only
    // (preset snapshots handle the sound configuration)
}

void LoopRecorder::reset_playback_cursors() {
    for (uint8_t i = 0; i < MAX_LOOP_LAYERS; i++) {
        playback_cursors_[i] = 0;
    }
}

// ---- Layer management ----

void LoopRecorder::undo_last_layer() {
    if (layer_count_ == 0) return;

    // Stop playback voices for the last layer
    if (voice_pool_) {
        voice_pool_->release_layer(layer_count_ - 1);
    }

    layer_count_--;

    // Reclaim event pool space
    if (layer_count_ == 0) {
        next_free_event_ = 0;
        loop_length_us_ = 0;
        playing_ = false;
    } else {
        // Recalculate next_free_event_ to the end of the last remaining layer
        const LoopLayer& last = layers_[layer_count_ - 1];
        next_free_event_ = (last.events - event_pool_) + last.event_count;
    }
}

void LoopRecorder::clear_all() {
    // Release all playback voices
    if (voice_pool_) {
        for (uint8_t i = 0; i < layer_count_; i++) {
            voice_pool_->release_layer(i);
        }
    }

    layer_count_ = 0;
    next_free_event_ = 0;
    loop_length_us_ = 0;
    playing_ = false;
    recording_ = false;

    // Reset layer structs
    for (uint8_t i = 0; i < MAX_LOOP_LAYERS; i++) {
        layers_[i].events = nullptr;
        layers_[i].event_count = 0;
        layers_[i].max_events = 0;
    }

    reset_playback_cursors();
}

uint8_t LoopRecorder::layers_for_mode(Mode mode) const {
    uint8_t count = 0;
    for (uint8_t i = 0; i < layer_count_; i++) {
        if (layers_[i].primary_mode == mode) {
            count++;
        }
    }
    return count;
}

bool LoopRecorder::can_record_mode(Mode mode) const {
    if (layer_count_ >= MAX_LOOP_LAYERS) return false;

    uint8_t mode_count = layers_for_mode(mode);
    switch (mode) {
        case Mode::SYNTH: return mode_count < MAX_SYNTH_LAYERS;
        case Mode::DRUM:  return mode_count < MAX_DRUM_LAYERS;
        case Mode::BASS:  return mode_count < MAX_BASS_LAYERS;
        case Mode::LEAD:  return mode_count < MAX_LEAD_LAYERS;
        default:          return false;
    }
}

// ---- Preset snapshot ----

void LoopRecorder::snapshot_presets() {
    if (!preset_mgr_) return;
    if (layer_count_ >= MAX_LOOP_LAYERS) return;

    LoopLayer& layer = layers_[layer_count_];

    // Snapshot synth mode params from the current sysex buffer
    const int16_t* synth_params = preset_mgr_->get_current_params();
    if (synth_params) {
        memcpy(layer.preset_snapshots[static_cast<uint8_t>(Mode::SYNTH)],
               synth_params, PARAMETER_SIZE * sizeof(int16_t));
    }

    // For other modes, load from their current bank
    for (uint8_t m = 1; m < MODE_COUNT; m++) {
        Mode mode = static_cast<Mode>(m);
        int8_t bank = preset_mgr_->get_mode_bank(mode);
        int16_t params[PARAMETER_SIZE];
        if (preset_mgr_->load_mode_preset(mode, bank, params)) {
            memcpy(layer.preset_snapshots[m], params, PARAMETER_SIZE * sizeof(int16_t));
        } else {
            // No preset saved — zero out (engine defaults will apply)
            memset(layer.preset_snapshots[m], 0, PARAMETER_SIZE * sizeof(int16_t));
        }
        layer.preset_indices[m] = bank;
    }
    layer.preset_indices[0] = preset_mgr_->get_mode_bank(Mode::SYNTH);
}

// ---- Loop storage (LittleFS) ----

void LoopRecorder::get_slot_filename(uint8_t slot, char* buf, uint8_t buf_size) {
    if (slot >= LOOP_SLOT_COUNT || buf_size < 12) {
        buf[0] = '\0';
        return;
    }
    snprintf(buf, buf_size, "loop%02d.dat", slot);
}

void LoopRecorder::save_to_slot(uint8_t slot) {
    if (!loop_fs_ready) return;
    if (slot >= LOOP_SLOT_COUNT) return;
    if (layer_count_ == 0) return;

    char filename[16];
    get_slot_filename(slot, filename, sizeof(filename));

    // Mute audio during flash write
    digitalWrite(_MUTE_PIN, LOW);
    AudioNoInterrupts();

    loop_fs.remove(filename);
    File f = loop_fs.open(filename, FILE_WRITE);
    if (!f) {
        Serial.print("LoopRecorder: failed to open ");
        Serial.println(filename);
        AudioInterrupts();
        digitalWrite(_MUTE_PIN, HIGH);
        return;
    }

    // Write file header
    LoopFileHeader header;
    header.layer_count = layer_count_;
    header.reserved = 0;
    header.total_events = next_free_event_;
    header.loop_length_us = loop_length_us_;
    f.write((const uint8_t*)&header, sizeof(header));

    // Write per-layer headers and preset snapshots
    for (uint8_t i = 0; i < layer_count_; i++) {
        LoopLayerHeader lh;
        lh.primary_mode = layers_[i].primary_mode;
        memcpy(lh.preset_indices, layers_[i].preset_indices, MODE_COUNT);
        lh.event_count = layers_[i].event_count;
        lh.reserved = 0;
        f.write((const uint8_t*)&lh, sizeof(lh));

        // Write preset snapshots (MODE_COUNT * PARAMETER_SIZE * 2 bytes)
        f.write((const uint8_t*)layers_[i].preset_snapshots,
                MODE_COUNT * PARAMETER_SIZE * sizeof(int16_t));
    }

    // Write all events (contiguous from event_pool_[0] to event_pool_[next_free_event_])
    if (next_free_event_ > 0) {
        f.write((const uint8_t*)event_pool_,
                next_free_event_ * sizeof(LoopEvent));
    }

    f.close();

    Serial.print("LoopRecorder: saved to ");
    Serial.println(filename);

    AudioInterrupts();
    digitalWrite(_MUTE_PIN, HIGH);
}

bool LoopRecorder::load_from_slot(uint8_t slot) {
    if (!loop_fs_ready) return false;
    if (slot >= LOOP_SLOT_COUNT) return false;

    char filename[16];
    get_slot_filename(slot, filename, sizeof(filename));

    File f = loop_fs.open(filename);
    if (!f) {
        Serial.print("LoopRecorder: slot empty: ");
        Serial.println(filename);
        return false;
    }

    // Clear current state first
    clear_all();

    // Read file header
    LoopFileHeader header;
    if (f.read((uint8_t*)&header, sizeof(header)) != sizeof(header)) {
        Serial.println("LoopRecorder: header read failed");
        f.close();
        return false;
    }

    if (header.layer_count > MAX_LOOP_LAYERS || header.total_events > MAX_LOOP_EVENTS) {
        Serial.println("LoopRecorder: invalid header values");
        f.close();
        return false;
    }

    loop_length_us_ = header.loop_length_us;

    // Read per-layer headers and preset snapshots
    uint16_t event_offset = 0;
    for (uint8_t i = 0; i < header.layer_count; i++) {
        LoopLayerHeader lh;
        if (f.read((uint8_t*)&lh, sizeof(lh)) != sizeof(lh)) {
            Serial.println("LoopRecorder: layer header read failed");
            f.close();
            clear_all();
            return false;
        }

        layers_[i].primary_mode = lh.primary_mode;
        memcpy(layers_[i].preset_indices, lh.preset_indices, MODE_COUNT);
        layers_[i].event_count = lh.event_count;
        layers_[i].events = &event_pool_[event_offset];
        layers_[i].max_events = lh.event_count;

        // Read preset snapshots
        size_t snap_size = MODE_COUNT * PARAMETER_SIZE * sizeof(int16_t);
        if (f.read((uint8_t*)layers_[i].preset_snapshots, snap_size) != snap_size) {
            Serial.println("LoopRecorder: snapshot read failed");
            f.close();
            clear_all();
            return false;
        }

        event_offset += lh.event_count;
    }

    // Read all events
    if (header.total_events > 0) {
        size_t ev_size = header.total_events * sizeof(LoopEvent);
        if (f.read((uint8_t*)event_pool_, ev_size) != ev_size) {
            Serial.println("LoopRecorder: event read failed");
            f.close();
            clear_all();
            return false;
        }
    }

    layer_count_ = header.layer_count;
    next_free_event_ = header.total_events;
    f.close();

    Serial.print("LoopRecorder: loaded from ");
    Serial.println(filename);
    return true;
}

bool LoopRecorder::is_slot_occupied(uint8_t slot) const {
    if (!loop_fs_ready) return false;
    if (slot >= LOOP_SLOT_COUNT) return false;

    char filename[16];
    get_slot_filename(slot, filename, sizeof(filename));

    File f = loop_fs.open(filename);
    if (f) {
        bool has_data = (f.size() > sizeof(LoopFileHeader));
        f.close();
        return has_data;
    }
    return false;
}

void LoopRecorder::set_current_slot(uint8_t slot) {
    if (slot < LOOP_SLOT_COUNT) {
        current_mgmt_slot_ = slot;
    }
}

void LoopRecorder::next_slot() {
    current_mgmt_slot_ = (current_mgmt_slot_ + 1) % LOOP_SLOT_COUNT;
}

void LoopRecorder::prev_slot() {
    if (current_mgmt_slot_ == 0) {
        current_mgmt_slot_ = LOOP_SLOT_COUNT - 1;
    } else {
        current_mgmt_slot_--;
    }
}

// ---- Auto-save recovery ----

void LoopRecorder::save_recovery() {
    if (!loop_fs_ready) return;
    if (layer_count_ == 0) return;

    // Use a special recovery filename
    loop_fs.remove("recovery.dat");
    File f = loop_fs.open("recovery.dat", FILE_WRITE);
    if (!f) return;

    LoopFileHeader header;
    header.layer_count = layer_count_;
    header.reserved = 0;
    header.total_events = next_free_event_;
    header.loop_length_us = loop_length_us_;
    f.write((const uint8_t*)&header, sizeof(header));

    for (uint8_t i = 0; i < layer_count_; i++) {
        LoopLayerHeader lh;
        lh.primary_mode = layers_[i].primary_mode;
        memcpy(lh.preset_indices, layers_[i].preset_indices, MODE_COUNT);
        lh.event_count = layers_[i].event_count;
        lh.reserved = 0;
        f.write((const uint8_t*)&lh, sizeof(lh));
        f.write((const uint8_t*)layers_[i].preset_snapshots,
                MODE_COUNT * PARAMETER_SIZE * sizeof(int16_t));
    }

    if (next_free_event_ > 0) {
        f.write((const uint8_t*)event_pool_,
                next_free_event_ * sizeof(LoopEvent));
    }

    f.close();
    Serial.println("LoopRecorder: recovery saved");
}

bool LoopRecorder::load_recovery() {
    if (!loop_fs_ready) return false;

    File f = loop_fs.open("recovery.dat");
    if (!f) return false;

    // Reuse load logic — copy recovery.dat to a temp slot then load
    // Actually, just read directly like load_from_slot but with different filename

    clear_all();

    LoopFileHeader header;
    if (f.read((uint8_t*)&header, sizeof(header)) != sizeof(header)) {
        f.close();
        return false;
    }

    if (header.layer_count > MAX_LOOP_LAYERS || header.total_events > MAX_LOOP_EVENTS) {
        f.close();
        return false;
    }

    loop_length_us_ = header.loop_length_us;

    uint16_t event_offset = 0;
    for (uint8_t i = 0; i < header.layer_count; i++) {
        LoopLayerHeader lh;
        if (f.read((uint8_t*)&lh, sizeof(lh)) != sizeof(lh)) {
            f.close();
            clear_all();
            return false;
        }

        layers_[i].primary_mode = lh.primary_mode;
        memcpy(layers_[i].preset_indices, lh.preset_indices, MODE_COUNT);
        layers_[i].event_count = lh.event_count;
        layers_[i].events = &event_pool_[event_offset];
        layers_[i].max_events = lh.event_count;

        size_t snap_size = MODE_COUNT * PARAMETER_SIZE * sizeof(int16_t);
        if (f.read((uint8_t*)layers_[i].preset_snapshots, snap_size) != snap_size) {
            f.close();
            clear_all();
            return false;
        }

        event_offset += lh.event_count;
    }

    if (header.total_events > 0) {
        size_t ev_size = header.total_events * sizeof(LoopEvent);
        if (f.read((uint8_t*)event_pool_, ev_size) != ev_size) {
            f.close();
            clear_all();
            return false;
        }
    }

    layer_count_ = header.layer_count;
    next_free_event_ = header.total_events;
    f.close();

    Serial.println("LoopRecorder: recovery loaded");
    return true;
}

// ---- MIDI export ----

const LoopLayer* LoopRecorder::get_layer(uint8_t index) const {
    if (index >= layer_count_) return nullptr;
    return &layers_[index];
}
