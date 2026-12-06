#ifndef PICOPUNK_DSP_VOCODER_H
#define PICOPUNK_DSP_VOCODER_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define VOCODER_FS          48000
#define VOCODER_BLOCK       64
#define VOCODER_NBANDS      20
#define VOCODER_USE_FLOAT   1
#define VOCODER_USE_SIBIL   1

typedef struct {
    float b0, b1, b2;
    float a1, a2;
    float z1, z2;
} Biquad;

typedef enum {
    VOCODER_LEGACY, VOCODER_STATIC, VOCODER_ADAPTIVE
} VocoderEngine;

typedef enum {
    VOC_CLASSIC, VOC_VINTAGE, VOC_PRECISION, VOC_VOICING_COUNT
} VocoderVoicing;

typedef struct {
    unsigned bands, sections;
    float center[VOCODER_NBANDS], makeup[VOCODER_NBANDS], calibrated[VOCODER_NBANDS];
    float tone[3][VOCODER_NBANDS];
    Biquad first[VOCODER_NBANDS];
} VocoderLayout;

/* Scalar controls shared by native tools and the WASM bridge. */
typedef enum {
    VOC_ENGINE, VOC_RMS, VOC_BANDED_NOISE, VOC_SOFT_CLIP, VOC_BYPASS,
    VOC_MOD_GAIN, VOC_CARRIER_GAIN, VOC_MAKEUP, VOC_BODY, VOC_PRESENCE,
    VOC_AIR, VOC_PROTECTION, VOC_OUTPUT_TRIM,
    VOC_SPECTRAL_CONTRAST, VOC_ENVELOPE_DYNAMICS, VOC_ARTICULATION, VOC_NOISE_AMOUNT,
    VOC_CONSONANT_BYPASS, VOC_PREEMPHASIS_SHELF, VOC_VOICING, VOC_ENVELOPE_RESPONSE,
    VOC_CONTROL_COUNT
} VocoderControl;

typedef struct {
    Biquad voice_hpf;
    Biquad out_hpf;

    Biquad ana[VOCODER_NBANDS];
    Biquad car[VOCODER_NBANDS];

    Biquad noise_hpf;
    Biquad noise_bpf;

    float env[VOCODER_NBANDS];
    float env_smooth[VOCODER_NBANDS];
    float makeup[VOCODER_NBANDS];

    float atk_coef[VOCODER_NBANDS];
    float rel_coef[VOCODER_NBANDS];
    float gain_smooth_coef;

    float preemph;
    float preemph_z;

    float sibilance;
    float sibilance_amount;
    float sibilance_coef;

    float output_gain;
    float wet;
    float dry;

    uint32_t rng;
    float fs;
    Biquad noise_band[5];
    float calibrated[VOCODER_NBANDS];
    float tone[3][VOCODER_NBANDS];
    float square_env[VOCODER_NBANDS];
    float current[VOC_CONTROL_COUNT], target[VOC_CONTROL_COUNT];
    float current_wet, current_dry, current_output, current_pre, current_sib;
    float attack_target[VOCODER_NBANDS], release_target[VOCODER_NBANDS];
    float attack_start[VOCODER_NBANDS], release_start[VOCODER_NBANDS];
    float envelope_remaining;
    float smooth_step, energy_step, adaptive_step;
    float input_power, adaptive_gain, banded_sibilance;
    uint32_t seed;
    VocoderLayout layouts[VOC_VOICING_COUNT];
    Biquad precision_second[VOCODER_NBANDS], ana_second[VOCODER_NBANDS], car_second[VOCODER_NBANDS];
    VocoderVoicing voicing, requested_voicing;
    unsigned bands, sections, warmup;
    float bank_gain, bank_step;
    float attack_ms, release_low_ms, release_high_ms;
    float shelf_state, shelf_a, shelf_b;
    Biquad consonant_filter;
    float articulation, fast_power, slow_power, high_power;
    float fast_step, slow_step, articulation_release;
} Vocoder;

void biquad_reset(Biquad *s);

/*
 * biquad_set_* updates coefficients only; it intentionally does not clear z1/z2.
 * This is safe during initialization when the state has already been zeroed.
 * For real-time coefficient changes, use parameter ramps/crossfades or call
 * biquad_reset() deliberately, understanding that a reset can click. Do not
 * swap whole filter banks directly in the audio hot loop without an anti-click
 * strategy.
 */
void biquad_set_bandpass(Biquad *s, float fs, float fc, float q);
void biquad_set_highpass(Biquad *s, float fs, float fc, float q);
void biquad_set_bandpass_reset(Biquad *s, float fs, float fc, float q);
void biquad_set_highpass_reset(Biquad *s, float fs, float fc, float q);

/* Checked initialization accepts 32–96 kHz. The compatibility entry
 * point uses 48 kHz when passed an unsupported rate. */
int vocoder_init_checked(Vocoder *v, float fs);
float vocoder_articulation_activity(const Vocoder *v);
const VocoderLayout *vocoder_layout(const Vocoder *v, VocoderVoicing voicing);
void vocoder_set_control(Vocoder *v, VocoderControl control, float value);
void vocoder_set_seed(Vocoder *v, uint32_t seed);
void vocoder_init(Vocoder *v, float fs);
void vocoder_reset(Vocoder *v);

void vocoder_set_wet_dry(Vocoder *v, float wet, float dry);
/* Historical pre-saturation gain. Use VOC_OUTPUT_TRIM for the wet fader. */
void vocoder_set_output_gain(Vocoder *v, float gain);
void vocoder_set_attack_release(Vocoder *v, float attack_ms,
                                float release_low_ms,
                                float release_high_ms);
void vocoder_set_sibilance(Vocoder *v, float amount);
void vocoder_set_preemphasis(Vocoder *v, float amount);

void vocoder_process_block(Vocoder *v,
                           const float *voice_in,
                           const float *carrier_in,
                           float *out,
                           unsigned nframes);

#ifdef __cplusplus
}
#endif

#endif /* PICOPUNK_DSP_VOCODER_H */
