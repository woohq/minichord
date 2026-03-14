#include "audio_graph.h"

// ===========================================================================
// POOL VOICE AUDIO OBJECTS (POOL_VOICE_COUNT voices x 13 objects each)
// ===========================================================================
AudioSynthWaveformModulated pool_osc1[POOL_VOICE_COUNT];
AudioSynthWaveformModulated pool_osc2[POOL_VOICE_COUNT];
AudioSynthWaveformModulated pool_osc3[POOL_VOICE_COUNT];
AudioSynthNoiseWhite        pool_noise[POOL_VOICE_COUNT];
AudioSynthWaveformDc        pool_freq_dc[POOL_VOICE_COUNT];
AudioMixer4                 pool_osc_mixer[POOL_VOICE_COUNT];
AudioMixer4                 pool_vibrato_mixer[POOL_VOICE_COUNT];
AudioFilterStateVariable    pool_filter[POOL_VOICE_COUNT];
AudioEffectEnvelope         pool_amp_env[POOL_VOICE_COUNT];
AudioEffectEnvelope         pool_filter_env[POOL_VOICE_COUNT];
AudioEffectEnvelope         pool_vib_lfo_env[POOL_VOICE_COUNT];
AudioEffectEnvelope         pool_vib_dc_env[POOL_VOICE_COUNT];
AudioEffectMultiply         pool_tremolo[POOL_VOICE_COUNT];

// Pool mixer tree
AudioMixer4 pool_sub_mix[POOL_SUB_MIX_COUNT];
AudioMixer4 pool_mid_mix[POOL_MID_MIX_COUNT];
AudioMixer4 pool_final_mix;

// Voice struct array
Voice voices[POOL_VOICE_COUNT];

// ===========================================================================
// SHARED LFOs
// ===========================================================================
AudioSynthWaveform    chords_vibrato_lfo;
AudioSynthWaveformDc  chords_vibrato_dc;
AudioSynthWaveform    chords_tremolo_lfo;
AudioSynthWaveform    chords_filter_lfo;

// ===========================================================================
// SHARED EFFECTS CHAIN (pool)
// ===========================================================================
AudioEffectWaveshaper     chord_waveshape;
AudioMixer4               chord_waveshaper_mix;
AudioFilterStateVariable  filter_delay_chords;
AudioMixer4               chord_delay_mix;
AudioEffectDelay          delay_chords;
AudioMixer4               chords_effect_mix;
AudioFilterStateVariable  chords_main_filter;
AudioMixer4               chords_main_filter_mixer;
AudioSynthWaveformDc      chords_gain;
AudioEffectMultiply       chords_multiplier;
AudioAmplifier            chords_amplifier;
AudioSynthWaveformDc      chords_l_stereo_gain;
AudioSynthWaveformDc      chords_r_stereo_gain;
AudioEffectMultiply       chords_l_stereo_multiply;
AudioEffectMultiply       chords_r_stereo_multiply;

// ===========================================================================
// HARP VOICES (12 dedicated — unchanged from original)
// ===========================================================================
AudioSynthWaveformDc  string_vibrato_dc;
AudioSynthWaveform    string_vibrato_lfo;
AudioEffectEnvelope   envelope_string_vibrato_dc;
AudioEffectEnvelope   envelope_string_vibrato_lfo;
AudioMixer4           string_vibrato_mixer;

AudioSynthWaveformModulated waveform_string_1;
AudioSynthWaveformModulated waveform_string_2;
AudioSynthWaveformModulated waveform_string_3;
AudioSynthWaveformModulated waveform_string_4;
AudioSynthWaveformModulated waveform_string_5;
AudioSynthWaveformModulated waveform_string_6;
AudioSynthWaveformModulated waveform_string_7;
AudioSynthWaveformModulated waveform_string_8;
AudioSynthWaveformModulated waveform_string_9;
AudioSynthWaveformModulated waveform_string_10;
AudioSynthWaveformModulated waveform_string_11;
AudioSynthWaveformModulated waveform_string_12;

AudioEffectEnvelope envelope_string_1;
AudioEffectEnvelope envelope_string_2;
AudioEffectEnvelope envelope_string_3;
AudioEffectEnvelope envelope_string_4;
AudioEffectEnvelope envelope_string_5;
AudioEffectEnvelope envelope_string_6;
AudioEffectEnvelope envelope_string_7;
AudioEffectEnvelope envelope_string_8;
AudioEffectEnvelope envelope_string_9;
AudioEffectEnvelope envelope_string_10;
AudioEffectEnvelope envelope_string_11;
AudioEffectEnvelope envelope_string_12;

AudioFilterStateVariable filter_string_1;
AudioFilterStateVariable filter_string_2;
AudioFilterStateVariable filter_string_3;
AudioFilterStateVariable filter_string_4;
AudioFilterStateVariable filter_string_5;
AudioFilterStateVariable filter_string_6;
AudioFilterStateVariable filter_string_7;
AudioFilterStateVariable filter_string_8;
AudioFilterStateVariable filter_string_9;
AudioFilterStateVariable filter_string_10;
AudioFilterStateVariable filter_string_11;
AudioFilterStateVariable filter_string_12;

AudioSynthWaveformDc     filter_dc;
AudioEffectEnvelope      envelope_filter_1;
AudioEffectEnvelope      envelope_filter_2;
AudioEffectEnvelope      envelope_filter_3;
AudioEffectEnvelope      envelope_filter_4;
AudioEffectEnvelope      envelope_filter_5;
AudioEffectEnvelope      envelope_filter_6;
AudioEffectEnvelope      envelope_filter_7;
AudioEffectEnvelope      envelope_filter_8;
AudioEffectEnvelope      envelope_filter_9;
AudioEffectEnvelope      envelope_filter_10;
AudioEffectEnvelope      envelope_filter_11;
AudioEffectEnvelope      envelope_filter_12;

AudioSynthWaveform waveform_transient_1;
AudioSynthWaveform waveform_transient_2;
AudioSynthWaveform waveform_transient_3;
AudioSynthWaveform waveform_transient_4;
AudioSynthWaveform waveform_transient_5;
AudioSynthWaveform waveform_transient_6;
AudioSynthWaveform waveform_transient_7;
AudioSynthWaveform waveform_transient_8;
AudioSynthWaveform waveform_transient_9;
AudioSynthWaveform waveform_transient_10;
AudioSynthWaveform waveform_transient_11;
AudioSynthWaveform waveform_transient_12;
AudioEffectEnvelope envelope_transient_1;
AudioEffectEnvelope envelope_transient_2;
AudioEffectEnvelope envelope_transient_3;
AudioEffectEnvelope envelope_transient_4;
AudioEffectEnvelope envelope_transient_5;
AudioEffectEnvelope envelope_transient_6;
AudioEffectEnvelope envelope_transient_7;
AudioEffectEnvelope envelope_transient_8;
AudioEffectEnvelope envelope_transient_9;
AudioEffectEnvelope envelope_transient_10;
AudioEffectEnvelope envelope_transient_11;
AudioEffectEnvelope envelope_transient_12;

AudioMixer4 string_mix_1;
AudioMixer4 string_mix_2;
AudioMixer4 string_mix_3;
AudioMixer4 transient_mix_1;
AudioMixer4 transient_mix_2;
AudioMixer4 transient_mix_3;
AudioMixer4 transient_full_mix;
AudioMixer4 all_string_mix;

AudioEffectWaveshaper    string_waveshape;
AudioMixer4              string_waveshaper_mix;
AudioFilterStateVariable filter_delay_strings;
AudioMixer4              string_delay_mix;
AudioEffectDelay         delay_strings;
AudioSynthWaveform       string_tremolo_lfo;
AudioMixer4              strings_effect_mix;
AudioEffectMultiply      string_multiply;
AudioSynthWaveform       string_filter_lfo;
AudioFilterStateVariable string_filter;
AudioMixer4              string_filter_mixer;
AudioSynthWaveformDc     string_gain;
AudioEffectMultiply      string_multiplier;
AudioAmplifier           string_amplifier;
AudioSynthWaveformDc     string_l_stereo_gain;
AudioSynthWaveformDc     string_r_stereo_gain;
AudioEffectMultiply      string_l_stereo_multiply;
AudioEffectMultiply      string_r_stereo_multiply;

// ===========================================================================
// METRONOME
// ===========================================================================
AudioSynthWaveform  metronome_osc;
AudioEffectEnvelope metronome_env;

// ===========================================================================
// OUTPUT SECTION
// ===========================================================================
AudioMixer4             reverb_mixer;
AudioEffectPlateReverb  main_reverb;
AudioMixer4             stereo_l_mixer;
AudioMixer4             stereo_r_mixer;
AudioOutputI2S          DAC_out;
AudioOutputUSB          USB_out;

// ===========================================================================
// CONVENIENCE POINTER ARRAYS (for harp)
// ===========================================================================
AudioSynthWaveformModulated* string_waveform_array[12] = {
    &waveform_string_1, &waveform_string_2, &waveform_string_3, &waveform_string_4,
    &waveform_string_5, &waveform_string_6, &waveform_string_7, &waveform_string_8,
    &waveform_string_9, &waveform_string_10, &waveform_string_11, &waveform_string_12
};
AudioEffectEnvelope* string_enveloppe_array[12] = {
    &envelope_string_1, &envelope_string_2, &envelope_string_3, &envelope_string_4,
    &envelope_string_5, &envelope_string_6, &envelope_string_7, &envelope_string_8,
    &envelope_string_9, &envelope_string_10, &envelope_string_11, &envelope_string_12
};
AudioEffectEnvelope* string_enveloppe_filter_array[12] = {
    &envelope_filter_1, &envelope_filter_2, &envelope_filter_3, &envelope_filter_4,
    &envelope_filter_5, &envelope_filter_6, &envelope_filter_7, &envelope_filter_8,
    &envelope_filter_9, &envelope_filter_10, &envelope_filter_11, &envelope_filter_12
};
AudioFilterStateVariable* string_filter_array[12] = {
    &filter_string_1, &filter_string_2, &filter_string_3, &filter_string_4,
    &filter_string_5, &filter_string_6, &filter_string_7, &filter_string_8,
    &filter_string_9, &filter_string_10, &filter_string_11, &filter_string_12
};
AudioSynthWaveform* string_transient_waveform_array[12] = {
    &waveform_transient_1, &waveform_transient_2, &waveform_transient_3, &waveform_transient_4,
    &waveform_transient_5, &waveform_transient_6, &waveform_transient_7, &waveform_transient_8,
    &waveform_transient_9, &waveform_transient_10, &waveform_transient_11, &waveform_transient_12
};
AudioEffectEnvelope* string_transient_envelope_array[12] = {
    &envelope_transient_1, &envelope_transient_2, &envelope_transient_3, &envelope_transient_4,
    &envelope_transient_5, &envelope_transient_6, &envelope_transient_7, &envelope_transient_8,
    &envelope_transient_9, &envelope_transient_10, &envelope_transient_11, &envelope_transient_12
};
AudioMixer4* string_mixer_array[3] = {&string_mix_1, &string_mix_2, &string_mix_3};
AudioMixer4* transient_mixer_array[3] = {&transient_mix_1, &transient_mix_2, &transient_mix_3};

// ===========================================================================
// AUDIO CONNECTIONS — POOL VOICES (dynamically created via placement new)
// ===========================================================================
// All pool voice connections are created at runtime in audio_graph_init_pool_connections().
// This allows POOL_VOICE_COUNT to be changed in config.h without editing connection lists.
//
// Per voice (19 connections):
//   4 shared LFO fan-outs: vibrato_lfo, vibrato_dc, tremolo_lfo, filter_lfo -> per-voice envs
//   14 internal: vibrato mixer, osc routing, filter, tremolo
//   1 voice-to-submix: tremolo -> sub_mix[i/4] input i%4
// Mixer tree: POOL_SUB_MIX_COUNT + POOL_MID_MIX_COUNT connections

// Connection count formula:
//   19 * POOL_VOICE_COUNT + POOL_SUB_MIX_COUNT + POOL_MID_MIX_COUNT
constexpr int POOL_CONN_COUNT = 19 * POOL_VOICE_COUNT + POOL_SUB_MIX_COUNT + POOL_MID_MIX_COUNT;

// Raw memory buffer for placement-new constructed AudioConnections.
// These live for the entire program lifetime (never destroyed).
alignas(AudioConnection) static uint8_t pool_conn_memory[sizeof(AudioConnection) * POOL_CONN_COUNT];
static int pool_conn_idx = 0;

// Placement-new helper: constructs one AudioConnection in the pre-allocated buffer.
static AudioConnection* make_conn(AudioStream& src, uint8_t srcOut,
                                   AudioStream& dst, uint8_t dstIn) {
    void* slot = &pool_conn_memory[pool_conn_idx * sizeof(AudioConnection)];
    pool_conn_idx++;
    return new (slot) AudioConnection(src, srcOut, dst, dstIn);
}

void audio_graph_init_pool_connections() {
    pool_conn_idx = 0;

    for (int i = 0; i < POOL_VOICE_COUNT; i++) {
        // --- Shared LFO fan-outs (4 per voice) ---
        make_conn(chords_vibrato_lfo, 0, pool_vib_lfo_env[i], 0);
        make_conn(chords_vibrato_dc,  0, pool_vib_dc_env[i],  0);
        make_conn(chords_tremolo_lfo, 0, pool_amp_env[i],     0);
        make_conn(chords_filter_lfo,  0, pool_filter_env[i],  0);

        // --- Per-voice internal routing (14 per voice) ---
        // Vibrato mixer inputs
        make_conn(pool_vib_lfo_env[i], 0, pool_vibrato_mixer[i], 0);
        make_conn(pool_vib_dc_env[i],  0, pool_vibrato_mixer[i], 1);
        make_conn(pool_freq_dc[i],     0, pool_vibrato_mixer[i], 2);
        // Vibrato mixer -> oscillators (frequency modulation)
        make_conn(pool_vibrato_mixer[i], 0, pool_osc1[i], 0);
        make_conn(pool_vibrato_mixer[i], 0, pool_osc2[i], 0);
        make_conn(pool_vibrato_mixer[i], 0, pool_osc3[i], 0);
        // Oscillators + noise -> osc mixer
        make_conn(pool_osc1[i],  0, pool_osc_mixer[i], 0);
        make_conn(pool_osc2[i],  0, pool_osc_mixer[i], 1);
        make_conn(pool_osc3[i],  0, pool_osc_mixer[i], 2);
        make_conn(pool_noise[i], 0, pool_osc_mixer[i], 3);
        // Osc mixer -> filter, filter envelope -> filter
        make_conn(pool_osc_mixer[i],  0, pool_filter[i], 0);
        make_conn(pool_filter_env[i], 0, pool_filter[i], 1);
        // Filter -> tremolo (amplitude modulation)
        make_conn(pool_filter[i],  0, pool_tremolo[i], 0);
        make_conn(pool_amp_env[i], 0, pool_tremolo[i], 1);

        // --- Voice output -> sub_mix (1 per voice) ---
        make_conn(pool_tremolo[i], 0, pool_sub_mix[i / 4], i % 4);
    }

    // --- Mixer tree: sub_mix -> mid_mix -> final_mix ---
    for (int i = 0; i < POOL_SUB_MIX_COUNT; i++) {
        make_conn(pool_sub_mix[i], 0, pool_mid_mix[i / 4], i % 4);
    }
    for (int i = 0; i < POOL_MID_MIX_COUNT; i++) {
        make_conn(pool_mid_mix[i], 0, pool_final_mix, i);
    }
}

// ===========================================================================
// AUDIO CONNECTIONS — POOL EFFECTS CHAIN
// ===========================================================================
// pool_final_mix -> chord effects chain (replaces chord_voice_mixer)
AudioConnection pc_pool_to_ws(pool_final_mix, 0, chord_waveshape, 0);
AudioConnection pc_pool_to_wsmix(pool_final_mix, 0, chord_waveshaper_mix, 0);
AudioConnection pc_ws_to_wsmix(chord_waveshape, 0, chord_waveshaper_mix, 1);
AudioConnection pc_wsmix_to_delaymix(chord_waveshaper_mix, 0, chord_delay_mix, 0);
AudioConnection pc_wsmix_to_effectmix(chord_waveshaper_mix, 0, chords_effect_mix, 0);
AudioConnection pc_filterdelay_to_delaymix0(filter_delay_chords, 0, chord_delay_mix, 1);
AudioConnection pc_filterdelay_to_delaymix1(filter_delay_chords, 1, chord_delay_mix, 2);
AudioConnection pc_filterdelay_to_delaymix2(filter_delay_chords, 2, chord_delay_mix, 3);
AudioConnection pc_delaymix_to_delay(chord_delay_mix, 0, delay_chords, 0);
AudioConnection pc_delaymix_to_effectmix(chord_delay_mix, 0, chords_effect_mix, 1);
AudioConnection pc_delay_to_filterdelay(delay_chords, 0, filter_delay_chords, 0);
AudioConnection pc_effectmix_to_mainfilter(chords_effect_mix, 0, chords_main_filter, 0);
AudioConnection pc_mainfilter_to_mixer0(chords_main_filter, 0, chords_main_filter_mixer, 0);
AudioConnection pc_mainfilter_to_mixer1(chords_main_filter, 1, chords_main_filter_mixer, 1);
AudioConnection pc_mainfilter_to_mixer2(chords_main_filter, 2, chords_main_filter_mixer, 2);
// Chord output chain
AudioConnection pc_filtermixer_to_mult(chords_main_filter_mixer, 0, chords_multiplier, 0);
AudioConnection pc_gain_to_mult(chords_gain, 0, chords_multiplier, 1);
AudioConnection pc_mult_to_amp(chords_multiplier, 0, chords_amplifier, 0);
AudioConnection pc_amp_to_lstmult(chords_amplifier, 0, chords_l_stereo_multiply, 0);
AudioConnection pc_lgain_to_lstmult(chords_l_stereo_gain, 0, chords_l_stereo_multiply, 1);
AudioConnection pc_amp_to_rstmult(chords_amplifier, 0, chords_r_stereo_multiply, 0);
AudioConnection pc_rgain_to_rstmult(chords_r_stereo_gain, 0, chords_r_stereo_multiply, 1);
AudioConnection pc_rstmult_to_rmix(chords_r_stereo_multiply, 0, stereo_r_mixer, 1);
AudioConnection pc_lstmult_to_lmix(chords_l_stereo_multiply, 0, stereo_l_mixer, 1);
AudioConnection pc_amp_to_revmix(chords_amplifier, 0, reverb_mixer, 1);

// ===========================================================================
// AUDIO CONNECTIONS — HARP (unchanged from original)
// ===========================================================================
AudioConnection hc_vibdc_to_env(string_vibrato_dc, envelope_string_vibrato_dc);
AudioConnection hc_viblfo_to_env(string_vibrato_lfo, envelope_string_vibrato_lfo);
AudioConnection hc_vibdc_env_to_mix(envelope_string_vibrato_dc, 0, string_vibrato_mixer, 1);
AudioConnection hc_viblfo_env_to_mix(envelope_string_vibrato_lfo, 0, string_vibrato_mixer, 0);

// String vibrato mixer -> all 12 string waveforms
AudioConnection hc_vibmix_to_str1(string_vibrato_mixer, 0, waveform_string_1, 0);
AudioConnection hc_vibmix_to_str2(string_vibrato_mixer, 0, waveform_string_2, 0);
AudioConnection hc_vibmix_to_str3(string_vibrato_mixer, 0, waveform_string_3, 0);
AudioConnection hc_vibmix_to_str4(string_vibrato_mixer, 0, waveform_string_4, 0);
AudioConnection hc_vibmix_to_str5(string_vibrato_mixer, 0, waveform_string_5, 0);
AudioConnection hc_vibmix_to_str6(string_vibrato_mixer, 0, waveform_string_6, 0);
AudioConnection hc_vibmix_to_str7(string_vibrato_mixer, 0, waveform_string_7, 0);
AudioConnection hc_vibmix_to_str8(string_vibrato_mixer, 0, waveform_string_8, 0);
AudioConnection hc_vibmix_to_str9(string_vibrato_mixer, 0, waveform_string_9, 0);
AudioConnection hc_vibmix_to_str10(string_vibrato_mixer, 0, waveform_string_10, 0);
AudioConnection hc_vibmix_to_str11(string_vibrato_mixer, 0, waveform_string_11, 0);
AudioConnection hc_vibmix_to_str12(string_vibrato_mixer, 0, waveform_string_12, 0);

// String waveforms -> string envelopes
AudioConnection hc_str1_to_env(waveform_string_1, envelope_string_1);
AudioConnection hc_str2_to_env(waveform_string_2, envelope_string_2);
AudioConnection hc_str3_to_env(waveform_string_3, envelope_string_3);
AudioConnection hc_str4_to_env(waveform_string_4, envelope_string_4);
AudioConnection hc_str5_to_env(waveform_string_5, envelope_string_5);
AudioConnection hc_str6_to_env(waveform_string_6, envelope_string_6);
AudioConnection hc_str7_to_env(waveform_string_7, envelope_string_7);
AudioConnection hc_str8_to_env(waveform_string_8, envelope_string_8);
AudioConnection hc_str9_to_env(waveform_string_9, envelope_string_9);
AudioConnection hc_str10_to_env(waveform_string_10, envelope_string_10);
AudioConnection hc_str11_to_env(waveform_string_11, envelope_string_11);
AudioConnection hc_str12_to_env(waveform_string_12, envelope_string_12);

// filter_dc -> 12 filter envelopes
AudioConnection hc_fdc_to_fenv1(filter_dc, envelope_filter_1);
AudioConnection hc_fdc_to_fenv2(filter_dc, envelope_filter_2);
AudioConnection hc_fdc_to_fenv3(filter_dc, envelope_filter_3);
AudioConnection hc_fdc_to_fenv4(filter_dc, envelope_filter_4);
AudioConnection hc_fdc_to_fenv5(filter_dc, envelope_filter_5);
AudioConnection hc_fdc_to_fenv6(filter_dc, envelope_filter_6);
AudioConnection hc_fdc_to_fenv7(filter_dc, envelope_filter_7);
AudioConnection hc_fdc_to_fenv8(filter_dc, envelope_filter_8);
AudioConnection hc_fdc_to_fenv9(filter_dc, envelope_filter_9);
AudioConnection hc_fdc_to_fenv10(filter_dc, envelope_filter_10);
AudioConnection hc_fdc_to_fenv11(filter_dc, envelope_filter_11);
AudioConnection hc_fdc_to_fenv12(filter_dc, envelope_filter_12);

// String envelopes -> string filters input 0
AudioConnection hc_senv1_to_filt(envelope_string_1, 0, filter_string_1, 0);
AudioConnection hc_senv2_to_filt(envelope_string_2, 0, filter_string_2, 0);
AudioConnection hc_senv3_to_filt(envelope_string_3, 0, filter_string_3, 0);
AudioConnection hc_senv4_to_filt(envelope_string_4, 0, filter_string_4, 0);
AudioConnection hc_senv5_to_filt(envelope_string_5, 0, filter_string_5, 0);
AudioConnection hc_senv6_to_filt(envelope_string_6, 0, filter_string_6, 0);
AudioConnection hc_senv7_to_filt(envelope_string_7, 0, filter_string_7, 0);
AudioConnection hc_senv8_to_filt(envelope_string_8, 0, filter_string_8, 0);
AudioConnection hc_senv9_to_filt(envelope_string_9, 0, filter_string_9, 0);
AudioConnection hc_senv10_to_filt(envelope_string_10, 0, filter_string_10, 0);
AudioConnection hc_senv11_to_filt(envelope_string_11, 0, filter_string_11, 0);
AudioConnection hc_senv12_to_filt(envelope_string_12, 0, filter_string_12, 0);

// Filter envelopes -> string filters input 1
AudioConnection hc_fenv1_to_filt(envelope_filter_1, 0, filter_string_1, 1);
AudioConnection hc_fenv2_to_filt(envelope_filter_2, 0, filter_string_2, 1);
AudioConnection hc_fenv3_to_filt(envelope_filter_3, 0, filter_string_3, 1);
AudioConnection hc_fenv4_to_filt(envelope_filter_4, 0, filter_string_4, 1);
AudioConnection hc_fenv5_to_filt(envelope_filter_5, 0, filter_string_5, 1);
AudioConnection hc_fenv6_to_filt(envelope_filter_6, 0, filter_string_6, 1);
AudioConnection hc_fenv7_to_filt(envelope_filter_7, 0, filter_string_7, 1);
AudioConnection hc_fenv8_to_filt(envelope_filter_8, 0, filter_string_8, 1);
AudioConnection hc_fenv9_to_filt(envelope_filter_9, 0, filter_string_9, 1);
AudioConnection hc_fenv10_to_filt(envelope_filter_10, 0, filter_string_10, 1);
AudioConnection hc_fenv11_to_filt(envelope_filter_11, 0, filter_string_11, 1);
AudioConnection hc_fenv12_to_filt(envelope_filter_12, 0, filter_string_12, 1);

// Transient waveforms -> transient envelopes
AudioConnection hc_twf1_to_tenv(waveform_transient_1, envelope_transient_1);
AudioConnection hc_twf2_to_tenv(waveform_transient_2, envelope_transient_2);
AudioConnection hc_twf3_to_tenv(waveform_transient_3, envelope_transient_3);
AudioConnection hc_twf4_to_tenv(waveform_transient_4, envelope_transient_4);
AudioConnection hc_twf5_to_tenv(waveform_transient_5, envelope_transient_5);
AudioConnection hc_twf6_to_tenv(waveform_transient_6, envelope_transient_6);
AudioConnection hc_twf7_to_tenv(waveform_transient_7, envelope_transient_7);
AudioConnection hc_twf8_to_tenv(waveform_transient_8, envelope_transient_8);
AudioConnection hc_twf9_to_tenv(waveform_transient_9, envelope_transient_9);
AudioConnection hc_twf10_to_tenv(waveform_transient_10, envelope_transient_10);
AudioConnection hc_twf11_to_tenv(waveform_transient_11, envelope_transient_11);
AudioConnection hc_twf12_to_tenv(waveform_transient_12, envelope_transient_12);

// String filters -> string mixers (4 per mixer)
AudioConnection hc_filt1_to_mix(filter_string_1, 0, string_mix_1, 0);
AudioConnection hc_filt2_to_mix(filter_string_2, 0, string_mix_1, 1);
AudioConnection hc_filt3_to_mix(filter_string_3, 0, string_mix_1, 2);
AudioConnection hc_filt4_to_mix(filter_string_4, 0, string_mix_1, 3);
AudioConnection hc_filt5_to_mix(filter_string_5, 0, string_mix_2, 0);
AudioConnection hc_filt6_to_mix(filter_string_6, 0, string_mix_2, 1);
AudioConnection hc_filt7_to_mix(filter_string_7, 0, string_mix_2, 2);
AudioConnection hc_filt8_to_mix(filter_string_8, 0, string_mix_2, 3);
AudioConnection hc_filt9_to_mix(filter_string_9, 0, string_mix_3, 0);
AudioConnection hc_filt10_to_mix(filter_string_10, 0, string_mix_3, 1);
AudioConnection hc_filt11_to_mix(filter_string_11, 0, string_mix_3, 2);
AudioConnection hc_filt12_to_mix(filter_string_12, 0, string_mix_3, 3);

// Transient envelopes -> transient mixers
AudioConnection hc_tenv1_to_mix(envelope_transient_1, 0, transient_mix_1, 0);
AudioConnection hc_tenv2_to_mix(envelope_transient_2, 0, transient_mix_1, 1);
AudioConnection hc_tenv3_to_mix(envelope_transient_3, 0, transient_mix_1, 2);
AudioConnection hc_tenv4_to_mix(envelope_transient_4, 0, transient_mix_1, 3);
AudioConnection hc_tenv5_to_mix(envelope_transient_5, 0, transient_mix_2, 0);
AudioConnection hc_tenv6_to_mix(envelope_transient_6, 0, transient_mix_2, 1);
AudioConnection hc_tenv7_to_mix(envelope_transient_7, 0, transient_mix_2, 2);
AudioConnection hc_tenv8_to_mix(envelope_transient_8, 0, transient_mix_2, 3);
AudioConnection hc_tenv9_to_mix(envelope_transient_9, 0, transient_mix_3, 0);
AudioConnection hc_tenv10_to_mix(envelope_transient_10, 0, transient_mix_3, 1);
AudioConnection hc_tenv11_to_mix(envelope_transient_11, 0, transient_mix_3, 2);
AudioConnection hc_tenv12_to_mix(envelope_transient_12, 0, transient_mix_3, 3);

// Transient sub-mixers -> transient_full_mix
AudioConnection hc_tmix1_to_full(transient_mix_1, 0, transient_full_mix, 0);
AudioConnection hc_tmix2_to_full(transient_mix_2, 0, transient_full_mix, 1);
AudioConnection hc_tmix3_to_full(transient_mix_3, 0, transient_full_mix, 2);

// String sub-mixers + transient -> all_string_mix
AudioConnection hc_smix1_to_all(string_mix_1, 0, all_string_mix, 0);
AudioConnection hc_smix2_to_all(string_mix_2, 0, all_string_mix, 1);
AudioConnection hc_smix3_to_all(string_mix_3, 0, all_string_mix, 2);
AudioConnection hc_tfull_to_all(transient_full_mix, 0, all_string_mix, 3);

// Harp effects chain
AudioConnection hc_all_to_ws(all_string_mix, string_waveshape);
AudioConnection hc_all_to_wsmix(all_string_mix, 0, string_waveshaper_mix, 0);
AudioConnection hc_ws_to_wsmix(string_waveshape, 0, string_waveshaper_mix, 1);
AudioConnection hc_wsmix_to_effmix(string_waveshaper_mix, 0, strings_effect_mix, 0);
AudioConnection hc_wsmix_to_delaymix(string_waveshaper_mix, 0, string_delay_mix, 0);
AudioConnection hc_fdelaystr0_to_delaymix(filter_delay_strings, 0, string_delay_mix, 1);
AudioConnection hc_fdelaystr1_to_delaymix(filter_delay_strings, 1, string_delay_mix, 2);
AudioConnection hc_fdelaystr2_to_delaymix(filter_delay_strings, 2, string_delay_mix, 3);
AudioConnection hc_delaymix_to_delay(string_delay_mix, delay_strings);
AudioConnection hc_delaymix_to_effmix(string_delay_mix, 0, strings_effect_mix, 1);
AudioConnection hc_delay_to_fdelay(delay_strings, 0, filter_delay_strings, 0);
AudioConnection hc_strlfo_to_mult(string_tremolo_lfo, 0, string_multiply, 1);
AudioConnection hc_effmix_to_mult(strings_effect_mix, 0, string_multiply, 0);
AudioConnection hc_strfiltlfo_to_filt(string_filter_lfo, 0, string_filter, 1);
AudioConnection hc_mult_to_filt(string_multiply, 0, string_filter, 0);
AudioConnection hc_filt_to_fmix0(string_filter, 0, string_filter_mixer, 0);
AudioConnection hc_filt_to_fmix1(string_filter, 1, string_filter_mixer, 1);
AudioConnection hc_filt_to_fmix2(string_filter, 2, string_filter_mixer, 2);

// Harp output chain
AudioConnection hc_fmix_to_mult(string_filter_mixer, 0, string_multiplier, 0);
AudioConnection hc_gain_to_mult(string_gain, 0, string_multiplier, 1);
AudioConnection hc_mult_to_amp(string_multiplier, 0, string_amplifier, 0);
AudioConnection hc_amp_to_lstmult(string_amplifier, 0, string_l_stereo_multiply, 0);
AudioConnection hc_lgain_to_lstmult(string_l_stereo_gain, 0, string_l_stereo_multiply, 1);
AudioConnection hc_amp_to_rstmult(string_amplifier, 0, string_r_stereo_multiply, 0);
AudioConnection hc_rgain_to_rstmult(string_r_stereo_gain, 0, string_r_stereo_multiply, 1);
AudioConnection hc_rstmult_to_rmix(string_r_stereo_multiply, 0, stereo_r_mixer, 0);
AudioConnection hc_lstmult_to_lmix(string_l_stereo_multiply, 0, stereo_l_mixer, 0);
AudioConnection hc_amp_to_revmix(string_amplifier, 0, reverb_mixer, 0);

// ===========================================================================
// AUDIO CONNECTIONS — METRONOME
// ===========================================================================
AudioConnection mc_osc_to_env(metronome_osc, 0, metronome_env, 0);
AudioConnection mc_env_to_lmix(metronome_env, 0, stereo_l_mixer, 3);
AudioConnection mc_env_to_rmix(metronome_env, 0, stereo_r_mixer, 3);

// ===========================================================================
// AUDIO CONNECTIONS — OUTPUT
// ===========================================================================
AudioConnection oc_revmix_to_reverb(reverb_mixer, 0, main_reverb, 0);
AudioConnection oc_reverb_to_rmix(main_reverb, 0, stereo_r_mixer, 2);
AudioConnection oc_reverb_to_lmix(main_reverb, 1, stereo_l_mixer, 2);
AudioConnection oc_lmix_to_dac(stereo_l_mixer, 0, DAC_out, 1);
AudioConnection oc_rmix_to_dac(stereo_r_mixer, 0, DAC_out, 0);
AudioConnection oc_lmix_to_usb(stereo_l_mixer, 0, USB_out, 1);
AudioConnection oc_rmix_to_usb(stereo_r_mixer, 0, USB_out, 0);

// ===========================================================================
// VOICE STRUCT INITIALIZATION
// ===========================================================================
void audio_graph_init_voices() {
    for (uint8_t i = 0; i < POOL_VOICE_COUNT; i++) {
        voices[i].osc[0] = &pool_osc1[i];
        voices[i].osc[1] = &pool_osc2[i];
        voices[i].osc[2] = &pool_osc3[i];
        voices[i].noise = &pool_noise[i];
        voices[i].freq_dc = &pool_freq_dc[i];
        voices[i].osc_mixer = &pool_osc_mixer[i];
        voices[i].vibrato_mixer = &pool_vibrato_mixer[i];
        voices[i].filter = &pool_filter[i];
        voices[i].amp_envelope = &pool_amp_env[i];
        voices[i].filter_envelope = &pool_filter_env[i];
        voices[i].vib_lfo_env = &pool_vib_lfo_env[i];
        voices[i].vib_dc_env = &pool_vib_dc_env[i];
        voices[i].tremolo_mult = &pool_tremolo[i];
        voices[i].active = false;
        voices[i].midi_note = 0;
        voices[i].velocity = 0;
        voices[i].mode = Mode::SYNTH;
        voices[i].layer_id = LAYER_LIVE;
        voices[i].start_time_ms = 0;
    }
}
