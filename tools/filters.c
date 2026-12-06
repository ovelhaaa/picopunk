#include "vocoder.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct { double real, imag; } Response;

static Response response(const Biquad *b, double w)
{
    const double c = cos(w), s = -sin(w), c2 = cos(2*w), s2 = -sin(2*w);
    const double nr = b->b0+b->b1*c+b->b2*c2, ni = b->b1*s+b->b2*s2;
    const double dr = 1+b->a1*c+b->a2*c2, di = b->a1*s+b->a2*s2;
    const double d = dr*dr + di*di;
    return (Response){(nr*dr+ni*di)/d,(ni*dr-nr*di)/d};
}

static double angle(Response value)
{
    return atan2(value.imag,value.real);
}

static double delay_ms(Response lo, Response hi, double step, double fs)
{
    return -1000.0*remainder(angle(hi)-angle(lo),2*acos(-1.0))/(2*step*fs);
}

static Response preemphasis(float amount, double w)
{
    return (Response){1-amount*cos(w),amount*sin(w)};
}

int main(int argc, char **argv)
{
    Vocoder v;
    const double fs = argc > 1 ? strtod(argv[1],NULL) : 48000;
    if (!vocoder_init_checked(&v,(float)fs)) return 2;
    const double pi = acos(-1.0);
    puts("hz,band,analysis_gain,synthesis_gain,synthesis_group_ms,analysis_group_ms,static_weight,legacy_weight");
    for (unsigned i = 0; i <= 1400; ++i) {
        const double f = 40 * pow(0.49*fs/40.0,i/1400.0);
        const double w = 2*pi*f/fs, delta = 0.01 * 2*pi/fs;
        double power = 0, synthesis_power = 0, real = 0, imag = 0, lr = 0, li = 0;
        const Response hp = response(&v.voice_hpf,w);
        const Response pre = preemphasis(v.preemph,w);
        const double analysis_gain = hypot(hp.real,hp.imag)*hypot(pre.real,pre.imag);
        const double front_delay = delay_ms(response(&v.voice_hpf,w-delta),
                                            response(&v.voice_hpf,w+delta),delta,fs) +
                                   delay_ms(preemphasis(v.preemph,w-delta),
                                            preemphasis(v.preemph,w+delta),delta,fs);
        for (unsigned k = 0; k < VOCODER_NBANDS; ++k) {
            const Response h = response(&v.car[k],w);
            const Response lo = response(&v.car[k],w-delta);
            const Response hi = response(&v.car[k],w+delta);
            const double mag = hypot(h.real,h.imag);
            const double delay = delay_ms(lo,hi,delta,fs);
            const double ana = mag*analysis_gain;
            power += ana*ana;
            synthesis_power += mag*mag;
            real += ana*h.real*v.calibrated[k];
            imag += ana*h.imag*v.calibrated[k];
            lr += ana*h.real*v.makeup[k];
            li += ana*h.imag*v.makeup[k];
            printf("%.5f,%u,%.9g,%.9g,%.6f,%.6f,%.8f,%.8f\n",f,k,ana,mag,delay,delay+front_delay,
                   v.calibrated[k],v.makeup[k]);
        }
        /* Band 20 contains each bank RSS and the two controlled synthesis sums. */
        printf("%.5f,20,%.9g,%.9g,,,%.9g,%.9g\n",f,sqrt(power),sqrt(synthesis_power),
               hypot(real,imag),hypot(lr,li));
    }
    return 0;
}
