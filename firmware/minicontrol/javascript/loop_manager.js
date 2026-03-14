// Loop Manager Module for Minicontrol
// Manages loop layers: view, save/load, delete, and MIDI export.

const LoopManager = (function() {
  'use strict';

  // Sysex command constants for loop management
  var SYSEX_CMD_QUERY_LOOP_INFO  = 10; // Request loop layer info
  var SYSEX_CMD_SAVE_LOOP        = 11; // Save current loop to slot
  var SYSEX_CMD_LOAD_LOOP        = 12; // Load loop from slot
  var SYSEX_CMD_DELETE_LOOP       = 13; // Delete loop from slot
  var SYSEX_CMD_REQUEST_LAYER     = 14; // Request layer event data for export

  var MAX_SLOTS = 8;
  var MAX_LAYERS = 8;

  var MODE_NAMES = ['Synth', 'Drum', 'Bass', 'Lead'];
  var MODE_ICONS = ['\u{1F3B9}', '\u{1F941}', '\u{1F3B8}', '\u{1F3B5}']; // keyboard, drum, guitar, note
  var MODE_COLORS = ['#DAA520', '#00CED1', '#2E8B57', '#9370DB'];

  // Current state
  var layers = []; // Array of {mode, presetName, eventCount}
  var loopSlots = new Array(MAX_SLOTS).fill(null); // null = empty, or {name, layerCount}
  var selectedSlot = 0;
  var loopName = '';
  var receivedLayerData = null; // Buffer for MIDI export

  // Render the loop manager UI
  function render(containerId) {
    var container = document.getElementById(containerId);
    if (!container) return;
    container.innerHTML = '';

    // Current Loop section
    var currentSection = document.createElement('div');
    currentSection.className = 'loop-current-section';

    var currentTitle = document.createElement('h4');
    currentTitle.textContent = 'current loop';
    currentTitle.className = 'loop-section-title';
    currentSection.appendChild(currentTitle);

    var refreshBtn = document.createElement('button');
    refreshBtn.textContent = 'refresh';
    refreshBtn.className = 'loop-btn loop-refresh-btn';
    refreshBtn.onclick = queryLoopInfo;
    currentSection.appendChild(refreshBtn);

    var layerList = document.createElement('div');
    layerList.id = 'loop_layer_list';
    layerList.className = 'loop-layer-list';
    renderLayerList(layerList);
    currentSection.appendChild(layerList);

    container.appendChild(currentSection);

    // Slot Management section
    var slotSection = document.createElement('div');
    slotSection.className = 'loop-slot-section';

    var slotTitle = document.createElement('h4');
    slotTitle.textContent = 'loop slots';
    slotTitle.className = 'loop-section-title';
    slotSection.appendChild(slotTitle);

    var slotGrid = document.createElement('div');
    slotGrid.id = 'loop_slot_grid';
    slotGrid.className = 'loop-slot-grid';
    renderSlotGrid(slotGrid);
    slotSection.appendChild(slotGrid);

    // Slot actions
    var actionsDiv = document.createElement('div');
    actionsDiv.className = 'loop-slot-actions';

    var nameInput = document.createElement('input');
    nameInput.type = 'text';
    nameInput.id = 'loop_name_input';
    nameInput.className = 'loop-name-input';
    nameInput.placeholder = 'Loop name...';
    nameInput.maxLength = 32;
    nameInput.value = loopName;
    nameInput.onchange = function() { loopName = this.value; };
    actionsDiv.appendChild(nameInput);

    var saveBtn = document.createElement('button');
    saveBtn.textContent = 'save to slot ' + (selectedSlot + 1);
    saveBtn.id = 'loop_save_btn';
    saveBtn.className = 'loop-btn loop-save-btn';
    saveBtn.onclick = saveCurrentLoop;
    actionsDiv.appendChild(saveBtn);

    var loadBtn = document.createElement('button');
    loadBtn.textContent = 'load from slot ' + (selectedSlot + 1);
    loadBtn.id = 'loop_load_btn';
    loadBtn.className = 'loop-btn loop-load-btn';
    loadBtn.onclick = loadLoop;
    actionsDiv.appendChild(loadBtn);

    var deleteBtn = document.createElement('button');
    deleteBtn.textContent = 'delete slot ' + (selectedSlot + 1);
    deleteBtn.id = 'loop_delete_btn';
    deleteBtn.className = 'loop-btn loop-delete-btn';
    deleteBtn.onclick = deleteLoop;
    actionsDiv.appendChild(deleteBtn);

    slotSection.appendChild(actionsDiv);
    container.appendChild(slotSection);

    // MIDI Export section
    var exportSection = document.createElement('div');
    exportSection.className = 'loop-export-section';

    var exportTitle = document.createElement('h4');
    exportTitle.textContent = 'midi export';
    exportTitle.className = 'loop-section-title';
    exportSection.appendChild(exportTitle);

    var exportDesc = document.createElement('p');
    exportDesc.className = 'loop-export-desc';
    exportDesc.textContent = 'Export the current loop as a standard MIDI file. Each layer becomes a separate MIDI track.';
    exportSection.appendChild(exportDesc);

    var exportBtn = document.createElement('button');
    exportBtn.textContent = 'export to MIDI';
    exportBtn.className = 'loop-btn loop-export-btn';
    exportBtn.onclick = exportToMidi;
    exportSection.appendChild(exportBtn);

    container.appendChild(exportSection);
  }

  // Render the layer list
  function renderLayerList(container) {
    container.innerHTML = '';
    if (layers.length === 0) {
      var empty = document.createElement('p');
      empty.className = 'loop-empty-msg';
      empty.textContent = 'No layers recorded. Connect device and click refresh.';
      container.appendChild(empty);
      return;
    }
    layers.forEach(function(layer, idx) {
      var row = document.createElement('div');
      row.className = 'loop-layer-row';

      var icon = document.createElement('span');
      icon.className = 'loop-layer-icon';
      icon.textContent = MODE_ICONS[layer.mode] || '?';
      icon.style.color = MODE_COLORS[layer.mode] || '#888';
      row.appendChild(icon);

      var modeName = document.createElement('span');
      modeName.className = 'loop-layer-mode';
      modeName.textContent = MODE_NAMES[layer.mode] || 'Unknown';
      row.appendChild(modeName);

      var preset = document.createElement('span');
      preset.className = 'loop-layer-preset';
      preset.textContent = layer.presetName || ('Preset ' + layer.presetIndex);
      row.appendChild(preset);

      var events = document.createElement('span');
      events.className = 'loop-layer-events';
      events.textContent = layer.eventCount + ' events';
      row.appendChild(events);

      container.appendChild(row);
    });
  }

  // Render the slot grid
  function renderSlotGrid(container) {
    container.innerHTML = '';
    for (var i = 0; i < MAX_SLOTS; i++) {
      var slot = document.createElement('div');
      slot.className = 'loop-slot' + (i === selectedSlot ? ' loop-slot-selected' : '');
      slot.setAttribute('data-slot', i);

      var label = document.createElement('div');
      label.className = 'loop-slot-label';
      label.textContent = 'Slot ' + (i + 1);
      slot.appendChild(label);

      var info = document.createElement('div');
      info.className = 'loop-slot-info';
      if (loopSlots[i]) {
        info.textContent = loopSlots[i].name || ('Loop ' + (i + 1));
        slot.classList.add('loop-slot-occupied');
      } else {
        info.textContent = 'empty';
        slot.classList.add('loop-slot-empty');
      }
      slot.appendChild(info);

      slot.onclick = (function(slotIndex) {
        return function() { selectSlot(slotIndex); };
      })(i);

      container.appendChild(slot);
    }
  }

  // Select a slot
  function selectSlot(idx) {
    selectedSlot = idx;
    // Update button labels
    var saveBtn = document.getElementById('loop_save_btn');
    var loadBtn = document.getElementById('loop_load_btn');
    var deleteBtn = document.getElementById('loop_delete_btn');
    if (saveBtn) saveBtn.textContent = 'save to slot ' + (idx + 1);
    if (loadBtn) loadBtn.textContent = 'load from slot ' + (idx + 1);
    if (deleteBtn) deleteBtn.textContent = 'delete slot ' + (idx + 1);
    // Update grid selection
    var slots = document.querySelectorAll('.loop-slot');
    slots.forEach(function(s) {
      s.classList.toggle('loop-slot-selected', parseInt(s.getAttribute('data-slot')) === idx);
    });
  }

  // Query device for loop info
  function queryLoopInfo() {
    if (!miniChordController.isConnected()) {
      console.warn('LoopManager: device not connected');
      return;
    }
    miniChordController.sendLoopCommand(SYSEX_CMD_QUERY_LOOP_INFO, 0);
  }

  // Save current loop to the selected slot
  function saveCurrentLoop() {
    if (!miniChordController.isConnected()) return;
    var name = document.getElementById('loop_name_input');
    loopName = name ? name.value : '';
    miniChordController.sendLoopCommand(SYSEX_CMD_SAVE_LOOP, selectedSlot);
    loopSlots[selectedSlot] = { name: loopName || ('Loop ' + (selectedSlot + 1)), layerCount: layers.length };
    var grid = document.getElementById('loop_slot_grid');
    if (grid) renderSlotGrid(grid);
  }

  // Load a loop from the selected slot
  function loadLoop() {
    if (!miniChordController.isConnected()) return;
    miniChordController.sendLoopCommand(SYSEX_CMD_LOAD_LOOP, selectedSlot);
    // Refresh after a short delay to get updated info
    setTimeout(queryLoopInfo, 200);
  }

  // Delete a loop from the selected slot
  function deleteLoop() {
    if (!miniChordController.isConnected()) return;
    if (!confirm('Delete loop from slot ' + (selectedSlot + 1) + '?')) return;
    miniChordController.sendLoopCommand(SYSEX_CMD_DELETE_LOOP, selectedSlot);
    loopSlots[selectedSlot] = null;
    var grid = document.getElementById('loop_slot_grid');
    if (grid) renderSlotGrid(grid);
  }

  // Handle received loop info data
  function onLoopInfoReceived(data) {
    layers = [];
    if (data && data.layers) {
      data.layers.forEach(function(l) {
        layers.push({
          mode: l.mode,
          presetName: l.presetName || '',
          presetIndex: l.presetIndex || 0,
          eventCount: l.eventCount || 0
        });
      });
    }
    if (data && data.slots) {
      data.slots.forEach(function(s, idx) {
        if (idx < MAX_SLOTS) {
          loopSlots[idx] = s.occupied ? { name: s.name || '', layerCount: s.layerCount || 0 } : null;
        }
      });
    }
    var layerList = document.getElementById('loop_layer_list');
    if (layerList) renderLayerList(layerList);
    var grid = document.getElementById('loop_slot_grid');
    if (grid) renderSlotGrid(grid);
  }

  // ---- MIDI Export ----
  // Minimal MIDI file writer (Type 1, multiple tracks)

  function exportToMidi() {
    if (layers.length === 0) {
      alert('No loop layers to export.');
      return;
    }

    // For now, create a basic MIDI file from available layer info.
    // In full implementation, we would request event data from device for each layer.
    // This provides the client-side MIDI file construction framework.

    if (miniChordController.isConnected()) {
      // Request layer data from device
      requestAllLayerData(function(allLayerEvents) {
        var midiData = buildMidiFile(allLayerEvents);
        downloadMidiFile(midiData, (loopName || 'minichord_loop') + '.mid');
      });
    } else {
      alert('Connect to device to export loop data.');
    }
  }

  function requestAllLayerData(callback) {
    // Request data for each layer sequentially
    var allEvents = [];
    var layerIndex = 0;
    receivedLayerData = null;

    function requestNext() {
      if (layerIndex >= layers.length) {
        callback(allEvents);
        return;
      }
      miniChordController.sendLoopCommand(SYSEX_CMD_REQUEST_LAYER, layerIndex);
      // Wait for response (poll-based with timeout)
      var attempts = 0;
      var checkInterval = setInterval(function() {
        attempts++;
        if (receivedLayerData !== null) {
          allEvents.push(receivedLayerData);
          receivedLayerData = null;
          clearInterval(checkInterval);
          layerIndex++;
          requestNext();
        } else if (attempts > 50) { // 5 second timeout
          allEvents.push([]); // Empty layer
          clearInterval(checkInterval);
          layerIndex++;
          requestNext();
        }
      }, 100);
    }
    requestNext();
  }

  // Handle received layer event data
  function onLayerDataReceived(data) {
    receivedLayerData = data || [];
  }

  // Build a Type 1 MIDI file from layer events
  function buildMidiFile(allLayerEvents) {
    var tracks = [];

    // Tempo track (track 0)
    var tempoTrack = [];
    tempoTrack.push(makeMetaEvent(0, 0x03, stringToBytes('Minichord Loop'))); // Track name
    tempoTrack.push(makeMetaEvent(0, 0x51, [0x07, 0xA1, 0x20])); // 120 BPM (500000 us/beat)
    tempoTrack.push(makeMetaEvent(0, 0x2F, [])); // End of track
    tracks.push(tempoTrack);

    // One track per layer
    allLayerEvents.forEach(function(layerEvents, layerIdx) {
      var track = [];
      var layer = layers[layerIdx] || {};
      var trackName = (MODE_NAMES[layer.mode] || 'Layer') + ' ' + (layerIdx + 1);
      track.push(makeMetaEvent(0, 0x03, stringToBytes(trackName)));

      // Sort events by timestamp
      var sorted = (layerEvents || []).slice().sort(function(a, b) {
        return a.timestamp - b.timestamp;
      });

      var prevTick = 0;
      sorted.forEach(function(evt) {
        var tick = microsToTicks(evt.timestamp, 120, 480);
        var delta = Math.max(0, tick - prevTick);
        prevTick = tick;

        if (evt.type === 1) { // NOTE_ON
          track.push(makeMidiEvent(delta, 0x90 | (layerIdx & 0x0F), evt.note, evt.velocity));
        } else if (evt.type === 2) { // NOTE_OFF
          track.push(makeMidiEvent(delta, 0x80 | (layerIdx & 0x0F), evt.note, 0));
        }
      });

      track.push(makeMetaEvent(0, 0x2F, []));
      tracks.push(track);
    });

    return encodeMidiFile(tracks);
  }

  // Convert microseconds to MIDI ticks
  function microsToTicks(us, bpm, ppqn) {
    var usPerBeat = 60000000 / bpm;
    return Math.round((us / usPerBeat) * ppqn);
  }

  // Encode a variable-length quantity
  function encodeVLQ(value) {
    if (value < 0) value = 0;
    var bytes = [];
    bytes.push(value & 0x7F);
    value >>= 7;
    while (value > 0) {
      bytes.push((value & 0x7F) | 0x80);
      value >>= 7;
    }
    bytes.reverse();
    return bytes;
  }

  function stringToBytes(str) {
    var bytes = [];
    for (var i = 0; i < str.length; i++) {
      bytes.push(str.charCodeAt(i) & 0x7F);
    }
    return bytes;
  }

  function makeMetaEvent(delta, type, data) {
    return { delta: delta, bytes: [0xFF, type].concat([data.length], data) };
  }

  function makeMidiEvent(delta, status, d1, d2) {
    return { delta: delta, bytes: [status, d1, d2] };
  }

  function encodeMidiFile(tracks) {
    var headerChunk = [];
    // MThd
    headerChunk.push(0x4D, 0x54, 0x68, 0x64);
    // Length = 6
    headerChunk.push(0x00, 0x00, 0x00, 0x06);
    // Format = 1
    headerChunk.push(0x00, 0x01);
    // Number of tracks
    headerChunk.push((tracks.length >> 8) & 0xFF, tracks.length & 0xFF);
    // Division = 480 ticks per quarter note
    headerChunk.push(0x01, 0xE0);

    var fileBytes = headerChunk;

    tracks.forEach(function(track) {
      var trackData = [];
      track.forEach(function(event) {
        var vlq = encodeVLQ(event.delta);
        trackData = trackData.concat(vlq, event.bytes);
      });

      // MTrk
      fileBytes.push(0x4D, 0x54, 0x72, 0x6B);
      // Track length
      var len = trackData.length;
      fileBytes.push((len >> 24) & 0xFF, (len >> 16) & 0xFF, (len >> 8) & 0xFF, len & 0xFF);
      fileBytes = fileBytes.concat(trackData);
    });

    return new Uint8Array(fileBytes);
  }

  function downloadMidiFile(data, filename) {
    var blob = new Blob([data], { type: 'audio/midi' });
    var url = URL.createObjectURL(blob);
    var link = document.createElement('a');
    link.href = url;
    link.download = filename;
    link.style.display = 'none';
    document.body.appendChild(link);
    link.click();
    document.body.removeChild(link);
    URL.revokeObjectURL(url);
  }

  return {
    render: render,
    onLoopInfoReceived: onLoopInfoReceived,
    onLayerDataReceived: onLayerDataReceived,
    queryLoopInfo: queryLoopInfo
  };
})();
