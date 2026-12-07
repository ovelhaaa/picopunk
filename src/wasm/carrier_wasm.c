#include "../dsp/carrier_performance.h"

#include <emscripten/emscripten.h>
#include <stdlib.h>

EMSCRIPTEN_KEEPALIVE
CarrierPerformance *wasm_carrier_create(float rate)
{
    CarrierPerformance *p = malloc(sizeof *p);
    if (p && !carrier_performance_init(p, rate)) {
        free(p);
        return NULL;
    }
    return p;
}

EMSCRIPTEN_KEEPALIVE
void wasm_carrier_destroy(CarrierPerformance *p) { free(p); }

EMSCRIPTEN_KEEPALIVE
void wasm_carrier_process(CarrierPerformance *p, float *out, unsigned length)
{
    carrier_performance_process(p, out, length);
}

EMSCRIPTEN_KEEPALIVE
int wasm_carrier_event(CarrierPerformance *p, unsigned offset, int type, int channel, int key, float value)
{
    return carrier_performance_enqueue(p, offset, type, channel, key, value);
}

EMSCRIPTEN_KEEPALIVE
void wasm_carrier_panic(CarrierPerformance *p) { carrier_performance_panic(p); }

EMSCRIPTEN_KEEPALIVE
void wasm_carrier_seed(CarrierPerformance *p, unsigned seed) { carrier_synth_seed(&p->synth, seed); }

EMSCRIPTEN_KEEPALIVE
int wasm_carrier_interval(const CarrierPerformance *p, unsigned index)
{
    return index < CARRIER_CHORD_NOTES ? p->memory[index] : -1;
}

EMSCRIPTEN_KEEPALIVE
unsigned wasm_carrier_dropped(const CarrierPerformance *p) { return p->dropped; }

EMSCRIPTEN_KEEPALIVE
void wasm_carrier_telemetry(const CarrierPerformance *p, float *out)
{
    CarrierTelemetry t = carrier_synth_telemetry(&p->synth);
    out[0] = (float)t.active_voices;
    out[1] = (float)t.active_oscillators;
    out[2] = (float)t.pending_notes;
    out[3] = (float)t.voice_limit;
    out[4] = t.envelope;
    out[5] = p->capturing ? 1 : 0;
}
