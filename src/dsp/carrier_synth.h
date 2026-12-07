#ifndef PICOPUNK_CARRIER_SYNTH_H
#define PICOPUNK_CARRIER_SYNTH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { CARRIER_VOICES = 8, CARRIER_OSCILLATORS = 4, CARRIER_CHANNELS = 17 };
typedef enum { CARRIER_SAW, CARRIER_PULSE, CARRIER_TRIANGLE, CARRIER_SINE,
               CARRIER_NOISE, CARRIER_WAVES } CarrierWave;
typedef enum { CARRIER_DUAL, CARRIER_ENSEMBLE, CARRIER_SUPERSAW } CarrierUnison;
typedef enum { CARRIER_SPREAD, CARRIER_RESET_PHASE, CARRIER_FREE_PHASE } CarrierPhase;
typedef enum {
    CARRIER_WAVE_1, CARRIER_LEVEL_1, CARRIER_OCTAVE_1, CARRIER_SEMITONE_1,
    CARRIER_FINE_1, CARRIER_WIDTH_1,
    CARRIER_WAVE_2, CARRIER_LEVEL_2, CARRIER_OCTAVE_2, CARRIER_SEMITONE_2,
    CARRIER_FINE_2, CARRIER_WIDTH_2,
    CARRIER_ATTACK, CARRIER_DECAY, CARRIER_SUSTAIN, CARRIER_RELEASE,
    CARRIER_VELOCITY, CARRIER_BEND_RANGE, CARRIER_DETUNE, CARRIER_BRIGHTNESS,
    CARRIER_NOISE_MIX, CARRIER_POLYPHONY, CARRIER_UNISON, CARRIER_PHASE,
    CARRIER_GAIN, CARRIER_NOISE_TONE, CARRIER_GAIN_MODE, CARRIER_PARAMETERS
} CarrierParameter;
typedef enum { CARRIER_IDLE, CARRIER_ATTACKING, CARRIER_DECAYING,
               CARRIER_HELD, CARRIER_RELEASING } CarrierStage;

typedef struct {
    float low, high;
    bool integer;
} CarrierRange;

typedef struct {
    const char *id, *name;
    float value[CARRIER_PARAMETERS];
    const char *description, *voicings, *use;
} CarrierPreset;

typedef struct {
    uint64_t age;
    uint32_t owner;
    uint8_t channel, note, velocity;
    bool gate;
} CarrierNote;

typedef struct {
    CarrierNote note, pending;
    float phase[CARRIER_OSCILLATORS], step[CARRIER_OSCILLATORS], target[CARRIER_OSCILLATORS];
    uint64_t progress;
    float envelope, release_start;
    unsigned fade;
    CarrierStage stage;
} CarrierVoice;

/* Caller-owned storage. Initialize before use and serialize calls on the audio thread. */
typedef struct {
    CarrierVoice voice[CARRIER_VOICES];
    float parameter[CARRIER_PARAMETERS], smooth[CARRIER_PARAMETERS], wave_mix[2][CARRIER_WAVES];
    float bend[CARRIER_CHANNELS], extra[2], rate, smoothing, gain_smoothing, dc_coefficient;
    float lowpass, dc_input, dc_output, noise_lowpass, noise_coefficient, compensation;
    float extra_saw;
    uint64_t frame, age, envelope_increment[5];
    uint32_t seed, random;
    unsigned fade_frames, active_limit;
    bool pedal[CARRIER_CHANNELS];
} CarrierSynth;

typedef struct {
    unsigned active_voices, active_oscillators, pending_notes, voice_limit;
    float envelope;
} CarrierTelemetry;

typedef struct {
    unsigned min_rate, reference_rate, max_rate, oscillator_limit;
    unsigned voices_per_mode[3], oscillators_per_voice[3];
} CarrierCapabilities;

extern const CarrierRange carrier_ranges[CARRIER_PARAMETERS];
CarrierCapabilities carrier_synth_capabilities(void);
size_t carrier_preset_count(void);
const CarrierPreset *carrier_preset(size_t index);
bool carrier_synth_validate(int parameter, float value);
bool carrier_synth_init(CarrierSynth *s, float rate);
/* Changing rates clears sounding notes, preserving patch, seed and sample clock.
 * For an embedded performance synth, use carrier_performance_set_rate. */
bool carrier_synth_set_rate(CarrierSynth *s, float rate);
void carrier_synth_reset(CarrierSynth *s);
void carrier_synth_seed(CarrierSynth *s, uint32_t seed);
bool carrier_synth_set(CarrierSynth *s, int parameter, float value);
bool carrier_synth_preset(CarrierSynth *s, size_t index);
/* Owner must be nonzero and unique within the channel. Reusing it retriggers. */
void carrier_synth_on(CarrierSynth *s, unsigned channel, unsigned note, unsigned velocity, uint32_t owner);
void carrier_synth_off(CarrierSynth *s, unsigned channel, uint32_t owner);
/* CARRIER_CHANNELS addresses all channels for both off commands. */
void carrier_synth_notes_off(CarrierSynth *s, unsigned channel);
void carrier_synth_sound_off(CarrierSynth *s, unsigned channel);
void carrier_synth_pedal(CarrierSynth *s, unsigned channel, bool down);
void carrier_synth_bend(CarrierSynth *s, unsigned channel, float amount);
void carrier_synth_process(CarrierSynth *s, float *out, size_t length);
CarrierTelemetry carrier_synth_telemetry(const CarrierSynth *s);

#ifdef __cplusplus
}
#endif
#endif
