#include "vocoder.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#if VOCODER_NBANDS != 20
#error "The maximum and Classic band count must remain 20."
#endif

#if defined(__FAST_MATH__) || (defined(__FINITE_MATH_ONLY__) && __FINITE_MATH_ONLY__)
#error "PicoPunk requires IEEE finite checks"
#endif

typedef struct {
    float edges[VOCODER_NBANDS + 1];
    float (*q)(unsigned band);
} BandLayout;

static float band_q(unsigned k);
static const BandLayout original_layout = {{

    90.0f, 113.0f, 143.0f, 180.0f, 226.0f, 285.0f, 358.0f,
    451.0f, 568.0f, 715.0f, 900.0f, 1133.0f, 1426.0f, 1796.0f,
    2261.0f, 2846.0f, 3583.0f, 4511.0f, 5680.0f, 7150.0f, 9000.0f
}, band_q};

static float clampf_default(float x, float lo, float hi, float def)
{
    if (!isfinite(x)) x = def;
    if (x < lo) return lo;
    if (x > hi) return hi;
    return x;
}

static inline float time_to_coef(float time_s, float fs)
{
    time_s = clampf_default(time_s, 0.0001f, 10.0f, 0.001f);
    fs = clampf_default(fs, 1000.0f, 384000.0f, (float)VOCODER_FS);
    return expf(-1.0f / (time_s * fs));
}

static inline float env_follow(float env, float x_abs, float atk_coef, float rel_coef)
{
    const float c = (x_abs > env) ? atk_coef : rel_coef;
    return c * env + (1.0f - c) * x_abs;
}

static inline float xorshift_noise(uint32_t *state)
{
    uint32_t x = *state;
    if (x == 0u) x = 0x12345678u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return ((float)x * (1.0f / 2147483648.0f)) - 1.0f;
}

static inline float softclip(float x)
{
    if (x >  2.0f) x =  2.0f;
    if (x < -2.0f) x = -2.0f;
    return x * (27.0f + x * x) / (27.0f + 9.0f * x * x);
}

static inline float biquad_process(Biquad *s, float x)
{
    float y = s->b0 * x + s->z1;
    s->z1 = s->b1 * x - s->a1 * y + s->z2;
    s->z2 = s->b2 * x - s->a2 * y;
    if (!isfinite(y) || !isfinite(s->z1) || !isfinite(s->z2)) {
        s->z1 = s->z2 = 0.0f;
        return 0.0f;
    }
    if (fabsf(s->z1) < 1.0e-30f) s->z1 = 0.0f;
    if (fabsf(s->z2) < 1.0e-30f) s->z2 = 0.0f;
    return y;
}

void biquad_reset(Biquad *s)
{
    if (s != NULL) {
        s->z1 = 0.0f;
        s->z2 = 0.0f;
    }
}

static void biquad_normalize(Biquad *s, float b0, float b1, float b2,
                             float a0, float a1, float a2)
{
    const float inv_a0 = 1.0f / a0;
    s->b0 = b0 * inv_a0;
    s->b1 = b1 * inv_a0;
    s->b2 = b2 * inv_a0;
    s->a1 = a1 * inv_a0;
    s->a2 = a2 * inv_a0;
}

void biquad_set_bandpass(Biquad *s, float fs, float fc, float q)
{
    if (s == NULL) return;
    fs = clampf_default(fs, 1000.0f, 384000.0f, (float)VOCODER_FS);
    fc = clampf_default(fc, 1.0f, 0.45f * fs, 1000.0f);
    q = clampf_default(q, 0.1f, 20.0f, 0.707f);

    const float w0 = 2.0f * (float)M_PI * fc / fs;
    const float cw = cosf(w0);
    const float sw = sinf(w0);
    const float alpha = sw / (2.0f * q);

    biquad_normalize(s, alpha, 0.0f, -alpha,
                     1.0f + alpha, -2.0f * cw, 1.0f - alpha);
}

void biquad_set_highpass(Biquad *s, float fs, float fc, float q)
{
    if (s == NULL) return;
    fs = clampf_default(fs, 1000.0f, 384000.0f, (float)VOCODER_FS);
    fc = clampf_default(fc, 1.0f, 0.45f * fs, 1000.0f);
    q = clampf_default(q, 0.1f, 20.0f, 0.707f);

    const float w0 = 2.0f * (float)M_PI * fc / fs;
    const float cw = cosf(w0);
    const float sw = sinf(w0);
    const float alpha = sw / (2.0f * q);
    const float b0 = (1.0f + cw) * 0.5f;
    const float b1 = -(1.0f + cw);
    const float b2 = (1.0f + cw) * 0.5f;

    biquad_normalize(s, b0, b1, b2,
                     1.0f + alpha, -2.0f * cw, 1.0f - alpha);
}

static float band_q(unsigned k)
{
    if (k < 4u) return 3.0f + 0.5f * ((float)k / 3.0f);
    if (k < 16u) return 3.5f + 1.0f * ((float)(k - 4u) / 11.0f);
    return 4.0f - 1.0f * ((float)(k - 16u) / 3.0f);
}

void biquad_set_bandpass_reset(Biquad *s, float fs, float fc, float q)
{
    biquad_set_bandpass(s, fs, fc, q);
    biquad_reset(s);
}

void biquad_set_highpass_reset(Biquad *s, float fs, float fc, float q)
{
    biquad_set_highpass(s, fs, fc, q);
    biquad_reset(s);
}

void vocoder_set_attack_release(Vocoder *v, float attack_ms,
                                float release_low_ms,
                                float release_high_ms)
{
    if (v == NULL) return;
    attack_ms = clampf_default(attack_ms, 0.5f, 50.0f, 3.0f);
    release_low_ms = clampf_default(release_low_ms, 10.0f, 500.0f, 120.0f);
    release_high_ms = clampf_default(release_high_ms, 10.0f, 500.0f, 50.0f);
    v->attack_ms = attack_ms;
    v->release_low_ms = release_low_ms;
    v->release_high_ms = release_high_ms;
    const unsigned response = (unsigned)v->target[VOC_ENVELOPE_RESPONSE];
    const float attack_scale[] = {0.5f, 1.0f, 1.6f, 1.25f};
    const float release_scale[] = {0.55f, 1.0f, 1.45f, 2.0f};
    const float vintage = v->requested_voicing == VOC_VINTAGE ? 1.25f : 1.0f;
    const float attack = time_to_coef(attack_ms * 0.001f * attack_scale[response] * vintage, v->fs);
    const unsigned bands = v->layouts[v->requested_voicing].bands;
    int changed = 0;
    for (unsigned k = 0; k < VOCODER_NBANDS; ++k) {
        /* Use the requested layout, even during a bank transition.
         * Inactive slots take the high-band endpoint, not an extrapolation. */
        const float t = k < bands ? (float)k / (float)(bands - 1u) : 1.0f;
        const float rel_ms = release_low_ms + (release_high_ms - release_low_ms) * t;
        const float release = time_to_coef(rel_ms * 0.001f * release_scale[response] * vintage, v->fs);
        changed |= attack != v->attack_target[k] || release != v->release_target[k];
        v->attack_target[k] = attack;
        v->release_target[k] = release;
    }
    if (changed) {
        memcpy(v->attack_start, v->atk_coef, sizeof(v->atk_coef));
        memcpy(v->release_start, v->rel_coef, sizeof(v->rel_coef));
        v->envelope_remaining = 1.0f;
    }
}

/* Complex response of one synthesis band, evaluated only during init. */
static void response(const Biquad *b, double w, double *real, double *imag)
{
    const double c = cos(w), si = -sin(w);
    const double c2 = cos(2*w), s2 = -sin(2*w);
    const double nr = b->b0 + b->b1*c + b->b2*c2;
    const double ni = b->b1*si + b->b2*s2;
    const double dr = 1 + b->a1*c + b->a2*c2;
    const double di = b->a1*si + b->a2*s2;
    const double d = dr*dr + di*di;
    *real = (nr*dr + ni*di) / d;
    *imag = (ni*dr - nr*di) / d;
}

const VocoderLayout *vocoder_layout(const Vocoder *v, VocoderVoicing voicing)
{
    return v && (unsigned)voicing < VOC_VOICING_COUNT ? &v->layouts[voicing] : NULL;
}

static void build_layout(Vocoder *v, VocoderVoicing voicing)
{
    VocoderLayout *layout = &v->layouts[voicing];
    const unsigned stride = voicing == VOC_VINTAGE ? 2 : 1;
    layout->bands = VOCODER_NBANDS / stride;
    layout->sections = voicing == VOC_PRECISION ? 2 : 1;
    for (unsigned k = 0; k < layout->bands; ++k) {
        const unsigned edge = k * stride;
        const float fc = sqrtf(original_layout.edges[edge] * original_layout.edges[edge+stride]);
        const float q = voicing == VOC_VINTAGE ? 1.55f : original_layout.q(k);
        const float t = (float)k / (layout->bands - 1u);
        const float presence = k*stride >= 10 && k*stride <= 16 ? 1.25f : 1.0f;
        layout->center[k] = fc;
        biquad_set_bandpass(&layout->first[k], v->fs, fc, q * (voicing == VOC_PRECISION ? 0.65f : 1.0f));
        if (layout->sections == 2)
            biquad_set_bandpass(&v->precision_second[k], v->fs, fc, q * 0.80f);
        const float tilt = voicing == VOC_VINTAGE ? 1.0f - 0.35f*t*t : 1.0f;
        layout->makeup[k] = presence * (0.65f + 0.35f*t) * (1.0f / layout->bands) * tilt;
        const float anchors[] = {220.0f, 1800.0f, 6200.0f};
        for (unsigned j = 0; j < 3; ++j) {
            const float distance = log2f(fc / anchors[j]);
            layout->tone[j][k] = expf(-0.5f * distance * distance);
        }
    }
    for (unsigned k = 0; k < layout->bands; ++k) {
        double sr = 0, si = 0;
        const double w = 2.0*M_PI*layout->center[k]/v->fs;
        for (unsigned j = 0; j < layout->bands; ++j) {
            double re, im;
            response(&layout->first[j], w, &re, &im);
            if (layout->sections == 2) {
                double second_re, second_im;
                response(&v->precision_second[j], w, &second_re, &second_im);
                const double first_re = re;
                re = first_re*second_re - im*second_im;
                im = first_re*second_im + im*second_re;
            }
            const double analysis = sqrt(re*re + im*im);
            sr += analysis*re;
            si += analysis*im;
        }
        const float t = (float)k / (layout->bands - 1u);
        const float tilt = voicing == VOC_VINTAGE ? 1.0f - 0.35f*t*t : 1.0f;
        layout->calibrated[k] = (float)(1.0 / sqrt(sr*sr + si*si)) * tilt;
    }
}

static void install_layout(Vocoder *v)
{
    v->voicing = v->requested_voicing;
    const VocoderLayout *layout = &v->layouts[v->voicing];
    v->bands = layout->bands;
    v->sections = layout->sections;
    memcpy(v->ana, layout->first, sizeof(v->ana));
    memcpy(v->car, layout->first, sizeof(v->car));
    if (v->sections == 2) {
        memcpy(v->ana_second, v->precision_second, sizeof(v->ana_second));
        memcpy(v->car_second, v->precision_second, sizeof(v->car_second));
    }
    memcpy(v->makeup, layout->makeup, sizeof(v->makeup));
    memcpy(v->calibrated, layout->calibrated, sizeof(v->calibrated));
    memcpy(v->tone, layout->tone, sizeof(v->tone));
    memset(v->env, 0, sizeof(v->env));
    memset(v->env_smooth, 0, sizeof(v->env_smooth));
    memset(v->square_env, 0, sizeof(v->square_env));
    const unsigned highs = (layout->bands + 3) / 4;
    for (unsigned k = 0; k < highs; ++k)
        v->noise_band[k] = layout->first[layout->bands-highs+k];
}

int vocoder_init_checked(Vocoder *v, float fs)
{
    if (!v) return 0;
    memset(v, 0, sizeof(*v));
    if (!isfinite(fs) || fs < 32000.0f || fs > 96000.0f) return 0;
    v->fs = fs;
    v->preemph = 0.70f;
    v->output_gain = 0.8f;
    v->wet = 1.0f;
    v->sibilance_amount = 1.0f;
    v->sibilance_coef = time_to_coef(0.010f, fs);
    v->gain_smooth_coef = time_to_coef(0.003f, fs);
    v->smooth_step = 1.0f - time_to_coef(0.015f, fs);
    v->energy_step = 1.0f - time_to_coef(0.080f, fs);
    v->adaptive_step = 1.0f - time_to_coef(0.350f, fs);
    v->seed = 0x12345678u;
    v->target[VOC_MOD_GAIN] = v->target[VOC_CARRIER_GAIN] = v->target[VOC_MAKEUP] = 1.0f;
    v->target[VOC_SOFT_CLIP] = v->target[VOC_OUTPUT_TRIM] = 1.0f;

    biquad_set_highpass(&v->voice_hpf, fs, 70.0f, 0.707f);
    biquad_set_highpass(&v->out_hpf, fs, 30.0f, 0.707f);
    biquad_set_highpass(&v->noise_hpf, fs, 4000.0f, 0.707f);
    biquad_set_bandpass(&v->noise_bpf, fs, 7000.0f, 1.2f);

    for (unsigned i = 0; i < VOC_VOICING_COUNT; ++i)
        build_layout(v, (VocoderVoicing)i);
    v->target[VOC_NOISE_AMOUNT] = 1.0f;
    v->target[VOC_ENVELOPE_RESPONSE] = 1.0f;
    v->bank_step = 1.0f / (0.012f * fs);
    /* Prewarp to make the bilinear shelf reduce to the original FIR at 48 kHz. */
    const float shelf_k = (float)VOCODER_FS / fs;
    v->shelf_a = (1.0f - shelf_k)/(1.0f + shelf_k);
    v->shelf_b = shelf_k/(1.0f + shelf_k);
    v->fast_step = 1.0f - time_to_coef(0.003f, fs);
    v->slow_step = 1.0f - time_to_coef(0.065f, fs);
    v->articulation_release = 1.0f - time_to_coef(0.030f, fs);
    biquad_set_bandpass(&v->consonant_filter, fs, 4600.0f, 0.72f);

    vocoder_set_attack_release(v, 3.0f, 120.0f, 50.0f);
    vocoder_reset(v);
    return 1;
}

void vocoder_init(Vocoder *v, float fs)
{
    if (v && !vocoder_init_checked(v, fs)) vocoder_init_checked(v, VOCODER_FS);
}

void vocoder_set_control(Vocoder *v, VocoderControl control, float value)
{
    if (!v || (unsigned)control >= VOC_CONTROL_COUNT || !isfinite(value)) return;
    if (control == VOC_VOICING || control == VOC_ENVELOPE_RESPONSE) {
        value = floorf(clampf_default(value, 0, control == VOC_VOICING ? 2 : 3, 0) + 0.5f);
        if (v->target[control] != value) {
            v->target[control] = value;
            if (control == VOC_VOICING) v->requested_voicing = (VocoderVoicing)value;
            vocoder_set_attack_release(v, v->attack_ms, v->release_low_ms, v->release_high_ms);
        }
        return;
    }
    if (control == VOC_ENGINE) value = floorf(clampf_default(value, 0, 2, 0) + 0.5f);
    else if (control == VOC_MOD_GAIN || control == VOC_CARRIER_GAIN || control == VOC_MAKEUP)
        value = clampf_default(value, 0, 8, 1);
    else if (control == VOC_OUTPUT_TRIM) value = clampf_default(value, 0, 4, 1);
    else if (control == VOC_SPECTRAL_CONTRAST || control == VOC_ENVELOPE_DYNAMICS)
        value = clampf_default(value, -1, 1, 0);
    else if (control == VOC_NOISE_AMOUNT || control == VOC_CONSONANT_BYPASS)
        value = clampf_default(value, 0, 1, 0);
    else if (control >= VOC_BODY && control <= VOC_AIR)
        value = clampf_default(value, -0.5f, 1, 0);
    else value = value >= 0.5f ? 1.0f : 0.0f;
    /* A detector that was fully faded out has stale history. Initialize it
     * before it becomes audible again, while retaining active crossfades. */
    if (control == VOC_RMS && value > 0 && v->current[VOC_RMS] == 0)
        memset(v->square_env, 0, sizeof(v->square_env));
    const int entering_banded = control == VOC_BANDED_NOISE && value > 0 &&
                                v->current[VOC_BANDED_NOISE] == 0 &&
                                v->current[VOC_ARTICULATION] == 0;
    const int entering_adaptive = control == VOC_ENGINE && value == VOCODER_ADAPTIVE &&
                                  v->current[VOC_ENGINE] <= VOCODER_STATIC;
    if (entering_banded) {
        v->banded_sibilance = 0;
        for (unsigned k = 0; k < 5; ++k) biquad_reset(&v->noise_band[k]);
    }
    if (entering_adaptive) v->adaptive_gain = 1;
    if ((entering_banded || entering_adaptive) &&
        v->current[VOC_ENGINE] <= VOCODER_STATIC && v->current[VOC_BANDED_NOISE] == 0)
        v->input_power = 0;

    v->target[control] = value;
}

void vocoder_set_seed(Vocoder *v, uint32_t seed)
{
    if (v) v->rng = v->seed = seed ? seed : 0x12345678u;
}

void vocoder_reset(Vocoder *v)
{
    if (v == NULL) return;
    biquad_reset(&v->voice_hpf);
    biquad_reset(&v->out_hpf);
    biquad_reset(&v->noise_hpf);
    biquad_reset(&v->noise_bpf);
    install_layout(v);
    v->bank_gain = 1.0f;
    v->warmup = 0;
    v->fast_power = v->slow_power = v->high_power = v->articulation = 0.0f;
    v->shelf_state = 0.0f;
    biquad_reset(&v->consonant_filter);
    v->preemph_z = 0.0f;
    v->sibilance = 0.0f;
    for (unsigned k = 0; k < 5; ++k) biquad_reset(&v->noise_band[k]);
    memset(v->square_env, 0, sizeof(v->square_env));
    memcpy(v->current, v->target, sizeof(v->current));
    memcpy(v->atk_coef, v->attack_target, sizeof(v->atk_coef));
    memcpy(v->rel_coef, v->release_target, sizeof(v->rel_coef));
    v->envelope_remaining = 0.0f;
    v->current_wet = v->wet;
    v->current_dry = v->dry;
    v->current_pre = v->preemph;
    v->current_sib = v->sibilance_amount;
    v->current_output = v->output_gain;
    v->input_power = v->banded_sibilance = 0.0f;
    v->adaptive_gain = 1.0f;
    v->rng = v->seed;
}

void vocoder_set_wet_dry(Vocoder *v, float wet, float dry)
{
    if (v == NULL) return;
    v->wet = clampf_default(wet, 0.0f, 1.0f, 1.0f);
    v->dry = clampf_default(dry, 0.0f, 1.0f, 0.0f);
}

void vocoder_set_output_gain(Vocoder *v, float gain)
{
    if (v != NULL) v->output_gain = clampf_default(gain, 0.0f, 4.0f, 0.8f);
}

void vocoder_set_sibilance(Vocoder *v, float amount)
{
    if (v != NULL) v->sibilance_amount = clampf_default(amount, 0.0f, 1.0f, 1.0f);
}

void vocoder_set_preemphasis(Vocoder *v, float amount)
{
    if (v != NULL) v->preemph = clampf_default(amount, 0.0f, 0.95f, 0.70f);
}

static inline float smooth(float current, float target, float step)
{
    if (current == target) return target;
    const float delta = target - current;
    const float next = current + step * delta;
    return fabsf(delta) < 1.0e-6f || next == current ? target : next;
}

static inline float blend(float a, float b, float amount)
{
    if (amount == 0.0f) return a;
    if (amount == 1.0f) return b;
    return a + amount * (b-a);
}

static inline float audio_sample(float sample)
{
    /* Keep input headroom and reject values outside the audio API domain. */
    return isfinite(sample) && fabsf(sample) <= 64.0f ? sample : 0.0f;
}

void vocoder_process_block(Vocoder *v, const float *voice_in,
                           const float *carrier_in, float *out, unsigned nframes)
{
    if (!v || !voice_in || !carrier_in || !out) return;
    if (!v->fs) {
        for (unsigned n = 0; n < nframes; ++n) out[n] = 0;
        return;
    }

    if (!isfinite(v->input_power)) v->input_power = 0.0f;
    if (!isfinite(v->adaptive_gain)) v->adaptive_gain = 1.0f;
    if (!isfinite(v->sibilance)) v->sibilance = 0.0f;
    if (!isfinite(v->banded_sibilance)) v->banded_sibilance = 0.0f;
    for (unsigned n = 0; n < nframes; ++n) {
        const float step = v->smooth_step;
        const float *target = v->target;
        float *c = v->current;
        const float previous_rms = c[VOC_RMS];
        const float previous_noise = c[VOC_BANDED_NOISE]+c[VOC_ARTICULATION];
        for (unsigned k = 0; k < VOC_VOICING; ++k)
            c[k] = smooth(c[k], target[k], step);
        if (previous_rms > 0.0f && c[VOC_RMS] == 0.0f)
            memset(v->square_env, 0, sizeof(v->square_env));
        if (previous_noise > 0.0f && c[VOC_BANDED_NOISE]+c[VOC_ARTICULATION] == 0.0f) {
            v->banded_sibilance = 0.0f;
            for (unsigned k = 0; k < 5; ++k) biquad_reset(&v->noise_band[k]);
        }
        if (v->envelope_remaining > 0.0f) {
            /* Smooth the remaining fraction independently of the near-unity
             * coefficients, so rounding a coefficient cannot stop its ramp. */
            float remaining = v->envelope_remaining * (1.0f - step);
            if (remaining < 1.0e-6f) remaining = 0.0f;
            v->envelope_remaining = remaining;
            for (unsigned k = 0; k < VOCODER_NBANDS; ++k) {
                v->atk_coef[k] = blend(v->attack_target[k], v->attack_start[k], remaining);
                v->rel_coef[k] = blend(v->release_target[k], v->release_start[k], remaining);
            }
        }
        v->current_wet = smooth(v->current_wet, v->wet, step);
        v->current_dry = smooth(v->current_dry, v->dry, step);
        v->current_output = smooth(v->current_output, v->output_gain, step);
        v->current_pre = smooth(v->current_pre, v->preemph, step);
        v->current_sib = smooth(v->current_sib, v->sibilance_amount, step);

        if (v->voicing != v->requested_voicing) {
            v->bank_gain = fmaxf(0.0f, v->bank_gain - v->bank_step);
            if (v->bank_gain == 0.0f) {
                install_layout(v);
                v->warmup = (unsigned)(0.015f*v->fs);
            }
        } else if (v->warmup) --v->warmup;
        else if (v->bank_gain < 1.0f) v->bank_gain = fminf(1.0f, v->bank_gain + v->bank_step);

        const unsigned bands = v->bands;
        const unsigned first_high = bands - (bands+3)/4;
        const float raw = audio_sample(voice_in[n]);
        const float modulator = raw * c[VOC_MOD_GAIN];
        const float carrier = audio_sample(carrier_in[n]) * c[VOC_CARRIER_GAIN];
        const float hp = biquad_process(&v->voice_hpf, modulator);
        float voice = hp - v->current_pre * v->preemph_z;
        if (c[VOC_PREEMPHASIS_SHELF] > 0.0f && v->fs != VOCODER_FS) {
            v->shelf_state = v->shelf_a*v->shelf_state + v->shelf_b*(hp+v->preemph_z);
            if (fabsf(v->shelf_state) < 1e-30f) v->shelf_state = 0.0f;
            const float shelf = (1.0f+v->current_pre)*hp - 2.0f*v->current_pre*v->shelf_state;
            voice = blend(voice, shelf, c[VOC_PREEMPHASIS_SHELF]);
        } else v->shelf_state = hp;
        v->preemph_z = hp;
        const float calibration = fminf(c[VOC_ENGINE], 1.0f);
        const float adaptive = fmaxf(c[VOC_ENGINE] - 1.0f, 0.0f);

        if (adaptive > 0.0f || c[VOC_BANDED_NOISE] > 0.0f) {
            v->input_power += v->energy_step * (modulator*modulator - v->input_power);
            if (v->input_power < 1.0e-30f) v->input_power = 0.0f;
        } else v->input_power = 0.0f;
        if (adaptive > 0.0f) {
            const float power = v->input_power;
            const float activity = power / (power + 0.0025f);
            const float adjustment = 1.0f + 0.30f * activity *
                                     (0.04f - power) / (0.04f + power);
            v->adaptive_gain += v->adaptive_step * (adjustment - v->adaptive_gain);
        } else v->adaptive_gain = 1.0f;
        const float energy_gain = blend(1.0f, v->adaptive_gain, adaptive);
        const int spectral = c[VOC_SPECTRAL_CONTRAST] != 0.0f || c[VOC_ENVELOPE_DYNAMICS] != 0.0f;
        float envelopes[VOCODER_NBANDS];
        float env_sum = 0.0f, env_hi = 0.0f;
        for (unsigned k = 0; k < bands; ++k) {
            float vk = biquad_process(&v->ana[k], voice);
            if (v->sections == 2) vk = biquad_process(&v->ana_second[k], vk);
            float e = env_follow(v->env[k], fabsf(vk), v->atk_coef[k], v->rel_coef[k]);
            v->env[k] = e >= 1.0e-30f ? e : 0.0f;
            if (c[VOC_RMS] > 0.0f) {
                const float power = env_follow(v->square_env[k], vk*vk,
                                               v->atk_coef[k], v->rel_coef[k]);
                v->square_env[k] = power >= 1.0e-30f ? power : 0.0f;
                e = blend(e, sqrtf(v->square_env[k]), c[VOC_RMS]);
            }
            env_sum += e;
            if (k >= first_high) env_hi += e;
            envelopes[k] = e;
        }
        float spectral_gain = 1.0f;
        if (spectral && env_sum > 0.0f) {
            const float mean = env_sum/bands;
            if (c[VOC_SPECTRAL_CONTRAST] != 0.0f) {
                float shaped_sum = 0.0f;
                for (unsigned k = 0; k < bands; ++k) {
                    const float e = envelopes[k];
                    envelopes[k] *= 1.0f + 0.65f*c[VOC_SPECTRAL_CONTRAST]*(e-mean)/(e+mean+1e-8f);
                    shaped_sum += envelopes[k];
                }
                spectral_gain = env_sum/shaped_sum;
            }
            const float dynamics = c[VOC_ENVELOPE_DYNAMICS];
            spectral_gain *= 1.0f + 0.5f*dynamics*((mean-0.04f)/(mean+0.04f))*(mean/(mean+0.002f));
        }
        const int voiced_tone = c[VOC_BODY] != 0 || c[VOC_PRESENCE] != 0 || c[VOC_AIR] != 0;
        for (unsigned k = 0; k < bands; ++k) {
            const float e = envelopes[k]*spectral_gain;
            const float weight = blend(v->makeup[k], v->calibrated[k], calibration);
            const float tone = voiced_tone ? 1.0f + c[VOC_BODY]*v->tone[0][k] +
                               c[VOC_PRESENCE]*v->tone[1][k] + c[VOC_AIR]*v->tone[2][k] : 1.0f;
            const float gain = e * weight * tone;
            const float smoothed = v->gain_smooth_coef * v->env_smooth[k] +
                                   (1.0f - v->gain_smooth_coef) * gain;
            v->env_smooth[k] = smoothed >= 1.0e-30f ? smoothed : 0.0f;
        }
        const float ratio = env_hi / (env_sum + 1.0e-6f);
        const float sib = clampf_default((ratio - 0.25f)*3.0f, 0, 1, 0) * v->current_sib;
        v->sibilance = v->sibilance_coef*v->sibilance + (1.0f-v->sibilance_coef)*sib;
        if (v->sibilance < 1.0e-30f) v->sibilance = 0.0f;

        const float white = xorshift_noise(&v->rng);
        const float shared_noise = biquad_process(&v->noise_bpf,
                                  biquad_process(&v->noise_hpf, white));
        const float noise_mode = fminf(1.0f,c[VOC_BANDED_NOISE]+c[VOC_ARTICULATION]);
        float consonant = 0.0f;
        if (c[VOC_ARTICULATION] > 0.0f || c[VOC_CONSONANT_BYPASS] > 0.0f) {
            consonant = biquad_process(&v->consonant_filter, hp);
            v->fast_power += v->fast_step*(hp*hp - v->fast_power);
            v->slow_power += v->slow_step*(hp*hp - v->slow_power);
            v->high_power += v->fast_step*(consonant*consonant - v->high_power);
            if (v->fast_power < 1e-30f) v->fast_power = 0.0f;
            if (v->slow_power < 1e-30f) v->slow_power = 0.0f;
            if (v->high_power < 1e-30f) v->high_power = 0.0f;
            const float gate = clampf_default((v->fast_power-0.00016f)/0.00084f, 0, 1, 0);
            const float high_ratio = v->high_power/(v->fast_power+1e-7f);
            const float high = clampf_default((high_ratio-0.08f)/0.32f, 0, 1, 0);
            const float transient = clampf_default((v->fast_power/(v->slow_power+1e-6f)-1.2f)/4.0f, 0, 1, 0);
            const float upper = clampf_default((ratio-0.20f)/0.42f, 0, 1, 0);
            const float onset = transient*clampf_default((high_ratio-0.03f)/0.23f, 0, 1, 0);
            const float mix = fminf(1.0f,0.70f*high*(0.35f+0.65f*upper)+0.55f*onset);
            const float activity = gate*gate*(3-2*gate)*mix;
            v->articulation = smooth(v->articulation, activity,
                                     activity > v->articulation ? v->fast_step : v->articulation_release);
        } else {
            v->fast_power = v->slow_power = v->high_power = v->articulation = 0.0f;
            v->consonant_filter.z1 = v->consonant_filter.z2 = 0.0f;
        }
        if (noise_mode > 0.0f) {
            /* A continuous gate ignores quiet input and replaces hard switching. */
            const float gate = clampf_default((v->input_power - 0.0001f) / 0.0008f, 0, 1, 0);
            const float hf = clampf_default((ratio - 0.28f) / 0.32f, 0, 1, 0);
            const float directed = v->current_sib * hf*hf*(3-2*hf) * gate*gate*(3-2*gate);
            v->banded_sibilance = smooth(v->banded_sibilance, directed, step);
        }
        float y = 0.0f;
        for (unsigned k = 0; k < bands; ++k) {
            float ck = biquad_process(&v->car[k], carrier);
            if (v->sections == 2) ck = biquad_process(&v->car_second[k], ck);
            if (k >= first_high) {
                const float mix = v->sibilance * 0.6f * c[VOC_NOISE_AMOUNT];
                const float original = ck*(1.0f-mix) + shared_noise*mix;
                float banded = original;
                if (noise_mode > 0.0f) {
                    const float own_noise = biquad_process(&v->noise_band[k-first_high], white);
                    const float noise_activity = blend(v->banded_sibilance,
                        v->articulation*v->current_sib, c[VOC_ARTICULATION]);
                    banded = ck + own_noise * (0.50f*noise_activity*c[VOC_NOISE_AMOUNT]);
                }
                ck = blend(original, banded, noise_mode);
            }
            y += ck * v->env_smooth[k];
        }
        y *= v->current_output * c[VOC_MAKEUP] * energy_gain;
        y = biquad_process(&v->out_hpf, y);
        const float saturated = c[VOC_SOFT_CLIP] == 0.0f ? y :
                                blend(y, softclip(y), c[VOC_SOFT_CLIP]);
        float wet = saturated;
        if (c[VOC_CONSONANT_BYPASS] > 0.0f)
            wet += 0.30f*c[VOC_CONSONANT_BYPASS]*v->articulation * clampf_default(consonant, -1, 1, 0);
        wet *= c[VOC_OUTPUT_TRIM] * v->bank_gain;
        float result = v->current_wet == 0.0f && v->current_dry == 1.0f ?
                       raw : v->current_wet*wet + v->current_dry*raw;
        result = c[VOC_BYPASS] == 1.0f ? raw : blend(result, raw, c[VOC_BYPASS]);
        if (c[VOC_PROTECTION] != 0.0f)
            result = blend(result, clampf_default(result, -1, 1, 0), c[VOC_PROTECTION]);
        out[n] = result;
    }
}

float vocoder_articulation_activity(const Vocoder *v)
{
    if (!v) return 0;
    if (v->current[VOC_ARTICULATION] > 0 || v->current[VOC_CONSONANT_BYPASS] > 0)
        return v->articulation;
    return v->current[VOC_BANDED_NOISE] > 0 ? v->banded_sibilance : v->sibilance;
}
