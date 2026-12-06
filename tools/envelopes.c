#include "vocoder.h"
#include <math.h>
#include <stdio.h>

int main(void)
{
    const unsigned fs = 48000;
    const unsigned selected[] = {0, 9, 19};
    const float frequency[] = {100.846f, 802.184f, 8021.85f};
    puts("detector,band,scenario,time_ms,envelope,synthesis_gain");
    for (unsigned rms = 0; rms < 2; ++rms) {
        for (unsigned band = 0; band < 3; ++band) {
            for (unsigned scenario = 0; scenario < 4; ++scenario) {
                Vocoder v;
                vocoder_init(&v,fs);
                vocoder_set_control(&v,VOC_RMS,rms);
                vocoder_set_sibilance(&v,0);
                vocoder_reset(&v);
                const unsigned k = selected[band];
                for (unsigned i = 0; i < fs; ++i) {
                    const unsigned active = i >= 2400 && i < 16800;
                    const float sinusoid = sinf(6.283185307f*frequency[band]*i/fs);
                    float voice = active * 0.5f * sinusoid;
                    if (scenario == 1) voice = i == 2400 ? 1 : 0;
                    if (scenario == 2) voice = i >= 2400 && i < 2640 ? 0.5f*sinusoid : 0;
                    if (scenario == 3) voice *= 0.002f;
                    float out;
                    vocoder_process_block(&v,&voice,&sinusoid,&out,1);
                    if (i % 24 == 0) {
                        const float value = rms ? sqrtf(v.square_env[k]) : v.env[k];
                        printf("%s,%u,%u,%.3f,%.9g,%.9g\n",rms ? "RMS" : "Rectified",k,scenario,
                               1000.0*i/fs,value,v.env_smooth[k]);
                    }
                }
            }
        }
    }
    return 0;
}
