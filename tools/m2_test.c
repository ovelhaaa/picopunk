#include "vocoder.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FRAMES 32768u
#define CHECK(expression) do { \
    if (!(expression)) { fprintf(stderr, "M2 line %d: %s\n", __LINE__, #expression); return 1; } \
} while (0)

static float modulator[FRAMES], carrier[FRAMES], reference[FRAMES], probe[FRAMES];

static void setup(Vocoder *v, unsigned stage)
{
    static const float contrast[] = {0, 0.75f, -0.6f, 1, 0};
    static const float dynamics[] = {0, 0.5f, -0.5f, 1, 0};
    static const unsigned voicing[] = {0, 1, 2, 1, 0};
    vocoder_set_control(v,VOC_ENGINE,stage % 3);
    vocoder_set_control(v,VOC_VOICING,voicing[stage]);
    vocoder_set_control(v,VOC_RMS,stage % 2);
    vocoder_set_control(v,VOC_ARTICULATION,stage == 1 || stage == 2);
    vocoder_set_control(v,VOC_BANDED_NOISE,stage == 3);
    vocoder_set_control(v,VOC_NOISE_AMOUNT,0.7f);
    vocoder_set_control(v,VOC_CONSONANT_BYPASS,stage == 2 ? 0.45f : 0);
    vocoder_set_control(v,VOC_PREEMPHASIS_SHELF,stage > 0 && stage < 4);
    vocoder_set_control(v,VOC_SPECTRAL_CONTRAST,contrast[stage]);
    vocoder_set_control(v,VOC_ENVELOPE_DYNAMICS,dynamics[stage]);
    vocoder_set_control(v,VOC_ENVELOPE_RESPONSE,stage % 4);
    vocoder_set_control(v,VOC_MAKEUP,stage == 3 ? 8 : 1);
    vocoder_set_control(v,VOC_PROTECTION,1);
    vocoder_set_attack_release(v,3,stage == 3 ? 500 : 120,50);
}

static void fill(void)
{
    for (unsigned i = 0; i < FRAMES; ++i) {
        /* Binary fractions make the fixture exactly reproducible in JS. */
        const unsigned phase = i & 511;
        float m = ((int)(i % 61) - 30) / 64.0f;
        if (i < 4096) m = 0;
        else if (i >= 8192 && i < 16384)
            m = phase < 32 ? ((int)((i*117u)%127) - 63)/128.0f : 0;
        else if (i >= 16384) m = ((int)((i*209u)%251)-125)/256.0f;
        modulator[i] = m;
        carrier[i] = ((int)(i % 181)-90) / 128.0f;
    }
}

static void render(Vocoder *v, float *out, unsigned block)
{
    const unsigned times[] = {0,4096,8192,14000,14108,FRAMES};
    for (unsigned stage = 0; stage < 5; ++stage) {
        setup(v,stage);
        for (unsigned off = times[stage]; off < times[stage+1];) {
            const unsigned left = times[stage+1]-off;
            const unsigned n = left < block ? left : block;
            vocoder_process_block(v,modulator+off,carrier+off,out+off,n);
            off += n;
        }
    }
}

static int reactivation(void)
{
    const VocoderControl controls[] = {VOC_RMS,VOC_BANDED_NOISE,VOC_ENGINE,VOC_ARTICULATION};
    for (unsigned kind = 0; kind < 4; ++kind) {
        Vocoder v;
        const float on = kind == 2 ? 2 : 1, off = kind == 2 ? 1 : 0;
        CHECK(vocoder_init_checked(&v,48000));
        vocoder_set_control(&v,VOC_ENGINE,VOCODER_STATIC);
        vocoder_set_control(&v,controls[kind],on);
        vocoder_reset(&v);
        for (unsigned i = 0; i < FRAMES; ++i) {
            carrier[i] = 0.5f*sinf(6.283185307f*(i%60)/60);
            modulator[i] = kind == 1 || kind == 3 ?
                0.35f*sinf(6.283185307f*(i%8)/8) : carrier[i];
        }
        vocoder_process_block(&v,modulator,carrier,probe,FRAMES);
        if (kind == 0) CHECK(v.square_env[9] > 1e-4f);
        if (kind == 1) CHECK(v.banded_sibilance > 0.1f);
        if (kind == 2) CHECK(fabsf(v.adaptive_gain-1) > 1e-4f);
        if (kind == 3) CHECK(v.articulation > 0.1f);
        memset(modulator,0,sizeof modulator);
        if (kind == 3) {
            Vocoder control = v;
            vocoder_set_control(&v,controls[kind],off);
            for (unsigned i = 0; i < 120; ++i) {
                vocoder_process_block(&v,modulator+i,carrier+i,probe+i,1);
                vocoder_process_block(&control,modulator+i,carrier+i,reference+i,1);
                /* The audible noise mix fades, but the detector tail must
                 * continue tracking as if Articulation had stayed enabled. */
                CHECK(v.articulation > 0.0f);
                CHECK(v.articulation == control.articulation);
            }
        } else {
            vocoder_set_control(&v,controls[kind],off);
            vocoder_process_block(&v,modulator,carrier,probe,120);
        }
        vocoder_set_control(&v,controls[kind],on);
        vocoder_process_block(&v,modulator,carrier,probe+120,120);
        CHECK(isfinite(probe[120]) && fabsf(probe[120]-probe[119]) < 0.08f);
        vocoder_set_control(&v,controls[kind],off);
        for (unsigned i = 0; i < 8; ++i)
            vocoder_process_block(&v,modulator,carrier,probe,FRAMES);
        vocoder_set_control(&v,controls[kind],on);
        vocoder_process_block(&v,modulator,carrier,probe,4800);
        for (unsigned i = 0; i < 4800; ++i) CHECK(fabsf(probe[i]) < 1e-6f);
    }
    return 0;
}

static int consonant_gate(void)
{
    Vocoder v;
    CHECK(vocoder_init_checked(&v,48000));
    memset(carrier,0,sizeof carrier);
    vocoder_set_control(&v,VOC_ARTICULATION,1);
    vocoder_set_control(&v,VOC_NOISE_AMOUNT,0);
    vocoder_set_control(&v,VOC_CONSONANT_BYPASS,1);
    vocoder_reset(&v);
    for (unsigned i = 0; i < FRAMES; ++i)
        modulator[i] = 0.004f*sinf(6.283185307f*(i%8)/8);
    vocoder_process_block(&v,modulator,carrier,probe,FRAMES);
    for (unsigned i = 0; i < FRAMES; ++i) CHECK(probe[i] == 0);
    for (unsigned i = 0; i < FRAMES; ++i) modulator[i] *= 50;
    vocoder_process_block(&v,modulator,carrier,probe,FRAMES);
    CHECK(v.articulation > 0.2f && fabsf(probe[FRAMES-3]) > 0.005f);
    vocoder_set_control(&v,VOC_CONSONANT_BYPASS,0);
    vocoder_reset(&v);
    vocoder_process_block(&v,modulator,carrier,probe,FRAMES);
    for (unsigned i = 0; i < FRAMES; ++i) CHECK(probe[i] == 0);
    return 0;
}

static int release_layout(unsigned rate)
{
    Vocoder v;
    const float scales[] = {0.55f, 1.0f, 1.45f, 2.0f};
    const float endpoints[][2] = {{500.0f, 10.0f}, {10.0f, 500.0f}, {120.0f, 50.0f}};
    CHECK(vocoder_init_checked(&v, rate));
    for (unsigned layout = 0; layout < VOC_VOICING_COUNT; ++layout) {
        vocoder_set_control(&v, VOC_VOICING, layout);
        const unsigned bands = vocoder_layout(&v, (VocoderVoicing)layout)->bands;
        for (unsigned macro = 0; macro < 4; ++macro) {
            vocoder_set_control(&v, VOC_ENVELOPE_RESPONSE, macro);
            const float scale = scales[macro] * (layout == VOC_VINTAGE ? 1.25f : 1.0f);
            for (unsigned pair = 0; pair < sizeof endpoints / sizeof *endpoints; ++pair) {
                const float low = endpoints[pair][0], high = endpoints[pair][1];
                vocoder_set_attack_release(&v, 3.0f, low, high);
                vocoder_reset(&v);
                for (unsigned k = 0; k < bands; ++k) {
                    const double t = (double)k / (bands - 1u);
                    const double ms = (low + (high - low)*t) * scale;
                    const double expected = exp(-1000.0 / (ms * rate));
                    CHECK(fabs(v.release_target[k] - expected) < 2e-7);
                    CHECK(v.rel_coef[k] == v.release_target[k]);
                }
            }
        }
    }

    /* Changing layouts and times together must use the requested bank,
     * rather than the still-active bank during the fade-out. */
    vocoder_set_control(&v, VOC_VOICING, VOC_CLASSIC);
    vocoder_set_control(&v, VOC_ENVELOPE_RESPONSE, 1);
    vocoder_reset(&v);
    vocoder_set_control(&v, VOC_VOICING, VOC_VINTAGE);
    vocoder_set_attack_release(&v, 3.0f, 500.0f, 10.0f);
    CHECK(v.voicing == VOC_CLASSIC);
    const double vintage_high = exp(-1000.0 / (12.5 * rate));
    CHECK(fabs(v.release_target[9] - vintage_high) < 2e-7);
    for (unsigned i = 0; i < 2; ++i)
        vocoder_process_block(&v, modulator, carrier, probe, FRAMES);
    CHECK(v.voicing == VOC_VINTAGE && v.bands == 10u);
    CHECK(fabs(v.rel_coef[9] - vintage_high) < 2e-7);
    vocoder_set_control(&v, VOC_VOICING, VOC_PRECISION);
    CHECK(fabs(v.release_target[19] - exp(-1000.0 / (10.0 * rate))) < 2e-7);
    for (unsigned i = 0; i < 2; ++i)
        vocoder_process_block(&v, modulator, carrier, probe, FRAMES);
    CHECK(v.voicing == VOC_PRECISION && v.bands == 20u);
    CHECK(fabs(v.rel_coef[19] - exp(-1000.0 / (10.0 * rate))) < 2e-7);
    return 0;
}

int main(int argc, char **argv)
{
    const unsigned rates[] = {32000,44100,48000,96000};
    Vocoder v;
    fill();
    if (argc == 2) {
        CHECK(vocoder_init_checked(&v,strtof(argv[1],NULL)));
        render(&v,reference,113);
        CHECK(fwrite(reference,sizeof(float),FRAMES,stdout) == FRAMES);
        return 0;
    }
    for (unsigned r = 0; r < sizeof rates/sizeof *rates; ++r) {
        const unsigned rate = rates[r];
        CHECK(!release_layout(rate));
        CHECK(vocoder_init_checked(&v,rate));
        render(&v,reference,113);
        CHECK(vocoder_init_checked(&v,rate));
        render(&v,probe,1);
        CHECK(!memcmp(reference,probe,sizeof probe));
        for (unsigned i = 0; i < FRAMES; ++i) {
            CHECK(isfinite(probe[i]) && fabsf(probe[i]) <= 1.0f);
            if (i < 4096) CHECK(probe[i] == 0);
        }
        for (unsigned layout = 0; layout < VOC_VOICING_COUNT; ++layout) {
            const VocoderLayout *bank = vocoder_layout(&v,(VocoderVoicing)layout);
            CHECK(bank->bands == (layout == VOC_VINTAGE ? 10u : 20u));
            CHECK(bank->sections == (layout == VOC_PRECISION ? 2u : 1u));
            for (unsigned k = 0; k < bank->bands; ++k)
                CHECK(isfinite(bank->calibrated[k]) && bank->calibrated[k] > 0 &&
                      bank->calibrated[k] < 4 && bank->center[k] < rate/2);
            for (unsigned engine = 0; engine < 3; ++engine) {
                vocoder_set_control(&v,VOC_VOICING,layout);
                vocoder_set_control(&v,VOC_ENGINE,engine);
                vocoder_set_control(&v,VOC_SPECTRAL_CONTRAST,0);
                vocoder_set_control(&v,VOC_ENVELOPE_DYNAMICS,0);
                vocoder_set_control(&v,VOC_CONSONANT_BYPASS,0);
                vocoder_reset(&v);
                CHECK(v.bands == bank->bands && v.sections == bank->sections);
                vocoder_process_block(&v,modulator,carrier,probe,FRAMES);
                vocoder_set_control(&v,VOC_SPECTRAL_CONTRAST,NAN);
                vocoder_set_control(&v,VOC_ENVELOPE_DYNAMICS,0);
                vocoder_reset(&v);
                vocoder_process_block(&v,modulator,carrier,reference,FRAMES);
                CHECK(!memcmp(reference,probe,sizeof probe));
                double energy = 0;
                for (unsigned i = 0; i < FRAMES; ++i) {
                    CHECK(isfinite(probe[i]));
                    energy += probe[i]*probe[i];
                }
                CHECK(energy > 0.001);
            }
        }
    }
    CHECK(!reactivation());
    CHECK(!consonant_gate());
    puts("M2 bank matrix, transitions, neutral controls and detector reactivation passed");
    return 0;
}
