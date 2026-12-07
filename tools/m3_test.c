#include "carrier_performance.h"
#include "vocoder.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

enum { FRAMES = 24576 };
static float isolated[FRAMES], reference[FRAMES], blocks[FRAMES], modulator[FRAMES];
static const CarrierEvent sequence[] = {
    {507,CARRIER_BEND,0,0,.71f}, {0,CARRIER_PRESET,0,7,0},
    {0,CARRIER_NOTE_ON,0,48,91}, {0,CARRIER_NOTE_ON,1,52,110},
    {19,CARRIER_NOTE_ON,0,55,78}, {93,CARRIER_PEDAL,0,0,1},
    {179,CARRIER_NOTE_OFF,0,48,0}, {1841,CARRIER_PRESET,0,11,0},
    {1842,CARRIER_NOTE_ON,0,48,119}, {3012,CARRIER_PARAMETER,0,CARRIER_WIDTH_2,.17f},
    {6001,CARRIER_PARAMETER,0,CARRIER_BRIGHTNESS,.5f}, {6010,CARRIER_PARAMETER,0,CARRIER_UNISON,2},
    {6011,CARRIER_NOTE_ON,0,57,97}, {6012,CARRIER_NOTE_ON,0,64,99},
    {6013,CARRIER_NOTE_ON,0,69,100}, {7181,CARRIER_NOTE_OFF,1,52,0},
    {8121,CARRIER_PEDAL,0,0,0}, {10001,CARRIER_MODE,0,0,CARRIER_CHORD_MEMORY},
    {10001,CARRIER_INTERVAL,0,1,4}, {10001,CARRIER_INTERVAL,0,2,7},
    {10050,CARRIER_NOTE_ON,0,46,91}, {10411,CARRIER_NOTE_ON,1,53,91},
    {11435,CARRIER_NOTE_OFF,0,46,0}, {13037,CARRIER_NOTE_OFF,1,53,0},
    {14401,CARRIER_SOUND_OFF,17,0,0}, {15009,CARRIER_PARAMETER,0,CARRIER_NOISE_MIX,.33f},
    {15010,CARRIER_NOTE_ON,0,38,117}, {19631,CARRIER_NOTES_OFF,17,0,0}
};

static void prepare(CarrierPerformance *p, unsigned rate)
{
    assert(carrier_performance_init(p, (float)rate));
    carrier_synth_seed(&p->synth, 127);
    for (unsigned i = 0; i < sizeof sequence/sizeof sequence[0]; ++i) {
        CarrierEvent e = sequence[i];
        assert(carrier_performance_enqueue(p, (unsigned)e.frame,e.type,e.channel,e.key,e.value));
    }
}

static void vocoder_settings(Vocoder *v, unsigned rate, int layout)
{
    vocoder_init(v, (float)rate);
    vocoder_set_control(v, VOC_ENGINE, VOCODER_STATIC);
    vocoder_set_control(v, VOC_ARTICULATION, 1);
    vocoder_set_control(v, VOC_ENVELOPE_DYNAMICS, .35f);
    vocoder_set_control(v, VOC_SPECTRAL_CONTRAST, .5f);
    vocoder_set_control(v, VOC_VOICING, (float)layout);
    vocoder_set_seed(v, 127);
}

static void render(unsigned rate, int partitioned)
{
    CarrierPerformance p;
    prepare(&p, rate);
    if (!partitioned) carrier_performance_process(&p, isolated, FRAMES);
    else {
        static const size_t spans[] = {1, 32, 971, 64, 128, 253};
        for (size_t i = 0, j = 0; i < FRAMES; ++j) {
            size_t n = spans[j % (sizeof spans/sizeof spans[0])];
            if (n > FRAMES - i) n = FRAMES - i;
            carrier_performance_process(&p, blocks + i, n);
            i += n;
        }
        assert(memcmp(isolated, blocks, sizeof isolated) == 0);
    }
    assert(p.queued == 0 && p.dropped == 0);
    for (int i = 0; i < FRAMES; ++i) {
        assert(isfinite(isolated[i]) && fabsf(isolated[i]) < 1);
        modulator[i] = (i * 49 % 127 - 63) * (1.0f/128);
    }
}

static void advance(CarrierSynth *s, unsigned samples)
{
    while (samples) {
        float out[256];
        unsigned n = samples < 256 ? samples : 256;
        carrier_synth_process(s, out, n);
        samples -= n;
    }
}

static CarrierVoice *playing(CarrierSynth *s, unsigned channel, unsigned note)
{
    for (unsigned i = 0; i < CARRIER_VOICES; ++i)
        if (s->voice[i].stage != CARRIER_IDLE && s->voice[i].note.channel == channel &&
            s->voice[i].note.note == note) return &s->voice[i];
    return NULL;
}

static void voices(unsigned rate)
{
    CarrierSynth s;
    assert(carrier_synth_init(&s, (float)rate));
    assert(!carrier_synth_set(&s, CARRIER_WIDTH_1, NAN));
    assert(!carrier_synth_set(&s, CARRIER_POLYPHONY, 7));
    assert(!carrier_synth_set_rate(&s, INFINITY));
    assert(carrier_synth_set(&s, CARRIER_ATTACK, 10));
    assert(carrier_synth_set(&s, CARRIER_DECAY, 20));
    assert(carrier_synth_set(&s, CARRIER_SUSTAIN, .5f));
    assert(carrier_synth_set(&s, CARRIER_RELEASE, 50));
    assert(carrier_synth_set(&s, CARRIER_POLYPHONY, 2));
    carrier_synth_reset(&s);
    carrier_synth_on(&s, 0, 60, 120, 1);
    CarrierVoice *v = playing(&s, 0, 60);
    assert(v && v->stage == CARRIER_ATTACKING);
    advance(&s, rate/200);
    assert(fabsf(v->envelope - .5f) < .005f);
    advance(&s, rate/200+3);
    assert(v->stage == CARRIER_DECAYING);
    advance(&s, rate/50+3);
    assert(v->stage == CARRIER_HELD && fabsf(v->envelope-.5f) < 1e-5f);
    carrier_synth_pedal(&s, 0, true);
    carrier_synth_off(&s, 1, 1);
    assert(v->note.gate);
    carrier_synth_off(&s, 0, 1);
    assert(v->stage == CARRIER_HELD && !v->note.gate);
    carrier_synth_pedal(&s, 0, false);
    advance(&s, rate/40);
    assert(v->stage == CARRIER_RELEASING && fabsf(v->envelope-.25f) < .002f);
    carrier_synth_on(&s, 1, 60, 100, 1);
    carrier_synth_on(&s, 1, 67, 100, 2);
    assert(v->pending.note == 67 && v->fade && carrier_synth_telemetry(&s).active_voices == 2);
    carrier_synth_off(&s, 1, 2);
    advance(&s, s.fade_frames+1);
    assert(!playing(&s,1,67) && playing(&s,1,60));
    carrier_synth_on(&s, 1, 60, 120, 1);
    assert(carrier_synth_telemetry(&s).pending_notes == 1);
    advance(&s, s.fade_frames+2);
    assert(playing(&s,1,60)->note.velocity == 120);
    assert(carrier_synth_preset(&s, 9));
    assert(playing(&s,1,60));
    carrier_synth_on(&s,0,72,89,2);
    assert(carrier_synth_set(&s, CARRIER_POLYPHONY, 1));
    advance(&s, s.fade_frames+1);
    assert(carrier_synth_telemetry(&s).active_voices == 1);
    carrier_synth_notes_off(&s, CARRIER_CHANNELS);
    advance(&s, rate + 16);
    assert(carrier_synth_telemetry(&s).active_voices == 0);
    carrier_synth_on(&s, 16, 69, 127, 1);
    advance(&s, 64);
    carrier_synth_sound_off(&s, CARRIER_CHANNELS);
    float silence[256];
    carrier_synth_process(&s, silence, 256);
    for (unsigned i = 0; i < 256; ++i) assert(silence[i] == 0);

    carrier_synth_set(&s,CARRIER_POLYPHONY,2);
    carrier_synth_set(&s,CARRIER_VELOCITY,1);
    carrier_synth_reset(&s);
    carrier_synth_on(&s,0,55,127,1);
    carrier_synth_on(&s,0,60,8,2);
    advance(&s,rate/4);
    carrier_synth_off(&s,0,1);
    advance(&s,rate/5);
    carrier_synth_off(&s,0,2);
    assert(playing(&s,0,55)->envelope < playing(&s,0,60)->envelope);
    carrier_synth_on(&s,0,67,100,3);
    assert(playing(&s,0,60)->pending.note == 67);
}

static void steal_short_release(unsigned rate)
{
    CarrierSynth s;
    assert(carrier_synth_init(&s, (float)rate));
    assert(carrier_synth_set(&s, CARRIER_POLYPHONY, 1));
    assert(carrier_synth_set(&s, CARRIER_RELEASE, 1));
    carrier_synth_on(&s, 0, 60, 100, 1);
    advance(&s, rate/4);
    carrier_synth_on(&s, 0, 62, 100, 2);
    carrier_synth_off(&s, 0, 1);
    unsigned elapsed = rate/1000 + 2;
    advance(&s, elapsed);
    assert(s.voice[0].stage == CARRIER_IDLE);
    assert(s.voice[0].fade == s.fade_frames-elapsed);
    assert(s.voice[0].pending.owner == 2 && !playing(&s,0,62));
    carrier_synth_on(&s, 0, 64, 100, 3);
    advance(&s, s.fade_frames-elapsed-1);
    assert(s.voice[0].pending.owner == 3 && !playing(&s,0,64));
    advance(&s, 1);
    assert(playing(&s,0,64) && !s.voice[0].fade);
    advance(&s, rate/4);
    carrier_synth_on(&s, 0, 65, 100, 4);
    carrier_synth_off(&s, 0, 3);
    advance(&s, elapsed);
    carrier_synth_off(&s, 0, 4);
    advance(&s, s.fade_frames);
    assert(!s.voice[0].pending.owner && !s.voice[0].fade && !playing(&s,0,65));
    carrier_synth_on(&s, 0, 67, 100, 5);
    carrier_synth_on(&s, 0, 69, 100, 6);
    carrier_synth_sound_off(&s, CARRIER_CHANNELS);
    assert(!s.voice[0].pending.owner && !s.voice[0].fade && s.voice[0].stage == CARRIER_IDLE);
}

static void rate_change(unsigned rate)
{
    CarrierPerformance p;
    assert(carrier_performance_init(&p, (float)rate));
    carrier_performance_process(&p, blocks, 1000);
    assert(carrier_performance_enqueue(&p, 100, CARRIER_NOTE_ON, 0, 60, 100));
    carrier_performance_process(&p, blocks, 25);
    const float next = rate == 48000 ? 44100 : 48000;
    assert(!carrier_performance_set_rate(&p, NAN));
    assert(p.synth.frame == 1025 && p.queued == 1);
    assert(carrier_performance_set_rate(&p, next));
    assert(p.synth.frame == 1025 && p.queued == 1);
    carrier_performance_process(&p, blocks, 75);
    assert(!playing(&p.synth,0,60));
    carrier_performance_process(&p, blocks, 1);
    assert(playing(&p.synth,0,60) && p.queued == 0);
    assert(carrier_performance_enqueue(&p, 20, CARRIER_NOTE_ON, 0, 62, 100));
    assert(carrier_synth_set_rate(&p.synth, (float)rate));
    carrier_performance_process(&p, blocks, 20);
    assert(!playing(&p.synth,0,62));
    carrier_performance_process(&p, blocks, 1);
    assert(playing(&p.synth,0,62) && p.queued == 0);
}

static void play(CarrierPerformance *p, int type, int channel, int key, float value)
{
    float sample;
    assert(carrier_performance_enqueue(p, 0,type,channel,key,value));
    carrier_performance_process(p, &sample, 1);
}

static void performance(unsigned rate)
{
    CarrierPerformance p;
    assert(carrier_performance_init(&p, (float)rate));
    play(&p,CARRIER_CAPTURE,0,0,1);
    play(&p,CARRIER_NOTE_ON,0,48,98);
    play(&p,CARRIER_NOTE_ON,0,52,98);
    play(&p,CARRIER_NOTE_ON,0,55,98);
    play(&p,CARRIER_CAPTURE,0,0,0);
    assert(p.memory[0] == 0 && p.memory[1] == 4 && p.memory[2] == 7 && p.memory[3] == -1);
    play(&p,CARRIER_PANIC,0,0,0);
    play(&p,CARRIER_MODE,0,0,CARRIER_CHORD_MEMORY);
    play(&p,CARRIER_NOTE_ON,0,50,100);
    play(&p,CARRIER_NOTE_ON,0,57,100);
    assert(playing(&p.synth,0,50) && playing(&p.synth,0,54) && playing(&p.synth,0,57));
    play(&p,CARRIER_NOTE_OFF,0,50,0);
    unsigned released = 0, held = 0;
    for (unsigned k = 0; k < CARRIER_VOICES; ++k) {
        CarrierVoice *v = &p.synth.voice[k];
        if (v->note.owner && v->note.note == 57) {
            released += !v->note.gate;
            held += v->note.gate;
        }
    }
    assert(released == 1 && held == 1);
    play(&p,CARRIER_SOUND_OFF,0,0,0);
    play(&p,CARRIER_NOTE_ON,0,125,101);
    assert(carrier_synth_telemetry(&p.synth).active_voices == 1);
    play(&p,CARRIER_SOUND_OFF,0,0,0);
    play(&p,CARRIER_MODE,0,0,CARRIER_DRONE);
    play(&p,CARRIER_NOTE_ON,1,62,101);
    play(&p,CARRIER_NOTE_OFF,1,62,0);
    assert(playing(&p.synth,1,62)->note.gate);
    play(&p,CARRIER_NOTE_ON,1,62,101);
    assert(!playing(&p.synth,1,62)->note.gate);
    play(&p,CARRIER_SOUND_OFF,1,0,0);
    play(&p,CARRIER_MODE,0,0,CARRIER_KEYBOARD);
    play(&p,CARRIER_CHORD,0,0,CARRIER_DIATONIC);
    play(&p,CARRIER_INVERSION,0,0,1);
    play(&p,CARRIER_NOTE_ON,0,62,100); /* D in C major gives F, A, D. */
    assert(playing(&p.synth,0,65) && playing(&p.synth,0,69) && playing(&p.synth,0,74));
    for (unsigned i = 0; i < CARRIER_EVENT_CAPACITY; ++i)
        assert(carrier_performance_enqueue(&p, i, CARRIER_NOTE_ON, 0, 52, 100));
    assert(!carrier_performance_enqueue(&p, 0, CARRIER_NOTE_OFF, 0, 62, 0));
    float sample = NAN;
    carrier_performance_process(&p, &sample, 1);
    assert(sample == 0 && p.dropped == CARRIER_EVENT_CAPACITY+1 &&
           carrier_synth_telemetry(&p.synth).active_voices == 0);
    play(&p,CARRIER_CHORD,0,0,CARRIER_CHORD_OFF);
    play(&p,CARRIER_NOTE_ON,0,60,100);
    assert(playing(&p.synth,0,60) && !p.overflow && !p.queued);
    carrier_performance_process(&p, blocks, 256);
    bool audible = false;
    for (unsigned i = 0; i < 256; ++i) audible |= fabsf(blocks[i]) > 1e-6f;
    assert(audible && p.dropped == CARRIER_EVENT_CAPACITY+1);
}

static double residual(const float *x, unsigned frames, unsigned rate, double fundamental)
{
    double mean = 0, energy = 0, harmonic = 0;
    for (unsigned i = 0; i < frames; ++i) {
        mean += x[i];
        energy += (double)x[i]*x[i];
    }
    for (unsigned h = 1; h*fundamental < rate*.5; ++h) {
        double re = 0, im = 0, omega = 6.283185307179586*h*fundamental/rate;
        for (unsigned i = 0; i < frames; ++i) {
            re += x[i]*cos(omega*i);
            im += x[i]*sin(omega*i);
        }
        harmonic += 2*(re*re+im*im)/frames;
    }
    return (energy - mean*mean/frames - harmonic) / energy;
}

static void oscillators(unsigned rate)
{
    CarrierSynth s;
    assert(carrier_synth_init(&s, (float)rate));
    assert(carrier_synth_set(&s, CARRIER_PHASE, CARRIER_RESET_PHASE));
    assert(carrier_synth_set(&s, CARRIER_GAIN, 1));
    unsigned n = rate/10;
    for (int wave = CARRIER_SAW; wave <= CARRIER_NOISE; ++wave) {
        carrier_synth_set(&s, CARRIER_WAVE_1, (float)wave);
        carrier_synth_reset(&s);
        carrier_synth_on(&s,0,105,127,1); /* 3520 Hz */
        advance(&s,rate/2);
        carrier_synth_process(&s,reference,n);
        double dc = 0, energy = 0, peak = 0;
        unsigned crossings = 0;
        for (unsigned i = 0; i < n; ++i) {
            assert(isfinite(reference[i]));
            dc += reference[i];
            energy += (double)reference[i]*reference[i];
            peak = fmax(peak,fabs(reference[i]));
            if (i && reference[i-1] < 0 && reference[i] >= 0) crossings++;
            double phase = i*3520.0/rate;
            phase -= floor(phase);
            blocks[i] = (float)(wave == CARRIER_PULSE ? (phase < .5 ? 1 : -1) : 2*phase - 1);
        }
        assert(peak < .125 && fabs(dc/n) < .001 && energy/n > .0001);
        if (wave == CARRIER_SINE) assert(crossings >= 351 && crossings <= 353);
        if (wave == CARRIER_SAW || wave == CARRIER_PULSE)
            assert(residual(reference,n,rate,3520) < .45*residual(blocks,n,rate,3520));
        carrier_synth_reset(&s);
        carrier_synth_on(&s,0,105,127,1);
        advance(&s,rate/2);
        carrier_synth_process(&s,blocks,n);
        assert(memcmp(reference,blocks,n*sizeof(float)) == 0);
    }
    carrier_synth_set(&s,CARRIER_WAVE_1,CARRIER_TRIANGLE);
    carrier_synth_reset(&s);
    carrier_synth_on(&s,0,0,127,1);
    advance(&s,rate);
    carrier_synth_process(&s,blocks,n);
    for (unsigned k = 0; k < n; ++k) assert(isfinite(blocks[k]) && fabsf(blocks[k]) < .125f);
    carrier_synth_sound_off(&s,CARRIER_CHANNELS);
    carrier_synth_set(&s,CARRIER_OCTAVE_1,3);
    carrier_synth_on(&s,0,127,127,1);
    advance(&s,rate/2);
    carrier_synth_process(&s,blocks,n);
    for (unsigned k = 0; k < n; ++k) assert(fabsf(blocks[k]) < 1e-7f);
}

static void expression(unsigned rate)
{
    CarrierSynth s;
    assert(carrier_synth_init(&s,(float)rate));
    carrier_synth_set(&s,CARRIER_WAVE_1,CARRIER_SINE);
    carrier_synth_set(&s,CARRIER_VELOCITY,1);
    carrier_synth_set(&s,CARRIER_PHASE,CARRIER_RESET_PHASE);
    carrier_synth_reset(&s);
    unsigned n = rate/10;
    carrier_synth_on(&s,0,57,127,1);
    carrier_synth_process(&s,reference,n);
    carrier_synth_reset(&s);
    carrier_synth_on(&s,0,57,32,1);
    carrier_synth_process(&s,blocks,n);
    for (unsigned i = 0; i < n; ++i)
        assert(fabsf(blocks[i] - reference[i]*(32.0f/127)) < 2e-6f);
    CarrierVoice *v = playing(&s,0,57);
    float old_step = v->step[0], old_phase = v->phase[0];
    carrier_synth_bend(&s,0,1);
    carrier_synth_set(&s,CARRIER_WAVE_1,CARRIER_PULSE);
    carrier_synth_set(&s,CARRIER_WIDTH_1,.05f);
    carrier_synth_set(&s,CARRIER_BRIGHTNESS,.25f);
    assert(v->step[0] == old_step && v->phase[0] == old_phase);
    carrier_synth_process(&s,reference,n);
    assert(v->step[0] > old_step && fabsf(v->step[0]*rate - 246.94165f) < .11f);
    float previous = blocks[n-1];
    for (unsigned i = 0; i < n; ++i) {
        assert(isfinite(reference[i]) && fabsf(reference[i] - previous) < .035f);
        previous = reference[i];
    }
}

int main(int argc, char **argv)
{
    if (argc == 2) {
#ifdef _WIN32
        if (_setmode(_fileno(stdout), _O_BINARY) == -1) return 1;
#endif
        unsigned rate = (unsigned)strtoul(argv[1],NULL,10);
        render(rate,0);
        if (fwrite(isolated,sizeof(float),FRAMES,stdout) != FRAMES) return 1;
        for (int layout = 0; layout < VOC_VOICING_COUNT; ++layout) {
            Vocoder v;
            vocoder_settings(&v, rate, layout);
            vocoder_process_block(&v,modulator,isolated,reference,FRAMES);
            if (fwrite(reference,sizeof(float),FRAMES,stdout) != FRAMES) return 1;
        }
        return 0;
    }
    for (size_t i = 0; i < carrier_preset_count(); ++i)
        for (int j = 0; j < CARRIER_PARAMETERS; ++j)
            assert(carrier_synth_validate(j,carrier_preset(i)->value[j]));
    const unsigned rates[] = {32000,44100,48000,96000};
    for (unsigned i = 0; i < sizeof rates/sizeof rates[0]; ++i) {
        unsigned rate = rates[i];
        oscillators(rate);
        expression(rate);
        voices(rate);
        steal_short_release(rate);
        rate_change(rate);
        performance(rate);
        render(rate,0);
        render(rate,1);
        for (int layout = 0; layout < VOC_VOICING_COUNT; ++layout) {
            Vocoder v;
            vocoder_settings(&v, rate, layout);
            vocoder_process_block(&v,modulator,isolated,reference,FRAMES);
            vocoder_settings(&v, rate, layout);
            for (unsigned k = 0; k < FRAMES; k += 32)
                vocoder_process_block(&v,modulator+k,isolated+k,blocks+k,32);
            assert(memcmp(reference,blocks,sizeof reference) == 0);
            for (unsigned k = 0; k < FRAMES; ++k) assert(isfinite(reference[k]));
        }
    }
    puts("M3 oscillators, envelopes, ownership, queue and block invariance passed at four rates");
    return 0;
}
