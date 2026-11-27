#include "Params.h"

namespace mcr7
{
    namespace
    {
        const char* const monoPoly[]  = { "MONO", "POLY" };
        const char* const offOn[]     = { "OFF", "ON" };
        const char* const oscTypes[]  = { "VA", "SuperSAW", "NOISE" };
        const char* const vaWaves[]   = { "SAW", "SQR", "TRI", "SIN", "RAMP", "JUNO", "TRI2", "TRI3", "SIN2" };
        const char* const fltTypes[]  = { "OFF", "LPF", "BPF", "HPF", "PKG" };
        const char* const slopes[]    = { "-12dB", "-24dB" };
        const char* const lfoWaves[]  = { "SIN", "TRI", "SAW-UP", "SAW-DW", "SQR", "RND", "S&H" };
        const char* const scales[]    = { "1/8", "1/16", "1/32", "1/4T", "1/8T", "1/16T" };
        const char* const modes[]     = { "FWD", "REV", "FWD+REV", "INV", "RND" };
        const char* const muteGrps[]  = { "OFF", "1", "2", "3", "4", "5", "6", "7", "8" };
    }

    const char* const noteValueNames[] =
        { "1/32", "1/16T", "1/16", "1/8T", "1/16.", "1/8", "1/4T", "1/8.", "1/4", "1/2T", "1/4.", "1/2" };

    double noteValueToQuarters (int i)
    {
        static const double q[] = { 0.125, 1.0 / 6.0, 0.25, 1.0 / 3.0, 0.375, 0.5, 2.0 / 3.0, 0.75, 1.0, 4.0 / 3.0, 1.5, 2.0 };
        return q[juce::jlimit (0, kNumNoteValues - 1, i)];
    }

    double scaleToQuarters (int s)
    {
        static const double q[] = { 0.5, 0.25, 0.125, 2.0 / 3.0, 1.0 / 3.0, 1.0 / 6.0 };
        return q[juce::jlimit (0, 5, s)];
    }

    // L'ordre doit suivre exactement l'enum ToneP.
    const ParamDef toneDefs[ToneP::Count] =
    {
        // SOUND
        { "level",      "Level",        "SOUND",   0,   127,  100, Fmt::Number },
        { "pan",        "Pan",          "SOUND", -64,    63,    0, Fmt::Pan },
        { "monoPoly",   "Mono/Poly",    "SOUND",   0,     1,    1, Fmt::Choice, monoPoly },
        { "octave",     "Octave Shift", "SOUND",  -3,     3,    0, Fmt::Signed },
        { "coarse",     "Coarse Tune",  "SOUND", -48,    48,    0, Fmt::Signed },
        { "fine",       "Fine Tune",    "SOUND", -50,    50,    0, Fmt::Signed },
        { "portaSw",    "Portamento",   "SOUND",   0,     1,    0, Fmt::Choice, offOn },
        { "portaTime",  "Porta Time",   "SOUND",   0,  1023,  300, Fmt::Number },
        { "bendRange",  "Bend Range",   "SOUND",   0,    48,    2, Fmt::Number },
        // OSC
        { "oscType",    "OSC Type",     "OSC",     0,     2,    0, Fmt::Choice, oscTypes },
        { "vaWave",     "VA Waveform",  "OSC",     0,     8,    0, Fmt::Choice, vaWaves },
        { "pw",         "Pulse Width",  "OSC",     0,   127,    0, Fmt::Number },
        { "pwm",        "PWM Depth",    "OSC",     0,   127,    0, Fmt::Number },
        { "ssawDetune", "SSAW Detune",  "OSC",     0,   127,   50, Fmt::Number },
        { "oscGain",    "OSC Gain",     "OSC",   -18,    12,    0, Fmt::Signed },
        // PITCH ENV
        { "penvDepth",  "PEnv Depth",   "PENV", -100,   100,    0, Fmt::Signed },
        { "penvA",      "PEnv Attack",  "PENV",    0,  1023,    0, Fmt::Number },
        { "penvD",      "PEnv Decay",   "PENV",    0,  1023,  300, Fmt::Number },
        // FILTER
        { "fltType",    "Filter Type",  "FILTER",  0,     4,    1, Fmt::Choice, fltTypes },
        { "fltSlope",   "Filter Slope", "FILTER",  0,     1,    0, Fmt::Choice, slopes },
        { "cutoff",     "Cutoff",       "FILTER",  0,  1023,  800, Fmt::Number },
        { "reso",       "Resonance",    "FILTER",  0,  1023,  100, Fmt::Number },
        { "keyfollow",  "Keyfollow",    "FILTER", -200,  200,    0, Fmt::Signed },
        // FILTER ENV
        { "fenvDepth",  "FEnv Depth",   "FENV",  -63,    63,    0, Fmt::Signed },
        { "fenvVel",    "FEnv Velo",    "FENV",  -63,    63,    0, Fmt::Signed },
        { "fenvA",      "FEnv Attack",  "FENV",    0,  1023,    0, Fmt::Number },
        { "fenvD",      "FEnv Decay",   "FENV",    0,  1023,  450, Fmt::Number },
        { "fenvS",      "FEnv Sustain", "FENV",    0,  1023,    0, Fmt::Number },
        { "fenvR",      "FEnv Release", "FENV",    0,  1023,  350, Fmt::Number },
        // AMP
        { "ampVel",     "Velocity Sens","AMP",   -63,    63,   32, Fmt::Signed },
        // AMP ENV
        { "aenvA",      "AEnv Attack",  "AENV",    0,  1023,    0, Fmt::Number },
        { "aenvD",      "AEnv Decay",   "AENV",    0,  1023,  500, Fmt::Number },
        { "aenvS",      "AEnv Sustain", "AENV",    0,  1023, 1023, Fmt::Number },
        { "aenvR",      "AEnv Release", "AENV",    0,  1023,  350, Fmt::Number },
        // LFO1
        { "lfoWave",    "LFO Wave",     "LFO",     0,     6,    0, Fmt::Choice, lfoWaves },
        { "lfoSync",    "Tempo Sync",   "LFO",     0,     1,    0, Fmt::Choice, offOn },
        { "lfoRate",    "Rate",         "LFO",     0,  1023,  500, Fmt::Number },
        { "lfoNote",    "Rate Note",    "LFO",     0, kNumNoteValues - 1, 8, Fmt::Choice, noteValueNames },
        { "lfoPitch",   "Pitch Depth",  "LFO",  -100,   100,    0, Fmt::Signed },
        { "lfoFilter",  "Filter Depth", "LFO",  -100,   100,    0, Fmt::Signed },
        { "lfoAmp",     "Amp Depth",    "LFO",  -100,   100,    0, Fmt::Signed },
        { "lfoPan",     "Pan Depth",    "LFO",   -63,    63,    0, Fmt::Signed },
    };

    const ParamDef drumDefs[DrumP::Count] =
    {
        { "level",   "Level",       "INST",    0,  127,  100, Fmt::Number },
        { "pan",     "Pan",         "INST",  -64,   63,    0, Fmt::Pan },
        { "coarse",  "Coarse Tune", "INST",  -24,   24,    0, Fmt::Signed },
        { "fine",    "Fine Tune",   "INST",  -50,   50,    0, Fmt::Signed },
        { "decay",   "Decay",       "INST",    0, 1023, 1023, Fmt::Number },
        { "cutoff",  "Cutoff",      "INST",    0, 1023, 1023, Fmt::Number },
        { "reso",    "Resonance",   "INST",    0, 1023,    0, Fmt::Number },
        { "muteGrp", "Mute Grp",    "INST",    0,    8,    0, Fmt::Choice, muteGrps },
        { "velSens", "Velo Sens",   "INST",    0,  127,  100, Fmt::Number },
    };

    const ParamDef trackDefs[TrackP::Count] =
    {
        { "level",   "Level",       "MIX",     0,  127,  100, Fmt::Number },
        { "pan",     "Pan",         "MIX",   -64,   63,    0, Fmt::Pan },
        { "rev",     "Reverb Send", "MIX",     0,  127,    0, Fmt::Number },
        { "dly",     "Delay Send",  "MIX",     0,  127,    0, Fmt::Number },
    };

    const ParamDef clipDefs[ClipP::Count] =
    {
        { "stepLen",   "Step Length", "CLIP",   1, 128, 16, Fmt::Number },
        { "scale",     "Scale",       "CLIP",   0,   5,  1, Fmt::Choice, scales },
        { "mode",      "Mode",        "CLIP",   0,   4,  0, Fmt::Choice, modes },
        { "shuffle",   "Shuffle",     "CLIP", -50,  50,  0, Fmt::Signed },
        { "transpose", "Transpose",   "CLIP", -12,  12,  0, Fmt::Signed },
    };

    const ParamDef globalDefs[GlobalP::Count] =
    {
        { "bpm",        "BPM",          "TEMPO",   20,  300, 120, Fmt::Number },
        { "projLevel",  "Proj Level",   "COMMON",   0,  127, 100, Fmt::Number },
        { "revTime",    "Time",         "REVERB",   0,  127,  80, Fmt::Number },
        { "revDamp",    "HF Damp",      "REVERB",   0,  127,  60, Fmt::Number },
        { "revWidth",   "Width",        "REVERB",   0,  127, 127, Fmt::Number },
        { "revLevel",   "Level",        "REVERB",   0,  127,  90, Fmt::Number },
        { "dlyTime",    "Time (Note)",  "DELAY",    0, kNumNoteValues - 1, 7, Fmt::Choice, noteValueNames },
        { "dlyFb",      "Feedback",     "DELAY",    0,  127,  50, Fmt::Number },
        { "dlyHfDamp",  "HF Damp",      "DELAY",    0,  127,  60, Fmt::Number },
        { "dlyLevel",   "Level",        "DELAY",    0,  127,  90, Fmt::Number },
        { "inputQtz",   "Input Qtz",    "REC",      0,    1,   1, Fmt::Choice, offOn },
        { "padVelo",    "Pad Velo",     "NOTE",     1,  127, 100, Fmt::Number },
        { "noteOct",    "Octave",       "NOTE",    -5,    5,   0, Fmt::Signed },
        { "noteTrans",  "Transpose",    "NOTE",    -6,    6,   0, Fmt::Signed },
    };

    juce::String formatParam (const ParamDef& d, int v)
    {
        switch (d.fmt)
        {
            case Fmt::Choice:
                if (d.choices != nullptr)
                    return d.choices[juce::jlimit (d.min, d.max, v) - d.min];
                return juce::String (v);
            case Fmt::Pan:
                if (v == 0) return "0";
                return v < 0 ? "L" + juce::String (-v) : juce::String (v) + "R";
            case Fmt::Signed:
                return v > 0 ? "+" + juce::String (v) : juce::String (v);
            case Fmt::Percent:
                return juce::String (v) + "%";
            case Fmt::Number:
            default:
                return juce::String (v);
        }
    }
}
