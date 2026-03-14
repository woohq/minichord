# Minichord Firmware Mod — Consolidated Design Summary

## Overview

Transform the minichord from a chord-focused synth into a multi-instrument looping workstation, while preserving 100% of the original functionality as the default experience.

---

## 1. Four Instrument Modes

**Cycling:** Hold Up+Down cycles forward through synth → drum → bass → lead → synth.

### Synth Mode (Original)
- **Buttons:** 7 chord roots (circle of 5ths) × 3 chord types = chords
- **Strip:** 12-segment harp
- **Arpeggiator:** Long-press rhythm (original behavior)
- **Presets:** 12 (original 12 factory presets preserved)
- **Loop layers:** Max 1 (harp included in chord layer)

### Drum Mode
- **Buttons:** Top row = hi-hats, middle = snares, bottom = kicks. 7 columns = 7 pitches tuned to current key/scale. Multiple simultaneous hits supported.
- **Sharp modifier:** Preset-dependent alternates (default: open/closed hat, 808 kick, rimshot/clap snare)
- **Strip:** Configurable per preset (toms, drum rolls, shaker, etc.). Pot can switch strip behavior.
- **Patterns:** Long-press rhythm activates preset-defined drum pattern
- **Presets:** 12
- **Loop layers:** Max 2

### Bass Mode
- **Buttons:** 7 columns = same notes (circle of 5ths), 3 rows = 3 octaves (low range). Multiple simultaneous notes supported.
- **Sharp:** Half step up
- **Strip:** Vibrato depth control
- **Arpeggiator:** Programmable step sequencer — hold buttons to define note set, preset defines pattern with direct + derived intervals (octaves, 3rds, 5ths of held notes). Sustain behavior preset-dependent.
- **Presets:** 12
- **Loop layers:** Max 2

### Lead Mode
- Same as bass but higher octave range
- **Presets:** 12
- **Loop layers:** Max 2

**Total presets:** 48 (12 per mode) stored on LittleFS.

---

## 2. Voice Pool

**Architecture:** Shared pool of ~32 full-featured voices + 12 dedicated harp voices.

- All modes draw from the same pool
- Every voice is full quality (multiple oscillators, filter, envelopes, LFOs) — no simplified playback voices
- Polyphony per mode is a preset parameter (mono, 2-voice, 4-voice chord, etc.)
- Harp keeps 12 dedicated voices (1:1 segment mapping, not pooled)

**Voice stealing:** When pool is exhausted, oldest voice is stolen. Brief LED flash indicates stealing.

**Layer limits using pool:**
- Synth chords: 1 loop layer (4 voices × 1 = 4 pool voices for playback)
- Drum/bass/lead: 2 loop layers each
- Total max 8 layers across all modes
- Live playing also draws from pool

**Backwards compatible:** Default synth preset uses 4 voices per chord, behaving identically to original firmware.

---

## 3. Loop Recorder

**Concept:** MIDI/note-event recorder. Records timestamped button/strip events and replays through voice pool. Each layer stores a preset snapshot for distinct playback sounds. Not audio looping.

### Interaction Flow
1. **Sharp + tap rhythm** → recording standby
2. **Play anything** → existing loops resume + new layer recording starts
3. **Tap rhythm** → save layer, all layers loop
4. Improvise freely over loops (not recorded)
5. **Sharp + tap rhythm** → pause playback, back to standby for overdubbing

**First loop sets the length.** Overdubs auto-stop at that boundary.

### Controls in Recording Standby
| Input | Action |
|---|---|
| Tap rhythm | Tap-tempo (set BPM) |
| Double-tap rhythm | Toggle metronome |
| Long-press rhythm | Arp/pattern toggle |
| Sharp + tap rhythm | Exit standby |
| Hold Up+Down | Cycle modes (stay in standby) |

### Controls While Recording
| Input | Action |
|---|---|
| Tap rhythm | Save layer → playback |
| Sharp + tap rhythm | Discard layer (cancel) |
| Hold Up+Down | Cycle modes mid-recording |

### Controls During Playback
| Input | Action |
|---|---|
| Sharp + tap rhythm | Pause → standby |
| Hold Down + tap Sharp | Undo last layer (LED red warning while Down held) |
| Hold Up + tap Sharp | Clear all → normal (LED dark red warning while Up held) |
| Long-press rhythm | Arp/pattern toggle |
| Hold Up+Down | Cycle modes (loops keep playing) |
| Up/Down | Cycle presets |
| Play anything | Live improvisation (not recorded) |

### On-Device Loop Storage (8 slots)
- **Sharp + hold Up+Down** → enter loop management
- **Up/Down** → cycle slots
- **Long-press Up+Down** → save current loop to slot (copy — loop stays active)
- **Tap rhythm** → load selected slot (replaces current loop)
- **Sharp + hold Up+Down** → exit loop management
- To start fresh: clear all (hold Up + tap Sharp), then record

### Metronome
- Toggle via double-tap rhythm in standby
- BPM set by tap-tempo
- Quiet reference click, no quantization
- Patterns share the same BPM

### Pattern Recording
- Arm pattern in standby (long-press rhythm)
- First note triggers both pattern and recording
- Pattern notes are baked into the loop layer

---

## 4. LED System

**Per-mode color gradients:** Each mode has a two-color gradient. Item position (preset number, loop slot) determines where on the gradient the color falls. Mode is instantly recognizable by color range. Red is reserved exclusively for destructive/warning states (undo, clear-all confirmations).

| Mode | Gradient |
|---|---|
| Synth | Warm gold → amber |
| Drum | Cyan → blue |
| Bass | Green → teal |
| Lead | Purple → magenta |
| Loop Mgmt | White → yellow |

**State indication via behavior:**
| State | LED Behavior |
|---|---|
| Normal / Playback | Solid |
| Recording standby | Slow pulse |
| Recording | Fast pulse |
| Loop management | Solid (loop mgmt gradient) |
| Metronome on | Beat-synced flash overlay |
| Pattern armed | Rapid blink overlay |
| Hold Down (undo warning) | Red while held |
| Hold Up (clear-all warning) | Dark red while held |
| Layer count | Blink N times on entering standby |
| Near layer limit | Warning flash pattern |

---

## 5. USB MIDI Output

**9 virtual cables:**
- Ports 1-8: one per loop layer slot (assigned as recorded, silent if empty)
- Port 9: live playing

Per-layer ports allow DAWs to route each layer to a different instrument. Merging is easy; splitting after the fact is impossible — so per-layer is the right default.

---

## 6. Preset Library & AI Generation

**Local JSON preset files:**
```json
{
  "name": "Dark Ambient Pad",
  "type": "synth",
  "description": "Slow attack, heavy reverb, dark filtered pad",
  "tags": ["ambient", "dark", "pad"],
  "prompt": "dark ambient pad with slow attack and heavy reverb",
  "history": [
    {"feedback": "too bright", "previous_parameters": "127,64,89,..."}
  ],
  "parameters": "110,64,45,12,..."
}
```

**AI workflow:** Prompt a preset → AI generates parameters → load via minicontrol or CLI → tweak to taste → iterate with feedback ("too bright", "more reverb").

**Loading:** Minicontrol webapp (primary) or CLI tool (for automation/AI workflows).

---

## 7. Minicontrol Webapp Extensions

- **Drum preset editor:** per-drum synthesis params, sharp modifier config, strip behavior, rhythm pattern editor
- **Bass/lead preset editor:** oscillator/filter/envelope params, arpeggiator step sequencer pattern editor
- **Loop management:** view layers, save/name loops, export to MIDI (each layer = separate track with mode/preset labels)
- **Mode detection:** webapp detects current mode and shows relevant editor

---

## 8. MIDI Export

- Each layer exports as a separate MIDI track
- Track names include mode and preset info
- Accessible via minicontrol webapp and CLI tool

---

## 9. Soundfonts (Future — Details TBD)

- Soundfont (.sf2) support only while connected to laptop with minicontrol open
- Data streamed over USB (not stored on device)
- Could apply to any mode (synth, drums, bass, lead)
- Design details deferred: USB protocol, rendering approach, preset integration

---

## Storage Budget

| Data | Size | Count | Total |
|---|---|---|---|
| Synth presets | ~2KB | 12 | ~24KB |
| Drum presets | ~2KB | 12 | ~24KB |
| Bass presets | ~2KB | 12 | ~24KB |
| Lead presets | ~2KB | 12 | ~24KB |
| Saved loops | ~10-20KB | 8 | ~80-160KB |
| **Total** | | | **~176-256KB** |

LittleFS capacity: ~960KB+. Well within limits.

---

## Button Map Summary (All Modes)

| Input | Normal | Rec Standby | Recording | Playback | Loop Mgmt |
|---|---|---|---|---|---|
| Hold Up+Down | Cycle mode | Cycle mode | Cycle mode | Cycle mode (loops play) | — |
| Up/Down | Cycle presets | — | — | Cycle presets | Cycle loop slots |
| Sharp + tap rhythm | → Standby | Exit standby | Discard layer | → Standby | — |
| Tap rhythm | Tap-tempo | Tap-tempo | Save layer | Tap-tempo | Load slot |
| Double-tap rhythm | — | Toggle metronome | — | — | — |
| Long-press rhythm | Arp/pattern | Arp/pattern | — | Arp/pattern | — |
| Hold Down + tap Sharp | — | — | — | Undo layer | — |
| Hold Up + tap Sharp | — | — | — | Clear all | — |
| Sharp + hold Up+Down | → Loop mgmt | — | — | → Loop mgmt | Exit loop mgmt |
| Long-press Up+Down | — | — | — | — | Save loop |
| Play buttons | Play notes | Start recording | Record events | Improvise | — |
