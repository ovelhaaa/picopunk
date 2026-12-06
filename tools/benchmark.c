#define _POSIX_C_SOURCE 200809L
#include "vocoder.h"
#include <math.h>
#include <stdio.h>
#include <time.h>

static double seconds(void)
{
    struct timespec clock;
    clock_gettime(CLOCK_MONOTONIC,&clock);
    return clock.tv_sec + clock.tv_nsec * 1e-9;
}

int main(void)
{
    const unsigned sizes[] = {32,64,128,256};
    float m[256], c[256], out[256];
    unsigned seed = 123;
    for (unsigned i = 0; i < 256; ++i) {
        seed = seed*1664525u + 1013904223u;
        m[i] = 0.35f*((int)(seed >> 16)-32768)/32768;
        c[i] = ((int)(i % 81)-40)/48.0f;
    }
    fprintf(stderr,"Vocoder=%zu bytes; Biquad=%zu bytes; DSP heap=0 bytes\n",sizeof(Vocoder),sizeof(Biquad));
    puts("engine,rms,banded,block,mean_us,worst_us,samples_per_second,realtime_factor");
    double checksum = 0;
    for (unsigned engine = 0; engine < 3; ++engine) {
        for (unsigned mode = 0; mode < 4; ++mode) {
            for (unsigned k = 0; k < 4; ++k) {
                Vocoder v;
                vocoder_init(&v,VOCODER_FS);
                vocoder_set_control(&v,VOC_ENGINE,engine);
                vocoder_set_control(&v,VOC_RMS,mode & 1);
                vocoder_set_control(&v,VOC_BANDED_NOISE,mode >> 1);
                vocoder_reset(&v);
                const unsigned n = sizes[k], iterations = 240000/n;
                for (unsigned i = 0; i < 256; ++i) vocoder_process_block(&v,m,c,out,n);
                double total = 0, worst = 0;
                for (unsigned i = 0; i < iterations; ++i) {
                    const double start = seconds();
                    vocoder_process_block(&v,m,c,out,n);
                    const double elapsed = seconds()-start;
                    total += elapsed;
                    if (elapsed > worst) worst = elapsed;
                    checksum += out[i % n];
                }
                const double throughput = iterations*n/total;
                printf("%u,%u,%u,%u,%.3f,%.3f,%.0f,%.2f\n",engine,mode&1,mode>>1,n,
                       1e6*total/iterations,1e6*worst,throughput,throughput/VOCODER_FS);
            }
        }
    }
    fprintf(stderr,"Output checksum %.6g\n",checksum);
    return !isfinite(checksum);
}
