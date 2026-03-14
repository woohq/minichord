#ifndef AUDIO_GRAPH_H
#define AUDIO_GRAPH_H

#include <Audio.h>
#include "config.h"
#include "types.h"
#include "effect_platervbstereo.h"

// ===========================================================================
// POOL VOICES (POOL_VOICE_COUNT voices, each with 13 audio objects)
// ===========================================================================
extern AudioSynthWaveformModulated pool_osc1[POOL_VOICE_COUNT];
extern AudioSynthWaveformModulated pool_osc2[POOL_VOICE_COUNT];
extern AudioSynthWaveformModulated pool_osc3[POOL_VOICE_COUNT];
extern AudioSynthNoiseWhite        pool_noise[POOL_VOICE_COUNT];
extern AudioSynthWaveformDc        pool_freq_dc[POOL_VOICE_COUNT];
extern AudioMixer4                 pool_osc_mixer[POOL_VOICE_COUNT];
extern AudioMixer4                 pool_vibrato_mixer[POOL_VOICE_COUNT];
extern AudioFilterStateVariable    pool_filter[POOL_VOICE_COUNT];
extern AudioEffectEnvelope         pool_amp_env[POOL_VOICE_COUNT];
extern AudioEffectEnvelope         pool_filter_env[POOL_VOICE_COUNT];
extern AudioEffectEnvelope         pool_vib_lfo_env[POOL_VOICE_COUNT];
extern AudioEffectEnvelope         pool_vib_dc_env[POOL_VOICE_COUNT];
extern AudioEffectMultiply         pool_tremolo[POOL_VOICE_COUNT];

// Pool mixer tree: N voices -> N/4 sub_mix -> ceil(N/16) mid_mix -> 1 final_mix
constexpr uint8_t POOL_SUB_MIX_COUNT = (POOL_VOICE_COUNT + 3) / 4;  // 6 for 24 voices
constexpr uint8_t POOL_MID_MIX_COUNT = (POOL_SUB_MIX_COUNT + 3) / 4; // 2 for 6 sub-mixes
extern AudioMixer4 pool_sub_mix[POOL_SUB_MIX_COUNT];
extern AudioMixer4 pool_mid_mix[POOL_MID_MIX_COUNT];
extern AudioMixer4 pool_final_mix;

// Voice struct array
extern Voice voices[POOL_VOICE_COUNT];

// ===========================================================================
// SHARED LFOs (fan out to all pool voices)
// ===========================================================================
extern AudioSynthWaveform    chords_vibrato_lfo;
extern AudioSynthWaveformDc  chords_vibrato_dc;
extern AudioSynthWaveform    chords_tremolo_lfo;
extern AudioSynthWaveform    chords_filter_lfo;  // renamed from chords_filter_LFO

// ===========================================================================
// SHARED EFFECTS CHAIN (pool voices)
// ===========================================================================
extern AudioEffectWaveshaper     chord_waveshape;
extern AudioMixer4               chord_waveshaper_mix;
extern AudioFilterStateVariable  filter_delay_chords;
extern AudioMixer4               chord_delay_mix;
extern AudioEffectDelay          delay_chords;
extern AudioMixer4               chords_effect_mix;
extern AudioFilterStateVariable  chords_main_filter;
extern AudioMixer4               chords_main_filter_mixer;
// Chord output chain
extern AudioSynthWaveformDc      chords_gain;
extern AudioEffectMultiply       chords_multiplier;
extern AudioAmplifier            chords_amplifier;
extern AudioSynthWaveformDc      chords_l_stereo_gain;
extern AudioSynthWaveformDc      chords_r_stereo_gain;
extern AudioEffectMultiply       chords_l_stereo_multiply;
extern AudioEffectMultiply       chords_r_stereo_multiply;

// ===========================================================================
// HARP VOICES (12 dedicated, unchanged from original)
// ===========================================================================
// Harp vibrato
extern AudioSynthWaveformDc  string_vibrato_dc;
extern AudioSynthWaveform    string_vibrato_lfo;
extern AudioEffectEnvelope   envelope_string_vibrato_dc;
extern AudioEffectEnvelope   envelope_string_vibrato_lfo;
extern AudioMixer4           string_vibrato_mixer;

// Harp main voices
extern AudioSynthWaveformModulated waveform_string_1;
extern AudioSynthWaveformModulated waveform_string_2;
extern AudioSynthWaveformModulated waveform_string_3;
extern AudioSynthWaveformModulated waveform_string_4;
extern AudioSynthWaveformModulated waveform_string_5;
extern AudioSynthWaveformModulated waveform_string_6;
extern AudioSynthWaveformModulated waveform_string_7;
extern AudioSynthWaveformModulated waveform_string_8;
extern AudioSynthWaveformModulated waveform_string_9;
extern AudioSynthWaveformModulated waveform_string_10;
extern AudioSynthWaveformModulated waveform_string_11;
extern AudioSynthWaveformModulated waveform_string_12;

// Harp envelopes
extern AudioEffectEnvelope envelope_string_1;
extern AudioEffectEnvelope envelope_string_2;
extern AudioEffectEnvelope envelope_string_3;
extern AudioEffectEnvelope envelope_string_4;
extern AudioEffectEnvelope envelope_string_5;
extern AudioEffectEnvelope envelope_string_6;
extern AudioEffectEnvelope envelope_string_7;
extern AudioEffectEnvelope envelope_string_8;
extern AudioEffectEnvelope envelope_string_9;
extern AudioEffectEnvelope envelope_string_10;
extern AudioEffectEnvelope envelope_string_11;
extern AudioEffectEnvelope envelope_string_12;

// Harp filters
extern AudioFilterStateVariable filter_string_1;
extern AudioFilterStateVariable filter_string_2;
extern AudioFilterStateVariable filter_string_3;
extern AudioFilterStateVariable filter_string_4;
extern AudioFilterStateVariable filter_string_5;
extern AudioFilterStateVariable filter_string_6;
extern AudioFilterStateVariable filter_string_7;
extern AudioFilterStateVariable filter_string_8;
extern AudioFilterStateVariable filter_string_9;
extern AudioFilterStateVariable filter_string_10;
extern AudioFilterStateVariable filter_string_11;
extern AudioFilterStateVariable filter_string_12;

// Harp filter envelopes (from filter_dc)
extern AudioSynthWaveformDc     filter_dc;
extern AudioEffectEnvelope      envelope_filter_1;
extern AudioEffectEnvelope      envelope_filter_2;
extern AudioEffectEnvelope      envelope_filter_3;
extern AudioEffectEnvelope      envelope_filter_4;
extern AudioEffectEnvelope      envelope_filter_5;
extern AudioEffectEnvelope      envelope_filter_6;
extern AudioEffectEnvelope      envelope_filter_7;
extern AudioEffectEnvelope      envelope_filter_8;
extern AudioEffectEnvelope      envelope_filter_9;
extern AudioEffectEnvelope      envelope_filter_10;
extern AudioEffectEnvelope      envelope_filter_11;
extern AudioEffectEnvelope      envelope_filter_12;

// Harp transients
extern AudioSynthWaveform    waveform_transient_1;
extern AudioSynthWaveform    waveform_transient_2;
extern AudioSynthWaveform    waveform_transient_3;
extern AudioSynthWaveform    waveform_transient_4;
extern AudioSynthWaveform    waveform_transient_5;
extern AudioSynthWaveform    waveform_transient_6;
extern AudioSynthWaveform    waveform_transient_7;
extern AudioSynthWaveform    waveform_transient_8;
extern AudioSynthWaveform    waveform_transient_9;
extern AudioSynthWaveform    waveform_transient_10;
extern AudioSynthWaveform    waveform_transient_11;
extern AudioSynthWaveform    waveform_transient_12;
extern AudioEffectEnvelope   envelope_transient_1;
extern AudioEffectEnvelope   envelope_transient_2;
extern AudioEffectEnvelope   envelope_transient_3;
extern AudioEffectEnvelope   envelope_transient_4;
extern AudioEffectEnvelope   envelope_transient_5;
extern AudioEffectEnvelope   envelope_transient_6;
extern AudioEffectEnvelope   envelope_transient_7;
extern AudioEffectEnvelope   envelope_transient_8;
extern AudioEffectEnvelope   envelope_transient_9;
extern AudioEffectEnvelope   envelope_transient_10;
extern AudioEffectEnvelope   envelope_transient_11;
extern AudioEffectEnvelope   envelope_transient_12;

// Harp mixers
extern AudioMixer4 string_mix_1;
extern AudioMixer4 string_mix_2;
extern AudioMixer4 string_mix_3;
extern AudioMixer4 transient_mix_1;
extern AudioMixer4 transient_mix_2;
extern AudioMixer4 transient_mix_3;
extern AudioMixer4 transient_full_mix;
extern AudioMixer4 all_string_mix;

// Harp effects chain
extern AudioEffectWaveshaper    string_waveshape;
extern AudioMixer4              string_waveshaper_mix;
extern AudioFilterStateVariable filter_delay_strings;
extern AudioMixer4              string_delay_mix;
extern AudioEffectDelay         delay_strings;
extern AudioSynthWaveform       string_tremolo_lfo;
extern AudioMixer4              strings_effect_mix;
extern AudioEffectMultiply      string_multiply;
extern AudioSynthWaveform       string_filter_lfo;
extern AudioFilterStateVariable string_filter;
extern AudioMixer4              string_filter_mixer;
// Harp output chain
extern AudioSynthWaveformDc     string_gain;
extern AudioEffectMultiply      string_multiplier;
extern AudioAmplifier           string_amplifier;
extern AudioSynthWaveformDc     string_l_stereo_gain;
extern AudioSynthWaveformDc     string_r_stereo_gain;
extern AudioEffectMultiply      string_l_stereo_multiply;
extern AudioEffectMultiply      string_r_stereo_multiply;

// ===========================================================================
// METRONOME (dedicated, outside pool)
// ===========================================================================
extern AudioSynthWaveform       metronome_osc;
extern AudioEffectEnvelope      metronome_env;

// ===========================================================================
// OUTPUT SECTION
// ===========================================================================
extern AudioMixer4             reverb_mixer;
extern AudioEffectPlateReverb  main_reverb;
extern AudioMixer4             stereo_l_mixer;
extern AudioMixer4             stereo_r_mixer;
extern AudioOutputI2S          DAC_out;
extern AudioOutputUSB          USB_out;

// ===========================================================================
// CONVENIENCE POINTER ARRAYS (for harp, matching original code)
// ===========================================================================
extern AudioSynthWaveformModulated* string_waveform_array[12];
extern AudioEffectEnvelope*         string_enveloppe_array[12];
extern AudioEffectEnvelope*         string_enveloppe_filter_array[12];
extern AudioFilterStateVariable*    string_filter_array[12];
extern AudioSynthWaveform*          string_transient_waveform_array[12];
extern AudioEffectEnvelope*         string_transient_envelope_array[12];
extern AudioMixer4*                 string_mixer_array[3];
extern AudioMixer4*                 transient_mixer_array[3];

// ===========================================================================
// INITIALIZATION
// ===========================================================================
/// Create all pool voice AudioConnections via placement new.
/// MUST be called once in setup() BEFORE AudioMemory().
void audio_graph_init_pool_connections();

/// Populate Voice struct pointers from the pool arrays.
void audio_graph_init_voices();

#endif // AUDIO_GRAPH_H
