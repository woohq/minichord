# Loop Recorder — State Diagram

## States

```mermaid
stateDiagram-v2
    [*] --> NORMAL

    state "NORMAL (Synth)" as NORMAL
    state "DRUM MODE" as DRUM
    state "REC STANDBY" as STANDBY
    state "RECORDING" as RECORDING
    state "PLAYBACK" as PLAYBACK
    state "LOOP MGMT" as LOOP_MGMT

    %% === NORMAL ===
    NORMAL --> DRUM : Hold Up+Down
    NORMAL --> STANDBY : Sharp + Tap Rhythm
    NORMAL --> LOOP_MGMT : Sharp + Hold Up+Down

    %% === DRUM MODE ===
    DRUM --> NORMAL : Hold Up+Down
    DRUM --> STANDBY : Sharp + Tap Rhythm
    DRUM --> LOOP_MGMT : Sharp + Hold Up+Down

    %% === REC STANDBY ===
    note right of STANDBY
        Tap Rhythm = tap-tempo (set BPM)
        Double-tap Rhythm = toggle metronome
        Long-press Rhythm = arp/pattern toggle
        Hold Up+Down = toggle synth/drum (stay in standby)
        LED: slow pulse, color from mode gradient
    end note

    STANDBY --> RECORDING : Play anything (chord/drum/harp)
    STANDBY --> NORMAL : Sharp + Tap Rhythm (exit, no layers)
    STANDBY --> PLAYBACK : Sharp + Tap Rhythm (exit, layers exist → resume)

    %% === RECORDING ===
    note right of RECORDING
        If pattern armed: pattern plays along
        If existing layers: they play simultaneously
        Overdub auto-stops at first loop's length
        Layer stores current preset + mode snapshot
        Hold Up+Down = toggle synth/drum mid-recording
        LED: fast pulse, color from mode gradient
    end note

    RECORDING --> PLAYBACK : Tap Rhythm (save layer)
    RECORDING --> PLAYBACK : Auto-stop (overdub hit loop length)
    RECORDING --> PLAYBACK : Sharp + Tap Rhythm (discard, layers exist)
    RECORDING --> NORMAL : Sharp + Tap Rhythm (discard, no other layers)

    %% === PLAYBACK ===
    note right of PLAYBACK
        Improvise freely — not recorded
        Up/Down = cycle presets
        Hold Up+Down = toggle synth/drum (loops keep playing)
        Tap Rhythm = tap-tempo
        Long-press Rhythm = arp/pattern toggle
        Hold Down + tap Sharp = undo last layer (LED red while Down held)
        Hold Up + tap Sharp = clear all (LED dark red while Up held)
        Each layer plays back through voice pool with its own preset
        LED: solid, color from mode gradient
    end note

    PLAYBACK --> STANDBY : Sharp + Tap Rhythm (pause playback)
    PLAYBACK --> PLAYBACK : Hold Down + Tap Sharp (undo layer, others remain)
    PLAYBACK --> NORMAL : Hold Down + Tap Sharp (undo layer, was the only one)
    PLAYBACK --> NORMAL : Hold Up + Tap Sharp (clear all)
    PLAYBACK --> DRUM : Hold Up+Down (loops keep playing)
    PLAYBACK --> LOOP_MGMT : Sharp + Hold Up+Down

    %% === LOOP MGMT ===
    note right of LOOP_MGMT
        Up/Down = cycle saved loop slots
        Long-press Up+Down = save current loop to slot
        Tap Rhythm = load selected slot → PLAYBACK
        Cannot start new recording until current loop saved or deleted
        LED: color from loop mgmt gradient
    end note

    LOOP_MGMT --> PLAYBACK : Tap Rhythm (load slot, replaces current loop)
    LOOP_MGMT --> NORMAL : Sharp + Hold Up+Down (exit, no change)
```

## Full Button Map by State

### NORMAL / DRUM MODE
| Input | Action |
|---|---|
| Hold Up+Down | Toggle synth ↔ drum mode |
| Sharp + Tap Rhythm | → REC STANDBY |
| Sharp + Hold Up+Down | → LOOP MGMT |
| Tap Rhythm | Tap-tempo (set BPM) |
| Long-press Rhythm | Arp/pattern toggle |
| Up/Down | Cycle presets |
| Sharp + turn pot | Alternate pot function |

### REC STANDBY
| Input | Action |
|---|---|
| Play anything | → RECORDING (starts loop + any armed pattern) |
| Tap Rhythm | Tap-tempo (set BPM for metronome + patterns) |
| Double-tap Rhythm | Toggle metronome on/off |
| Long-press Rhythm | Arp/pattern toggle |
| Sharp + Tap Rhythm | Exit standby (→ PLAYBACK if layers exist, → NORMAL if none) |
| Hold Up+Down | Toggle synth ↔ drum (stay in standby) |

### RECORDING
| Input | Action |
|---|---|
| Tap Rhythm | Save layer → PLAYBACK |
| Sharp + Tap Rhythm | Discard layer (→ PLAYBACK if other layers, → NORMAL if first) |
| Play chords/drums/harp | Recorded into current layer |
| (Auto) Overdub hits loop length | Auto-save layer → PLAYBACK |
| Hold Up+Down | Toggle synth ↔ drum (stay in recording) |

### PLAYBACK
| Input | Action |
|---|---|
| Sharp + Tap Rhythm | Pause playback → REC STANDBY |
| Hold Down + Tap Sharp | Undo last layer (LED red while Down held; → NORMAL if only layer) |
| Hold Up + Tap Sharp | Clear all → NORMAL (LED dark red while Up held) |
| Long-press Rhythm | Arp/pattern toggle |
| Hold Up+Down | Toggle synth ↔ drum (loops keep playing) |
| Sharp + Hold Up+Down | → LOOP MGMT |
| Up/Down | Cycle presets (not loops) |
| Tap Rhythm | Tap-tempo (update BPM for future recordings) |
| Play anything | Live improvisation (not recorded) |

### LOOP MGMT
| Input | Action |
|---|---|
| Up/Down | Cycle through saved loop slots |
| Long-press Up+Down | Save current loop to selected slot |
| Tap Rhythm | Load selected slot → PLAYBACK (replaces current loop) |
| Sharp + Hold Up+Down | Exit loop management (no change) |

---

## LED Behavior

Each mode uses a **two-color gradient** — item position (preset number, loop slot, etc.) determines where on the gradient the color falls. Red is reserved exclusively for destructive/warning states (undo and clear-all confirmations) — no mode gradient uses red.

| Mode | Gradient |
|---|---|
| Synth | Warm gold → amber |
| Drum | Cyan → blue |
| Bass | Green → teal |
| Lead | Purple → magenta |
| Loop Mgmt | White → yellow |

| State | LED Behavior |
|---|---|
| Normal / Playback | Solid — color = current preset on mode gradient |
| Rec Standby | Slow pulse — inherits mode gradient |
| Recording | Fast pulse — inherits mode gradient |
| Loop Mgmt | Solid — color = current slot on loop mgmt gradient |
| Metronome on | Beat-synced flash overlaid on current color |
| Pattern armed | Rapid blink overlaid on current color |
| Hold Down (undo warning) | Red while Down is held |
| Hold Up (clear-all warning) | Dark red while Up is held |
| Layer count | Blink N times on entering standby |
| Near layer limit (8) | Warning flash pattern |

---

## Current Loop vs Saved Loops

There is always one **"current" working loop** (unsaved). Saved loops live in numbered slots on device storage.

- You can only have one current loop at a time
- To start a fresh recording, you must either **save** or **delete** the current loop
- Loading a saved loop from loop management **replaces** the current loop (save first if you want to keep it)
- In loop management, you browse saved slots and can switch between them without affecting the current loop until you explicitly load one (Tap Rhythm)

---

## Voice Pool Integration

Each layer records a **preset snapshot** (which preset + mode was active). On playback:
- The voice pool allocates voices per-layer
- Each voice is configured to that layer's stored preset
- Layers sound like distinct instruments (bass ≠ chords ≠ drums ≠ lead)
- Max 8 layers enforced by voice pool capacity
- If pool exhausted mid-playback, oldest notes stolen

---

## Resolved Inconsistencies

1. **Exiting drum mode:** Hold Up+Down toggles synth ↔ drum
2. **Exiting REC STANDBY:** Sharp + Tap Rhythm exits (→ PLAYBACK if layers, → NORMAL if none)
3. **Loop management exit:** Sharp + Hold Up+Down toggles it
4. **Loading saved loops:** Tap Rhythm in loop mgmt = load + start playback, replaces current
5. **Tap-tempo in standby:** Single-tap = tap-tempo, double-tap = metronome toggle (distinct timing)
6. **Mode switching mid-recording:** Hold Up+Down works in all states
7. **Current vs saved loops:** Current loop is a working scratchpad; loading a saved loop replaces it
8. **Canceling a recording:** Sharp + Tap Rhythm discards in-progress layer
9. **Long-press rhythm is consistent:** Always arp/pattern toggle in every state — no state-dependent overloading
10. **Undo/clear use distinct gestures:** Hold Down + tap Sharp = undo, Hold Up + tap Sharp = clear all — with red LED warnings
11. **Red is reserved:** Only used for destructive/warning states (undo, clear-all), never in mode gradients
