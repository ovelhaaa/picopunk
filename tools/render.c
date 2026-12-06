/* Native streaming runner. tools/lab.py handles PCM WAV I/O and metadata. */
#include "vocoder.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

static int parameter(Vocoder *v, const char *argument)
{
    char key[32];
    const char *equals = strchr(argument, '=');
    if (!equals || equals == argument || (size_t)(equals-argument) >= sizeof(key)) return 0;
    const size_t length = (size_t)(equals-argument);
    memcpy(key,argument,length);
    key[length] = '\0';
    char *end;
    const float value = strtof(equals+1,&end);
    if (end == equals+1 || *end || !isfinite(value)) return 0;
    const char *controls[] = {
        "engine","rms","banded_noise","soft_clip","bypass","mod_gain","carrier_gain",
        "makeup","body","presence","air","protection","output_gain"
    };
    for (unsigned k = 0; k < VOC_CONTROL_COUNT; ++k) {
        if (!strcmp(key,controls[k])) {
            vocoder_set_control(v,(VocoderControl)k,value);
            return v->target[k] == value;
        }
    }
    if (!strcmp(key,"legacy_drive")) {
        vocoder_set_output_gain(v,value);
        return v->output_gain == value;
    }
    if (!strcmp(key,"preemphasis")) {
        vocoder_set_preemphasis(v,value);
        return v->preemph == value;
    }
    if (!strcmp(key,"sibilance")) {
        vocoder_set_sibilance(v,value);
        return v->sibilance_amount == value;
    }
    if (!strcmp(key,"wet")) {
        vocoder_set_wet_dry(v,value,v->dry);
        return v->wet == value;
    }
    if (!strcmp(key,"dry")) {
        vocoder_set_wet_dry(v,v->wet,value);
        return v->dry == value;
    }
    return 0;
}

int main(int argc, char **argv)
{
#ifdef _WIN32
    if (_setmode(_fileno(stdin), _O_BINARY) == -1 ||
        _setmode(_fileno(stdout), _O_BINARY) == -1) return 1;
#endif
    Vocoder v;
    if (argc < 6 || !vocoder_init_checked(&v,strtof(argv[1],NULL))) {
        fputs("Usage: render RATE SEED ATTACK RELEASE_LOW RELEASE_HIGH [PARAM=VALUE ...]\n",stderr);
        return 2;
    }
    vocoder_set_seed(&v,(uint32_t)strtoul(argv[2],NULL,10));
    float times[3];
    for (unsigned k = 0; k < 3; ++k) {
        char *end;
        times[k] = strtof(argv[3+k],&end);
        if (end == argv[3+k] || *end || !isfinite(times[k]) ||
            times[k] < (k ? 10.0f : 0.5f) || times[k] > (k ? 500.0f : 50.0f)) {
            fputs("Envelope times must be within 0.5–50 ms (attack) and 10–500 ms (release)\n",stderr);
            return 2;
        }
    }
    vocoder_set_attack_release(&v,times[0],times[1],times[2]);
    for (int i = 6; i < argc; ++i) {
        if (!parameter(&v,argv[i])) {
            fprintf(stderr,"Invalid or out-of-range parameter: %s\n",argv[i]);
            return 2;
        }
    }
    vocoder_reset(&v);
    float input[256][2], m[256], c[256], out[256];
    double envelope[VOCODER_NBANDS] = {0};
    unsigned windows = 0;
    size_t frames;
    while ((frames = fread(input,sizeof(input[0]),256,stdin))) {
        for (size_t i = 0; i < frames; ++i) {
            m[i] = input[i][0];
            c[i] = input[i][1];
        }
        vocoder_process_block(&v,m,c,out,(unsigned)frames);
        if (fwrite(out,sizeof(float),frames,stdout) != frames) return 1;
        for (unsigned k = 0; k < VOCODER_NBANDS; ++k)
            envelope[k] += v.current[VOC_RMS] ? sqrtf(v.square_env[k]) : v.env[k];
        ++windows;
    }
    fputs("[",stderr);
    for (unsigned k = 0; k < VOCODER_NBANDS; ++k)
        fprintf(stderr,"%s%.9g",k ? "," : "",windows ? envelope[k]/windows : 0.0);
    fputs("]\n",stderr);
    return ferror(stdin) || fflush(stdout) == EOF;
}
