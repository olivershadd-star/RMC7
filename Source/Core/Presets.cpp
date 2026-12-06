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

        constexpr int kNumPresets = (int) (sizeof (presets) / sizeof (presets[0]));
    }

    int numTonePresets() { return kNumPresets; }

    const char* tonePresetName (int i)     { return juce::isPositiveAndBelow (i, kNumPresets) ? presets[i].name : ""; }
    const char* tonePresetCategory (int i) { return juce::isPositiveAndBelow (i, kNumPresets) ? presets[i].category : ""; }

    void applyTonePreset (ToneData& tone, int i)
    {
        tone.reset();
        if (! juce::isPositiveAndBelow (i, kNumPresets))
            return;
        Ed e { tone };
        presets[i].build (e);
        tone.name = presets[i].name;
    }

    // ================================================================== KITS
    namespace
    {
        // un pad : son du generateur + quelques reglages
        struct Pad { int synth; int coarse = 0; int decay = 1023; int cutoff = 1023; int reso = 0; int level = 100; int pan = 0; int grp = 0; bool reverse = false; };

        struct Kit
        {
            const char* name;
            std::array<Pad, 16> pads;
            int mfx = Mfx::Thru;
            std::vector<std::pair<int, int>> mfxParams;
        };

        // 0 KICK 1 SNARE 2 CLAP 3 CL HAT 4 OP HAT 5 LO TOM 6 HI TOM 7 RIM 8 COWBELL 9 ZAP 10 NOISE 11 BLIP
        // 12 CRASH 13 SHAKER 14 CONGA 15 SUB 808
        const std::vector<Kit>& kits()
        {
            static const std::vector<Kit> k = {
                { "ANKS KIT", {{ {0}, {1}, {2}, {3, 0, 1023, 1023, 0, 100, 12, 1}, {4, 0, 1023, 1023, 0, 100, 12, 1}, {5}, {6}, {7},
                                 {8}, {9}, {10}, {11}, {12, 0, 1023, 1023, 0, 100, -14}, {13, 0, 1023, 1023, 0, 100, 20}, {14}, {15} }} },
                { "808 STYLE", {{ {15, 0, 1023}, {1, 2, 700}, {2, 0, 1023, 900}, {3, -2, 1023, 1023, 0, 90, 10, 1}, {4, -2, 1023, 1023, 0, 90, 10, 1},
                                  {5, -5}, {6, -3}, {7, 0}, {8, 0}, {15, 5, 600}, {14, -3}, {13}, {12, -2, 900}, {0, -4, 500}, {11, -12}, {9, -5} }} },
                { "909 STYLE", {{ {0, 3, 620}, {1, 3, 1023, 1023, 0, 110}, {2, 1}, {3, 1, 1023, 1023, 0, 95, 14, 1}, {4, 1, 1023, 1023, 0, 95, 14, 1},
                                  {5, -2}, {6, 0}, {7, 2}, {12, 0}, {12, 4, 700, 800}, {10, 0, 600}, {8, 2}, {13, 3}, {14, 0}, {0, 0, 1023, 700}, {2, -3, 800} }},
                  Mfx::Saturator, { { 0, 30 } } },
                { "ELECTRO", {{ {0, -2, 700}, {9, 0, 500}, {2, 3}, {3, 4, 1023, 1023, 0, 90, 0, 1}, {4, 4, 1023, 1023, 0, 90, 0, 1}, {9, -7},
                                {9, 5}, {11, 0}, {11, 7}, {11, 12}, {10, 5, 500}, {8, 5}, {15, 7, 700}, {13, 5}, {7, 7}, {12, 7, 500} }},
                  Mfx::Delay, { { 3, 25 }, { 5, 25 } } },
                { "INDUS", {{ {0, -6, 800, 900, 300}, {1, -4, 1023, 800}, {10, -5, 700}, {3, -6, 1023, 1023, 0, 100, 0, 1}, {4, -6, 1023, 1023, 0, 100, 0, 1},
                              {5, -9}, {6, -7}, {7, -5}, {12, -8}, {9, -12}, {10, -10}, {8, -7}, {15, -3}, {13, -8}, {14, -9}, {2, -6} }},
                  Mfx::HmsDistortion, { { 0, 70 }, { 3, 120 } } },
                { "LO-FI", {{ {0, -1, 1023, 700}, {1, -1, 1023, 650}, {2, 0, 1023, 650}, {3, -3, 1023, 600, 0, 100, 0, 1}, {4, -3, 1023, 600, 0, 100, 0, 1},
                              {5, 0, 1023, 650}, {6, 0, 1023, 650}, {7, 0, 1023, 650}, {8, -2, 1023, 600}, {14, 0, 1023, 650}, {13, 0, 1023, 600},
                              {12, -4, 800, 600}, {15, 0, 1023, 650}, {11, -5}, {10, -3, 700, 600}, {9, -9} }},
                  Mfx::BitCrusher, { { 0, 45 }, { 1, 10 } } },
                { "PERCUSSION", {{ {14, -5}, {14, 0}, {14, 5}, {14, 7}, {5, 0}, {6, 0}, {6, 5}, {7, 0}, {8, 0}, {8, 7}, {13, 0}, {13, 5},
                                   {2, 0}, {11, -7}, {0, 2, 500}, {12, 5, 500} }} },
                { "GLITCH", {{ {11, -12}, {11, 0}, {11, 12}, {9, 0}, {9, 12}, {9, -12, 1023, 1023, 0, 100, 0, 0, true}, {10, 0, 300},
                               {10, 12, 200, 1023, 0, 100, 0, 0, true}, {3, 12, 1023, 1023, 0, 100, -30}, {3, 12, 1023, 1023, 0, 100, 30},
                               {7, 12}, {8, 12}, {2, 7, 1023, 1023, 0, 100, 0, 0, true}, {0, 12, 300}, {1, 12, 400}, {4, 7, 1023, 1023, 0, 100, 0, 0, true} }},
                  Mfx::RingMod, { { 0, 80 }, { 1, 40 } } },
                { "MINIMAL", {{ {0, 0, 450}, {7, 0}, {11, -5, 300}, {3, 2, 200, 1023, 0, 90, 0, 1}, {4, 2, 500, 1023, 0, 90, 0, 1}, {7, -5},
                                {7, 5}, {8, -5, 300}, {13, 7, 300}, {10, 10, 150}, {14, 3, 400}, {2, 4, 400}, {11, 5, 200}, {9, 0, 250},
                                {12, 0, 300}, {15, 0, 500} }},
                  Mfx::TapeEcho, { { 5, 30 } } },
            };
            return k;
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
            project.setSynthDrum (t, p, pd.synth);
            auto& in = tr.insts[(size_t) p];
            in.p.set (drumDefs, DrumP::Coarse, pd.coarse);
            in.p.set (drumDefs, DrumP::AenvD, pd.decay);
            in.p.set (drumDefs, DrumP::Cutoff, pd.cutoff);
            in.p.set (drumDefs, DrumP::Reso, pd.reso);
            in.p.set (drumDefs, DrumP::Level, pd.level);
            in.p.set (drumDefs, DrumP::Pan, pd.pan);
            in.p.set (drumDefs, DrumP::MuteGrp, pd.grp);
            in.layers[0].p.set (layerDefs, LayerP::Reverse, pd.reverse ? 1 : 0);
        }
        Mfx::setType (tr.kitMfx, kit.mfx);
        for (auto& [k, v] : kit.mfxParams) Mfx::setParam (tr.kitMfx, k, v);
        tr.kitName = kit.name;
    }

    int findTonePreset (const juce::String& name)
    {
        for (int i = 0; i < kNumPresets; ++i)
            if (name == presets[i].name)
                return i;
        return -1;
    }
}
