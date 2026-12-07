#include "carrier_synth.h"

/* Wave, level, octave, semitone, fine, width (twice), then voice and mix settings. */
static const CarrierPreset presets[] = {
    {"analog-robot", "Analog Robot",
     {0,1,0,0,0,.5f, 1,0,0,0,0,.5f, 5,80,1,100,0,2,0,1,0,8,0,0,.85f,1,0},
     "Direct saw for spoken phrases.", "Vintage, Classic", "Start with single notes around A2."},
    {"warm-ensemble", "Warm Ensemble",
     {0,.65f,0,0,0,.5f, 2,.55f,0,0,0,.5f, 24,180,.88f,280,.25f,2,15,.68f,0,6,1,0,.9f,1,0},
     "Soft detuned saw and triangle.", "Classic, Vintage", "Try open triads with a sung modulator."},
    {"velvet-choir", "Velvet Choir",
     {0,.7f,0,0,0,.5f, 1,.45f,0,0,0,.44f, 65,340,.9f,510,.2f,2,22,.44f,.035f,6,1,0,.85f,.4f,0},
     "Dark sustained texture with a light noise layer.", "Vintage, Classic", "Hold seventh chords with CC64."},
    {"french-electro", "French Electro",
     {0,.65f,0,0,0,.5f, 1,.55f,0,0,0,.28f, 3,90,.92f,130,.22f,2,8,.95f,0,8,0,0,.9f,1,0},
     "Bright saw and asymmetric pulse.", "Classic, Precision", "Try rhythmic triads and short syllables."},
    {"glass-voices", "Glass Voices",
     {2,.65f,0,0,0,.5f, 3,.45f,1,0,0,.5f, 16,180,.85f,190,.4f,3,3,.82f,0,8,0,0,.95f,1,0},
     "Triangle with an octave sine.", "Classic, Vintage", "Use open chords and compare the quieter output with RMS matching."},
    {"hollow-machine", "Hollow Machine",
     {1,.86f,0,0,0,.16f, 3,.18f,0,0,0,.5f, 4,90,.92f,90,.18f,2,0,.9f,0,8,0,0,.87f,1,0},
     "Narrow pulse with a sine foundation.", "Vintage, Classic", "Try a single note or fifths."},
    {"industrial-buzz", "Industrial Buzz",
     {0,.65f,0,0,0,.5f, 1,.48f,0,7,0,.2f, 3,80,1,70,.12f,7,34,1,.12f,4,2,0,.95f,1,0},
     "Bright fifths, unison and broadband noise.", "Precision, Classic", "Use short phrases and keep monitor gain low."},
    {"vintage-strings", "Vintage Strings",
     {0,.74f,0,0,0,.5f, 0,.46f,1,0,0,.5f, 39,220,.92f,380,.12f,2,19,.7f,.02f,6,1,0,.87f,.5f,0},
     "Detuned octave saws with a long release.", "Classic, Vintage", "Try chord inversions and legato changes."},
    {"subharmonic-robot", "Subharmonic Robot",
     {0,.78f,0,0,0,.5f, 1,.45f,-1,0,0,.5f, 5,105,.96f,140,0,2,5,.93f,0,8,0,0,.92f,1,0},
     "Saw with a pulse an octave below.", "Vintage, Classic", "Use the middle register to keep the lower oscillator in range."},
    {"spectral-pad", "Spectral Pad",
     {0,.75f,0,0,0,.5f, 0,.55f,0,0,0,.5f, 110,480,.86f,1000,.28f,2,28,.56f,.03f,4,2,0,.87f,.5f,0},
     "Slow detuned saw texture.", "Precision, Classic", "Hold sparse chords and compare wet and solo."},
    {"noise-choir", "Noise Choir",
     {0,.55f,0,0,0,.5f, 2,.45f,0,0,0,.5f, 23,200,.88f,320,.17f,2,18,.83f,.22f,6,1,0,.91f,.65f,0},
     "Tonal layers with filtered noise.", "Classic, Precision", "Compare against the same patch with noise at zero."},
    {"precision-carrier", "Precision Carrier",
     {0,.72f,0,0,0,.5f, 1,.5f,1,0,0,.33f, 4,80,.98f,180,.13f,2,13,1,.07f,8,0,0,.95f,1,0},
     "Saw, octave pulse and a small amount of white noise.", "Precision, Classic", "Check upper-band excitation with sustained vowels."}
};

size_t carrier_preset_count(void)
{
    return sizeof presets / sizeof presets[0];
}

const CarrierPreset *carrier_preset(size_t index)
{
    return index < carrier_preset_count() ? &presets[index] : NULL;
}
