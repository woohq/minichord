// Bass/Lead Editor Module for Minicontrol
// Combined editor for bass and lead modes — same parameter structure, different addresses.
// Includes oscillator/filter/envelope sliders and arpeggiator pattern editor.

const BassLeadEditor = (function() {
  'use strict';

  let bassParameters = [];
  let leadParameters = [];
  let currentMode = 'bass'; // 'bass' or 'lead'
  let arpPattern = []; // Array of {note_index, octave_offset, interval, active}
  const MAX_ARP_STEPS = 32;

  // Arp pattern sysex base addresses (within mode range)
  // Bass: 0x0300 + 0x80 = 768 + 128 = 896
  // Lead: 0x0400 + 0x80 = 1024 + 128 = 1152
  // Each step uses 3 addresses: note_index, octave_offset, interval
  function getArpPatternBase() {
    return currentMode === 'bass' ? 896 : 1152;
  }

  // Load both parameter sets
  async function loadParameters() {
    try {
      var bassResp = await fetch('./json/bass_parameters.json');
      bassParameters = await bassResp.json();
    } catch (e) {
      console.error('BassLeadEditor: failed to load bass_parameters.json', e);
      bassParameters = [];
    }
    try {
      var leadResp = await fetch('./json/lead_parameters.json');
      leadParameters = await leadResp.json();
    } catch (e) {
      console.error('BassLeadEditor: failed to load lead_parameters.json', e);
      leadParameters = [];
    }
  }

  function getActiveParameters() {
    return currentMode === 'bass' ? bassParameters : leadParameters;
  }

  // Group parameters by category
  function groupByCategory(params) {
    var groups = {};
    var order = [];
    params.forEach(function(p) {
      if (!groups[p.group]) {
        groups[p.group] = [];
        order.push(p.group);
      }
      groups[p.group].push(p);
    });
    return { groups: groups, order: order };
  }

  // Create a slider row
  function createSliderRow(param) {
    var row = document.createElement('div');
    row.className = 'line data_line content_line bl-param-row';
    row.setAttribute('data-sysex', param.sysex_adress);

    var nameCol = document.createElement('div');
    nameCol.className = 'bloc B6 M5 S6';
    var dfn = document.createElement('dfn');
    dfn.title = param.tooltip;
    dfn.textContent = param.name;
    nameCol.appendChild(dfn);
    row.appendChild(nameCol);

    var sliderCol = document.createElement('div');
    sliderCol.className = 'bloc B4 M4 S6';
    var input = document.createElement('input');
    input.type = 'range';
    input.className = 'slider bl-slider';
    input.setAttribute('adress_field', param.sysex_adress);
    input.setAttribute('curve', param.curve);
    input.setAttribute('data_type', param.data_type);
    if (param.data_type === 'float') {
      input.min = param.min_value;
      input.max = param.max_value;
      input.step = '0.01';
    } else {
      input.min = param.min_value;
      input.max = param.max_value;
      input.step = '1';
    }
    input.setAttribute('target_min', param.min_value);
    input.setAttribute('target_max', param.max_value);
    input.value = param.default_value;
    input.onchange = function() { handleBLSliderChange(this); };
    input.oninput = function() { handleBLSliderChange(this); };
    sliderCol.appendChild(input);
    row.appendChild(sliderCol);

    var valCol = document.createElement('div');
    valCol.className = 'bloc B2 M2 S2 right_aligned';
    var valP = document.createElement('p');
    valP.className = 'value_zone';
    valP.id = 'bl_value_' + param.sysex_adress;
    valP.textContent = param.default_value;
    valCol.appendChild(valP);
    row.appendChild(valCol);

    return row;
  }

  // Handle slider change
  function handleBLSliderChange(element) {
    var address = parseInt(element.getAttribute('adress_field'));
    var curveType = element.getAttribute('curve');
    var dataType = element.getAttribute('data_type');
    var rangeValue;

    if (curveType === 'exponential') {
      rangeValue = Math.exp((Math.log(element.max) / element.max) * element.value);
    } else {
      rangeValue = parseFloat(element.value);
    }

    var displayedValue;
    if (dataType === 'int') {
      displayedValue = map_value(rangeValue, element.min, element.max,
        element.getAttribute('target_min'), element.getAttribute('target_max')).toFixed(0);
    } else {
      displayedValue = map_value(rangeValue, element.min, element.max,
        element.getAttribute('target_min'), element.getAttribute('target_max')).toFixed(2);
      rangeValue = Math.round(rangeValue * miniChordController.float_multiplier);
    }

    var valEl = document.getElementById('bl_value_' + address);
    if (valEl) valEl.textContent = displayedValue;

    if (miniChordController.isConnected()) {
      miniChordController.sendParameter(address, Math.round(rangeValue));
    }
  }

  // Build the arpeggiator pattern editor
  function createArpEditor(container) {
    var section = document.createElement('div');
    section.className = 'arp-pattern-section';

    var title = document.createElement('h4');
    title.textContent = 'arpeggiator pattern';
    title.className = 'bl-section-title';
    section.appendChild(title);

    var description = document.createElement('p');
    description.className = 'arp-description';
    description.textContent = 'Each step defines which held note to use (index), octave shift, and interval offset in semitones. Inactive steps act as rests.';
    section.appendChild(description);

    // Header
    var headerRow = document.createElement('div');
    headerRow.className = 'arp-grid-header';
    ['Step', 'Active', 'Note Idx', 'Octave', 'Interval'].forEach(function(label) {
      var span = document.createElement('span');
      span.className = 'arp-grid-cell arp-header-cell';
      span.textContent = label;
      headerRow.appendChild(span);
    });
    section.appendChild(headerRow);

    // Initialize default pattern
    if (arpPattern.length === 0) {
      for (var i = 0; i < 8; i++) {
        arpPattern.push({
          note_index: 0,
          octave_offset: 0,
          interval: 0,
          active: i < 4
        });
      }
    }

    // Step rows
    for (var step = 0; step < MAX_ARP_STEPS; step++) {
      var row = document.createElement('div');
      row.className = 'arp-grid-row';
      row.id = 'arp_step_' + step;
      if (step >= 8) row.style.display = 'none';

      // Step number
      var stepLabel = document.createElement('span');
      stepLabel.className = 'arp-grid-cell arp-step-label';
      stepLabel.textContent = step + 1;
      row.appendChild(stepLabel);

      // Active checkbox
      var activeCb = document.createElement('input');
      activeCb.type = 'checkbox';
      activeCb.className = 'arp-active-cb';
      activeCb.id = 'arp_active_' + step;
      activeCb.checked = step < 4;
      activeCb.setAttribute('data-step', step);
      activeCb.onchange = function() { onArpStepChange(this); };
      var activeCell = document.createElement('span');
      activeCell.className = 'arp-grid-cell';
      activeCell.appendChild(activeCb);
      row.appendChild(activeCell);

      // Note index
      var noteIdx = document.createElement('input');
      noteIdx.type = 'number';
      noteIdx.className = 'arp-input arp-note-idx';
      noteIdx.id = 'arp_note_' + step;
      noteIdx.min = 0;
      noteIdx.max = 20;
      noteIdx.value = 0;
      noteIdx.setAttribute('data-step', step);
      noteIdx.onchange = function() { onArpStepChange(this); };
      var noteCell = document.createElement('span');
      noteCell.className = 'arp-grid-cell';
      noteCell.appendChild(noteIdx);
      row.appendChild(noteCell);

      // Octave offset
      var octave = document.createElement('input');
      octave.type = 'number';
      octave.className = 'arp-input arp-octave';
      octave.id = 'arp_octave_' + step;
      octave.min = -3;
      octave.max = 3;
      octave.value = 0;
      octave.setAttribute('data-step', step);
      octave.onchange = function() { onArpStepChange(this); };
      var octaveCell = document.createElement('span');
      octaveCell.className = 'arp-grid-cell';
      octaveCell.appendChild(octave);
      row.appendChild(octaveCell);

      // Interval (semitones)
      var interval = document.createElement('input');
      interval.type = 'number';
      interval.className = 'arp-input arp-interval';
      interval.id = 'arp_interval_' + step;
      interval.min = -24;
      interval.max = 24;
      interval.value = 0;
      interval.setAttribute('data-step', step);
      interval.onchange = function() { onArpStepChange(this); };
      var intervalCell = document.createElement('span');
      intervalCell.className = 'arp-grid-cell';
      intervalCell.appendChild(interval);
      row.appendChild(intervalCell);

      section.appendChild(row);
    }

    container.appendChild(section);
  }

  // Handle arp step change — send updated step data via sysex
  function onArpStepChange(element) {
    if (!miniChordController.isConnected()) return;
    var step = parseInt(element.getAttribute('data-step'));
    if (isNaN(step)) return;

    var active = document.getElementById('arp_active_' + step);
    var noteIdx = document.getElementById('arp_note_' + step);
    var octave = document.getElementById('arp_octave_' + step);
    var interval = document.getElementById('arp_interval_' + step);

    if (!active || !noteIdx || !octave || !interval) return;

    var base = getArpPatternBase();
    // Each step = 3 sysex addresses (note_index, octave_offset, interval)
    // Encode active flag in the high bit of note_index
    var noteVal = parseInt(noteIdx.value) & 0x1F;
    if (active.checked) noteVal |= 0x80; // bit 7 = active

    miniChordController.sendParameter(base + step * 3, noteVal);
    miniChordController.sendParameter(base + step * 3 + 1, parseInt(octave.value) + 128); // offset to avoid negative sysex
    miniChordController.sendParameter(base + step * 3 + 2, parseInt(interval.value) + 128);
  }

  // Update visible step count based on pattern length parameter
  function updateVisibleSteps(length) {
    for (var i = 0; i < MAX_ARP_STEPS; i++) {
      var row = document.getElementById('arp_step_' + i);
      if (row) {
        row.style.display = i < length ? '' : 'none';
      }
    }
  }

  // Set mode and re-render
  function setMode(mode) {
    if (mode !== 'bass' && mode !== 'lead') return;
    currentMode = mode;
  }

  // Render the full editor
  async function render(containerId) {
    await loadParameters();

    var container = document.getElementById(containerId);
    if (!container) return;
    container.innerHTML = '';

    var params = getActiveParameters();
    var result = groupByCategory(params);

    result.order.forEach(function(groupName) {
      var groupDiv = document.createElement('div');
      groupDiv.className = 'bl-param-group parameter_group';

      var groupTitle = document.createElement('h4');
      groupTitle.textContent = groupName.toLowerCase();
      groupTitle.className = 'bl-section-title';
      groupDiv.appendChild(groupTitle);

      result.groups[groupName].forEach(function(param) {
        groupDiv.appendChild(createSliderRow(param));
      });

      container.appendChild(groupDiv);
    });

    // Arp pattern editor
    createArpEditor(container);
  }

  // Set a slider value (from received device data)
  function setSliderValue(address, sysexValue) {
    var container = document.getElementById(currentMode === 'bass' ? 'bass_editor_content' : 'lead_editor_content');
    if (!container) return;
    var slider = container.querySelector('[adress_field="' + address + '"]');
    if (!slider) return;
    if (slider.getAttribute('curve') === 'exponential') {
      slider.value = Math.round((slider.max * Math.log(sysexValue) / Math.log(slider.max)));
    } else if (slider.getAttribute('data_type') === 'float') {
      slider.value = sysexValue / miniChordController.float_multiplier;
    } else {
      slider.value = sysexValue;
    }
    var valEl = document.getElementById('bl_value_' + address);
    if (valEl) {
      if (slider.getAttribute('data_type') === 'float') {
        valEl.textContent = (sysexValue / miniChordController.float_multiplier).toFixed(2);
      } else {
        valEl.textContent = sysexValue;
      }
    }
  }

  // Export settings as a map of address -> value
  function exportSettings() {
    var containerId = currentMode === 'bass' ? 'bass_editor_content' : 'lead_editor_content';
    var sliders = document.querySelectorAll('#' + containerId + ' .bl-slider');
    var values = {};
    sliders.forEach(function(s) {
      var addr = parseInt(s.getAttribute('adress_field'));
      var val = parseFloat(s.value);
      if (s.getAttribute('curve') === 'exponential') {
        val = Math.round(Math.exp((Math.log(s.max) / s.max) * s.value));
      }
      if (s.getAttribute('data_type') === 'float') {
        val = Math.round(val * miniChordController.float_multiplier);
      }
      values[addr] = Math.round(val);
    });
    return values;
  }

  // Load a preset file
  function loadPresetFile(presetJson) {
    if (!presetJson) return;
    if (presetJson.type !== currentMode) {
      console.warn('BassLeadEditor: preset type "' + presetJson.type + '" does not match current mode "' + currentMode + '"');
      return;
    }
    var paramValues = presetJson.parameters.split(',').map(Number);
    var params = getActiveParameters();
    params.forEach(function(param, index) {
      var value = paramValues[index];
      if (value !== undefined && !isNaN(value)) {
        if (miniChordController.isConnected()) {
          var sendVal = value;
          if (param.data_type === 'float') {
            sendVal = Math.round(value * miniChordController.float_multiplier);
          }
          miniChordController.sendParameter(param.sysex_adress, sendVal);
        }
        setSliderValue(param.sysex_adress, param.data_type === 'float' ?
          Math.round(value * miniChordController.float_multiplier) : value);
      }
    });
  }

  return {
    render: render,
    setMode: setMode,
    setSliderValue: setSliderValue,
    updateVisibleSteps: updateVisibleSteps,
    exportSettings: exportSettings,
    loadPresetFile: loadPresetFile,
    getCurrentMode: function() { return currentMode; },
    getActiveParameters: getActiveParameters
  };
})();
