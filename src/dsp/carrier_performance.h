#ifndef PICOPUNK_CARRIER_PERFORMANCE_H
#define PICOPUNK_CARRIER_PERFORMANCE_H

#include "carrier_synth.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { CARRIER_EVENT_CAPACITY = 128, CARRIER_CHORD_NOTES = 8 };
typedef enum { CARRIER_KEYBOARD, CARRIER_DRONE, CARRIER_CHORD_MEMORY } CarrierMode;
typedef enum {
    CARRIER_CHORD_OFF, CARRIER_MAJOR, CARRIER_MINOR, CARRIER_SUS2, CARRIER_SUS4,
    CARRIER_MAJOR7, CARRIER_MINOR7, CARRIER_DOMINANT7, CARRIER_FIFTH, CARRIER_OCTAVES,
    CARRIER_DIATONIC
} CarrierChord;
typedef enum {
    CARRIER_NOTE_ON, CARRIER_NOTE_OFF, CARRIER_PEDAL, CARRIER_BEND,
    CARRIER_NOTES_OFF, CARRIER_SOUND_OFF, CARRIER_PANIC, CARRIER_PARAMETER,
    CARRIER_PRESET, CARRIER_MODE, CARRIER_CHORD, CARRIER_INVERSION, CARRIER_SCALE,
    CARRIER_KEY, CARRIER_CAPTURE, CARRIER_INTERVAL
} CarrierEventType;

typedef struct {
    uint64_t frame;
    int type, channel, key;
    float value;
} CarrierEvent;

typedef struct {
    CarrierSynth synth;
    CarrierEvent events[CARRIER_EVENT_CAPACITY];
    uint32_t held[CARRIER_CHANNELS][4], drone[CARRIER_CHANNELS][4], captured[4];
    int memory[CARRIER_CHORD_NOTES];
    unsigned queued, dropped, mode, chord, inversion, scale, key;
    bool overflow, capturing;
} CarrierPerformance;

bool carrier_performance_init(CarrierPerformance *p, float rate);
/* Clears active gestures and notes; queued events retain remaining sample offsets. */
bool carrier_performance_set_rate(CarrierPerformance *p, float rate);
/* Offset is relative to the next sample. Equal offsets retain arrival order.
 * Serialize submissions with processing. Overflow latches panic for the next block. */
bool carrier_performance_enqueue(CarrierPerformance *p, uint32_t offset, int type,
                                 int channel, int key, float value);
void carrier_performance_panic(CarrierPerformance *p);
void carrier_performance_process(CarrierPerformance *p, float *out, size_t length);

#ifdef __cplusplus
}
#endif
#endif
