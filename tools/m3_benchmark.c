#define _POSIX_C_SOURCE 200809L
#include "carrier_performance.h"
#include "vocoder.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

enum { RATE = 48000, ITERATIONS = 1800 };

typedef struct {
    const char *name;
    int layout;
    unsigned notes, unison;
    float level_2, noise, brightness;
    bool advanced, transitions;
    unsigned wave;
} Profile;

static const Profile profiles[] = {
    {"Synth 1x1",-1,1,0,0,0,1,false,false,CARRIER_SAW}, {"Synth 1x2",-1,1,0,.6f,0,1,false,false,CARRIER_SAW},
    {"Synth Pulse",-1,1,0,0,0,1,false,false,CARRIER_PULSE},
    {"Synth Triangle",-1,1,0,0,0,1,false,false,CARRIER_TRIANGLE},
    {"Synth Sine",-1,1,0,0,0,1,false,false,CARRIER_SINE},
    {"Synth White",-1,1,0,0,0,1,false,false,CARRIER_NOISE},
    {"Synth 2x2",-1,2,0,.6f,0,1,false,false,CARRIER_SAW}, {"Synth 4x2",-1,4,0,.6f,0,1,false,false,CARRIER_SAW},
    {"Synth 6x2",-1,6,0,.6f,0,1,false,false,CARRIER_SAW}, {"Synth 8x2",-1,8,0,.6f,0,1,false,false,CARRIER_SAW},
    {"Synth Ensemble",-1,6,1,.6f,0,1,false,false,CARRIER_SAW}, {"Synth Supersaw",-1,4,2,.6f,0,1,false,false,CARRIER_SAW},
    {"Synth Noise",-1,8,0,.6f,.3f,1,false,false,CARRIER_SAW}, {"Synth Dark",-1,8,0,.6f,0,.25f,false,false,CARRIER_SAW},
    {"Synth Stealing",-1,8,0,.6f,0,1,false,true,CARRIER_SAW},
    {"Vintage 4x2",VOC_VINTAGE,4,0,.6f,0,1,false,false,CARRIER_SAW},
    {"Vintage 8x2",VOC_VINTAGE,8,0,.6f,0,1,false,false,CARRIER_SAW},
    {"Classic 4x2",VOC_CLASSIC,4,0,.6f,0,1,false,false,CARRIER_SAW},
    {"Classic 8x2",VOC_CLASSIC,8,0,.6f,0,1,false,false,CARRIER_SAW},
    {"Precision 4x2",VOC_PRECISION,4,0,.6f,0,1,false,false,CARRIER_SAW},
    {"Precision 8x2",VOC_PRECISION,8,0,.6f,0,1,false,false,CARRIER_SAW},
    {"Precision Advanced Ensemble",VOC_PRECISION,6,1,.6f,.08f,.8f,true,false,CARRIER_SAW}
};

static double now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + 1e-9*t.tv_nsec;
}

static int compare(const void *a, const void *b)
{
    double x = *(const double*)a, y = *(const double*)b;
    return (x > y) - (x < y);
}

static void set_up(CarrierPerformance *p, Vocoder *v, Profile profile)
{
    carrier_performance_init(p, RATE);
    carrier_synth_set(&p->synth,CARRIER_WAVE_1,(float)profile.wave);
    carrier_synth_set(&p->synth,CARRIER_LEVEL_2,profile.level_2);
    carrier_synth_set(&p->synth,CARRIER_POLYPHONY,(float)profile.notes);
    carrier_synth_set(&p->synth,CARRIER_UNISON,(float)profile.unison);
    carrier_synth_set(&p->synth,CARRIER_NOISE_MIX,profile.noise);
    carrier_synth_set(&p->synth,CARRIER_BRIGHTNESS,profile.brightness);
    carrier_synth_set(&p->synth,CARRIER_DETUNE,17);
    carrier_synth_reset(&p->synth);
    for (unsigned i = 0; i < profile.notes; ++i)
        carrier_performance_enqueue(p,0,CARRIER_NOTE_ON,0,(int)(48+i*3),100);
    if (profile.layout >= 0) {
        vocoder_init(v, RATE);
        vocoder_set_control(v,VOC_ENGINE,VOCODER_STATIC);
        vocoder_set_control(v,VOC_VOICING,(float)profile.layout);
        if (profile.advanced) {
            vocoder_set_control(v,VOC_RMS,1);
            vocoder_set_control(v,VOC_ARTICULATION,1);
            vocoder_set_control(v,VOC_CONSONANT_BYPASS,.45f);
            vocoder_set_control(v,VOC_SPECTRAL_CONTRAST,.5f);
            vocoder_set_control(v,VOC_ENVELOPE_DYNAMICS,.35f);
            vocoder_set_control(v,VOC_PREEMPHASIS_SHELF,1);
        }
    }
}

int main(void)
{
    double checksum = 0;
    puts("profile,block,mean_us,p95_us,p99_us,worst_us,realtime_factor,synth_bytes,voice_bytes,"
         "performance_bytes,vocoder_bytes,heap_bytes,active_oscillators,transition_mean_us,transition_p99_us");
    for (unsigned i = 0; i < sizeof profiles/sizeof profiles[0]; ++i) {
        Profile profile = profiles[i];
        for (unsigned block = 32; block <= 256; block *= 2) {
            CarrierPerformance p;
            Vocoder v;
            float mod[256], carrier[256], output[256];
            set_up(&p,&v,profile);
            double durations[ITERATIONS], transition[ITERATIONS / 8], total = 0, transition_total = 0;
            unsigned transition_count = 0;
            for (unsigned run = 0; run < ITERATIONS+128; ++run) {
                for (unsigned k = 0; k < block; ++k)
                    mod[k] = (float)((int)((run*block+k)*97%251)-125)/256;
                double start = now();
                bool stealing = profile.transitions && run%8 == 0;
                if (stealing)
                    carrier_performance_enqueue(&p,block/2,CARRIER_NOTE_ON,0,(int)(80+run/8%32),100);
                carrier_performance_process(&p,carrier,block);
                if (profile.layout >= 0) vocoder_process_block(&v,mod,carrier,output,block);
                double duration = now() - start;
                checksum += profile.layout >= 0 ? output[run%block] : carrier[run%block];
                if (run >= 128) {
                    durations[run-128] = duration;
                    total += duration;
                    if (stealing) {
                        transition[transition_count++] = duration;
                        transition_total += duration;
                    }
                }
            }
            qsort(durations,ITERATIONS,sizeof durations[0],compare);
            CarrierTelemetry t = carrier_synth_telemetry(&p.synth);
            printf("%s,%u,%.4f,%.4f,%.4f,%.4f,%.3f,%zu,%zu,%zu,%zu,0,%u,", profile.name,
                block,1e6*total/ITERATIONS,1e6*durations[1709],1e6*durations[1781],
                1e6*durations[1799],block*ITERATIONS/(total*RATE),sizeof p.synth,
                sizeof(CarrierVoice),sizeof p,profile.layout >= 0 ? sizeof v : 0,t.active_oscillators);
            if (transition_count) {
                qsort(transition,transition_count,sizeof transition[0],compare);
                printf("%.4f,%.4f\n",1e6*transition_total/transition_count,
                    1e6*transition[(99*transition_count+99)/100-1]);
            } else puts(",");
        }
    }
    fprintf(stderr,"Output checksum: %.9g\n",checksum);
    return !isfinite(checksum);
}
