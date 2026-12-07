#include "carrier_performance.h"

#include <limits.h>
#include <math.h>
#include <string.h>

bool carrier_performance_init(CarrierPerformance *p, float rate)
{
    memset(p, 0, sizeof *p);
    for (unsigned i = 1; i < CARRIER_CHORD_NOTES; ++i) p->memory[i] = -1;
    return carrier_synth_init(&p->synth, rate);
}

static void clear_keys(CarrierPerformance *p, unsigned channel)
{
    if (channel == CARRIER_CHANNELS) {
        memset(p->held, 0, sizeof p->held);
        memset(p->drone, 0, sizeof p->drone);
    } else {
        memset(p->held[channel], 0, sizeof p->held[channel]);
        memset(p->drone[channel], 0, sizeof p->drone[channel]);
    }
}

bool carrier_performance_set_rate(CarrierPerformance *p, float rate)
{
    if (!carrier_synth_set_rate(&p->synth, rate)) return false;
    clear_keys(p, CARRIER_CHANNELS);
    p->capturing = false;
    memset(p->captured, 0, sizeof p->captured);
    return true;
}

void carrier_performance_panic(CarrierPerformance *p)
{
    p->queued = 0;
    p->overflow = false;
    p->capturing = false;
    memset(p->captured, 0, sizeof p->captured);
    clear_keys(p, CARRIER_CHANNELS);
    carrier_synth_sound_off(&p->synth, CARRIER_CHANNELS);
}

static bool integer_in(float value, int low, int high)
{
    return isfinite(value) && value >= (float)low && value <= (float)high && value == truncf(value);
}

static bool valid(int type, int channel, int key, float value)
{
    bool by_channel = channel >= 0 && channel < CARRIER_CHANNELS;
    switch (type) {
    case CARRIER_NOTE_ON: return by_channel && key >= 0 && key <= 127 && integer_in(value, 0, 127);
    case CARRIER_NOTE_OFF: return by_channel && key >= 0 && key <= 127;
    case CARRIER_PEDAL: return by_channel && integer_in(value, 0, 1);
    case CARRIER_BEND: return by_channel && isfinite(value) && value >= -1 && value <= 1;
    case CARRIER_NOTES_OFF:
    case CARRIER_SOUND_OFF: return by_channel || channel == CARRIER_CHANNELS;
    case CARRIER_PANIC: return true;
    case CARRIER_PARAMETER: return carrier_synth_validate(key, value);
    case CARRIER_PRESET: return key >= 0 && (size_t)key < carrier_preset_count();
    case CARRIER_MODE: return integer_in(value, CARRIER_KEYBOARD, CARRIER_CHORD_MEMORY);
    case CARRIER_CHORD: return integer_in(value, CARRIER_CHORD_OFF, CARRIER_DIATONIC);
    case CARRIER_INVERSION: return integer_in(value, 0, 3);
    case CARRIER_SCALE: return integer_in(value, 0, 3);
    case CARRIER_KEY: return integer_in(value, 0, 11);
    case CARRIER_CAPTURE: return integer_in(value, -1, 1);
    case CARRIER_INTERVAL: return key >= 0 && key < CARRIER_CHORD_NOTES && integer_in(value, -1, 127);
    default: return false;
    }
}

bool carrier_performance_enqueue(CarrierPerformance *p, uint32_t offset, int type,
                                 int channel, int key, float value)
{
    if (!valid(type, channel, key, value)) return false;
    if (p->overflow || p->queued == CARRIER_EVENT_CAPACITY) {
        unsigned lost = p->overflow ? 1 : p->queued + 1;
        p->dropped = UINT32_MAX - p->dropped < lost ? UINT32_MAX : p->dropped + lost;
        p->overflow = true;
        p->queued = 0;
        return false;
    }
    uint64_t frame = p->synth.frame + offset;
    unsigned index = p->queued++;
    while (index && frame < p->events[index-1].frame) {
        p->events[index] = p->events[index-1];
        --index;
    }
    p->events[index] = (CarrierEvent){frame, type, channel, key, value};
    return true;
}

static bool marked(const uint32_t *map, unsigned note)
{
    return (map[note / 32] & (UINT32_C(1) << (note % 32))) != 0;
}

static void mark(uint32_t *map, unsigned note, bool down)
{
    uint32_t bit = UINT32_C(1) << (note % 32);
    if (down) map[note / 32] |= bit;
    else map[note / 32] &= ~bit;
}

static void release_root(CarrierPerformance *p, unsigned channel, unsigned root)
{
    for (unsigned i = 0; i < CARRIER_CHORD_NOTES; ++i)
        carrier_synth_off(&p->synth, channel, 1 + root * CARRIER_CHORD_NOTES + i);
}

static unsigned chord_notes(const CarrierPerformance *p, int root, int *notes)
{
    static const int shapes[][4] = {
        {0,-1,-1,-1}, {0,4,7,-1}, {0,3,7,-1}, {0,2,7,-1}, {0,5,7,-1},
        {0,4,7,11}, {0,3,7,10}, {0,4,7,10}, {0,7,-1,-1}, {0,12,24,-1}
    };
    static const int scales[][7] = {
        {0,2,4,5,7,9,11}, {0,2,3,5,7,8,10}, {0,2,3,5,7,9,10}, {0,2,4,5,7,9,10}
    };
    unsigned count = 0;
    if (p->mode == CARRIER_CHORD_MEMORY) {
        for (unsigned i = 0; i < CARRIER_CHORD_NOTES; ++i)
            if (p->memory[i] >= 0) notes[count++] = root + p->memory[i];
        return count;
    }
    if (p->chord == CARRIER_DIATONIC) {
        const int *scale = scales[p->scale];
        int chromatic = (root - (int)p->key + 12) % 12;
        int octave = root - chromatic;
        int degree = 6;
        while (scale[degree] > chromatic) --degree;
        for (int i = degree; i <= degree + 4; i += 2)
            notes[count++] = octave + 12 * (i / 7) + scale[i % 7];
    } else {
        const int *shape = shapes[p->chord];
        while (count < 4 && shape[count] >= 0) {
            notes[count] = root + shape[count];
            ++count;
        }
    }
    if (count > 1) {
        unsigned inversion = p->inversion < count ? p->inversion : count - 1;
        for (unsigned i = 0; i < inversion; ++i) notes[i] += 12;
        /* Octave stacks can collide after inversion. Keep exactly one owner per pitch. */
        for (unsigned i = 1; i < count; ++i) {
            int note = notes[i];
            unsigned j = i;
            while (j && notes[j-1] > note) {
                notes[j] = notes[j-1];
                --j;
            }
            notes[j] = note;
        }
    }
    return count;
}

static void key_event(CarrierPerformance *p, unsigned channel, unsigned root, unsigned velocity)
{
    bool down = velocity != 0;
    bool was_held = marked(p->held[channel], root);
    mark(p->held[channel], root, down);
    if (p->capturing && down) mark(p->captured, root, true);
    if (p->mode == CARRIER_DRONE) {
        if (!down || was_held) return;
        bool latched = marked(p->drone[channel], root);
        mark(p->drone[channel], root, !latched);
        if (latched) {
            release_root(p, channel, root);
            return;
        }
    } else {
        if (!down || was_held) release_root(p, channel, root);
        if (!down) return;
    }
    int notes[CARRIER_CHORD_NOTES];
    unsigned count = chord_notes(p, (int)root, notes);
    for (unsigned i = 0; i < count; ++i) {
        if (notes[i] < 0 || notes[i] > 127) continue;
        bool duplicate = false;
        for (unsigned j = 0; j < i; ++j) duplicate |= notes[j] == notes[i];
        if (!duplicate)
            carrier_synth_on(&p->synth, channel, (unsigned)notes[i], velocity, 1 + root * CARRIER_CHORD_NOTES + i);
    }
}

static void capture(CarrierPerformance *p, bool start)
{
    if (start) {
        memset(p->captured, 0, sizeof p->captured);
        for (unsigned c = 0; c < CARRIER_CHANNELS; ++c)
            for (unsigned i = 0; i < 4; ++i) p->captured[i] |= p->held[c][i];
    } else if (p->capturing) {
        int root = -1;
        unsigned count = 0;
        for (unsigned i = 0; i < 128 && count < CARRIER_CHORD_NOTES; ++i) {
            if (!marked(p->captured, i)) continue;
            if (root < 0) root = (int)i;
            p->memory[count++] = (int)i - root;
        }
        if (count)
            while (count < CARRIER_CHORD_NOTES) p->memory[count++] = -1;
    }
    p->capturing = start;
}

static void dispatch(CarrierPerformance *p, CarrierEvent e)
{
    unsigned channel = (unsigned)e.channel;
    unsigned key = (unsigned)e.key;
    switch (e.type) {
    case CARRIER_NOTE_ON: key_event(p, channel, key, (unsigned)e.value); break;
    case CARRIER_NOTE_OFF: key_event(p, channel, key, 0); break;
    case CARRIER_PEDAL: carrier_synth_pedal(&p->synth, channel, e.value != 0); break;
    case CARRIER_BEND: carrier_synth_bend(&p->synth, channel, e.value); break;
    case CARRIER_NOTES_OFF:
        clear_keys(p, channel);
        carrier_synth_notes_off(&p->synth, channel);
        break;
    case CARRIER_SOUND_OFF:
        clear_keys(p, channel);
        carrier_synth_sound_off(&p->synth, channel);
        break;
    case CARRIER_PANIC: carrier_performance_panic(p); break;
    case CARRIER_PARAMETER: carrier_synth_set(&p->synth, e.key, e.value); break;
    case CARRIER_PRESET: carrier_synth_preset(&p->synth, key); break;
    case CARRIER_MODE:
        if (p->mode != (unsigned)e.value) {
            clear_keys(p, CARRIER_CHANNELS);
            for (unsigned c = 0; c < CARRIER_CHANNELS; ++c) carrier_synth_pedal(&p->synth, c, false);
            carrier_synth_notes_off(&p->synth, CARRIER_CHANNELS);
            p->mode = (unsigned)e.value;
        }
        break;
    case CARRIER_CHORD: p->chord = (unsigned)e.value; break;
    case CARRIER_INVERSION: p->inversion = (unsigned)e.value; break;
    case CARRIER_SCALE: p->scale = (unsigned)e.value; break;
    case CARRIER_KEY: p->key = (unsigned)e.value; break;
    case CARRIER_CAPTURE:
        if (e.value < 0) p->capturing = false;
        else capture(p, e.value != 0);
        break;
    case CARRIER_INTERVAL: p->memory[key] = (int)e.value; break;
    }
}

void carrier_performance_process(CarrierPerformance *p, float *out, size_t length)
{
    if (p->overflow) carrier_performance_panic(p);
    unsigned used = 0;
    while (length) {
        unsigned queued = p->queued;
        while (used < queued && p->events[used].frame <= p->synth.frame) {
            dispatch(p, p->events[used++]);
            if (!p->queued) {
                used = 0;
                break;
            }
        }
        size_t span = length;
        if (used < p->queued) {
            uint64_t delta = p->events[used].frame - p->synth.frame;
            if (delta < span) span = (size_t)delta;
        }
        carrier_synth_process(&p->synth, out, span);
        out += span;
        length -= span;
    }
    if (used) {
        p->queued -= used;
        memmove(p->events, p->events + used, p->queued * sizeof *p->events);
    }
}
