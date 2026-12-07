#include "carrier_synth.h"

#include <math.h>
#include <string.h>

enum { MIN_RATE = 32000, REFERENCE_RATE = 48000, MAX_RATE = 96000 };
static const unsigned unison_limits[] = {8, 6, 4};

const CarrierRange carrier_ranges[CARRIER_PARAMETERS] = {
    {0,4,true}, {0,1,false}, {-3,3,true}, {-12,12,true}, {-100,100,false}, {.05f,.95f,false},
    {0,4,true}, {0,1,false}, {-3,3,true}, {-12,12,true}, {-100,100,false}, {.05f,.95f,false},
    {1,2000,false}, {1,3000,false}, {0,1,false}, {1,5000,false}, {0,1,false}, {0,24,false},
    {0,60,false}, {0,1,false}, {0,1,false}, {1,8,true}, {0,2,true}, {0,2,true},
    {0,1,false}, {0,1,false}, {0,2,true}
};

CarrierCapabilities carrier_synth_capabilities(void)
{
    CarrierCapabilities capabilities = {
        MIN_RATE, REFERENCE_RATE, MAX_RATE, CARRIER_VOICES * CARRIER_OSCILLATORS,
        {unison_limits[0], unison_limits[1], unison_limits[2]}, {2,3,4}
    };
    return capabilities;
}

static float clamp(float x, float low, float high)
{
    return x < low ? low : x > high ? high : x;
}

bool carrier_synth_validate(int parameter, float value)
{
    if (parameter < 0 || parameter >= CARRIER_PARAMETERS || !isfinite(value)) return false;
    CarrierRange range = carrier_ranges[parameter];
    return value >= range.low && value <= range.high &&
           (!range.integer || value == truncf(value)) &&
           (parameter != CARRIER_POLYPHONY || value <= 2 || value == 4 || value == 6 || value == 8);
}

static float approach(float current, float target, float step)
{
    float difference = target - current;
    float next = current + step * difference;
    return next == current || fabsf(difference) < 1e-6f ? target : next;
}

static uint32_t random_bits(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return *state = x;
}

static float white(CarrierSynth *s)
{
    return (float)(random_bits(&s->random) >> 8) * (1.0f / 8388608.0f) - 1.0f;
}

static float octave_ratio(float octaves)
{
    /* Split out the exact power of two and approximate exp(log(2)*x) on [-.5,.5]. */
    int whole = (int)floorf(octaves + .5f);
    float x = octaves - (float)whole;
    float ratio = 1 + x * (.69314718f + x * (.24022651f + x * (.055504109f +
        x * (.0096181291f + x * (.0013333558f + x * (.00015403530f + x * .000015252734f))))));
    return ldexpf(ratio, whole);
}

static void pitch(const CarrierSynth *s, CarrierVoice *v)
{
    float detune = s->parameter[CARRIER_DETUNE] * .01f;
    float bend = s->bend[v->note.channel] * s->parameter[CARRIER_BEND_RANGE];
    for (unsigned i = 0; i < CARRIER_OSCILLATORS; ++i) {
        unsigned p = (i == 1 || i == 3) ? CARRIER_WAVE_2 : CARRIER_WAVE_1;
        static const float spread[] = {-.5f, .5f, -1.37f, 1.61f};
        float semitones = (float)v->note.note - 69 + bend + spread[i] * detune +
            12 * s->parameter[p+2] + s->parameter[p+3] + .01f * s->parameter[p+4];
        v->target[i] = fminf(.5f, (440.0f / s->rate) * octave_ratio(semitones / 12));
    }
}

static void release_voice(CarrierVoice *v)
{
    if (v->stage == CARRIER_RELEASING || v->stage == CARRIER_IDLE) return;
    v->stage = CARRIER_RELEASING;
    v->progress = 0;
    v->release_start = v->envelope;
}

static void fade_voice(const CarrierSynth *s, CarrierVoice *v)
{
    if (!v->fade && v->stage != CARRIER_IDLE) v->fade = s->fade_frames;
}

static void update_envelope(CarrierSynth *s)
{
    /* Fixed-point phase preserves long stage times and handles time automation without jumps. */
    double units_per_ms = (double)UINT64_MAX * 1000 / s->rate;
    s->envelope_increment[CARRIER_ATTACKING] = (uint64_t)(units_per_ms / s->parameter[CARRIER_ATTACK] + .5);
    s->envelope_increment[CARRIER_DECAYING] = (uint64_t)(units_per_ms / s->parameter[CARRIER_DECAY] + .5);
    s->envelope_increment[CARRIER_RELEASING] = (uint64_t)(units_per_ms / s->parameter[CARRIER_RELEASE] + .5);
}

static void update_patch(CarrierSynth *s)
{
    unsigned limit = (unsigned)s->parameter[CARRIER_POLYPHONY];
    unsigned unison = (unsigned)s->parameter[CARRIER_UNISON];
    s->active_limit = limit < unison_limits[unison] ? limit : unison_limits[unison];
    for (unsigned i = 0; i < CARRIER_VOICES; ++i) {
        CarrierVoice *v = &s->voice[i];
        if (i >= s->active_limit) {
            v->pending = (CarrierNote){0};
            fade_voice(s, v);
        }
        if (v->stage != CARRIER_IDLE) pitch(s, v);
    }
}

void carrier_synth_seed(CarrierSynth *s, uint32_t seed)
{
    s->seed = s->random = seed ? seed : UINT32_C(0x12345678);
}

void carrier_synth_reset(CarrierSynth *s)
{
    memset(s->voice, 0, sizeof s->voice);
    memset(s->pedal, 0, sizeof s->pedal);
    memset(s->bend, 0, sizeof s->bend);
    memset(s->wave_mix, 0, sizeof s->wave_mix);
    memcpy(s->smooth, s->parameter, sizeof s->smooth);
    s->wave_mix[0][(unsigned)s->parameter[CARRIER_WAVE_1]] = 1;
    s->wave_mix[1][(unsigned)s->parameter[CARRIER_WAVE_2]] = 1;
    unsigned unison = (unsigned)s->parameter[CARRIER_UNISON];
    s->extra[0] = unison != CARRIER_DUAL ? .42f : 0;
    s->extra[1] = unison == CARRIER_SUPERSAW ? .42f : 0;
    s->extra_saw = unison == CARRIER_SUPERSAW ? 1 : 0;
    s->lowpass = s->dc_input = s->dc_output = s->noise_lowpass = 0;
    s->compensation = 1;
    s->frame = s->age = 0;
    s->random = s->seed;
    update_envelope(s);
    update_patch(s);
}

bool carrier_synth_set_rate(CarrierSynth *s, float rate)
{
    if (!isfinite(rate) || rate < MIN_RATE || rate > MAX_RATE) return false;
    s->rate = rate;
    s->smoothing = (float)(1 - exp(-1.0 / (.008 * rate)));
    s->gain_smoothing = (float)(1 - exp(-1.0 / (.08 * rate)));
    s->dc_coefficient = (float)exp(-6.283185307179586 * 5 / rate);
    s->noise_coefficient = (float)(1 - exp(-6.283185307179586 * 1800 / rate));
    s->fade_frames = (unsigned)(.003f * rate + .5f);
    const uint64_t frame = s->frame;
    carrier_synth_reset(s);
    s->frame = frame;
    return true;
}

bool carrier_synth_init(CarrierSynth *s, float rate)
{
    memset(s, 0, sizeof *s);
    memcpy(s->parameter, carrier_preset(0)->value, sizeof s->parameter);
    carrier_synth_seed(s, 0);
    return carrier_synth_set_rate(s, rate);
}

bool carrier_synth_set(CarrierSynth *s, int parameter, float value)
{
    if (!carrier_synth_validate(parameter, value)) return false;
    s->parameter[parameter] = value;
    if (parameter == CARRIER_ATTACK || parameter == CARRIER_DECAY || parameter == CARRIER_RELEASE)
        update_envelope(s);
    if (parameter == CARRIER_POLYPHONY || parameter == CARRIER_UNISON ||
        parameter == CARRIER_BEND_RANGE || parameter == CARRIER_DETUNE ||
        (parameter >= CARRIER_OCTAVE_1 && parameter <= CARRIER_FINE_1) ||
        (parameter >= CARRIER_OCTAVE_2 && parameter <= CARRIER_FINE_2))
        update_patch(s);
    return true;
}

bool carrier_synth_preset(CarrierSynth *s, size_t index)
{
    const CarrierPreset *p = carrier_preset(index);
    if (!p) return false;
    memcpy(s->parameter, p->value, sizeof s->parameter);
    update_envelope(s);
    update_patch(s);
    return true;
}

static void start_note(CarrierSynth *s, CarrierVoice *v, CarrierNote note)
{
    *v = (CarrierVoice){.note=note, .stage=CARRIER_ATTACKING};
    pitch(s, v);
    for (unsigned i = 0; i < CARRIER_OSCILLATORS; ++i) {
        v->step[i] = v->target[i];
        switch ((int)s->parameter[CARRIER_PHASE]) {
        case CARRIER_SPREAD: {
            /* Hash the allocation order independently of the noise sequence. */
            uint32_t hash = s->seed + (uint32_t)note.age * UINT32_C(0x9e3779b9) + (i << 24);
            hash ^= hash >> 16;
            hash *= UINT32_C(0x7feb352d);
            hash ^= hash >> 15;
            v->phase[i] = (float)(hash >> 8) * (1.0f / 16777216.0f);
            break;
        }
        case CARRIER_FREE_PHASE:
            v->phase[i] = (float)fmod((double)s->frame * v->step[i], 1.0);
            break;
        default: break;
        }
    }
}

static int priority(const CarrierVoice *v)
{
    if (v->stage == CARRIER_IDLE && !v->fade) return 0;
    if (v->stage == CARRIER_RELEASING && !v->pending.owner) return 1;
    return 2;
}

static float voice_amplitude(const CarrierSynth *s, const CarrierVoice *v)
{
    float amplitude = v->envelope * (1 - s->smooth[CARRIER_VELOCITY] *
        (1 - v->note.velocity * (1.0f / 127)));
    if (v->fade) amplitude *= (float)(v->fade - 1) / (float)s->fade_frames;
    return amplitude;
}

static bool prefer(const CarrierSynth *s, const CarrierVoice *a, const CarrierVoice *b)
{
    int pa = priority(a), pb = priority(b);
    if (pa != pb) return pa < pb;
    if (pa == 1) {
        float aa = voice_amplitude(s, a), ab = voice_amplitude(s, b);
        if (aa != ab) return aa < ab;
    }
    uint64_t age_a = a->pending.owner ? a->pending.age : a->note.age;
    uint64_t age_b = b->pending.owner ? b->pending.age : b->note.age;
    return age_a < age_b;
}

static bool owns(CarrierNote note, unsigned channel, uint32_t owner)
{
    return note.owner == owner && note.channel == channel;
}

void carrier_synth_on(CarrierSynth *s, unsigned channel, unsigned note, unsigned velocity, uint32_t owner)
{
    if (channel >= CARRIER_CHANNELS || note > 127 || velocity > 127 || !owner) return;
    if (!velocity) {
        carrier_synth_off(s, channel, owner);
        return;
    }
    CarrierVoice *candidate = &s->voice[0];
    for (unsigned i = 0; i < s->active_limit; ++i) {
        CarrierVoice *v = &s->voice[i];
        if (owns(v->pending, channel, owner) ||
            (!v->fade && owns(v->note, channel, owner))) {
            candidate = v;
            break;
        }
        if (prefer(s, v, candidate)) candidate = v;
    }
    CarrierNote next = {++s->age, owner, (uint8_t)channel, (uint8_t)note, (uint8_t)velocity, true};
    if (candidate->stage == CARRIER_IDLE && !candidate->fade) start_note(s, candidate, next);
    else {
        fade_voice(s, candidate);
        candidate->pending = next;
    }
}

void carrier_synth_off(CarrierSynth *s, unsigned channel, uint32_t owner)
{
    if (channel >= CARRIER_CHANNELS || !owner) return;
    for (unsigned i = 0; i < CARRIER_VOICES; ++i) {
        CarrierVoice *v = &s->voice[i];
        if (owns(v->pending, channel, owner)) {
            v->pending.gate = false;
            if (!s->pedal[channel]) v->pending = (CarrierNote){0};
        }
        if (owns(v->note, channel, owner)) {
            v->note.gate = false;
            if (!s->pedal[channel]) release_voice(v);
        }
    }
}

void carrier_synth_pedal(CarrierSynth *s, unsigned channel, bool down)
{
    if (channel >= CARRIER_CHANNELS) return;
    s->pedal[channel] = down;
    if (down) return;
    for (unsigned i = 0; i < CARRIER_VOICES; ++i) {
        CarrierVoice *v = &s->voice[i];
        if (v->pending.channel == channel && !v->pending.gate) v->pending = (CarrierNote){0};
        if (v->note.channel == channel && !v->note.gate) release_voice(v);
    }
}

static bool matches(unsigned channel, CarrierNote note)
{
    return note.owner && (channel == CARRIER_CHANNELS || channel == note.channel);
}

void carrier_synth_notes_off(CarrierSynth *s, unsigned channel)
{
    for (unsigned i = 0; i < CARRIER_VOICES; ++i) {
        CarrierVoice *v = &s->voice[i];
        if (matches(channel, v->pending)) {
            v->pending.gate = false;
            if (!s->pedal[v->pending.channel]) v->pending = (CarrierNote){0};
        }
        if (matches(channel, v->note)) {
            v->note.gate = false;
            if (!s->pedal[v->note.channel]) release_voice(v);
        }
    }
}

void carrier_synth_sound_off(CarrierSynth *s, unsigned channel)
{
    if (channel > CARRIER_CHANNELS) return;
    bool active = false;
    for (unsigned i = 0; i < CARRIER_VOICES; ++i) {
        CarrierVoice *v = &s->voice[i];
        if (matches(channel, v->pending)) v->pending = (CarrierNote){0};
        if (matches(channel, v->note)) {
            if (v->pending.owner) start_note(s, v, v->pending);
            else *v = (CarrierVoice){0};
        }
        active |= v->stage != CARRIER_IDLE;
    }
    if (channel == CARRIER_CHANNELS) {
        memset(s->pedal, 0, sizeof s->pedal);
        memset(s->bend, 0, sizeof s->bend);
    } else {
        s->pedal[channel] = false;
        s->bend[channel] = 0;
    }
    if (!active) {
        s->lowpass = s->dc_input = s->dc_output = s->noise_lowpass = 0;
        s->compensation = 1;
    }
}

void carrier_synth_bend(CarrierSynth *s, unsigned channel, float amount)
{
    if (channel >= CARRIER_CHANNELS || !isfinite(amount)) return;
    s->bend[channel] = clamp(amount, -1, 1);
    for (unsigned i = 0; i < CARRIER_VOICES; ++i)
        if (s->voice[i].note.owner && s->voice[i].note.channel == channel)
            pitch(s, &s->voice[i]);
}

static float wrap(float phase)
{
    return phase >= 1 ? phase - 1 : phase;
}

static float blep(float phase, float step)
{
    if (phase < step) {
        float t = 1 - phase / step;
        return -t * t;
    }
    if (phase > 1 - step) {
        float t = 1 + (phase - 1) / step;
        return t * t;
    }
    return 0;
}

static float blamp(float phase, float step)
{
    float distance = fminf(phase, 1 - phase);
    if (distance >= step) return 0;
    float t = 1 - distance / step;
    return (step / 3) * t * t * t;
}

static float waveform(CarrierSynth *s, unsigned wave, float phase, float step, float width)
{
    switch (wave) {
    case CARRIER_SAW: return 2 * phase - 1 - blep(phase, step);
    case CARRIER_PULSE: {
        float pulse = 2 * ((phase < width ? 1.0f : 0.0f) - width) + blep(phase, step) -
            blep(wrap(phase + (1 - width)), step);
        return pulse / (2 * fmaxf(width, 1 - width));
    }
    case CARRIER_TRIANGLE:
        return 1 - 4 * fabsf(phase - .5f) +
            4 * (blamp(phase, step) - blamp(wrap(phase + .5f), step));
    case CARRIER_SINE: {
        /* Fold to a quarter cycle, then use an odd polynomial on [-pi/2, pi/2]. */
        float x = phase > .75f ? phase - 1 : phase > .25f ? .5f - phase : phase;
        x *= 6.2831853f;
        float q = x * x;
        return x * (1 + q * (-.16666667f + q * (.008333331f + q * (-.000198409f + q * .0000027526f))));
    }
    default: return white(s);
    }
}

static float oscillator(CarrierSynth *s, CarrierVoice *v, unsigned index, float gain)
{
    float phase = v->phase[index];
    float step = v->step[index] = approach(v->step[index], v->target[index], s->smoothing);
    v->phase[index] = wrap(phase + step);
    if (gain == 0) return 0;
    float nyquist = clamp((.49f - step) * (1.0f / .07f), 0, 1);
    unsigned layer = index % 2;
    if (index == 3) return gain * nyquist * waveform(s, CARRIER_SAW, phase, step, .5f);
    float fixed_saw = index == 2 ? s->extra_saw : 0;
    if (fixed_saw == 1) return gain * nyquist * waveform(s, CARRIER_SAW, phase, step, .5f);
    unsigned parameter = layer ? CARRIER_WAVE_2 : CARRIER_WAVE_1;
    unsigned selected = (unsigned)s->parameter[parameter];
    float width = s->smooth[parameter+5];
    float sample = 0;
    if (s->wave_mix[layer][selected] == 1) {
        sample = (selected == CARRIER_NOISE ? 1 : nyquist) * waveform(s, selected, phase, step, width);
    } else {
        for (unsigned w = 0; w < CARRIER_WAVES; ++w)
            if (s->wave_mix[layer][w] > 0)
                sample += s->wave_mix[layer][w] * (w == CARRIER_NOISE ? 1 : nyquist) *
                    waveform(s, w, phase, step, width);
    }
    if (fixed_saw > 0) sample += fixed_saw * (nyquist * waveform(s, CARRIER_SAW, phase, step, .5f) - sample);
    return gain * sample;
}

static void envelope(CarrierVoice *v, float sustain, const uint64_t *increment)
{
    if (v->stage == CARRIER_HELD) {
        v->envelope = sustain;
        return;
    }
    uint64_t next = v->progress + increment[v->stage];
    bool complete = next < v->progress;
    v->progress = next;
    float progress = complete ? 1 : (float)(next >> 40) * (1.0f / 16777216.0f);
    switch (v->stage) {
    case CARRIER_ATTACKING: v->envelope = progress; break;
    case CARRIER_DECAYING: v->envelope = 1 + (sustain - 1) * progress; break;
    case CARRIER_RELEASING: v->envelope = v->release_start * (1 - progress); break;
    default: break;
    }
    if (complete) {
        v->progress = 0;
        v->stage = v->stage == CARRIER_RELEASING ? CARRIER_IDLE : v->stage + 1;
    }
}

void carrier_synth_process(CarrierSynth *s, float *out, size_t length)
{
    static const unsigned smoothed[] = {CARRIER_LEVEL_1, CARRIER_LEVEL_2, CARRIER_WIDTH_1, CARRIER_WIDTH_2,
        CARRIER_SUSTAIN, CARRIER_BRIGHTNESS, CARRIER_NOISE_MIX, CARRIER_VELOCITY, CARRIER_GAIN, CARRIER_NOISE_TONE};
    unsigned unison = (unsigned)s->parameter[CARRIER_UNISON];
    unsigned gain_mode = (unsigned)s->parameter[CARRIER_GAIN_MODE];
    for (size_t i = 0; i < length; ++i, ++s->frame) {
        for (unsigned j = 0; j < sizeof smoothed / sizeof smoothed[0]; ++j) {
            unsigned k = smoothed[j];
            s->smooth[k] = approach(s->smooth[k], s->parameter[k], s->smoothing);
        }
        for (unsigned j = 0; j < 2; ++j) {
            unsigned target = (unsigned)s->parameter[j ? CARRIER_WAVE_2 : CARRIER_WAVE_1];
            if (s->wave_mix[j][target] < 1) {
                float next = approach(s->wave_mix[j][target], 1, s->smoothing);
                for (unsigned w = 0; w < CARRIER_WAVES; ++w)
                    s->wave_mix[j][w] = w == target ? next :
                        next == 1 ? 0 : approach(s->wave_mix[j][w], 0, s->smoothing);
            }
        }
        s->extra[0] = approach(s->extra[0], unison != CARRIER_DUAL ? .42f : 0, s->smoothing);
        s->extra[1] = approach(s->extra[1], unison == CARRIER_SUPERSAW ? .42f : 0, s->smoothing);
        s->extra_saw = approach(s->extra_saw, unison == CARRIER_SUPERSAW ? 1 : 0, s->smoothing);
        float gains[] = {s->smooth[CARRIER_LEVEL_1], s->smooth[CARRIER_LEVEL_2],
            s->smooth[CARRIER_LEVEL_1] * s->extra[0], s->smooth[CARRIER_LEVEL_1] * s->extra[1]};
        float norm = fmaxf(1, gains[0] + gains[1] + gains[2] + gains[3]);
        float mixed = 0, presence = 0, energy = 0;
        for (unsigned k = 0; k < CARRIER_VOICES; ++k) {
            CarrierVoice *v = &s->voice[k];
            if (v->stage == CARRIER_IDLE && !v->fade) continue;
            if (v->stage != CARRIER_IDLE) {
                envelope(v, s->smooth[CARRIER_SUSTAIN], s->envelope_increment);
                float amplitude = voice_amplitude(s, v);
                float sum = 0;
                for (unsigned osc = 0; osc < CARRIER_OSCILLATORS; ++osc)
                    sum += oscillator(s, v, osc, gains[osc]);
                mixed += sum * amplitude;
                presence += 1;
                energy += amplitude * amplitude;
            }
            /* Keep the steal reservation even if the old release is silent. */
            if (v->fade ? --v->fade == 0 : v->stage == CARRIER_IDLE) {
                if (v->pending.owner) start_note(s, v, v->pending);
                else *v = (CarrierVoice){0};
            }
        }
        float noise_mix = s->smooth[CARRIER_NOISE_MIX];
        mixed *= (1 - noise_mix) / norm;
        if (noise_mix > 0 && energy > 0) {
            float noise = white(s);
            s->noise_lowpass += s->noise_coefficient * (noise - s->noise_lowpass);
            float tone = s->smooth[CARRIER_NOISE_TONE];
            mixed += noise_mix * sqrtf(energy) * (s->noise_lowpass + tone * (noise - s->noise_lowpass));
        } else s->noise_lowpass = 0;
        float compensation = 1;
        if (gain_mode) {
            float density = gain_mode == 1 ? presence : energy;
            compensation += .5f * (1 - clamp((density - 1) / 7, 0, 1));
        }
        s->compensation = approach(s->compensation, compensation, s->gain_smoothing);
        mixed *= .11f * s->smooth[CARRIER_GAIN] * s->compensation;
        float brightness = s->smooth[CARRIER_BRIGHTNESS];
        /* One shared low-pass, blended out at full brightness. */
        float cutoff = 400 + 9000 * brightness * brightness;
        float normalized = 6.2831853f * cutoff / s->rate;
        s->lowpass += (normalized / (1 + normalized)) * (mixed - s->lowpass);
        float y = s->lowpass + brightness * brightness * (mixed - s->lowpass);
        s->dc_output = y - s->dc_input + s->dc_coefficient * s->dc_output;
        s->dc_input = y;
        if (fabsf(s->dc_output) < 1e-20f) s->dc_output = 0;
        if (fabsf(s->lowpass) < 1e-20f) s->lowpass = 0;
        out[i] = s->dc_output;
    }
}

CarrierTelemetry carrier_synth_telemetry(const CarrierSynth *s)
{
    CarrierTelemetry info = {.voice_limit=s->active_limit};
    unsigned osc = (s->smooth[CARRIER_LEVEL_1] > 0) + (s->smooth[CARRIER_LEVEL_2] > 0) +
        (s->extra[0] > 0 && s->smooth[CARRIER_LEVEL_1] > 0) +
        (s->extra[1] > 0 && s->smooth[CARRIER_LEVEL_1] > 0);
    for (unsigned i = 0; i < CARRIER_VOICES; ++i) {
        const CarrierVoice *v = &s->voice[i];
        if (v->stage != CARRIER_IDLE) {
            ++info.active_voices;
            info.active_oscillators += osc;
            info.envelope = fmaxf(info.envelope, v->envelope);
        }
        if (v->pending.owner) ++info.pending_notes;
    }
    return info;
}
