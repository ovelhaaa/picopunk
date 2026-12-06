#define _POSIX_C_SOURCE 200809L
#include "vocoder.h"
#include <math.h>
#include <stdio.h>
#include <time.h>
static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + 1e-9*t.tv_nsec;
}
int main(void) {
    const unsigned rates[]={32000,44100,48000,96000};
    for (unsigned r=0;r<4;r++) {
        const unsigned fs=rates[r];
        Vocoder v;
        float m[64], c[64], o[64];
        double sum=0, peak=0, total=0, worst=0;
        unsigned count=0;
        vocoder_init(&v,fs);
        char name[64];
        snprintf(name,sizeof name,"legacy-%u.f32",fs);
        FILE *file=fopen(name,"wb");
        if (!file) {
            perror(name);
            return 1;
        }
        int write_failed = 0;
        for(unsigned offset=0;offset<2*fs;offset+=64) {
            unsigned n=2*fs-offset;
            if(n>64) n=64;
            for(unsigned i=0;i<n;i++) {
                double t=(double)(offset+i)/fs;
                m[i]=(0.55+0.45*sin(6.283185307179586*3*t))*
                      (0.45*sin(6.283185307179586*180*t)+0.25*sin(6.283185307179586*720*t)+0.18*sin(6.283185307179586*2400*t));
                double p=110*t;
                c[i]=0.7*(2*(p-floor(p))-1);
            }
            double begin=now();
            vocoder_process_block(&v,m,c,o,n);
            double elapsed=now()-begin;
            total+=elapsed;
            worst=fmax(worst,elapsed);
            count++;
            if (fwrite(o,sizeof(float),n,file) != n) {
                fprintf(stderr,"Could not write all samples to %s\n",name);
                write_failed = 1;
                break;
            }
            for(unsigned i=0;i<n;i++) {sum+=o[i]*o[i];peak=fmax(peak,fabs(o[i]));}
        }
        if (fclose(file) == EOF) {
            perror(name);
            return 1;
        }
        if (write_failed) return 1;
        printf("%u %zu %.9f %.9f %.3f %.3f\n",fs,sizeof(v),sqrt(sum/(2*fs)),peak,total/count*1e6,worst*1e6);
    }
}
