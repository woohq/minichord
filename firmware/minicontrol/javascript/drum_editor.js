// Drum Editor Module for Minicontrol
// Handles drum preset editing: per-drum synthesis sliders, pattern editor, strip config

const DrumEditor = (function() {
  'use strict';

  let parameters = [];
  let patternData = new Array(16).fill(0); // 16 steps, each a 7-bit bitmask
  const DRUM_PATTERN_BASE = 608; // sysex_adress for pattern[0] = 512 + 96
  const DRUM_VOICE_NAMES = ['Kick', 'Snare', 'Hat Cl', 'Hat Op', 'Tom Lo', 'Tom Mi', 'Tom Hi'];

  // Load drum parameter definitions from JSON
  async function loadParameters() {
    try {
      const response = await fetch('./json/drum_parameters.json');
      parameters = await response.json();
    } catch (error) {
      console.error('DrumEditor: failed to load drum_parameters.json', error);
      parameters = [];
    }
  }

  // Group parameters by their "group" field
  function groupByCategory(params) {
    const groups = {};
    params.forEach(function(p) {
      if (!groups[p.group]) groups[p.group] = [];
      groups[p.group].push(p);
    });
    return groups;
  }

  // Create a slider row matching the existing minicontrol style
  function createSliderRow(param) {
    var row = document.createElement('div');
    row.className = 'line data_line content_line drum-param-row';
    row.setAttribute('data-sysex', param.sysex_adress);

    // Name column
    var nameCol = document.createElement('div');
    nameCol.className = 'bloc B6 M5 S6';
    var dfn = document.createElement('dfn');
    dfn.title = param.tooltip;
    dfn.textContent = param.name;
    nameCol.appendChild(dfn);
    row.appendChild(nameCol);

    // Slider column
    var sliderCol = document.createElement('div');
    sliderCol.className = 'bloc B4 M4 S6';
    var input = document.createElement('input');
    input.type = 'range';
    input.className = 'slider drum-slider';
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
    input.onchange = function() { handleDrumSliderChange(this); };
    input.oninput = function() { handleDrumSliderChange(this); };
    sliderCol.appendChild(input);
    row.appendChild(sliderCol);

    // Value display column
    var valCol = document.createElement('div');
    valCol.className = 'bloc B2 M2 S2 right_aligned';
    var valP = document.createElement('p');
    valP.className = 'value_zone';
    valP.id = 'drum_value_' + param.sysex_adress;
    valP.textContent = param.default_value;
    valCol.appendChild(valP);
    row.appendChild(valCol);

    return row;
  }

  // Handle slider value change — send sysex parameter to device
  function handleDrumSliderChange(element) {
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

    var valEl = document.getElementById('drum_value_' + address);
    if (valEl) valEl.textContent = displayedValue;

    if (miniChordController.isConnected()) {
      miniChordController.sendParameter(address, Math.round(rangeValue));
    }
  }

  // Build the drum pattern step sequencer (16 steps x 7 voices)
  function createPatternEditor(container) {
    var section = document.createElement('div');
    section.className = 'drum-pattern-section';

    var title = document.createElement('h4');
    title.textContent = 'drum pattern';
    title.className = 'drum-section-title';
    section.appendChild(title);

    // Step number header
    var headerRow = document.createElement('div');
    headerRow.className = 'drum-pattern-header';
    var labelSpace = document.createElement('span');
    labelSpace.className = 'drum-pattern-label';
    labelSpace.textContent = '';
    headerRow.appendChild(labelSpace);
    for (var s = 0; s < 16; s++) {
      var stepNum = document.createElement('span');
      stepNum.className = 'drum-pattern-step-num';
      stepNum.textContent = (s + 1);
      headerRow.appendChild(stepNum);
    }
    section.appendChild(headerRow);

    // One row per voice
    for (var v = 0; v < 7; v++) {
      var row = document.createElement('div');
      row.className = 'drum-pattern-row';

      var label = document.createElement('span');
      label.className = 'drum-pattern-label';
      label.textContent = DRUM_VOICE_NAMES[v];
      row.appendChild(label);

      for (var step = 0; step < 16; step++) {
        var cb = document.createElement('input');
        cb.type = 'checkbox';
        cb.className = 'drum-pattern-checkbox';
        cb.id = 'drum_pat_' + v + '_' + step;
        cb.setAttribute('data-voice', v);
        cb.setAttribute('data-step', step);
        cb.onclick = sendDrumPatternData;
        row.appendChild(cb);
      }
      section.appendChild(row);
    }

    container.appendChild(section);
  }

  // Send the full drum pattern to the device
  function sendDrumPatternData() {
    if (!miniChordController.isConnected()) return;
    for (var step = 0; step < 16; step++) {
      var bitmask = 0;
      for (var voice = 0; voice < 7; voice++) {
        var cb = document.getElementById('drum_pat_' + voice + '_' + step);
        if (cb && cb.checked) {
          bitmask |= (1 << voice);
        }
      }
      patternData[step] = bitmask;
      miniChordController.sendParameter(DRUM_PATTERN_BASE + step, bitmask);
    }
  }

  // Update the pattern checkboxes from received data
  function setPatternFromData(stepIndex, bitmask) {
    patternData[stepIndex] = bitmask;
    for (var voice = 0; voice < 7; voice++) {
      var cb = document.getElementById('drum_pat_' + voice + '_' + stepIndex);
      if (cb) {
        cb.checked = !!(bitmask & (1 << voice));
      }
    }
  }

  // Render the full drum editor UI into the container
  async function render(containerId) {
    await loadParameters();

    var container = document.getElementById(containerId);
    if (!container) return;
    container.innerHTML = '';

    var groups = groupByCategory(parameters);
    var groupOrder = ['Kick', 'Kick Alt', 'Snare', 'Snare Alt', 'Hi-Hat', 'Tom', 'Strip', 'Effects', 'Global'];

    groupOrder.forEach(function(groupName) {
      if (!groups[groupName]) return;

      var groupDiv = document.createElement('div');
      groupDiv.className = 'drum-param-group parameter_group';

      var groupTitle = document.createElement('h4');
      groupTitle.textContent = groupName.toLowerCase();
      groupTitle.className = 'drum-section-title';
      groupDiv.appendChild(groupTitle);

      groups[groupName].forEach(function(param) {
        groupDiv.appendChild(createSliderRow(param));
      });

      container.appendChild(groupDiv);
    });

    // Pattern editor
    createPatternEditor(container);
  }

  // Set a slider to a specific value (called when receiving data from device)
  function setSliderValue(address, sysexValue) {
    var slider = container_querySelector('[adress_field="' + address + '"]');
    if (!slider) return;
    if (slider.getAttribute('curve') === 'exponential') {
      slider.value = Math.round((slider.max * Math.log(sysexValue) / Math.log(slider.max)));
    } else if (slider.getAttribute('data_type') === 'float') {
      slider.value = sysexValue / miniChordController.float_multiplier;
    } else {
      slider.value = sysexValue;
    }
    var valEl = document.getElementById('drum_value_' + address);
    if (valEl) {
      if (slider.getAttribute('data_type') === 'float') {
        valEl.textContent = (sysexValue / miniChordController.float_multiplier).toFixed(2);
      } else {
        valEl.textContent = sysexValue;
      }
    }
  }

  // Helper to query within the drum editor container
  function container_querySelector(selector) {
    var container = document.getElementById('drum_editor_content');
    if (!container) return document.querySelector('#drum_editor_content ' + selector);
    return container.querySelector(selector);
  }

  // Export current drum settings as a parameter string
  function exportSettings() {
    var sliders = document.querySelectorAll('#drum_editor_content .drum-slider');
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
    // Add pattern data
    for (var i = 0; i < 16; i++) {
      values[DRUM_PATTERN_BASE + i] = patternData[i];
    }
    return values;
  }

  // Load a preset file (JSON) into the drum editor
  function loadPresetFile(presetJson) {
    if (!presetJson || presetJson.type !== 'drum') {
      console.warn('DrumEditor: preset type mismatch');
      return;
    }
    var paramValues = presetJson.parameters.split(',').map(Number);
    // Send all values to device
    parameters.forEach(function(param, index) {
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

  // Public API
  return {
    render: render,
    setSliderValue: setSliderValue,
    setPatternFromData: setPatternFromData,
    exportSettings: exportSettings,
    loadPresetFile: loadPresetFile,
    DRUM_PATTERN_BASE: DRUM_PATTERN_BASE,
    getParameters: function() { return parameters; }
  };
})();
