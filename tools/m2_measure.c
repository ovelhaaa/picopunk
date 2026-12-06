/* Native measurements of the exact runtime layouts and independent DSP cost. */
#define _POSIX_C_SOURCE 200809L
#include "vocoder.h"

#include <complex.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static double complex response(const Biquad *filter, double w)
{
    const double complex z = cos(w) - I*sin(w);
    return (filter->b0 + filter->b1*z + filter->b2*z*z) /
           (1 + filter->a1*z + filter->a2*z*z);
}

static double complex band_response(const Vocoder *v, const VocoderLayout *layout,
                                    unsigned band, double w)
{
    double complex h = response(&layout->first[band],w);
    return layout->sections == 2 ? h*response(&v->precision_second[band],w) : h;
}

static int filters(float fs)
{
    Vocoder v;
    if (!vocoder_init_checked(&v,fs)) return 1;
    puts("voicing,band,center_hz,sections,frequency_hz,magnitude,delay_ms,static_weight");
    const double tau = 2*acos(-1.0);
    for (unsigned id = 0; id < VOC_VOICING_COUNT; ++id) {
        const VocoderLayout *layout = vocoder_layout(&v,(VocoderVoicing)id);
        for (unsigned k = 0; k < layout->bands; ++k) {
            for (unsigned i = 0; i <= 800; ++i) {
                const double f = i == 800 ? layout->center[k] : 45*pow(0.45*fs/45.0, i/799.0);
                const double w = tau*f/fs, dw = 0.1*tau/fs;
                const double complex h = band_response(&v,layout,k,w);
                const double complex ahead = band_response(&v,layout,k,w+dw);
                const double complex behind = band_response(&v,layout,k,w-dw);
                const double delay = -carg(ahead*conj(behind))/(2*dw*fs)*1000;
                printf("%u,%u,%.6f,%u,%.6f,%.8f,%.8f,%.8f\n",id,k,layout->center[k],
                       layout->sections,f,cabs(h),delay,layout->calibrated[k]);
            }
        }
    }
    return !fflush(stdout) ? 0 : 1;
}

static int shelf(float fs)
{
    Vocoder v;
    if (!vocoder_init_checked(&v,fs)) return 1;
    const double tau = 2*acos(-1.0), amount = 0.7;
    const double points[] = {100,300,800,1000,2500,4000,8000,12000};
    puts("sample_rate,frequency_hz,legacy_db,shelf_db");
    for (unsigned i = 0; i < sizeof points/sizeof *points; ++i) {
        const double w = tau*points[i]/fs;
        const double complex z = cos(w)-I*sin(w);
        const double complex lp = v.shelf_b*(1+z)/(1-v.shelf_a*z);
        printf("%.0f,%.0f,%.8f,%.8f\n",fs,points[i],20*log10(cabs(1-amount*z)),
               20*log10(cabs(1+amount-2*amount*lp)));
    }
    return 0;
}

static double now(void)
{
    struct timespec clock;
    clock_gettime(CLOCK_MONOTONIC,&clock);
    return clock.tv_sec + 1e-9*clock.tv_nsec;
}

static int compare_times(const void *a, const void *b)
{
    const double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

enum { ITERATIONS = 1800 };

static int benchmark(void)
{
    static const struct {
        const char *name;
        unsigned layout, engine, rms, banded, articulation;
        float consonants, contrast, dynamics;
        int transition;
    } profiles[] = {
        {"Classic-L",0,0,0,0,0,0,0,0,0},
        {"Classic-A",0,1,0,0,0,0,0,0,0},
        {"Classic-B",0,2,0,0,0,0,0,0,0},
        {"Vintage-A",1,1,0,0,0,0,0,0,0},
        {"Precision-A",2,1,0,0,0,0,0,0,0},
        {"Classic-RMS",0,1,1,0,0,0,0,0,0},
        {"Classic-Banded",0,1,0,1,0,0,0,0,0},
        {"Classic-Articulation",0,1,0,0,1,0,0,0,0},
        {"Classic-Consonant",0,1,0,0,0,0.45f,0,0,0},
        {"Classic-Contrast",0,1,0,0,0,0,0.75f,0,0},
        {"Classic-Dynamics",0,1,0,0,0,0,0,0.5f,0},
        {"Precision-All",2,2,1,0,1,0.45f,0.75f,0.5f,0},
        {"Switch-Classic-Precision",0,1,0,0,0,0,0,0,1},
    };
    float m[256], c[256], y[256];
    static double durations[ITERATIONS];
    for (unsigned i = 0; i < 256; ++i) {
        m[i] = (float)(0.32*sin(0.1047*i)+0.17*sin(0.7069*i)+0.07*sin(0.9552*i));
        c[i] = ((int)(i % 181)-90)/128.0f;
    }
    puts("profile,block,mean_us,p95_us,p99_us,worst_us,samples_per_second,realtime_factor,instance_bytes,transition_bytes,heap_bytes");
    double checksum = 0;
    for (unsigned index = 0; index < sizeof profiles/sizeof *profiles; ++index) {
        for (unsigned size = 32; size <= 256; size *= 2) {
            Vocoder v;
            vocoder_init(&v,48000);
            vocoder_set_control(&v,VOC_VOICING,profiles[index].layout);
            vocoder_set_control(&v,VOC_ENGINE,profiles[index].engine);
            vocoder_set_control(&v,VOC_RMS,profiles[index].rms);
            vocoder_set_control(&v,VOC_BANDED_NOISE,profiles[index].banded);
            vocoder_set_control(&v,VOC_ARTICULATION,profiles[index].articulation);
            vocoder_set_control(&v,VOC_CONSONANT_BYPASS,profiles[index].consonants);
            vocoder_set_control(&v,VOC_SPECTRAL_CONTRAST,profiles[index].contrast);
            vocoder_set_control(&v,VOC_ENVELOPE_DYNAMICS,profiles[index].dynamics);
            vocoder_reset(&v);
            for (unsigned k = 0; k < 128; ++k) vocoder_process_block(&v,m,c,y,size);
            double total = 0;
            const unsigned interval = 4096 / size;
            for (unsigned i = 0; i < ITERATIONS; ++i) {
                const double begin = now();
                if (profiles[index].transition && i % interval == 0)
                    vocoder_set_control(&v,VOC_VOICING,(i/interval)%2 ? VOC_CLASSIC : VOC_PRECISION);
                vocoder_process_block(&v,m,c,y,size);
                durations[i] = now()-begin;
                total += durations[i];
                checksum += y[i%size];
            }
            qsort(durations,ITERATIONS,sizeof *durations,compare_times);
            const double throughput = size*ITERATIONS/total;
            printf("%s,%u,%.4f,%.4f,%.4f,%.4f,%.0f,%.3f,%zu,0,0\n",
                   profiles[index].name,size,1e6*total/ITERATIONS,1e6*durations[1709],
                   1e6*durations[1781],1e6*durations[1799],throughput,throughput/48000,sizeof v);
        }
    }
    fprintf(stderr,"Output checksum: %.6g\n",checksum);
    return !isfinite(checksum);
}

int main(int argc, char **argv)
{
    if (argc == 3 && !strcmp(argv[1],"filters")) return filters(strtof(argv[2],NULL));
    if (argc == 3 && !strcmp(argv[1],"shelf")) return shelf(strtof(argv[2],NULL));
    if (argc == 2 && !strcmp(argv[1],"benchmark")) return benchmark();
    fputs("Usage: m2_measure filters RATE | shelf RATE | benchmark\n",stderr);
    return 2;
}
