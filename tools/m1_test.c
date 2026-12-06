#include "vocoder.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LENGTH 65536
#define CHECK(condition) do { if (!(condition)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); return 1; \
} } while (0)

static float modulator[LENGTH], carrier[LENGTH], x[LENGTH], y[LENGTH];

static void fixture(unsigned count)
{
    uint32_t seed = 0x12345678;
    for (unsigned i = 0; i < count; ++i) {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        modulator[i] = i < 1024 ? 0.0f :
            ((int)(seed >> 17) - 16384) / 65536.0f + ((int)(i % 211) - 105) / 512.0f;
        carrier[i] = ((int)(i % 337) - 168) / 256.0f;
    }
    modulator[1025] = NAN;
    carrier[3000] = INFINITY;
}

static void automation(Vocoder *v, unsigned offset)
{
    switch (offset) {
    case 0:
        vocoder_set_seed(v, 42);
        break;
    case 4096:
        vocoder_set_control(v, VOC_ENGINE, VOCODER_STATIC);
        vocoder_set_control(v, VOC_RMS, 1);
        vocoder_set_control(v, VOC_BANDED_NOISE, 1);
        vocoder_set_control(v, VOC_SOFT_CLIP, 0);
        vocoder_set_attack_release(v, 12, 100, 60);
        break;
    case 8192:
        vocoder_set_control(v, VOC_ENGINE, VOCODER_ADAPTIVE);
        vocoder_set_control(v, VOC_BODY, 0.35f);
        vocoder_set_control(v, VOC_PRESENCE, -0.25f);
        vocoder_set_control(v, VOC_AIR, 0.20f);
        vocoder_set_control(v, VOC_MAKEUP, 2);
        vocoder_set_control(v, VOC_MOD_GAIN, 0.7f);
        vocoder_set_control(v, VOC_CARRIER_GAIN, 1.2f);
        vocoder_set_output_gain(v, 1.5f);
        vocoder_set_control(v, VOC_OUTPUT_TRIM, 0.75f);
        vocoder_set_preemphasis(v, 0.2f);
        vocoder_set_sibilance(v, 0.6f);
        vocoder_set_wet_dry(v, 0.8f, 0.1f);
        break;
    case 12288:
        vocoder_set_control(v, VOC_BYPASS, 1);
        break;
    }
}

static void automated(Vocoder *v, float *out, unsigned block)
{
    for (unsigned phase = 0; phase < 4; ++phase) {
        const unsigned start = phase * 4096;
        automation(v, start);
        for (unsigned i = start; i < start+4096;) {
            const unsigned count = start+4096-i < block ? start+4096-i : block;
            vocoder_process_block(v, modulator+i, carrier+i, out+i, count);
            i += count;
        }
    }
}

static double rms(const float *data, unsigned from, unsigned to)
{
    double power = 0;
    for (unsigned i = from; i < to; ++i) power += (double)data[i] * data[i];
    return sqrt(power / (to-from));
}

static int dynamics(unsigned rate)
{
    Vocoder v;
    double levels[3];
    for (unsigned i = 0; i < LENGTH; ++i) {
        const double t = (double)i / rate;
        const float pulse = i >= 2048 && i < 20000 ? 1.0f : 0.0f;
        modulator[i] = pulse * 0.5 * sin(6.283185307179586 * 800 * t);
        carrier[i] = 0.6 * sin(6.283185307179586 * 800 * t);
    }
    for (unsigned engine = 0; engine < 3; ++engine) {
        CHECK(vocoder_init_checked(&v, rate));
        vocoder_set_control(&v, VOC_ENGINE, engine);
        vocoder_set_sibilance(&v, 0);
        vocoder_reset(&v);
        vocoder_process_block(&v, modulator, carrier, x, 20000);
        CHECK(v.env[9] > 0.05f);
        const float attack = v.env[9];
        vocoder_process_block(&v, modulator+20000, carrier+20000, x+20000, LENGTH-20000);
        CHECK(v.env[9] < attack*0.05);
        CHECK(rms(x,0,2048) == 0);
        levels[engine] = rms(x,8000,19000);
    }
    CHECK(levels[1] > 8*levels[0] && levels[1] < 32*levels[0]);
    CHECK(levels[2] > 0.7*levels[1] && levels[2] < 1.3*levels[1]);

    CHECK(vocoder_init_checked(&v, rate));
    vocoder_set_control(&v, VOC_ENGINE, VOCODER_STATIC);
    vocoder_set_control(&v, VOC_MAKEUP, 8);
    vocoder_reset(&v);
    vocoder_process_block(&v, modulator, carrier, x, LENGTH);
    vocoder_set_control(&v, VOC_OUTPUT_TRIM, 0.5f);
    vocoder_reset(&v);
    vocoder_process_block(&v, modulator, carrier, y, LENGTH);
    for (unsigned i = 0; i < LENGTH; ++i) CHECK(y[i] == 0.5f*x[i]);

    CHECK(vocoder_init_checked(&v, rate));
    vocoder_set_control(&v, VOC_ENGINE, VOCODER_STATIC);
    vocoder_set_control(&v, VOC_BANDED_NOISE, 1);
    vocoder_reset(&v);
    memset(carrier, 0, sizeof(carrier));
    for (unsigned i = 0; i < LENGTH; ++i)
        modulator[i] = 0.001 * sin(6.283185307179586 * 6800 * i / rate);
    vocoder_process_block(&v, modulator, carrier, x, LENGTH);
    CHECK(rms(x,0,LENGTH) == 0);
    for (unsigned i = 0; i < LENGTH; ++i) modulator[i] *= 350;
    vocoder_process_block(&v, modulator, carrier, x, LENGTH);
    CHECK(rms(x,LENGTH/2,LENGTH) > 0.001);
    vocoder_set_control(&v,VOC_BANDED_NOISE,0);
    vocoder_process_block(&v,modulator,carrier,x,LENGTH);
    for (unsigned i = 0; i < LENGTH; ++i) modulator[i] /= 350;
    vocoder_set_control(&v,VOC_BANDED_NOISE,1);
    vocoder_process_block(&v,modulator,carrier,x,LENGTH);
    CHECK(v.input_power < 0.0001f && v.banded_sibilance == 0);
    return 0;
}

static int envelope_transitions(void)
{
    Vocoder v;
    CHECK(vocoder_init_checked(&v, 96000));
    const float start = v.rel_coef[0];
    vocoder_set_attack_release(&v, 3, 500, 50);
    const float target = v.release_target[0];
    memset(modulator, 0, sizeof(modulator));
    memset(carrier, 0, sizeof(carrier));
    vocoder_process_block(&v, modulator, carrier, x, 1);
    CHECK(v.rel_coef[0] < target);
    vocoder_process_block(&v, modulator, carrier, x, 719);
    vocoder_set_attack_release(&v, 3, 500, 50);
    vocoder_process_block(&v, modulator, carrier, x, 720);
    const double expected = target + ((double)start - target) * exp(-1.0);
    CHECK(fabs(v.rel_coef[0] - expected) <= 1.0e-7);
    vocoder_process_block(&v, modulator, carrier, x, 24000);
    CHECK(v.rel_coef[0] == target && v.envelope_remaining == 0.0f);

    CHECK(vocoder_init_checked(&v, 48000));
    vocoder_set_control(&v, VOC_ENGINE, VOCODER_STATIC);
    vocoder_set_control(&v, VOC_RMS, 1);
    vocoder_set_attack_release(&v, 3, 500, 500);
    vocoder_reset(&v);
    for (unsigned i = 0; i < 48000; ++i) {
        carrier[i] = 0.6f * sinf(6.283185307f * (i % 60) / 60.0f);
        modulator[i] = carrier[i];
    }
    vocoder_process_block(&v, modulator, carrier, x, 48000);
    CHECK(v.square_env[9] > 0.001f);
    vocoder_set_control(&v, VOC_RMS, 0);
    memset(modulator, 0, sizeof(modulator));
    vocoder_process_block(&v, modulator, carrier, x, 24000);
    CHECK(v.current[VOC_RMS] == 0 && v.square_env[9] == 0);
    for (unsigned i = 0; i < 10; ++i)
        vocoder_process_block(&v, modulator, carrier, x, 48000);
    vocoder_set_control(&v, VOC_RMS, 1);
    vocoder_process_block(&v, modulator, carrier, x, 4800);
    CHECK(rms(x, 0, 4800) < 1e-6);
    return 0;
}

int main(int argc, char **argv)
{
    const unsigned rates[] = {32000,44100,48000,96000};
    Vocoder v;
    if (argc == 2) {
        CHECK(vocoder_init_checked(&v, strtof(argv[1],NULL)));
        fixture(16384);
        automated(&v,x,113);
        CHECK(fwrite(x,sizeof(float),16384,stdout) == 16384);
        return 0;
    }
    CHECK(!envelope_transitions());
    CHECK(!vocoder_init_checked(&v, NAN));
    CHECK(!vocoder_init_checked(&v, INFINITY));
    CHECK(!vocoder_init_checked(&v, 16000));
    CHECK(!vocoder_init_checked(&v, 192000));
    for (unsigned r = 0; r < sizeof(rates)/sizeof(*rates); ++r) {
        const unsigned rate = rates[r];
        CHECK(!dynamics(rate));
        fixture(LENGTH);
        CHECK(vocoder_init_checked(&v, rate));
        automated(&v,x,113);
        CHECK(vocoder_init_checked(&v, rate));
        automated(&v,y,1);
        CHECK(!memcmp(x,y,16384*sizeof(float)));
        for (unsigned i = 0; i < 16384; ++i) CHECK(isfinite(x[i]));
        for (unsigned i = 1; i < 12288; ++i) CHECK(fabsf(x[i]-x[i-1]) < 0.5f);
        vocoder_reset(&v);
        vocoder_process_block(&v,modulator,carrier,x,LENGTH);
        for (unsigned i = 0; i < LENGTH; ++i)
            CHECK(x[i] == (isfinite(modulator[i]) ? modulator[i] : 0));
        vocoder_reset(&v);
        vocoder_process_block(&v,modulator,carrier,y,LENGTH);
        CHECK(memcmp(x,y,sizeof(x)) == 0);

        CHECK(vocoder_init_checked(&v, rate));
        vocoder_set_control(&v,VOC_ENGINE,2);
        vocoder_set_control(&v,VOC_RMS,1);
        vocoder_set_control(&v,VOC_BANDED_NOISE,1);
        vocoder_set_control(&v,VOC_CARRIER_GAIN,100);
        vocoder_set_control(&v,VOC_MOD_GAIN,100);
        vocoder_set_control(&v,VOC_MAKEUP,100);
        vocoder_set_control(&v,VOC_BODY,NAN);
        vocoder_set_control(&v,VOC_AIR,INFINITY);
        vocoder_set_wet_dry(&v,0,1);
        vocoder_reset(&v);
        vocoder_process_block(&v,modulator,carrier,x,LENGTH);
        for (unsigned i = 0; i < LENGTH; ++i)
            CHECK(x[i] == (isfinite(modulator[i]) ? modulator[i] : 0));
        vocoder_set_wet_dry(&v,1,0);
        vocoder_reset(&v);
        vocoder_process_block(&v,modulator,carrier,x,LENGTH);
        vocoder_reset(&v);
        vocoder_process_block(&v,modulator,carrier,y,LENGTH);
        CHECK(!memcmp(x,y,sizeof(x)));
        vocoder_reset(&v);
        v.ana[0].z1 = NAN;
        v.car[0].z2 = INFINITY;
        memset(modulator,0,sizeof(modulator));
        modulator[0] = 1;
        double phase = 0;
        for (unsigned i = 1; i < LENGTH; ++i) {
            const double f = 80 * pow(120, (double)i/LENGTH);
            phase += 6.283185307179586*f/rate;
            carrier[i] = 0.6*sin(phase);
        }
        vocoder_process_block(&v,modulator,carrier,x,LENGTH);
        for (unsigned n = 0; n < 20; ++n) {
            modulator[0] = 0;
            vocoder_process_block(&v,carrier,carrier,x,LENGTH);
            for (unsigned i = 0; i < LENGTH; ++i) CHECK(isfinite(x[i]));
        }
    }
    puts("M1 DSP checks passed at 32/44.1/48/96 kHz");
    return 0;
}
