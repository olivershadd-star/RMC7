#include "Presets.h"
#include <vector>
#include "Engine/Mfx.h"

namespace mcr7
{
    namespace
    {
        using namespace PartialP;
        using namespace Choices;

        // Petit outil d'ecriture des sons
        struct Ed
        {
            ToneData& t;

            Ed& c (int param, int v) { t.set (param, v); return *this; }
            Ed& p (int partial, int param, int v) { t.setP (partial, param, v); return *this; }
            Ed& on (int partial) { return p (partial, Switch, 1); }

            Ed& va (int partial, int wave, int pw = 0)
            {
                on (partial);
                p (partial, OscType, OscVA); p (partial, VaWave, wave); p (partial, PulseWidth, pw);
                return *this;
            }

            Ed& amp (int partial, int a, int d, int s, int r)
            {
                p (partial, AenvT1, a); p (partial, AenvL1, 1023);
                p (partial, AenvT2, d); p (partial, AenvL2, s);
                p (partial, AenvT3, 0); p (partial, AenvL3, s);
                p (partial, AenvT4, r);
                return *this;
            }

            Ed& flt (int partial, int type, int cutoff, int reso, int slope = Slope12)
            {
                p (partial, FltModel, ModelTVF); p (partial, TvfType, type);
                p (partial, Cutoff, cutoff); p (partial, Reso, reso); p (partial, FltSlope, slope);
                return *this;
            }

            Ed& vcf (int partial, int type, int cutoff, int reso, int slope = Slope24)
            {
                p (partial, FltModel, ModelVCF); p (partial, VcfType, type);
                p (partial, Cutoff, cutoff); p (partial, Reso, reso); p (partial, FltSlope, slope);
                return *this;
            }

            Ed& fenv (int partial, int depth, int a, int d, int s, int r)
            {
                p (partial, FenvDepth, depth);
                p (partial, FenvL0, 0);   p (partial, FenvT1, a); p (partial, FenvL1, 1023);
                p (partial, FenvT2, d);   p (partial, FenvL2, s);
                p (partial, FenvT3, 0);   p (partial, FenvL3, s);
                p (partial, FenvT4, r);   p (partial, FenvL4, 0);
                return *this;
            }

            Ed& lfo1 (int partial, int wave, int rate, int pitch, int filter, int amp = 0)
            {
                p (partial, L1Wave, wave); p (partial, L1Rate, rate);
                p (partial, L1Pitch, pitch); p (partial, L1Filter, filter); p (partial, L1Amp, amp);
                return *this;
            }

            Ed& lfo1Sync (int partial, int wave, int note, int pitch, int filter, int amp = 0)
            {
                p (partial, L1Wave, wave); p (partial, L1Sync, 1); p (partial, L1Note, note);
                p (partial, L1Pitch, pitch); p (partial, L1Filter, filter); p (partial, L1Amp, amp);
                return *this;
            }

            Ed& mfx (int type, std::initializer_list<std::pair<int, int>> values = {})
            {
                Mfx::setType (t.mfx, type);
                for (auto& [i, v] : values) Mfx::setParam (t.mfx, i, v);
                return *this;
            }

            Ed& steps (int partial, int note, int filter, int amp, std::initializer_list<int> values, int curve = 0)
            {
                p (partial, S1Len, (int) values.size()); p (partial, S1Note, note);
                p (partial, S1Filter, filter); p (partial, S1Amp, amp); p (partial, S1Curve, curve);
                int i = 0;
                for (int v : values) p (partial, S1V0 + i++, v);
                return *this;
            }
        };

        struct Preset
        {
            const char* name;
            const char* category;
            void (*build) (Ed&);
        };

        // note : index des valeurs de note (noteValueNames) : 2 = 1/16, 5 = 1/8, 8 = 1/4, 11 = 1/2

        const Preset presets[] =
        {
            // ------------------------------------------------------------ BASS
            { "ACID BASS", "BASS", [] (Ed& e) {
                e.c (ToneP::MonoPoly, 0).c (ToneP::Octave, -1).c (ToneP::PortaSw, 1).c (ToneP::PortaTime, 180);
                e.va (0, WSaw).vcf (0, VcfM, 380, 760).fenv (0, 42, 0, 330, 0, 200).amp (0, 0, 420, 820, 120);
                e.mfx (Mfx::Overdrive, { { 0, 45 }, { 1, 80 } });
            } },
            { "SUB BASS", "BASS", [] (Ed& e) {
                e.c (ToneP::MonoPoly, 0).c (ToneP::Octave, -1);
                e.va (0, WSin).flt (0, FLpf, 700, 0).amp (0, 0, 600, 1023, 160);
                e.va (1, WTri).p (1, Coarse, 12).p (1, AmpLevel, 40).flt (1, FLpf, 600, 0).amp (1, 0, 600, 1023, 160);
            } },
            { "REESE BASS", "BASS", [] (Ed& e) {
                e.c (ToneP::MonoPoly, 0).c (ToneP::Octave, -1).c (ToneP::UnisonSw, 1).c (ToneP::UnisonSize, 3).c (ToneP::UnisonDetune, 14);
                e.va (0, WSaw).p (0, Fine, -9).vcf (0, VcfJP, 560, 200).amp (0, 0, 500, 1023, 200);
                e.va (1, WSaw).p (1, Fine, 9).vcf (1, VcfJP, 560, 200).amp (1, 0, 500, 1023, 200);
            } },
            { "SYNC BASS", "BASS", [] (Ed& e) {
                e.c (ToneP::MonoPoly, 0).c (ToneP::Octave, -1).c (ToneP::Struct12, StructSync);
                e.va (0, WSaw).p (0, AmpLevel, 0).amp (0, 0, 500, 1023, 150);
                e.va (1, WSaw).p (1, Coarse, 7).p (1, PenvDepth, 12).p (1, PenvT2, 350).p (1, PenvL2, 0)
                 .flt (1, FLpf, 760, 260).fenv (1, 20, 0, 300, 200, 150).amp (1, 0, 500, 900, 150);
            } },
            { "FM BASS", "BASS", [] (Ed& e) {
                e.c (ToneP::MonoPoly, 0).c (ToneP::Octave, -1).c (ToneP::Struct12, StructXmod).c (ToneP::Xmod12, 70);
                e.va (0, WSin).p (0, Coarse, 12).p (0, AmpLevel, 0).amp (0, 0, 280, 300, 120);
                e.va (1, WSin).flt (1, FLpf, 900, 0).amp (1, 0, 500, 900, 140);
            } },
            { "PLUCK BASS", "BASS", [] (Ed& e) {
                e.c (ToneP::Octave, -1);
                e.va (0, WSqr, 30).vcf (0, VcfP, 300, 400).fenv (0, 50, 0, 220, 0, 120).amp (0, 0, 380, 0, 140);
            } },
            { "WOBBLE BASS", "BASS", [] (Ed& e) {
                e.c (ToneP::MonoPoly, 0).c (ToneP::Octave, -1);
                e.va (0, WSaw).vcf (0, VcfM, 360, 620).lfo1Sync (0, LTri, 5, 0, 45).amp (0, 0, 500, 1023, 140);
                e.va (1, WSqr).p (1, Coarse, -12).p (1, AmpLevel, 70).flt (1, FLpf, 520, 0).amp (1, 0, 500, 1023, 140);
                e.mfx (Mfx::Saturator, { { 0, 50 } });
            } },

            // ------------------------------------------------------------ LEAD
            { "SQUARE LEAD", "LEAD", [] (Ed& e) {
                e.va (0, WSqr, 40).p (0, PwmDepth, 40).p (0, L1Rate, 380).flt (0, FLpf, 760, 120).amp (0, 0, 500, 1023, 320);
            } },
            { "SAW LEAD", "LEAD", [] (Ed& e) {
                e.c (ToneP::MonoPoly, 0).c (ToneP::PortaSw, 1).c (ToneP::PortaTime, 220);
                e.va (0, WSaw).p (0, L1Delay, 500).lfo1 (0, LSin, 560, 6, 0).vcf (0, VcfJP, 740, 300).amp (0, 0, 500, 1023, 300);
                e.va (1, WSaw).p (1, Fine, 7).vcf (1, VcfJP, 740, 300).p (1, L1Delay, 500).lfo1 (1, LSin, 560, 6, 0).amp (1, 0, 500, 1023, 300);
            } },
            { "SYNC LEAD", "LEAD", [] (Ed& e) {
                e.c (ToneP::MonoPoly, 0).c (ToneP::Struct12, StructSync);
                e.va (0, WSaw).p (0, AmpLevel, 0).amp (0, 0, 500, 1023, 280);
                e.va (1, WSaw).p (1, Coarse, 12).p (1, PenvDepth, 12).p (1, PenvL1, 300).p (1, PenvT2, 600).p (1, PenvL2, -100)
                 .p (1, PenvL3, -100).flt (1, FLpf, 820, 200).amp (1, 0, 500, 1023, 280);
                e.mfx (Mfx::Distortion, { { 0, 40 }, { 1, 70 } });
            } },
            { "RING LEAD", "LEAD", [] (Ed& e) {
                e.c (ToneP::Struct12, StructRing).c (ToneP::Ring12, 110);
                e.va (0, WSqr).amp (0, 0, 500, 1023, 280);
                e.va (1, WSaw).p (1, Coarse, 19).p (1, Fine, 8).flt (1, FLpf, 780, 150).amp (1, 0, 500, 1023, 280);
            } },
            { "SUPERSAW LEAD", "LEAD", [] (Ed& e) {
                e.on (0).p (0, OscType, OscSuperSaw).p (0, SsawDetune, 70).flt (0, FLpf, 820, 160).amp (0, 0, 500, 1023, 340);
            } },
            { "WHISTLE", "LEAD", [] (Ed& e) {
                e.c (ToneP::MonoPoly, 0).c (ToneP::PortaSw, 1).c (ToneP::PortaTime, 300).c (ToneP::Octave, 1);
                e.va (0, WSin).p (0, L1Delay, 400).lfo1 (0, LSin, 600, 8, 0).flt (0, FOff, 1023, 0).amp (0, 120, 500, 1023, 360);
            } },
            { "CHIP LEAD", "LEAD", [] (Ed& e) {
                e.va (0, WSqr, 90).flt (0, FOff, 1023, 0).amp (0, 0, 250, 800, 120);
                e.steps (0, 2, 0, 0, { 0, 12, 21, 36 });   // petit arpege : 0, +4, +7, +12 demi-tons
                e.p (0, S1Pitch, 63);
                e.mfx (Mfx::BitCrusher, { { 0, 40 }, { 1, 10 } });
            } },

            // ------------------------------------------------------------ PAD
            { "WARM PAD", "PAD", [] (Ed& e) {
                e.c (ToneP::Level, 85);
                e.va (0, WSaw).vcf (0, VcfJP, 600, 120).lfo1 (0, LTri, 300, 0, 6).amp (0, 560, 600, 900, 640);
                e.va (1, WSqr, 50).p (1, PwmDepth, 60).p (1, Fine, 6).p (1, AmpLevel, 80).vcf (1, VcfJP, 600, 120).amp (1, 560, 600, 900, 640);
            } },
            { "SUPERSAW PAD", "PAD", [] (Ed& e) {
                e.c (ToneP::Level, 80);
                e.on (0).p (0, OscType, OscSuperSaw).p (0, SsawDetune, 90).flt (0, FLpf, 640, 100).amp (0, 600, 600, 1000, 700);
            } },
            { "PWM STRINGS", "PAD", [] (Ed& e) {
                e.c (ToneP::Level, 85);
                e.va (0, WSqr, 30).p (0, PwmDepth, 90).p (0, L1Rate, 420).flt (0, FLpf, 700, 60).amp (0, 480, 600, 1000, 560);
                e.va (1, WSqr, 30).p (1, PwmDepth, 90).p (1, L1Rate, 460).p (1, Fine, -7).flt (1, FLpf, 700, 60).amp (1, 480, 600, 1000, 560);
            } },
            { "NOISE PAD", "PAD", [] (Ed& e) {
                e.c (ToneP::Level, 80);
                e.on (0).p (0, OscType, OscNoise).flt (0, FBpf, 560, 600).lfo1 (0, LRnd, 260, 0, 20).amp (0, 700, 600, 1000, 700);
                e.va (1, WSin).p (1, AmpLevel, 70).amp (1, 600, 600, 1000, 700);
            } },
            { "STEP PAD", "PAD", [] (Ed& e) {
                e.c (ToneP::Level, 85);
                e.va (0, WSaw).vcf (0, VcfM, 420, 520).amp (0, 300, 600, 1000, 500);
                e.steps (0, 2, 50, 0, { 60, 10, 40, -20, 72, 0, 30, -40 });
            } },
            { "DARK DRONE", "PAD", [] (Ed& e) {
                e.c (ToneP::Level, 85).c (ToneP::AnalogFeel, 80);
                e.va (0, WSaw).p (0, Coarse, -12).vcf (0, VcfM, 380, 500).lfo1 (0, LSin, 120, 0, 18).amp (0, 700, 600, 1023, 800);
                e.va (1, WSaw).p (1, Fine, 11).vcf (1, VcfM, 380, 500).lfo1 (1, LSin, 140, 0, 18).amp (1, 700, 600, 1023, 800);
                e.va (2, WSqr).p (2, Coarse, 7).p (2, AmpLevel, 50).flt (2, FLpf, 500, 0).amp (2, 800, 600, 1023, 800);
                e.mfx (Mfx::TapeEcho, { { 5, 45 } });
            } },

            // ------------------------------------------------------------ KEYS / PLUCK
            { "PLUCK", "KEYS", [] (Ed& e) {
                e.va (0, WSaw).flt (0, FLpf, 400, 300, Slope24).fenv (0, 48, 0, 260, 0, 160).amp (0, 0, 420, 0, 300);
                e.va (1, WSqr, 20).p (1, Coarse, 12).p (1, AmpLevel, 50).flt (1, FLpf, 400, 300).fenv (1, 40, 0, 200, 0, 160).amp (1, 0, 300, 0, 260);
            } },
            { "JUNO KEYS", "KEYS", [] (Ed& e) {
                e.va (0, WJuno, 40).p (0, PwmDepth, 30).vcf (0, VcfJP, 560, 160).fenv (0, 26, 0, 420, 300, 300).amp (0, 0, 500, 700, 360);
            } },
            { "BELL", "KEYS", [] (Ed& e) {
                e.c (ToneP::Struct12, StructRing).c (ToneP::Ring12, 100);
                e.va (0, WSin).amp (0, 0, 700, 0, 600);
                e.va (1, WSin).p (1, Coarse, 26).p (1, Fine, 10).flt (1, FOff, 1023, 0).amp (1, 0, 700, 0, 600);
                e.va (2, WSin).p (2, Coarse, 12).p (2, AmpLevel, 60).amp (2, 0, 800, 0, 700);
            } },
            { "ORGAN", "KEYS", [] (Ed& e) {
                e.va (0, WSin2).flt (0, FOff, 1023, 0).amp (0, 0, 300, 1023, 120);
                e.va (1, WSin).p (1, Coarse, 12).p (1, AmpLevel, 80).flt (1, FOff, 1023, 0).amp (1, 0, 300, 1023, 120);
                e.va (2, WSin).p (2, Coarse, 19).p (2, AmpLevel, 50).flt (2, FOff, 1023, 0).amp (2, 0, 300, 1023, 120);
                e.p (0, L1Rate, 640).p (0, L1Amp, 8);
            } },
            { "MARIMBA", "KEYS", [] (Ed& e) {
                e.va (0, WSin).flt (0, FOff, 1023, 0).amp (0, 0, 360, 0, 280);
                e.va (1, WTri).p (1, Coarse, 24).p (1, AmpLevel, 45).flt (1, FOff, 1023, 0).amp (1, 0, 160, 0, 120);
            } },

            // ------------------------------------------------------------ FX
            { "ZAP", "FX", [] (Ed& e) {
                e.va (0, WSqr).p (0, PenvDepth, 12).p (0, PenvL0, 511).p (0, PenvT1, 0).p (0, PenvL1, 511)
                 .p (0, PenvT2, 160).p (0, PenvL2, -511).p (0, PenvL3, -511).flt (0, FLpf, 900, 200).amp (0, 0, 250, 0, 100);
            } },
            { "LASER", "FX", [] (Ed& e) {
                e.c (ToneP::Struct12, StructXmod).c (ToneP::Xmod12, 90);
                e.va (0, WSin).p (0, AmpLevel, 0).p (0, PenvDepth, 12).p (0, PenvL0, 511).p (0, PenvL1, 511).p (0, PenvT2, 300)
                 .p (0, PenvL2, -400).p (0, PenvL3, -400).amp (0, 0, 400, 0, 150);
                e.va (1, WSaw).flt (1, FLpf, 860, 400).amp (1, 0, 400, 0, 150);
                e.mfx (Mfx::Delay, { { 3, 55 }, { 5, 40 } });
            } },
            { "RISER", "FX", [] (Ed& e) {
                e.on (0).p (0, OscType, OscNoise).flt (0, FBpf, 300, 500).fenv (0, 63, 760, 0, 1023, 300).amp (0, 700, 0, 1023, 300);
                e.va (1, WSaw).p (1, PenvDepth, 12).p (1, PenvL0, -511).p (1, PenvT1, 760).p (1, PenvL1, 300).p (1, PenvL2, 300)
                 .p (1, PenvL3, 300).p (1, AmpLevel, 60).flt (1, FLpf, 500, 200).fenv (1, 40, 760, 0, 1023, 300).amp (1, 700, 0, 1023, 300);
            } },
            { "GATED CHORD", "FX", [] (Ed& e) {
                e.on (0).p (0, OscType, OscSuperSaw).p (0, SsawDetune, 60).flt (0, FLpf, 700, 150).amp (0, 0, 500, 1023, 200);
                e.steps (0, 2, 0, 63, { 72, -72, 72, 72, -72, 72, -72, 72 });
            } },
            { "INIT TONE", "INIT", [] (Ed&) {} },
        };


        // ------------------------------------------------------------------ banque etendue
        // Sons simples decrits par une ligne : oscillateurs, filtre, enveloppes, LFO, effet.
        //  w : forme (0 SAW 1 SQR 2 TRI 3 SIN 4 RAMP 5 JUNO 6 TRI2 7 TRI3 8 SIN2, 10 SUPERSAW, 11 NOISE), -1 = aucun
        //  f : filtre  L/B/H = TVF LPF/BPF/HPF, J/M/P = VCF JP/M/P, - = sans
        struct Recipe
        {
            const char* name; const char* cat;
            int w1, w2, c2, f2;
            char f; int cut, res, fenv, fdec;
            int a, d, s, r;
            int mono, oct;
            int lfoRate, lfoPitch, lfoFilter, lfoAmp;
            int uni, mfx, m0;
        };

        const Recipe recipes[] =
        {
            // name              cat        w1  w2  c2   f2  f    cut  res fenv fdec   A    D     S    R   mono oct  lfoR lP lF lA  uni mfx                   m0
            { "DEEP SUB",       "BASS",     3, -1,   0,  0, 'L', 500,   0,  0,   0,   0,  600, 1023, 150, 1, -1,   0, 0, 0, 0,  0, -1,                    0 },
            { "808 BASS",       "BASS",     3,  2,  12,  0, 'L', 600,   0,  0,   0,   0,  760,    0, 500, 1, -1,   0, 0, 0, 0,  0, Mfx::Saturator,       40 },
            { "MOOG BASS",      "BASS",     0,  1, -12,  0, 'M', 420, 500, 40, 300,   0,  450,  800, 120, 1, -1,   0, 0, 0, 0,  0, -1,                    0 },
            { "DIRTY BASS",     "BASS",     0,  0,   0,  8, 'J', 520, 300, 30, 350,   0,  500, 1023, 150, 1, -1,   0, 0, 0, 0,  0, Mfx::Distortion,      50 },
            { "SQUARE BASS",    "BASS",     1, -1,   0,  0, 'P', 480, 300, 30, 280,   0,  500,  900, 120, 1, -1,   0, 0, 0, 0,  0, -1,                    0 },
            { "BUZZ BASS",      "BASS",     4, -1,   0,  0, 'M', 350, 700, 45, 250,   0,  500,  900, 120, 1, -1,   0, 0, 0, 0,  0, Mfx::Fuzz,            60 },
            { "HOLLOW BASS",    "BASS",     2,  1,  12,  0, 'L', 600, 200, 20, 300,   0,  500,  900, 150, 1, -1,   0, 0, 0, 0,  0, -1,                    0 },
            { "RUBBER BASS",    "BASS",     0, -1,   0,  0, 'M', 300, 600, 55, 180,   0,  300,  600, 100, 1, -1,   0, 0, 0, 0,  0, -1,                    0 },
            { "DUB BASS",       "BASS",     3,  2,  12,  0, 'L', 450, 100, 10, 300,   0,  600,  900, 200, 1, -1,   0, 0, 0, 0,  0, Mfx::TapeEcho,        35 },
            { "INDUS BASS",     "BASS",     0,  0, -12, 15, 'J', 500, 600, 40, 300,   0,  500, 1023, 150, 1, -1,   0, 0, 0, 0,  0, Mfx::HmsDistortion,   80 },
            { "TECHNO BASS",    "BASS",     1, -1,   0,  0, 'M', 380, 650, 50, 220,   0,  350,  500, 100, 1, -1,   0, 0, 0, 0,  0, -1,                    0 },
            { "GROWL BASS",     "BASS",     0,  1,   0,  6, 'M', 400, 750, 20, 300,   0,  500, 1023, 150, 1, -1, 600, 0,30, 0,  0, Mfx::Saturator,       70 },
            { "ACID SQUARE",    "BASS",     1, -1,   0,  0, 'M', 330, 800, 50, 300,   0,  420,  800, 120, 1, -1,   0, 0, 0, 0,  0, Mfx::Overdrive,       60 },
            { "SOFT BASS",      "BASS",     2, -1,   0,  0, 'L', 500,   0, 10, 400,  20,  600,  900, 150, 1, -1,   0, 0, 0, 0,  0, -1,                    0 },
            { "FAT BASS",       "BASS",     0, -1,   0,  0, 'J', 600, 200, 25, 300,   0,  500, 1023, 160, 1, -1,   0, 0, 0, 0,  3, -1,                    0 },
            { "PULSE BASS",     "BASS",     1,  2, -12,  0, 'P', 450, 400, 35, 200,   0,  400,  700, 120, 1, -1,   0, 0, 0, 0,  0, -1,                    0 },

            { "MONO LEAD",      "LEAD",     0, -1,   0,  0, 'M', 650, 300, 20, 400,   0,  500, 1023, 250, 1,  0,   0, 0, 0, 0,  0, -1,                    0 },
            { "SOFT LEAD",      "LEAD",     2,  3,  12,  0, 'L', 700, 100,  0,   0,  80,  500, 1023, 350, 1,  0, 560, 5, 0, 0,  0, Mfx::Delay,            30 },
            { "SCREAM LEAD",    "LEAD",     0,  1,   0, 10, 'J', 760, 500, 20, 400,   0,  500, 1023, 250, 1,  0, 600, 4, 0, 0,  0, Mfx::Distortion,      70 },
            { "FIFTH LEAD",     "LEAD",     0,  0,   7,  0, 'J', 700, 250, 20, 400,   0,  500, 1023, 280, 1,  0,   0, 0, 0, 0,  0, -1,                    0 },
            { "OCTAVE LEAD",    "LEAD",     1,  0,  12,  0, 'L', 720, 200, 15, 400,   0,  500, 1023, 280, 1,  0,   0, 0, 0, 0,  0, -1,                    0 },
            { "VIBRATO LEAD",   "LEAD",     1, -1,   0,  0, 'L', 750, 150,  0,   0,   0,  500, 1023, 300, 1,  0, 580,10, 0, 0,  0, -1,                    0 },
            { "BRIGHT SAW",     "LEAD",     0,  0,   0,  7, '-',1023,   0,  0,   0,   0,  500, 1023, 280, 0,  0,   0, 0, 0, 0,  0, -1,                    0 },
            { "SINE LEAD",      "LEAD",     3, -1,   0,  0, '-',1023,   0,  0,   0,  40,  500, 1023, 300, 1,  1, 560, 6, 0, 0,  0, Mfx::TapeEcho,        30 },
            { "TRI LEAD",       "LEAD",     2, -1,   0,  0, 'L', 800,   0,  0,   0,   0,  500, 1023, 280, 1,  0,   0, 0, 0, 0,  0, -1,                    0 },
            { "HOOVER",         "LEAD",    10,  0, -12,  0, 'L', 760, 200, 30, 500, 120,  500, 1023, 300, 1,  0, 300,12, 0, 0,  0, Mfx::Saturator,       50 },
            { "BUZZ LEAD",      "LEAD",     4,  4,   0, 12, 'M', 620, 400, 30, 400,   0,  500, 1023, 250, 1,  0,   0, 0, 0, 0,  0, Mfx::Fuzz,            50 },
            { "DETUNE LEAD",    "LEAD",     0,  0,   0, 14, 'J', 700, 200,  0,   0,   0,  500, 1023, 300, 0,  0,   0, 0, 0, 0,  0, -1,                    0 },
            { "NASAL LEAD",     "LEAD",     0, -1,   0,  0, 'B', 620, 600,  0,   0,   0,  500, 1023, 280, 1,  0, 400, 0,10, 0,  0, -1,                    0 },
            { "CRUSH LEAD",     "LEAD",     1, -1,   0,  0, 'L', 800, 200,  0,   0,   0,  500, 1023, 250, 1,  0,   0, 0, 0, 0,  0, Mfx::BitCrusher,      70 },
            { "ECHO LEAD",      "LEAD",     5, -1,   0,  0, 'J', 680, 200, 15, 400,   0,  500, 1023, 300, 0,  0,   0, 0, 0, 0,  0, Mfx::Delay,            55 },
            { "JUNO LEAD",      "LEAD",     5,  1,  12,  0, 'J', 650, 300, 20, 450,   0,  500, 1023, 300, 1,  0, 540, 5, 0, 0,  0, -1,                    0 },

            { "SOFT PAD",       "PAD",      2,  3,  12,  0, 'L', 600,  60,  0,   0, 600,  600, 1000, 650, 0,  0,   0, 0, 0, 0,  0, -1,                    0 },
            { "DARK PAD",       "PAD",      0,  0,   0,  9, 'M', 360, 300, 10, 700, 650,  600, 1000, 700, 0, -1, 140, 0,10, 0,  0, -1,                    0 },
            { "GLASS PAD",      "PAD",      3,  2,  19,  0, '-',1023,   0,  0,   0, 500,  600, 1000, 650, 0,  0, 300, 0, 0, 6,  0, Mfx::Delay,            35 },
            { "SWEEP PAD",      "PAD",      0,  0,   0,  8, 'J', 380, 500,  0,   0, 600,  600, 1000, 650, 0,  0, 120, 0,40, 0,  0, -1,                    0 },
            { "AIR PAD",        "PAD",     11,  3,   0,  0, 'B', 700, 300,  0,   0, 700,  600, 1000, 700, 0,  0, 200, 0,15, 0,  0, -1,                    0 },
            { "STRING PAD",     "PAD",      0,  0,   0,  8, 'L', 620, 100,  0,   0, 500,  600, 1000, 600, 0,  0, 500, 3, 0, 0,  0, -1,                    0 },
            { "CHOIR PAD",      "PAD",      0,  2,  12,  0, 'B', 560, 400,  0,   0, 600,  600, 1000, 650, 0,  0, 480, 3, 0, 0,  0, -1,                    0 },
            { "LO-FI PAD",      "PAD",      5, -1,   0,  0, 'J', 560, 150,  0,   0, 550,  600, 1000, 600, 0,  0, 260, 2, 0, 0,  0, Mfx::BitCrusher,      40 },
            { "WIDE PAD",       "PAD",      0, -1,   0,  0, 'J', 600, 120,  0,   0, 600,  600, 1000, 650, 0,  0,   0, 0, 0, 0,  4, -1,                    0 },
            { "HALO PAD",       "PAD",     10, -1,   0,  0, 'L', 700, 100,  0,   0, 650,  600, 1000, 750, 0,  0,   0, 0, 0, 0,  0, Mfx::TapeEcho,        45 },
            { "TREMOLO PAD",    "PAD",      1,  0,   0,  7, 'L', 620, 100,  0,   0, 400,  600, 1000, 600, 0,  0, 560, 0, 0,25,  0, -1,                    0 },
            { "SLOW PAD",       "PAD",      0,  2,  -12, 0, 'J', 560, 200,  0,   0, 700,  600, 1000, 800, 0,  0,   0, 0, 0, 0,  0, -1,                    0 },
            { "EVOLVE PAD",     "PAD",      4,  1,   7,  0, 'M', 420, 450, 20, 900, 700,  800, 1000, 750, 0,  0,  90, 0,25, 0,  0, Mfx::Delay,            30 },
            { "COLD PAD",       "PAD",      2,  2,  12,  9, 'H', 300, 200,  0,   0, 600,  600, 1000, 650, 0,  0, 200, 0, 0, 0,  0, -1,                    0 },
            { "SPACE PAD",      "PAD",     10,  3, -12,  0, 'L', 640, 150,  0,   0, 700,  600, 1000, 750, 0,  0, 150, 0,12, 0,  0, Mfx::Delay,            50 },
            { "DUST PAD",       "PAD",     11,  0,   0,  0, 'L', 520, 250,  0,   0, 650,  600, 1000, 700, 0,  0, 200, 0, 0, 0,  0, Mfx::LofiCompress,      0 },

            { "E-PIANO",        "KEYS",     3,  3,  12,  4, '-',1023,   0,  0,   0,   0,  650,    0, 450, 0,  0, 560, 0, 0, 8,  0, -1,                    0 },
            { "CLAV",           "KEYS",     1, -1,   0,  0, 'H', 400, 300,  0,   0,   0,  380,    0, 120, 0,  0,   0, 0, 0, 0,  0, Mfx::Overdrive,       30 },
            { "HARPSI",         "KEYS",     0,  1,  12,  0, 'H', 350, 100,  0,   0,   0,  500,    0, 250, 0,  0,   0, 0, 0, 0,  0, -1,                    0 },
            { "VIBES",          "KEYS",     3,  3,  24,  0, '-',1023,   0,  0,   0,   0,  700,    0, 600, 0,  0, 520, 0, 0,15,  0, -1,                    0 },
            { "TOY PIANO",      "KEYS",     2,  3,  24,  3, '-',1023,   0,  0,   0,   0,  420,    0, 300, 0,  0,   0, 0, 0, 0,  0, -1,                    0 },
            { "SOFT KEYS",      "KEYS",     2,  0,  12,  0, 'L', 480, 100, 20, 400,   0,  600,  300, 400, 0,  0,   0, 0, 0, 0,  0, -1,                    0 },
            { "STAB",           "KEYS",     0,  0,   0,  7, 'J', 500, 300, 40, 250,   0,  300,    0, 200, 0,  0,   0, 0, 0, 0,  0, Mfx::Delay,            30 },
            { "HOUSE ORGAN",    "KEYS",     1,  1,  12,  0, 'L', 700, 100,  0,   0,   0,  300, 1023, 120, 0,  0,   0, 0, 0, 0,  0, -1,                    0 },
            { "PERC ORGAN",     "KEYS",     8,  3,  19,  0, '-',1023,   0,  0,   0,   0,  400,  700, 120, 0,  0,   0, 0, 0, 0,  0, -1,                    0 },
            { "DIGI KEYS",      "KEYS",     7,  6,  12,  0, 'L', 760, 100, 15, 300,   0,  500,  400, 300, 0,  0,   0, 0, 0, 0,  0, -1,                    0 },
            { "MUTED KEYS",     "KEYS",     1,  2,  12,  0, 'L', 380, 100, 25, 200,   0,  250,    0, 150, 0,  0,   0, 0, 0, 0,  0, -1,                    0 },
            { "CHORD STAB",     "KEYS",    10, -1,   0,  0, 'L', 560, 200, 35, 280,   0,  320,    0, 220, 0,  0,   0, 0, 0, 0,  0, Mfx::TapeEcho,        35 },

            { "SAW PLUCK",      "PLUCK",    0, -1,   0,  0, 'L', 380, 250, 50, 220,   0,  380,    0, 260, 0,  0,   0, 0, 0, 0,  0, -1,                    0 },
            { "SQUARE PLUCK",   "PLUCK",    1, -1,   0,  0, 'P', 360, 300, 45, 200,   0,  360,    0, 240, 0,  0,   0, 0, 0, 0,  0, -1,                    0 },
            { "SINE PLUCK",     "PLUCK",    3,  3,  12,  0, '-',1023,   0,  0,   0,   0,  320,    0, 260, 0,  0,   0, 0, 0, 0,  0, Mfx::Delay,            35 },
            { "KALIMBA",        "PLUCK",    3,  2,  28,  0, '-',1023,   0,  0,   0,   0,  420,    0, 360, 0,  0,   0, 0, 0, 0,  0, -1,                    0 },
            { "HARP PLUCK",     "PLUCK",    2,  0,  12,  0, 'L', 520, 100, 30, 400,   0,  600,    0, 500, 0,  0,   0, 0, 0, 0,  0, -1,                    0 },
            { "PIZZ",           "PLUCK",    0,  0,   0,  6, 'L', 420, 100, 30, 160,   0,  260,    0, 180, 0,  0,   0, 0, 0, 0,  0, -1,                    0 },
            { "DIGI PLUCK",     "PLUCK",    7, -1,   0,  0, 'M', 400, 500, 50, 180,   0,  300,    0, 200, 0,  0,   0, 0, 0, 0,  0, Mfx::BitCrusher,      30 },
            { "RESO PLUCK",     "PLUCK",    0, -1,   0,  0, 'M', 320, 850, 55, 240,   0,  360,    0, 240, 0,  0,   0, 0, 0, 0,  0, -1,                    0 },
            { "DUB PLUCK",      "PLUCK",    1,  2,  12,  0, 'L', 420, 200, 40, 220,   0,  300,    0, 220, 0,  0,   0, 0, 0, 0,  0, Mfx::TapeEcho,        50 },
            { "WOOD PLUCK",     "PLUCK",    2,  3,  19,  0, 'L', 720, 300, 20, 250,   0,  320,    0, 220, 0,  0,   0, 0, 0, 0,  0, -1,                    0 },

            { "STRINGS",        "STRINGS",  0,  0,   0,  9, 'L', 640,  80,  0,   0, 420,  600, 1000, 550, 0,  0, 520, 3, 0, 0,  0, -1,                    0 },
            { "SLOW STRINGS",   "STRINGS",  0,  0,  12,  6, 'L', 560,  80,  0,   0, 750,  600, 1000, 700, 0,  0, 500, 3, 0, 0,  0, -1,                    0 },
            { "BRASS",          "STRINGS",  0,  0,   0,  7, 'J', 420, 200, 35, 450, 120,  600,  900, 300, 0,  0,   0, 0, 0, 0,  0, -1,                    0 },
            { "SOFT BRASS",     "STRINGS",  0,  1,   0,  0, 'L', 450, 100, 25, 500, 200,  600,  900, 350, 0,  0,   0, 0, 0, 0,  0, -1,                    0 },
            { "SYNTH BRASS",    "STRINGS",  5,  0,   0,  8, 'J', 400, 300, 45, 400,  60,  600,  850, 300, 0,  0,   0, 0, 0, 0,  2, -1,                    0 },
            { "ORCH HIT",       "STRINGS", 10,  0, -12,  0, 'L', 700, 100, 30, 200,   0,  300,    0, 250, 0,  0,   0, 0, 0, 0,  0, -1,                    0 },

            { "SINE BELL",      "BELL",     3,  3,  24,  7, '-',1023,   0,  0,   0,   0,  750,    0, 700, 0,  0,   0, 0, 0, 0,  0, Mfx::Delay,            30 },
            { "CRYSTAL",        "BELL",     3,  2,  31,  0, '-',1023,   0,  0,   0,   0,  700,    0, 650, 0,  1,   0, 0, 0, 0,  0, Mfx::TapeEcho,        40 },
            { "GAMELAN",        "BELL",     2,  3,  15,  0, 'B', 700, 200,  0,   0,   0,  600,    0, 550, 0,  0,   0, 0, 0, 0,  0, -1,                    0 },
            { "CHIME",          "BELL",     3,  3,  19, 10, '-',1023,   0,  0,   0,   0,  800,    0, 800, 0,  1,   0, 0, 0, 0,  0, -1,                    0 },
            { "GLOCK",          "BELL",     2,  3,  24,  0, '-',1023,   0,  0,   0,   0,  500,    0, 400, 0,  1,   0, 0, 0, 0,  0, -1,                    0 },
            { "METAL BELL",     "BELL",     1,  1,  18, 20, 'B', 640, 400,  0,   0,   0,  650,    0, 600, 0,  0,   0, 0, 0, 0,  0, Mfx::RingMod,         40 },

            { "SEQ SAW",        "SEQ",      0, -1,   0,  0, 'J', 420, 400, 45, 180,   0,  220,    0, 150, 0,  0,   0, 0, 0, 0,  0, Mfx::Delay,            30 },
            { "SEQ SQUARE",     "SEQ",      1, -1,   0,  0, 'P', 400, 400, 45, 160,   0,  200,    0, 140, 0,  0,   0, 0, 0, 0,  0, -1,                    0 },
            { "SEQ ACID",       "SEQ",      0, -1,   0,  0, 'M', 300, 850, 55, 200,   0,  300,  400, 100, 1, -1,   0, 0, 0, 0,  0, Mfx::Overdrive,       50 },
            { "SEQ BLIP",       "SEQ",      3, -1,   0,  0, '-',1023,   0,  0,   0,   0,  120,    0, 100, 0,  1,   0, 0, 0, 0,  0, -1,                    0 },
            { "SEQ PERC",       "SEQ",     11,  3,   0,  0, 'B', 600, 500, 40, 100,   0,  150,    0, 100, 0,  0,   0, 0, 0, 0,  0, -1,                    0 },
            { "SEQ CRUSH",      "SEQ",      1,  0,  12,  0, 'L', 600, 300, 30, 180,   0,  220,    0, 150, 0,  0,   0, 0, 0, 0,  0, Mfx::BitCrusher,      60 },
            { "SEQ DELAY",      "SEQ",      0, -1,   0,  0, 'L', 640, 300, 40, 300,   0,  380,    0, 260, 0,  0,   0, 0, 0, 0,  0, Mfx::Delay,            60 },
            { "SEQ GATE",       "SEQ",     10, -1,   0,  0, 'L', 620, 200,  0,   0,   0,  500, 1023, 200, 0,  0, 760, 0, 0,60,  0, -1,                    0 },

            { "NOISE SWEEP",    "FX",      11, -1,   0,  0, 'B', 300, 700,  0,   0, 300,  600, 1023, 500, 0,  0,  90, 0,60, 0,  0, -1,                    0 },
            { "WIND",           "FX",      11, -1,   0,  0, 'L', 500, 500,  0,   0, 600,  600, 1023, 700, 0,  0, 120, 0,35,10,  0, -1,                    0 },
            { "DRONE NOISE",    "FX",      11,  0, -24,  0, 'M', 400, 600,  0,   0, 500,  600, 1023, 700, 0,  0, 100, 0,20, 0,  0, Mfx::TapeEcho,        40 },
            { "SIREN",          "FX",       1, -1,   0,  0, 'L', 800, 100,  0,   0,   0,  500, 1023, 300, 1,  0, 380,63, 0, 0,  0, -1,                    0 },
            { "SCI-FI",         "FX",       3,  1,  13,  0, 'B', 650, 600,  0,   0,   0,  500, 1023, 400, 0,  0, 700,30,30, 0,  0, Mfx::Delay,            45 },
            { "BLEEPS",         "FX",       1,  3,  31,  0, '-',1023,   0,  0,   0,   0,  100,    0,  80, 0,  1, 820,40, 0, 0,  0, Mfx::BitCrusher,      50 },
            { "STATIC",         "FX",      11, -1,   0,  0, 'H', 600, 200,  0,   0,   0,  500, 1023, 200, 0,  0,   0, 0, 0, 0,  0, Mfx::BitCrusher,      90 },
            { "DARK HIT",       "FX",       0, 11, -12,  0, 'M', 500, 400, 40, 400,   0,  700,    0, 600, 0, -1,   0, 0, 0, 0,  0, Mfx::HmsDistortion,   60 },
        };

        void buildRecipe (Ed& e, const Recipe& r)
        {
            e.c (ToneP::Octave, r.oct);
            if (r.mono) e.c (ToneP::MonoPoly, 0);
            if (r.uni > 0) e.c (ToneP::UnisonSw, 1).c (ToneP::UnisonSize, r.uni).c (ToneP::UnisonDetune, 12);

            auto osc = [&] (int p, int w)
            {
                if (w == 10)      e.on (p).p (p, OscType, OscSuperSaw).p (p, SsawDetune, 70);
                else if (w == 11) e.on (p).p (p, OscType, OscNoise);
                else              e.va (p, w);
                switch (r.f)
                {
                    case 'L': e.flt (p, FLpf, r.cut, r.res); break;
                    case 'B': e.flt (p, FBpf, r.cut, r.res); break;
                    case 'H': e.flt (p, FHpf, r.cut, r.res); break;
                    case 'J': e.vcf (p, VcfJP, r.cut, r.res); break;
                    case 'M': e.vcf (p, VcfM, r.cut, r.res); break;
                    case 'P': e.vcf (p, VcfP, r.cut, r.res); break;
                    default:  e.flt (p, FOff, 1023, 0); break;
                }
                if (r.fenv != 0) e.fenv (p, r.fenv, 0, r.fdec, 0, juce::jmax (100, r.r));
                e.amp (p, r.a, r.d, r.s, r.r);
                if (r.lfoRate > 0) e.lfo1 (p, LTri, r.lfoRate, r.lfoPitch, r.lfoFilter, r.lfoAmp);
            };

            osc (0, r.w1);
            if (r.w2 >= 0)
            {
                osc (1, r.w2);
                e.p (1, Coarse, r.c2).p (1, Fine, r.f2).p (1, AmpLevel, 80);
            }

            if (r.mfx >= 0)
            {
                if (r.mfx == Mfx::Delay)         e.mfx (r.mfx, { { 3, 35 }, { 5, r.m0 } });
                else if (r.mfx == Mfx::TapeEcho) e.mfx (r.mfx, { { 5, r.m0 } });
                else if (r.mfx == Mfx::LofiCompress) e.mfx (r.mfx);
                else                             e.mfx (r.mfx, { { 0, r.m0 } });
            }
        }


        // ------------------------------------------------------------------ banque sombre (v0.9)
        // Chaque son tient en une ligne : reglages globaux, puis un bloc par partial apres chaque " | ".
        struct DarkSpec { const char* cat; const char* name; const char* spec; };

        const DarkSpec darkSpecs[] =
        {
            { "DARK BASS", "SUB RUMBLE", "mono oct=-1 | sin amp=0:600:1023:200 nof | tri c=12 lvl=40 drv=soft:30 nof" },
            { "DARK BASS", "REESE", "mono oct=-1 mfx=sat:50 | saw f=-12 jp=420:200 | saw f=12 jp=420:200" },
            { "DARK BASS", "FM GROWL BASS", "mono oct=-1 | fm r=1 i=60 fb=70 fe=50 fd=400 mf=500:400 env=20:0:400:300:200 drv=soft:40" },
            { "DARK BASS", "DIRT SUB", "mono oct=-1 | sin drv=fold:50 lpf=380:100" },
            { "DARK BASS", "WT GROWL", "mono oct=-1 | wt:GROWL pos=40 wl=40 lfo=520:0:0:0 mf=600:500 drv=soft:30" },
            { "DARK BASS", "RUST BASS", "mono oct=-1 mfx=hms:70 | sqr drv=hard:60 mf=380:650 env=35:0:300:200:150" },
            { "DARK BASS", "SYNC GRIND", "mono oct=-1 | wt:SYNC pos=20 we=40 env=0:0:500:300:200 jp=700:200" },
            { "DARK BASS", "FOLD BASS", "mono oct=-1 | tri drv=fold:80 lpf=450:200 env=25:0:350:300:200" },
            { "DARK BASS", "BITE BASS", "mono oct=-1 | saw mf=250:800 env=45:0:220:100:100 drv=soft:50" },
            { "DARK BASS", "DARK 808", "mono oct=-1 | sin pe=7:150 amp=0:900:0:600 drv=soft:40 nof" },
            { "DARK BASS", "TECHNO RUMBLE", "mono oct=-1 mfx=tape:40 | sin amp=0:500:600:250 nof | noise:brown lvl=60 lpf=200:400" },
            { "DARK BASS", "FM SUB", "mono oct=-1 | fm r=0.5 i=30 fb=20 nof" },
            { "DARK BASS", "CRUSH BASS", "mono oct=-1 | sqr drv=bit:70 lpf=500:300" },
            { "DARK BASS", "HOLLOW SUB", "mono oct=-1 | wt:HOLLOW pos=30 lpf=420:100" },
            { "DARK BASS", "PULSE GRIND", "mono oct=-1 | wt:PULSE pos=90 wl=30 lfo=300:0:0:0 mf=500:600 drv=hard:40" },
            { "DARK BASS", "MOAN BASS", "mono oct=-1 | saw form=300:500 lfo=180:0:20:0 | sin c=-12 lvl=70 nof" },
            { "DARK BASS", "TORN BASS", "mono oct=-1 s12=xmod xmod12=70 | sqr nof | saw c=7 mf=450:500 drv=soft:50" },
            { "DARK BASS", "ACID DARK", "mono oct=-1 mfx=dist:50 | saw mf=200:900 env=50:0:250:80:100 drv=hard:30" },
            { "DARK BASS", "DEEP REESE", "mono oct=-1 uni=4 | saw jp=300:150 drv=soft:20 | sin c=-12 lvl=80 nof" },
            { "DARK BASS", "WOBBLE DARK", "mono oct=-1 | wt:SAW>SQR pos=60 mf=380:600 lfos=5:0:40:0" },
            { "DARK BASS", "KNOCK BASS", "mono oct=-1 | fm r=2 i=20 fe=90 fd=120 amp=0:450:0:300 nof" },
            { "DARK BASS", "SAW SUB DIRT", "mono oct=-1 | saw lpf=300:300 drv=soft:70 | sin c=-12 lvl=70 nof" },
            { "DARK BASS", "IRON BASS", "mono oct=-1 | metal:ANVIL br=30 dc=60 amp=0:700:400:200 lvl=70 nof | sin lvl=90 nof" },
            { "DARK BASS", "GRIT BASS", "mono oct=-1 | wt:CRUSH pos=70 mf=500:500 drv=fold:30" },
            { "DARK BASS", "PHASE BASS", "mono oct=-1 mfx=phaser:0 | saw jp=500:300" },
            { "INDUS", "STEEL HIT", "| metal:PLATE br=80 dc=60 amp=0:700:0:600 nof drv=soft:30" },
            { "INDUS", "PIPE KNOCK", "| metal:PIPE br=50 dc=50 amp=0:600:0:500 nof" },
            { "INDUS", "ANVIL", "| metal:ANVIL br=90 dc=70 amp=0:800:0:700 nof" },
            { "INDUS", "SHEET METAL", "| noise:metal amp=0:500:0:400 bpf=600:400 | metal:TIN br=70 dc=55 lvl=80 nof" },
            { "INDUS", "FACTORY STAB", "mfx=hms:60 | saw drv=hard:70 mf=450:500 env=40:0:250:0:200 amp=0:350:0:200" },
            { "INDUS", "PISTON", "| noise:brown amp=0:200:0:150 lpf=300:700 env=40:0:150:0:100 | sin pe=12:120 amp=0:250:0:200 nof" },
            { "INDUS", "SCRAP STAB", "| wt:METAL pos=80 drv=fold:50 amp=0:550:0:400 jp=820:400" },
            { "INDUS", "CHAIN", "mfx=delay:30 | metal:CRACKED br=100 dc=40 inh=80 amp=0:500:0:400 nof" },
            { "INDUS", "RUSTY BELL", "| metal:CRACKED br=50 dc=90 inh=60 amp=0:900:0:800 nof" },
            { "INDUS", "IMPACT", "oct=-1 | noise:white amp=0:500:0:400 lpf=500:300 env=60:0:200:0:200 | sin pe=12:200 amp=0:600:0:400 drv=soft:60 nof" },
            { "INDUS", "GRINDER", "| noise:crackle amp=0:600:1023:300 bpf=500:600 lfo=700:0:30:0 drv=hard:40" },
            { "INDUS", "DRILL", "mono | sqr lfo=900:20:0:0 drv=hard:60 lpf=600:300" },
            { "INDUS", "STEAM", "| noise:pink amp=100:500:600:400 hpf=500:300 lfo=200:0:20:0" },
            { "INDUS", "HAMMER", "| metal:BAR br=60 dc=40 amp=0:400:0:300 nof | noise:white lvl=60 amp=0:100:0:100 bpf=700:300" },
            { "INDUS", "CLANG", "| metal:GONG br=80 dc=60 inh=40 amp=0:700:0:600 nof drv=soft:40" },
            { "INDUS", "RIVET", "| fm r=3.14 i=90 fe=80 fd=60 amp=0:200:0:150 nof" },
            { "INDUS", "BOLT", "| fm r=5.40 i=70 fb=40 amp=0:300:0:200 hpf=300:200" },
            { "INDUS", "MACHINE STAB", "| saw drv=fold:60 form=500:600 amp=0:350:0:250 | sqr c=7 drv=hard:50 lpf=500:400 amp=0:350:0:250" },
            { "INDUS", "COMB HIT", "| noise:white amp=0:400:0:300 comb=500:900 kf=100" },
            { "INDUS", "TUNED NOISE", "| noise:white comb=500:960 kf=100 amp=0:600:800:400" },
            { "INDUS", "METAL GRIND", "mfx=dist:40 | wt:METAL pos=60 wl=60 lfo=600:0:0:0 drv=hard:70 jp=650:400" },
            { "INDUS", "FURNACE", "| noise:brown amp=300:600:1023:500 lpf=350:500 lfo=150:0:30:0 | noise:crackle lvl=60 bpf=600:300" },
            { "INDUS", "CONVEYOR", "mono | sqr drv=bit:60 lfos=2:0:0:40 lpf=600:300" },
            { "INDUS", "SIGNAL", "| sin lfos=2:0:0:63 drv=hard:50 nof" },
            { "INDUS", "BROKEN RADIO", "mfx=lofi:0 | wt:NOISE pos=50 wl=63 lfo=800:0:0:0 bpf=600:500 drv=bit:50" },
            { "DRONE", "DEEP DRONE", "mfx=tape:40 | saw amp=600:600:1023:800 jp=300:300 lfo=60:0:30:0 | saw f=8 c=-12 amp=600:600:1023:800 jp=300:300" },
            { "DRONE", "WT DRIFT", "| wt:FORMANT wl=50 lfo=40:0:0:0 amp=500:600:1023:800 lpf=500:200 | wt:FORMANT c=-12 pos=60 wl=-40 lfo=55:0:0:0 amp=500:600:1023:800 lpf=500:200" },
            { "DRONE", "ABYSS", "oct=-1 | sin amp=700:600:1023:900 nof | noise:brown lvl=70 amp=700:600:1023:900 lpf=250:300 lfo=30:0:30:0" },
            { "DRONE", "CATHEDRAL", "mfx=delay:50 | wt:HOLLOW pos=50 amp=600:600:1023:900 lpf=600:100 | tri c=12 f=6 amp=600:600:1023:900 lvl=60 nof" },
            { "DRONE", "BOWED METAL", "| str exc=scrape br=40 dc=120 amp=500:600:1023:800 lpf=600:200" },
            { "DRONE", "VOID", "| noise:pink amp=800:600:1023:900 comb=300:900 kf=100 lfo=30:0:20:0" },
            { "DRONE", "ROT", "| wt:GROWL pos=30 wl=63 lfo=25:0:0:0 amp=600:600:1023:800 mf=400:400 drv=soft:30" },
            { "DRONE", "ASH", "| noise:crackle amp=500:600:1023:800 lpf=400:200 | sin c=-12 amp=600:600:1023:800 nof lvl=60" },
            { "DRONE", "HAUNTED", "| saw form=400:600 lfo=40:4:30:0 amp=600:600:1023:800 | saw f=10 form=500:600 lfo=50:-4:-30:0 amp=600:600:1023:800" },
            { "DRONE", "DEAD SIGNAL", "| fm r=1.41 i=50 fb=40 amp=600:600:1023:800 lpf=500:300" },
            { "DRONE", "UNDERWORLD", "oct=-1 | wt:SAW>SQR pos=20 we=40 env=0:800:600:800:900 amp=700:600:1023:900 jp=280:400" },
            { "DRONE", "GLASS FOG", "mfx=delay:50 | sin c=24 amp=700:600:1023:900 lfo=60:0:0:20 nof lvl=60 | noise:pink amp=700:600:1023:900 bpf=700:600 lvl=70" },
            { "DRONE", "PRESSURE", "oct=-1 | saw amp=800:600:1023:900 lpf=200:500 lfo=20:0:40:0 drv=soft:40" },
            { "DRONE", "BLACK SUN", "mfx=tape:40 | wt:METAL pos=30 wl=50 lfo=30:0:0:0 amp=700:600:1023:900 lpf=450:300" },
            { "DRONE", "TIDE", "| noise:brown amp=600:600:1023:800 lpf=400:300 lfo=40:0:40:0 | noise:pink amp=600:600:1023:800 hpf=600:200 lfo=35:0:0:30 lvl=50" },
            { "DRONE", "IRON LUNG", "| saw lfo=50:0:0:50 amp=500:600:1023:800 form=300:500 drv=soft:20" },
            { "DRONE", "SHIVER", "| ss det=90 amp=600:600:1023:800 lpf=450:300 lfo=600:3:0:0 | sin c=-12 nof lvl=60 amp=600:600:1023:800" },
            { "DRONE", "HOLLOW CHOIR", "| wt:FORMANT pos=70 wl=30 lfo=50:0:0:0 form=500:500 amp=600:600:1023:800" },
            { "DRONE", "DUST STORM", "mfx=phaser:0 | noise:white amp=700:600:1023:800 bpf=400:500 lfo=30:0:50:0" },
            { "DRONE", "SUNKEN", "mfx=chorus:0 | tri amp=600:600:1023:800 lpf=350:200 | tri c=-12 f=4 nof amp=600:600:1023:800" },
            { "DRONE", "GRAVE", "oct=-2 | wt:RESO pos=40 wl=30 lfo=30:0:0:0 amp=600:600:1023:900 lpf=400:200" },
            { "DRONE", "RITUAL", "| metal:GONG br=40 dc=127 amp=0:600:1023:900 nof | sin c=-12 amp=600:600:1023:900 nof lvl=60" },
            { "DRONE", "LOST STATION", "mfx=lofi:0 | wt:DIGITAL pos=60 wl=60 lfo=20:0:0:0 amp=600:600:1023:800 lpf=600:300" },
            { "DRONE", "FROZEN", "mfx=delay:50 | fm r=2.76 i=30 fe=20 fd=900 amp=700:600:1023:900 nof" },
            { "DRONE", "NIGHT ENGINE", "| saw lfos=11:0:20:0 amp=600:600:1023:800 jp=350:400 | noise:brown lvl=50 lpf=250:200 amp=600:600:1023:800" },
            { "METAL", "DARK BELL", "| metal:BELL br=40 dc=90 amp=0:900:0:800 nof" },
            { "METAL", "CRACKED BELL", "| metal:CRACKED br=60 dc=85 inh=50 amp=0:900:0:800 nof" },
            { "METAL", "GONG", "oct=-1 | metal:GONG br=60 dc=110 amp=0:1000:0:900 nof" },
            { "METAL", "PLATE", "| metal:PLATE br=70 dc=80 amp=0:800:0:700 nof" },
            { "METAL", "TUBE", "| metal:PIPE br=60 dc=75 amp=0:800:0:700 nof" },
            { "METAL", "MARIMBA DARK", "| metal:BAR br=30 dc=60 amp=0:600:0:500 nof" },
            { "METAL", "TIN CAN", "| metal:TIN br=90 dc=40 amp=0:400:0:300 nof" },
            { "METAL", "ANVIL BELL", "| metal:ANVIL br=50 dc=80 amp=0:800:0:700 nof" },
            { "METAL", "FM BELL DARK", "| fm r=3.59 i=50 fe=50 fd=500 amp=0:900:0:800 nof" },
            { "METAL", "FM GONG", "oct=-1 | fm r=1.41 i=70 fb=20 fe=60 fd=700 amp=0:1000:0:900 nof" },
            { "METAL", "TOLL", "oct=-1 mfx=delay:30 | metal:BELL br=30 dc=120 amp=0:1023:0:900 nof" },
            { "METAL", "KALIMBA DARK", "| str exc=click br=40 dc=60 amp=0:700:0:500 lpf=700:100" },
            { "METAL", "STEEL DRUM", "| metal:PLATE br=40 dc=60 inh=20 amp=0:600:0:500 lpf=700:200" },
            { "METAL", "CHIME DARK", "oct=1 | metal:TIN br=50 dc=100 amp=0:900:0:800 nof" },
            { "METAL", "RUST PERC", "| metal:CRACKED br=80 dc=40 inh=100 amp=0:400:0:300 drv=soft:40 nof" },
            { "METAL", "BOWL", "| metal:BELL br=20 dc=127 inh=10 amp=0:1023:0:900 nof" },
            { "METAL", "SCRAP PERC", "| metal:TIN br=100 dc=30 inh=127 amp=0:300:0:200 drv=hard:30 nof" },
            { "METAL", "GLASS HIT", "oct=1 | fm r=7.13 i=40 fe=60 fd=200 amp=0:500:0:400 nof" },
            { "METAL", "CYMBAL TONE", "| noise:metal amp=0:700:0:600 hpf=600:200" },
            { "METAL", "COWBELL DARK", "| noise:metal c=-12 amp=0:300:0:200 bpf=500:500" },
            { "METAL", "PING", "| sin amp=0:300:0:250 nof | metal:BELL br=70 dc=30 lvl=70 nof" },
            { "METAL", "VIBES DARK", "| metal:BAR br=40 dc=90 amp=0:900:0:800 lfo=560:0:0:15 nof" },
            { "METAL", "BELL TREE", "oct=1 mfx=delay:40 | metal:BELL br=90 dc=70 inh=30 amp=0:700:0:600 nof" },
            { "METAL", "BRASS PIPE", "| metal:PIPE br=90 dc=50 amp=0:500:0:400 drv=soft:30 nof" },
            { "METAL", "SPRING", "mfx=delay:30 | str exc=click br=90 dc=70 st=120 amp=0:600:0:500 nof" },
            { "DIST LEAD", "SCREAMER", "mono mfx=dist:50 | saw drv=hard:70 jp=650:500 lfo=560:4:0:0" },
            { "DIST LEAD", "FOLD LEAD", "mono | tri drv=fold:90 lpf=700:200" },
            { "DIST LEAD", "BITCRUSH LEAD", "mono | sqr drv=bit:80 lpf=800:200" },
            { "DIST LEAD", "SYNC SCREAM", "mono | wt:SYNC pos=60 wl=40 lfo=300:0:0:0 drv=soft:60 jp=700:400" },
            { "DIST LEAD", "FUZZ LEAD", "mono mfx=fuzz:80 | sqr lpf=600:300" },
            { "DIST LEAD", "ACID SCREAM", "mono | saw mf=350:950 env=50:0:250:100:150 drv=hard:60" },
            { "DIST LEAD", "TORTURED", "mono s12=ring ring12=127 | sqr drv=hard:50 nof | saw c=7 f=13 drv=soft:40 lpf=700:300" },
            { "DIST LEAD", "WAIL", "mono | saw form=500:700 lfo=500:6:30:0 drv=soft:50" },
            { "DIST LEAD", "RAZOR", "mono | wt:PULSE pos=110 drv=hard:60 hpc=200 jp=800:300" },
            { "DIST LEAD", "FM SCREAM", "mono | fm r=2 i=90 fb=100 jp=700:300 drv=soft:30" },
            { "DIST LEAD", "GRIT LEAD", "mono | wt:CRUSH pos=90 drv=bit:40 lpf=750:300" },
            { "DIST LEAD", "SIREN LEAD", "mono porta=300 | sqr drv=soft:60 lpf=700:400 lfo=450:8:0:0" },
            { "DIST LEAD", "DEMON", "mono oct=-1 mfx=hms:60 | saw drv=fold:60 mf=500:700 | sqr c=-12 drv=hard:50 nof lvl=70" },
            { "DIST LEAD", "NEEDLE", "mono oct=1 | sin drv=hard:90 hpc=300 nof" },
            { "DIST LEAD", "BUZZSAW", "mono uni=3 | saw drv=hard:50 jp=650:300" },
            { "DIST LEAD", "METAL LEAD", "mono | wt:METAL pos=100 drv=soft:50 jp=650:400 lfo=500:4:0:0" },
            { "DIST LEAD", "HOWL", "mono porta=200 | saw comb=500:900 kf=100 drv=soft:40 lfo=480:5:0:0" },
            { "DIST LEAD", "SHRIEK", "mono oct=1 | fm r=3 i=100 fb=80 drv=hard:40 lpf=800:300" },
            { "DIST LEAD", "DIRTY SQUARE", "mono | sqr pw=60 pwm=60 lfo=200:0:0:0 drv=soft:70 mf=500:500" },
            { "DIST LEAD", "BLOWN", "mono mfx=fuzz:50 | saw drv=fold:40 lpf=650:300" },
            { "DIST LEAD", "CORRODE", "mono | wt:GROWL pos=90 drv=bit:50 jp=650:400" },
            { "DIST LEAD", "SAWBLADE", "mono | ss det=80 drv=hard:40 lpf=750:300" },
            { "DIST LEAD", "OVERLOAD", "mono | sqr drv=hard:100 lpf=500:500 env=30:0:300:300:200" },
            { "DIST LEAD", "STATIC LEAD", "mono | saw drv=bit:60 hpc=300 nof | noise:crackle lvl=60 nof" },
            { "DIST LEAD", "VENOM", "mono | fm r=1.5 i=80 fb=60 fe=40 fd=300 drv=soft:50 mf=600:600" },
            { "FM DARK", "FM EP DARK", "| fm r=1 i=30 fe=60 fd=400 amp=0:800:300:500 lpf=600:100" },
            { "FM DARK", "FM CLAV", "| fm r=3 i=60 fe=40 fd=150 amp=0:400:0:200 nof" },
            { "FM DARK", "FM BRASS", "| fm r=1 i=20 fe=60 fd=300 amp=80:500:800:300 lpf=650:200" },
            { "FM DARK", "FM ORGAN", "| fm r=2 i=25 amp=0:500:1023:200 nof | fm r=4 i=10 c=12 lvl=60 amp=0:500:1023:200 nof" },
            { "FM DARK", "FM GLASS", "| fm r=7 i=40 fe=40 fd=600 amp=0:900:0:800 nof" },
            { "FM DARK", "FM METAL PAD", "| fm r=2.76 i=40 fb=30 amp=600:600:1023:800 lpf=600:200" },
            { "FM DARK", "FM DECAY PAD", "| fm r=1.5 i=10 fe=80 fd=900 amp=500:600:1023:800 nof" },
            { "FM DARK", "FM TOLL", "oct=-1 mfx=delay:30 | fm r=1.41 i=50 fe=50 fd=800 amp=0:1023:0:900 nof" },
            { "FM DARK", "FM BASS STAB", "mono oct=-1 | fm r=1 i=50 fb=40 fe=60 fd=200 amp=0:400:0:200 lpf=500:300" },
            { "FM DARK", "FM HARSH", "| fm r=11 i=80 fb=60 amp=0:600:600:300 lpf=650:200" },
            { "FM DARK", "FM GROWL PAD", "| fm r=0.5 i=60 fb=80 amp=500:600:1023:700 lfo=60:0:30:0 mf=450:400" },
            { "FM DARK", "FM NOISE", "| fm r=13 i=127 fb=127 amp=0:500:500:300 bpf=600:300" },
            { "FM DARK", "FM DRONE", "| fm r=1.73 i=40 fb=30 amp=700:600:1023:900 lpf=550:200 | fm r=2.24 c=-12 i=30 amp=700:600:1023:900 lpf=550:200" },
            { "FM DARK", "FM PLUCK", "| fm r=2 i=40 fe=80 fd=150 amp=0:400:0:300 nof" },
            { "FM DARK", "FM SITAR", "| fm r=3.14 i=50 fb=40 fe=40 fd=500 amp=0:700:0:600 nof" },
            { "FM DARK", "FM WIRE", "| fm r=4.19 i=70 fe=50 fd=300 amp=0:600:0:500 hpc=300" },
            { "FM DARK", "FM RUST", "| fm r=5.40 i=60 fb=60 drv=soft:40 amp=0:600:400:300 lpf=600:300" },
            { "FM DARK", "FM VOX", "| fm r=1 i=30 fb=50 form=500:500 lfo=500:4:20:0 amp=100:500:900:300" },
            { "FM DARK", "FM CHIME", "oct=1 | fm r=3.59 i=40 fe=50 fd=500 amp=0:800:0:700 nof" },
            { "FM DARK", "FM HORN", "| fm r=1 i=25 fe=30 fd=400 amp=100:500:800:300 lpf=550:300 drv=soft:30" },
            { "FM DARK", "FM SUB KICK", "mono oct=-1 | fm r=0.5 i=30 fe=100 fd=80 pe=12:100 amp=0:500:0:300 nof" },
            { "FM DARK", "FM PERC", "| fm r=2.24 i=60 fe=80 fd=100 amp=0:300:0:200 nof" },
            { "FM DARK", "FM DISSONANT", "| fm r=1.41 i=60 amp=200:600:900:500 lpf=600:200 | fm r=1.73 c=6 i=50 amp=200:600:900:500 lpf=600:200" },
            { "FM DARK", "FM ICE", "oct=1 mfx=delay:40 | fm r=9 i=30 fe=40 fd=400 amp=0:700:0:600 nof" },
            { "FM DARK", "FM ANGER", "mono | fm r=1 i=100 fb=127 drv=hard:40 mf=600:500" },
            { "ATMOS", "NOISE RISER", "| noise:white amp=600:600:1023:300 bpf=380:500 env=63:700:0:1023:300" },
            { "ATMOS", "DOWNER", "| saw pe=12:800 amp=0:1000:0:600 lpf=600:300" },
            { "ATMOS", "WIND TUNNEL", "| noise:pink amp=500:600:1023:800 bpf=400:700 lfo=60:0:40:0" },
            { "ATMOS", "FEEDBACK", "| sin comb=500:1000 kf=100 amp=300:600:1023:600 drv=soft:30 lfo=100:2:0:0" },
            { "ATMOS", "ALARM", "mono | sqr lfos=8:12:0:0 drv=soft:30 lpf=700:200" },
            { "ATMOS", "SONAR", "mfx=delay:60 | sin amp=0:900:0:800 nof" },
            { "ATMOS", "GEIGER", "| noise:crackle amp=0:600:1023:300 hpf=500:200" },
            { "ATMOS", "SPACE DEBRIS", "mfx=pitch:0 | wt:NOISE pos=40 wl=63 lfo=200:0:0:0 amp=300:600:1023:600 bpf=500:500" },
            { "ATMOS", "TRANSMISSION", "| sqr lfo=900:0:0:63 drv=bit:50 bpf=600:400" },
            { "ATMOS", "DEEP IMPACT", "oct=-1 | noise:brown amp=0:900:0:800 lpf=400:300 | sin pe=12:900 amp=0:900:0:800 nof" },
            { "ATMOS", "REVERSE SWELL", "| saw amp=760:300:0:100 lpf=500:200 | noise:pink amp=760:300:0:100 lvl=50 bpf=600:300" },
            { "ATMOS", "STATIC BURST", "| noise:white amp=0:200:0:200 drv=bit:80 hpf=500:200" },
            { "ATMOS", "ZAPPER", "| sin pe=12:200 amp=0:300:0:200 drv=fold:50 nof" },
            { "ATMOS", "SUBMARINE", "oct=-1 | sin lfo=60:0:0:40 amp=300:600:1023:600 nof | noise:brown lvl=60 lpf=200:400 amp=300:600:1023:600" },
            { "ATMOS", "THUNDER", "oct=-2 | noise:brown amp=50:1000:0:900 lpf=300:200 env=40:0:700:0:600 drv=soft:40" },
            { "ATMOS", "SCANNER", "| saw lfo=300:0:60:0 bpf=500:800 amp=0:600:1023:300" },
            { "ATMOS", "TENSION", "| ss det=100 amp=700:600:1023:600 lpf=400:300 lfo=600:2:0:0 | noise:white lvl=40 hpf=700:200 amp=700:600:1023:600" },
            { "ATMOS", "WHISPER", "| noise:pink form=500:600 lfo=80:0:40:0 amp=300:600:1023:500" },
            { "ATMOS", "METAL RAIN", "| noise:crackle comb=600:900 kf=100 amp=200:600:1023:600" },
            { "ATMOS", "COLLAPSE", "| wt:FOLD pos=100 we=-63 env=0:0:900:0:600 amp=0:1000:0:800 lpf=700:200 pe=12:900" },
            { "ATMOS", "ECHO PING", "mfx=delay:70 | fm r=3 i=40 fe=40 fd=100 amp=0:300:0:200 nof" },
            { "ATMOS", "NOISE GATE", "| noise:white lfos=2:0:0:63 bpf=600:400 amp=0:600:1023:200" },
            { "ATMOS", "GHOST", "mfx=delay:50 | sin c=12 lfo=480:6:0:30 amp=500:600:1023:700 nof" },
            { "ATMOS", "DRONE HIT", "oct=-1 | saw amp=0:1000:0:900 jp=300:500 env=40:0:800:0:700 drv=soft:40" },
            { "ATMOS", "BLACK HOLE", "oct=-2 | wt:GROWL pos=30 wl=63 lfo=20:0:0:0 amp=800:600:1023:900 lpf=250:600 drv=soft:30" },
            { "ORGANIC", "DARK HARP", "| str exc=soft br=40 dc=100 amp=0:900:0:800 nof" },
            { "ORGANIC", "NYLON DARK", "| str exc=noise br=50 dc=90 amp=0:800:0:600 lpf=700:100" },
            { "ORGANIC", "STEEL STRING", "| str exc=click br=90 dc=100 st=40 amp=0:900:0:700 nof" },
            { "ORGANIC", "DEAD STRING", "| str exc=click br=30 dc=40 amp=0:400:0:300 nof" },
            { "ORGANIC", "BOWED", "| str exc=scrape br=50 dc=127 amp=300:600:1023:600 nof" },
            { "ORGANIC", "KOTO DARK", "| str exc=click br=60 dc=80 st=60 amp=0:700:0:500 nof" },
            { "ORGANIC", "SITAR DARK", "| str exc=noise br=80 dc=110 st=90 amp=0:900:0:700 nof" },
            { "ORGANIC", "PIZZ DARK", "| str exc=noise br=60 dc=65 amp=0:500:0:350 lpf=750:100" },
            { "ORGANIC", "HAMMERED", "| str exc=click br=100 dc=90 amp=0:800:0:600 nof | str exc=click f=8 br=100 dc=90 amp=0:800:0:600 nof" },
            { "ORGANIC", "GUT BASS", "mono oct=-1 | str exc=soft br=30 dc=100 amp=0:900:0:500 nof" },
            { "ORGANIC", "WIRE", "| str exc=noise br=100 dc=120 st=127 amp=0:1000:0:800 hpc=300" },
            { "ORGANIC", "RESONATOR", "| str exc=scrape br=70 dc=120 amp=200:600:1023:600 comb=500:600 kf=100" },
            { "ORGANIC", "CELLO DARK", "mono | str exc=scrape br=40 dc=127 amp=200:600:1023:500 lpf=550:200 lfo=500:3:0:0" },
            { "ORGANIC", "THUMB PIANO", "| str exc=click br=40 dc=70 amp=0:600:0:400 nof | metal:BAR br=30 dc=40 lvl=50 nof" },
            { "ORGANIC", "DRONE STRING", "oct=-1 | str exc=scrape br=50 dc=127 amp=500:600:1023:800 nof | str exc=scrape c=7 br=50 dc=127 amp=500:600:1023:800 nof" },
            { "ORGANIC", "BONES", "| str exc=click br=20 dc=30 amp=0:250:0:200 nof drv=soft:30" },
            { "ORGANIC", "ROTTEN WOOD", "| str exc=soft br=20 dc=60 st=100 amp=0:600:0:400 lpf=500:300" },
            { "ORGANIC", "HARP SWARM", "uni=3 mfx=chorus:0 | str exc=noise br=60 dc=90 amp=0:900:0:700 nof" },
            { "ORGANIC", "TOY BROKEN", "oct=1 | str exc=click br=90 dc=60 st=110 amp=0:500:0:300 drv=bit:40 nof" },
            { "ORGANIC", "DULCIMER", "| str exc=click br=80 dc=100 amp=0:900:0:700 nof | str exc=click c=12 br=80 dc=100 lvl=60 amp=0:900:0:700 nof" },
            { "ORGANIC", "WOOD KNOCK", "| str exc=click br=40 dc=20 amp=0:200:0:150 nof" },
            { "ORGANIC", "SPIDER", "mfx=delay:40 | str exc=noise br=100 dc=80 st=127 amp=0:600:0:400 nof" },
            { "ORGANIC", "MUD", "oct=-1 | str exc=soft br=15 dc=90 amp=0:800:0:600 lpf=400:200 drv=soft:40" },
            { "ORGANIC", "GLASS STRING", "oct=1 mfx=delay:40 | str exc=click br=110 dc=110 amp=0:900:0:800 nof" },
            { "ORGANIC", "RAIN STRING", "| str exc=scrape br=90 dc=60 amp=0:600:1023:400 hpc=400" },
        };

        std::vector<int> nums (const juce::String& v)
        {
            std::vector<int> out;
            for (auto& t : juce::StringArray::fromTokens (v, ":", "")) out.push_back (t.getIntValue());
            return out;
        }

        int indexOf (const char* const* names, int n, const juce::String& v)
        {
            for (int i = 0; i < n; ++i) if (v.equalsIgnoreCase (names[i])) return i;
            return 0;
        }

        void buildSpec (Ed& e, const char* spec)
        {
            static const char* const vaNames[] = { "saw", "sqr", "tri", "sin", "ramp", "juno" };
            static const char* const colors[]  = { "white", "pink", "brown", "crackle", "metal" };
            static const char* const models[]  = { "BELL", "GONG", "PLATE", "PIPE", "BAR", "CRACKED", "TIN", "ANVIL" };
            static const char* const excites[] = { "noise", "click", "soft", "scrape" };
            static const char* const drives[]  = { "off", "soft", "hard", "fold", "bit" };

            const auto blocks = juce::StringArray::fromTokens (juce::String (spec), "|", "");
            for (int b = 0; b < blocks.size(); ++b)
            {
                const int p = b - 1;   // bloc 0 = reglages globaux, puis partials 1-4
                if (p >= kNumPartials) break;
                const auto toks = juce::StringArray::fromTokens (blocks[b].trim(), " ", "");
                int osc = -1;
                for (int k = 0; k < toks.size(); ++k)
                {
                    const auto tk = toks[k].trim();
                    if (tk.isEmpty()) continue;
                    const auto key = tk.upToFirstOccurrenceOf ("=", false, false);
                    const auto val = tk.fromFirstOccurrenceOf ("=", false, false);
                    const auto n = nums (val);
                    const int v0 = n.empty() ? 0 : n[0];

                    // ---- reglages globaux (valables partout)
                    if (tk == "mono") { e.c (ToneP::MonoPoly, 0); continue; }
                    if (key == "oct")    { e.c (ToneP::Octave, v0); continue; }
                    if (key == "uni")    { e.c (ToneP::UnisonSw, 1).c (ToneP::UnisonSize, v0).c (ToneP::UnisonDetune, 14); continue; }
                    if (key == "porta")  { e.c (ToneP::PortaSw, 1).c (ToneP::PortaTime, v0); continue; }
                    if (key == "analog") { e.c (ToneP::AnalogFeel, v0); continue; }
                    if (key == "ring12") { e.c (ToneP::Ring12, v0); continue; }
                    if (key == "xmod12") { e.c (ToneP::Xmod12, v0); continue; }
                    if (key == "s12")
                    {
                        const int st = val == "sync" ? StructSync : val == "ring" ? StructRing : val == "xmod2" ? StructXmod2 : StructXmod;
                        e.c (ToneP::Struct12, st);
                        continue;
                    }
                    if (key == "mfx")
                    {
                        const auto nm = val.upToFirstOccurrenceOf (":", false, false);
                        const int m0 = val.fromFirstOccurrenceOf (":", false, false).getIntValue();
                        struct M { const char* n; int t; };
                        static const M map[] = { { "dist", Mfx::Distortion }, { "od", Mfx::Overdrive }, { "fuzz", Mfx::Fuzz },
                            { "hms", Mfx::HmsDistortion }, { "sat", Mfx::Saturator }, { "warm", Mfx::WarmSaturator },
                            { "crush", Mfx::BitCrusher }, { "lofi", Mfx::LofiCompress }, { "delay", Mfx::Delay },
                            { "tape", Mfx::TapeEcho }, { "revdly", Mfx::ReverseDelay }, { "chorus", Mfx::Chorus },
                            { "flanger", Mfx::Flanger }, { "phaser", Mfx::Phaser }, { "wah", Mfx::AutoWah },
                            { "trem", Mfx::Tremolo }, { "pan", Mfx::AutoPan }, { "comp", Mfx::Compressor },
                            { "pitch", Mfx::PitchShifter }, { "ring", Mfx::RingMod } };
                        for (auto& mm : map)
                            if (nm == mm.n)
                            {
                                if (mm.t == Mfx::Delay)         e.mfx (mm.t, { { 3, 35 }, { 5, m0 } });
                                else if (mm.t == Mfx::TapeEcho) e.mfx (mm.t, { { 5, m0 } });
                                else if (m0 > 0)                e.mfx (mm.t, { { 0, m0 } });
                                else                            e.mfx (mm.t);
                            }
                        continue;
                    }
                    if (p < 0) continue;

                    // ---- source du partial (premier mot du bloc)
                    if (osc < 0)
                    {
                        const auto w = key.upToFirstOccurrenceOf (":", false, false);
                        const auto arg = tk.fromFirstOccurrenceOf (":", false, false);
                        e.on (p);
                        for (int i = 0; i < 6; ++i) if (w == vaNames[i]) { e.va (p, i); osc = OscVA; }
                        if (w == "ss")    { e.p (p, OscType, OscSuperSaw).p (p, SsawDetune, 70); osc = OscSuperSaw; }
                        if (w == "noise") { e.p (p, OscType, OscNoise).p (p, NoiseColor, indexOf (colors, 5, arg)); osc = OscNoise; }
                        if (w == "fm")    { e.p (p, OscType, OscFM); osc = OscFM; }
                        if (w == "wt")    { e.p (p, OscType, OscWT).p (p, WtTable, indexOf (wavetableNames, kNumWavetables, arg)); osc = OscWT; }
                        if (w == "str")   { e.p (p, OscType, OscPluck); osc = OscPluck; }
                        if (w == "metal") { e.p (p, OscType, OscMetal).p (p, MetModel, indexOf (models, 8, arg)); osc = OscMetal; }
                        if (osc >= 0) continue;
                        osc = OscVA;
                    }

                    auto filt = [&] (bool vcf, int type)
                    {
                        if (vcf) e.vcf (p, type, n.size() > 0 ? n[0] : 600, n.size() > 1 ? n[1] : 100);
                        else     e.flt (p, type, n.size() > 0 ? n[0] : 600, n.size() > 1 ? n[1] : 100);
                    };
                    if (key == "c")    e.p (p, Coarse, v0);
                    else if (key == "f")    e.p (p, Fine, v0);
                    else if (key == "lvl")  e.p (p, AmpLevel, v0);
                    else if (key == "pan")  e.p (p, AmpPan, v0);
                    else if (key == "pw")   e.p (p, PulseWidth, v0);
                    else if (key == "pwm")  e.p (p, PwmDepth, v0);
                    else if (key == "det")  e.p (p, SsawDetune, v0);
                    else if (key == "vel")  e.p (p, AmpVelSens, v0);
                    else if (key == "kf")   e.p (p, Keyfollow, v0);
                    else if (key == "hpc")  e.p (p, HpfCutoff, v0);
                    else if (key == "r")
                    {
                        int best = 0;
                        const float want = val.getFloatValue();
                        for (int i = 0; i < kNumFmRatios; ++i)
                            if (std::abs (fmRatioValues[i] - want) < std::abs (fmRatioValues[best] - want)) best = i;
                        e.p (p, FmRatio, best);
                    }
                    else if (key == "i")    e.p (p, FmIndex, v0);
                    else if (key == "fb")   e.p (p, FmFeedback, v0);
                    else if (key == "fe")   e.p (p, FmEnvDepth, v0);
                    else if (key == "fd")   e.p (p, FmDecay, v0);
                    else if (key == "pos")  e.p (p, WtPos, v0);
                    else if (key == "wl")   e.p (p, WtLfo, v0);
                    else if (key == "we")   e.p (p, WtEnv, v0);
                    else if (key == "exc")  e.p (p, PlkExcite, indexOf (excites, 4, val));
                    else if (key == "st")   e.p (p, PlkStiff, v0);
                    else if (key == "inh")  e.p (p, MetInharm, v0);
                    else if (key == "br")   e.p (p, osc == OscMetal ? MetBright : PlkBright, v0);
                    else if (key == "dc")   e.p (p, osc == OscMetal ? MetDecay : PlkDecay, v0);
                    else if (key == "drv")
                    {
                        e.p (p, DriveType, indexOf (drives, 5, val.upToFirstOccurrenceOf (":", false, false)));
                        e.p (p, Drive, n.size() > 1 ? n[1] : 40);
                    }
                    else if (key == "lpf")  filt (false, FLpf);
                    else if (key == "bpf")  filt (false, FBpf);
                    else if (key == "hpf")  filt (false, FHpf);
                    else if (key == "comb") filt (false, FComb);
                    else if (key == "form") filt (false, FFormant);
                    else if (key == "jp")   filt (true, VcfJP);
                    else if (key == "mf")   filt (true, VcfM);
                    else if (key == "vp")   filt (true, VcfP);
                    else if (tk == "nof")   e.flt (p, FOff, 1023, 0);
                    else if (key == "amp" && n.size() >= 4)  e.amp (p, n[0], n[1], n[2], n[3]);
                    else if (key == "env" && n.size() >= 5)  e.fenv (p, n[0], n[1], n[2], n[3], n[4]);
                    else if (key == "pe" && n.size() >= 2)   e.p (p, PenvDepth, juce::jlimit (-12, 12, n[0])).p (p, PenvT2, n[1]);
                    else if (key == "lfo" && n.size() >= 4)
                    {
                        e.lfo1 (p, n.size() > 4 ? n[4] : 1, n[0], n[1], n[2], n[3]);
                        e.p (p, L1Pitch, juce::jlimit (-63, 63, n[1]));
                    }
                    else if (key == "lfos" && n.size() >= 4)
                        e.lfo1Sync (p, n.size() > 4 ? n[4] : 1, n[0], n[1], n[2], n[3]);
                }
            }
        }

        // banque complete, rangee par categorie (SHIFT + VALUE saute d'une categorie a l'autre)
        struct Entry { const char* name; const char* cat; const Preset* preset; const Recipe* recipe; const DarkSpec* dark = nullptr; };

        const std::vector<Entry>& bank()
        {
            static const std::vector<Entry> b = []
            {
                std::vector<Entry> v;
                // la banque sombre en premier
                for (const char* cat : { "DARK BASS", "INDUS", "DRONE", "METAL", "DIST LEAD", "FM DARK", "ATMOS", "ORGANIC" })
                    for (const auto& d : darkSpecs)
                        if (juce::String (cat) == d.cat) v.push_back ({ d.name, d.cat, nullptr, nullptr, &d });
                const char* order[] = { "BASS", "LEAD", "PAD", "KEYS", "PLUCK", "STRINGS", "BELL", "SEQ", "FX", "INIT" };
                for (const char* cat : order)
                {
                    const juce::String c (cat);
                    for (const auto& p : presets) if (c == p.category) v.push_back ({ p.name, p.category, &p, nullptr });
                    for (const auto& r : recipes) if (c == r.cat)      v.push_back ({ r.name, r.cat, nullptr, &r });
                }
                return v;
            }();
            return b;
        }
    }

    int numTonePresets() { return (int) bank().size(); }

    const char* tonePresetName (int i)     { return juce::isPositiveAndBelow (i, numTonePresets()) ? bank()[(size_t) i].name : ""; }
    const char* tonePresetCategory (int i) { return juce::isPositiveAndBelow (i, numTonePresets()) ? bank()[(size_t) i].cat : ""; }

    void applyTonePreset (ToneData& tone, int i)
    {
        tone.reset();
        if (! juce::isPositiveAndBelow (i, numTonePresets()))
            return;
        const auto& en = bank()[(size_t) i];
        Ed e { tone };
        if (en.preset != nullptr)      en.preset->build (e);
        else if (en.recipe != nullptr) buildRecipe (e, *en.recipe);
        else                           buildSpec (e, en.dark->spec);
        tone.name = en.name;
    }

    // ================================================================== KITS
    // Tous les kits suivent le plan de pads des kits Roland (MC-101) :
    //   haut : 1 BASSE  2 CLAP  3 HAT FERME  4 HAT OUVERT  5 CYMBALE  6 RIDE/CLAVES  7 SHAKER  8 COWBELL/CLOCHE
    //   bas  : 9 KICK  10 SNARE  11 TOM GRAVE  12 TOM MEDIUM  13 TOM AIGU  14-16 CONGAS / PERCUSSIONS
    // Changer de kit garde donc chaque role a sa place.
    namespace
    {
        struct Pad { const char* sound; int coarse = 0; int decay = 1023; int level = -1; };

        struct Kit
        {
            const char* name;
            std::array<Pad, 16> pads;
            int mfx = Mfx::Thru;
            std::vector<std::pair<int, int>> mfxParams;
        };

        // niveau de depart de chaque role (pads 1 a 16)
        const int roleLevel[16] = { 104, 100, 82, 80, 74, 74, 76, 80, 118, 106, 96, 96, 96, 88, 88, 88 };

        const std::vector<Kit>& kits()
        {
            static const std::vector<Kit> k = {
                { "808", {{ {"808 BASS"}, {"808 CLAP"}, {"808 CL HAT"}, {"808 OP HAT"}, {"808 CYMBAL"}, {"CLAVES"}, {"MARACAS"}, {"808 COWBELL"},
                            {"808 KICK"}, {"808 SNARE"}, {"808 TOM", -5}, {"808 TOM", 0}, {"808 TOM", 5}, {"808 CONGA", 4}, {"808 CONGA", 0}, {"808 CONGA", -5} }} },
                { "909", {{ {"SUB BASS"}, {"909 CLAP"}, {"909 CL HAT"}, {"909 OP HAT"}, {"909 CRASH"}, {"909 RIDE"}, {"TAMBOURINE"}, {"909 RIM"},
                            {"909 KICK"}, {"909 SNARE"}, {"909 TOM", -5}, {"909 TOM", 0}, {"909 TOM", 5}, {"808 CONGA", 4}, {"808 CONGA", 0}, {"808 CONGA", -5} }},
                  Mfx::Saturator, { { 0, 20 } } },
                { "606", {{ {"SUB BASS", 2}, {"808 CLAP"}, {"606 CL HAT"}, {"606 OP HAT"}, {"808 CYMBAL", 2}, {"CLAVES"}, {"MARACAS"}, {"808 COWBELL"},
                            {"606 KICK"}, {"606 SNARE"}, {"808 TOM", -3}, {"808 TOM", 2}, {"808 TOM", 7}, {"808 CONGA", 4}, {"808 CONGA", 0}, {"808 CONGA", -5} }} },
                { "CR-78", {{ {"SUB BASS"}, {"808 CLAP", -2}, {"606 CL HAT", -2}, {"606 OP HAT", -2}, {"808 CYMBAL", -3}, {"CLAVES"}, {"MARACAS"}, {"METAL BELL", 3},
                              {"CR78 KICK"}, {"CR78 SNARE"}, {"BONGO", -7}, {"BONGO", -2}, {"BONGO", 3}, {"808 CONGA", 4}, {"808 CONGA", 0}, {"808 CONGA", -5} }} },
                { "TECHNO", {{ {"808 BASS"}, {"TECHNO CLAP"}, {"909 CL HAT"}, {"909 OP HAT"}, {"909 CRASH"}, {"909 RIDE"}, {"SHAKER"}, {"909 RIM"},
                               {"TECHNO KICK"}, {"TECHNO SNARE"}, {"909 TOM", -5}, {"909 TOM", 0}, {"909 TOM", 5}, {"808 CONGA", 4}, {"808 CONGA", 0}, {"808 CONGA", -5} }},
                  Mfx::Saturator, { { 0, 25 } } },
                { "BERLIN", {{ {"SUB BASS", -2}, {"909 CLAP", -2}, {"808 CL HAT"}, {"808 OP HAT"}, {"DARK RIDE"}, {"909 RIDE", -3}, {"SHAKER"}, {"METAL PERC"},
                               {"BERLIN KICK"}, {"TECHNO SNARE", -2}, {"808 TOM", -9}, {"808 TOM", -5}, {"808 TOM", -1}, {"METAL PERC", 5}, {"PIPE"}, {"PIPE", -5} }} },
                { "DUB TECHNO", {{ {"SUB BASS"}, {"808 CLAP"}, {"808 CL HAT"}, {"808 OP HAT"}, {"DARK RIDE"}, {"808 RIM"}, {"SHAKER"}, {"CLAVES", -5},
                                   {"DUB KICK"}, {"808 SNARE", -3}, {"808 TOM", -7}, {"808 TOM", -3}, {"808 TOM", 1}, {"808 CONGA", 2}, {"808 CONGA", -2}, {"808 CONGA", -7} }},
                  Mfx::TapeEcho, { { 5, 25 } } },
                { "MINIMAL", {{ {"FM BASS"}, {"TECHNO CLAP", 2}, {"606 CL HAT"}, {"606 OP HAT"}, {"808 CYMBAL"}, {"909 RIM"}, {"MARACAS"}, {"CLAVES"},
                                {"MINIMAL KICK"}, {"606 SNARE", 2}, {"SYNTH TOM", -5}, {"SYNTH TOM", 0}, {"SYNTH TOM", 5}, {"METAL PERC"}, {"BONGO"}, {"808 CONGA"} }} },
                { "EBM", {{ {"DIST BASS"}, {"909 CLAP"}, {"909 CL HAT"}, {"909 OP HAT"}, {"909 CRASH"}, {"909 RIDE"}, {"TAMBOURINE"}, {"808 COWBELL"},
                            {"EBM KICK"}, {"EBM SNARE"}, {"SYNTH TOM", -5}, {"SYNTH TOM", 0}, {"SYNTH TOM", 5}, {"METAL PERC", -3}, {"METAL PERC"}, {"METAL PERC", 4} }},
                  Mfx::Saturator, { { 0, 30 } } },
                { "INDUS", {{ {"DIST BASS"}, {"INDUS CLAP"}, {"METAL CL HAT"}, {"METAL OP HAT"}, {"METAL CYMBAL"}, {"ANVIL"}, {"SCRAPE"}, {"METAL BELL"},
                              {"INDUS KICK"}, {"INDUS SNARE"}, {"INDUS TOM", -5}, {"INDUS TOM", 0}, {"INDUS TOM", 5}, {"PIPE"}, {"METAL PERC"}, {"IMPACT"} }},
                  Mfx::HmsDistortion, { { 0, 35 }, { 3, 100 } } },
                { "INDUS METAL", {{ {"REESE BASS"}, {"INDUS CLAP", 2}, {"METAL CL HAT"}, {"METAL OP HAT"}, {"METAL CYMBAL", -3}, {"PIPE"}, {"TAMBOURINE"}, {"ANVIL"},
                                    {"DIST KICK"}, {"RUST SNARE"}, {"METAL TOM", -5}, {"METAL TOM", 0}, {"METAL TOM", 5}, {"METAL PERC"}, {"METAL BELL"}, {"IMPACT"} }} },
                { "RUST", {{ {"DIST BASS", -2}, {"LOFI CLAP"}, {"LOFI CL HAT"}, {"LOFI OP HAT"}, {"METAL CYMBAL", -5}, {"PIPE", -5}, {"SCRAPE"}, {"ANVIL", -7},
                             {"DIST KICK", -2}, {"RUST SNARE"}, {"INDUS TOM", -7}, {"INDUS TOM", -3}, {"INDUS TOM", 1}, {"METAL PERC", -3}, {"STATIC"}, {"IMPACT"} }},
                  Mfx::LofiCompress, { { 4, 70 } } },
                { "NOISE", {{ {"DIST BASS"}, {"LOFI CLAP"}, {"NOISE CL HAT"}, {"NOISE OP HAT"}, {"909 CRASH"}, {"STATIC"}, {"SHAKER"}, {"GLITCH 1"},
                              {"NOISE KICK"}, {"NOISE SNARE"}, {"SYNTH TOM", -5}, {"SYNTH TOM", 0}, {"SYNTH TOM", 5}, {"GLITCH 2"}, {"ZAP"}, {"NOISE HIT"} }} },
                { "ACID", {{ {"FM BASS"}, {"909 CLAP"}, {"909 CL HAT"}, {"909 OP HAT"}, {"909 CRASH"}, {"909 RIDE"}, {"TAMBOURINE"}, {"808 COWBELL"},
                             {"909 KICK"}, {"909 SNARE"}, {"909 TOM", -5}, {"909 TOM", 0}, {"909 TOM", 5}, {"808 CONGA", 4}, {"808 CONGA", 0}, {"808 CONGA", -5} }} },
                { "ELECTRO", {{ {"808 BASS"}, {"808 CLAP"}, {"808 CL HAT"}, {"808 OP HAT"}, {"808 CYMBAL"}, {"CLAVES"}, {"MARACAS"}, {"808 COWBELL"},
                                {"808 KICK SHORT"}, {"808 SNARE"}, {"SYNTH TOM", -5}, {"SYNTH TOM", 0}, {"SYNTH TOM", 5}, {"ZAP"}, {"BONGO"}, {"808 CONGA"} }} },
                { "AMBIENT", {{ {"SUB BASS"}, {"808 CLAP", -3}, {"NOISE CL HAT", -3}, {"NOISE OP HAT", -3}, {"DARK RIDE", -2}, {"METAL BELL", -5}, {"SHAKER", -3}, {"CLAVES", -7},
                                {"DUB KICK", 2}, {"CR78 SNARE", -3}, {"PIPE", -12}, {"PIPE", -7}, {"PIPE", -2}, {"BONGO", -5}, {"BONGO"}, {"METAL PERC", -7} }},
                  Mfx::TapeEcho, { { 5, 35 } } },
                { "LO-FI", {{ {"808 BASS"}, {"LOFI CLAP"}, {"LOFI CL HAT"}, {"LOFI OP HAT"}, {"909 CRASH", -2}, {"808 RIM"}, {"MARACAS"}, {"808 COWBELL"},
                              {"LOFI KICK"}, {"LOFI SNARE"}, {"808 TOM", -5}, {"808 TOM", 0}, {"808 TOM", 5}, {"808 CONGA", 4}, {"808 CONGA", 0}, {"808 CONGA", -5} }},
                  Mfx::LofiCompress, { { 4, 75 } } },
                { "GLITCH", {{ {"FM BASS"}, {"LOFI CLAP"}, {"NOISE CL HAT"}, {"NOISE OP HAT"}, {"STATIC"}, {"GLITCH 2"}, {"GLITCH 1"}, {"ZAP"},
                               {"NOISE KICK"}, {"NOISE SNARE"}, {"SYNTH TOM", -5}, {"SYNTH TOM", 0}, {"SYNTH TOM", 5}, {"GLITCH 1", 5}, {"GLITCH 2", -5}, {"ZAP", -7} }},
                  Mfx::BitCrusher, { { 0, 30 } } },
                { "DARK TECHNO", {{ {"REESE BASS"}, {"TECHNO CLAP", -2}, {"METAL CL HAT"}, {"METAL OP HAT"}, {"DARK RIDE"}, {"909 RIDE", -3}, {"SHAKER"}, {"METAL PERC"},
                                    {"BERLIN KICK", -1}, {"TECHNO SNARE", -3}, {"909 TOM", -7}, {"909 TOM", -3}, {"909 TOM", 1}, {"PIPE"}, {"808 CONGA", -3}, {"IMPACT"} }},
                  Mfx::Saturator, { { 0, 25 } } },
                { "HARD TECHNO", {{ {"DIST BASS"}, {"TECHNO CLAP"}, {"909 CL HAT"}, {"909 OP HAT"}, {"909 CRASH"}, {"909 RIDE"}, {"TAMBOURINE"}, {"909 RIM"},
                                    {"HARD KICK"}, {"EBM SNARE"}, {"909 TOM", -5}, {"909 TOM", 0}, {"909 TOM", 5}, {"ZAP"}, {"METAL PERC"}, {"IMPACT"} }},
                  Mfx::Saturator, { { 0, 35 } } },
            };
            return k;
        }

        int synthIndexOf (const char* name)
        {
            for (int i = 0; i < kNumSynthDrums; ++i)
                if (juce::String (synthDrumName (i)) == name) return i;
            jassertfalse;
            return 0;
        }
    }

    int numKitPresets() { return (int) kits().size(); }
    const char* kitPresetName (int i) { return juce::isPositiveAndBelow (i, numKitPresets()) ? kits()[(size_t) i].name : ""; }

    void applyKitPreset (Project& project, int t, int i)
    {
        if (! juce::isPositiveAndBelow (i, numKitPresets())) return;
        const auto& kit = kits()[(size_t) i];
        auto& tr = project.tracks[(size_t) t];
        for (int p = 0; p < kDrumInsts; ++p)
        {
            const auto& pd = kit.pads[(size_t) p];
            project.setSynthDrum (t, p, synthIndexOf (pd.sound));
            auto& in = tr.insts[(size_t) p];
            in.p.reset (drumDefs);
            in.p.set (drumDefs, DrumP::Coarse, pd.coarse);
            in.p.set (drumDefs, DrumP::AenvD, pd.decay);
            in.p.set (drumDefs, DrumP::Level, pd.level >= 0 ? pd.level : roleLevel[p]);
            in.p.set (drumDefs, DrumP::MuteGrp, (p == 2 || p == 3) ? 1 : 0);   // le hat ferme coupe le hat ouvert
        }
        Mfx::setType (tr.kitMfx, kit.mfx);
        for (auto& [k, v] : kit.mfxParams) Mfx::setParam (tr.kitMfx, k, v);
        tr.kitName = kit.name;
    }

    int findTonePreset (const juce::String& name)
    {
        for (int i = 0; i < numTonePresets(); ++i)
            if (name == bank()[(size_t) i].name)
                return i;
        return -1;
    }
}
