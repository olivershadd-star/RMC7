#include "Pages.h"
#include "PluginEditor.h"
#include "Workspace.h"
#include "DSP/Wavetables.h"
#include "DSP/Dsp.h"
#include "Engine/Mfx.h"

namespace mcr7::ui
{
    using R = ParamRef;
    namespace
    {
        const juce::Colour screenBg { 0xff0c0c0f };
        juce::Colour envColour (int i)
        {
            // hauteur, filtre, volume
            return i == 0 ? juce::Colour (0xff4fb37a) : i == 1 ? Colours::gold : Colours::accent;
        }
        juce::String two (int n) { return juce::String (n).paddedLeft ('0', 2); }
    }

    // ===================================================================== Graph
    void Graph::refresh()
    {
        std::vector<int> v;
        watch (v);
        if (v != seen) { seen = std::move (v); repaint(); }
    }

    void Graph::mouseDown (const juce::MouseEvent& e)
    {
        if (pageId.isNotEmpty()) ed.setKPage (pageId);
        if (e.mods.isPopupMenu()) return;
        if (ed.control.lockStep.load() >= 0) ed.pushUndo (ed.selTrack());
        grab (e.position, true);
        repaint();
    }

    void Graph::background (juce::Graphics& g)
    {
        drawBox (g, getLocalBounds().toFloat(), screenBg, Colours::panelEdge, 3.0f);
    }

    // ===================================================================== enveloppes
    float EnvGraph::segW() const { return ((float) getWidth() - 16.0f) * (hold >= 0 ? 0.86f : 1.0f) / (float) pts.size(); }

    std::vector<juce::Point<float>> EnvGraph::positions()
    {
        auto& c = ed.control;
        const float h = (float) getHeight() - 16.0f, base = (float) getHeight() - 8.0f;
        auto lvl = [&] (int idx, float fixed)
        {
            if (idx < 0) return base - h * fixed;
            const float v = (float) c.shown ({ scope, idx });
            return bip ? base - h * (0.5f + 0.5f * v / 511.0f) : base - h * v / 1023.0f;
        };
        std::vector<juce::Point<float>> out;
        float x = 8.0f;
        out.push_back ({ x, lvl (start, bip ? 0.5f : 0.0f) });
        for (int i = 0; i < (int) pts.size(); ++i)
        {
            if (hold >= 0 && i == hold + 1) x += ((float) getWidth() - 16.0f) * 0.14f;   // la note est tenue
            x += (float) c.shown ({ scope, pts[(size_t) i].time }) / 1023.0f * segW();
            out.push_back ({ x, lvl (pts[(size_t) i].level, pts[(size_t) i].fixed) });
        }
        return out;
    }

    void EnvGraph::watch (std::vector<int>& v)
    {
        if (start >= 0) v.push_back (ed.control.shown ({ scope, start }));
        for (auto& p : pts)
        {
            v.push_back (ed.control.shown ({ scope, p.time }));
            if (p.level >= 0) v.push_back (ed.control.shown ({ scope, p.level }));
        }
    }

    void EnvGraph::paint (juce::Graphics& g)
    {
        background (g);
        const auto p = positions();
        const float base = bip ? (float) getHeight() * 0.5f : (float) getHeight() - 8.0f;
        g.setColour (Colours::panelEdge);
        for (int i = 1; i < 4; ++i) g.drawVerticalLine (getWidth() * i / 4, 4.0f, (float) getHeight() - 4.0f);
        if (bip) g.drawHorizontalLine ((int) base, 4.0f, (float) getWidth() - 4.0f);
        const auto col = findColour (juce::Slider::trackColourId);

        juce::Path line;
        line.startNewSubPath (p[0]);
        for (int i = 1; i < (int) p.size(); ++i)
        {
            if (hold >= 0 && i == hold + 2) line.lineTo (p[(size_t) i - 1].x + ((float) getWidth() - 16.0f) * 0.14f, p[(size_t) i - 1].y);
            line.lineTo (p[(size_t) i]);
        }
        juce::Path fill (line);
        fill.lineTo (p.back().x, base);
        fill.lineTo (p[0].x, base);
        fill.closeSubPath();
        g.setColour (col.withAlpha (0.16f));
        g.fillPath (fill);
        g.setColour (col);
        g.strokePath (line, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved));
        for (int i = (start >= 0 ? 0 : 1); i < (int) p.size(); ++i)
        {
            const float r = held == i ? 6.0f : 4.5f;
            g.setColour (Colours::text);
            g.fillEllipse (p[(size_t) i].x - r, p[(size_t) i].y - r, r * 2.0f, r * 2.0f);
        }
    }

    void EnvGraph::grab (juce::Point<float> m, bool first)
    {
        const auto p = positions();
        if (first)
        {
            held = -1;
            float best = 1.0e9f;
            for (int i = (start >= 0 ? 0 : 1); i < (int) p.size(); ++i)
            {
                // le plus proche ; a egalite le dernier (un point colle a son voisin reste attrapable)
                const float d = p[(size_t) i].getDistanceFrom (m);
                if (d <= best + 0.5f) { best = d; held = i; }
            }
            return;
        }
        if (held < 0) return;
        auto& c = ed.control;
        const float h = (float) getHeight() - 16.0f;
        const float y01 = juce::jlimit (0.0f, 1.0f, ((float) getHeight() - 8.0f - m.y) / h);
        auto setLevel = [&] (int idx) { if (idx >= 0) c.setUser ({ scope, idx }, bip ? (int) std::lround ((y01 * 2.0f - 1.0f) * 511.0f) : (int) std::lround (y01 * 1023.0f)); };
        if (held == 0) { setLevel (start); return; }
        const auto& pt = pts[(size_t) held - 1];
        float x0 = p[(size_t) held - 1].x;
        if (hold >= 0 && held == hold + 2) x0 += ((float) getWidth() - 16.0f) * 0.14f;
        c.setUser ({ scope, pt.time }, (int) std::lround (juce::jlimit (0.0f, 1.0f, (m.x - x0) / segW()) * 1023.0f));
        setLevel (pt.level);
    }

    // ===================================================================== filtre
    void FilterGraph::ids (int& cut, int& res) const
    {
        cut = scope == R::Part ? (int) PartialP::Cutoff : scope == R::Drum ? (int) DrumP::Cutoff : (int) SamplerP::Cutoff;
        res = scope == R::Part ? (int) PartialP::Reso : scope == R::Drum ? (int) DrumP::Reso : (int) SamplerP::Reso;
    }

    void FilterGraph::watch (std::vector<int>& v)
    {
        int c, r;
        ids (c, r);
        auto& ct = ed.control;
        v = { ct.shown ({ scope, c }), ct.shown ({ scope, r }) };
        if (scope == R::Part) for (int i : { (int) PartialP::TvfType, (int) PartialP::VcfType, (int) PartialP::FltModel, (int) PartialP::FltSlope, (int) PartialP::HpfCutoff }) v.push_back (ct.shown ({ scope, i }));
        else if (scope == R::Drum) for (int i : { (int) DrumP::FltType, (int) DrumP::FltSlope }) v.push_back (ct.shown ({ scope, i }));
        else v.push_back (ct.shown ({ scope, SamplerP::FltType }));
    }

    void FilterGraph::paint (juce::Graphics& g)
    {
        background (g);
        auto& ct = ed.control;
        int ci, ri;
        ids (ci, ri);
        const float cut = dsp::cutoffHzFrom1023 ((float) ct.shown ({ scope, ci }));
        const float res = (float) ct.shown ({ scope, ri }) / 1023.0f;
        int type = Choices::FLpf, slope = 0;
        float hpf = 0.0f;
        if (scope == R::Part)
        {
            const bool vcf = ct.shown ({ scope, PartialP::FltModel }) == Choices::ModelVCF;
            type = vcf ? (int) Choices::FLpf : ct.shown ({ scope, PartialP::TvfType });
            slope = ct.shown ({ scope, PartialP::FltSlope });
            const int hv = ct.shown ({ scope, PartialP::HpfCutoff });
            if (hv > 0) hpf = dsp::cutoffHzFrom1023 ((float) hv);
        }
        else if (scope == R::Drum) { type = ct.shown ({ scope, DrumP::FltType }); slope = ct.shown ({ scope, DrumP::FltSlope }) * 2; }
        else type = ct.shown ({ scope, SamplerP::FltType });

        const float W = (float) getWidth(), H = (float) getHeight();
        g.setColour (Colours::panelEdge);
        for (float f : { 100.0f, 1000.0f, 10000.0f })
            g.drawVerticalLine ((int) (W * std::log10 (f / 20.0f) / 3.0f), 4.0f, H - 4.0f);
        g.drawHorizontalLine ((int) (H * 0.4f), 4.0f, W - 4.0f);

        juce::Path line;
        bool begun = false;
        const float q = 0.707f + res * res * 14.0f;
        for (float x = 2.0f; x <= W - 2.0f; x += 1.5f)
        {
            const float f = 20.0f * std::pow (1000.0f, x / W);
            const float w = f / cut;
            const float den = std::sqrt ((1.0f - w * w) * (1.0f - w * w) + (w / q) * (w / q)) + 1.0e-6f;
            float m = 1.0f;
            switch (type)
            {
                case Choices::FOff:  m = 1.0f; break;
                case Choices::FBpf:  m = (w / q) / den * juce::jmin (q, 2.5f); break;
                case Choices::FHpf:  m = w * w / den; break;
                case Choices::FPkg:  m = 1.0f + res * 5.0f * std::exp (-8.0f * std::pow (std::log2 (w), 2.0f)); break;
                case Choices::FComb: m = 1.0f / std::sqrt (1.0f + 0.9f * 0.9f - 2.0f * 0.9f * (0.4f + 0.6f * res) * std::cos (juce::MathConstants<float>::twoPi * w)); break;
                case Choices::FFormant:
                    m = 0.15f;
                    for (float k : { 1.0f, 2.4f, 4.6f }) m += 1.4f * std::exp (-22.0f * std::pow (std::log2 (w / k * 1.6f), 2.0f));
                    break;
                default: m = 1.0f / den; break;
            }
            if (type == Choices::FLpf || type == Choices::FHpf)
            {
                const float w2 = type == Choices::FLpf ? w : 1.0f / juce::jmax (0.0001f, w);
                if (slope >= 1) m *= 1.0f / std::sqrt (1.0f + std::pow (w2, slope == 1 ? 2.0f : 4.0f));
            }
            if (hpf > 0.0f) { const float r2 = f / hpf; m *= r2 * r2 / std::sqrt (1.0f + r2 * r2 * r2 * r2); }
            const float db = juce::jlimit (-48.0f, 26.0f, 20.0f * std::log10 (m + 1.0e-5f));
            const float y = H * 0.4f - db / 48.0f * H * 0.56f;
            if (! begun) { line.startNewSubPath (x, y); begun = true; } else line.lineTo (x, y);
        }
        juce::Path fill (line);
        fill.lineTo (W - 2.0f, H - 2.0f);
        fill.lineTo (2.0f, H - 2.0f);
        fill.closeSubPath();
        g.saveState();
        g.reduceClipRegion (getLocalBounds().reduced (1));
        g.setColour (Colours::accent.withAlpha (0.16f));
        g.fillPath (fill);
        g.setColour (Colours::accent);
        g.strokePath (line, juce::PathStrokeType (2.0f));
        g.restoreState();
        const float px = W * std::log10 (cut / 20.0f) / 3.0f, py = 10.0f + (1.0f - res) * (H - 20.0f);
        g.setColour (Colours::text);
        g.fillEllipse (juce::jlimit (6.0f, W - 6.0f, px) - 5.0f, py - 5.0f, 10.0f, 10.0f);
    }

    void FilterGraph::grab (juce::Point<float> m, bool)
    {
        int c, r;
        ids (c, r);
        ed.control.setUser ({ scope, c }, (int) std::lround (juce::jlimit (0.0f, 1.0f, m.x / (float) getWidth()) * 1023.0f));
        ed.control.setUser ({ scope, r }, (int) std::lround (juce::jlimit (0.0f, 1.0f, 1.0f - (m.y - 10.0f) / ((float) getHeight() - 20.0f)) * 1023.0f));
    }

    // ===================================================================== oscillateur
    void OscView::watch (std::vector<int>& v)
    {
        for (int i = PartialP::OscType; i <= PartialP::PcmStart; ++i) v.push_back (ed.control.shown ({ R::Part, i }));
        for (auto& s : ed.control.oscSlots()) v.push_back (ed.control.shown (s.ref));
        v.push_back (ed.control.selPartial.load());
        auto* p = ed.track (ed.selTrack()).tone.pcm[(size_t) ed.control.selPartial.load()].load();
        v.push_back (p != nullptr ? p->buffer.getNumSamples() : 0);
    }

    static void drawPeaks (juce::Graphics& g, const juce::AudioBuffer<float>& b, juce::Rectangle<float> r, juce::Colour c)
    {
        const int N = b.getNumSamples();
        if (N <= 0) return;
        g.setColour (c);
        const int w = juce::jmax (1, (int) r.getWidth());
        for (int x = 0; x < w; ++x)
        {
            const int a = (int) ((juce::int64) N * x / w), e = juce::jmax (a + 1, (int) ((juce::int64) N * (x + 1) / w));
            const auto rg = b.findMinMax (0, a, juce::jmin (e, N) - a);
            const float y0 = r.getCentreY() - juce::jlimit (-1.0f, 1.0f, rg.getEnd()) * r.getHeight() * 0.48f;
            const float y1 = r.getCentreY() - juce::jlimit (-1.0f, 1.0f, rg.getStart()) * r.getHeight() * 0.48f;
            g.fillRect (r.getX() + (float) x, y0, 1.0f, juce::jmax (1.0f, y1 - y0));
        }
    }

    void OscView::paint (juce::Graphics& g)
    {
        background (g);
        using namespace PartialP;
        auto P = [this] (int i) { return ed.control.shown ({ R::Part, i }); };
        const int type = P (OscType);
        const auto area = getLocalBounds().toFloat().reduced (6.0f, 8.0f);
        g.setColour (Colours::panelEdge);
        g.drawHorizontalLine (getHeight() / 2, 4.0f, (float) getWidth() - 4.0f);

        if (type == Choices::OscPCM)
        {
            auto* s = ed.track (ed.selTrack()).tone.pcm[(size_t) ed.control.selPartial.load()].load();
            if (s != nullptr) { drawPeaks (g, s->buffer, area, Colours::accent); return; }
            g.setColour (Colours::textDim);
            g.setFont (panelFont (12.0f));
            g.drawFittedText ("Glisse un WAV ici", getLocalBounds().reduced (6), juce::Justification::centred, 2);
            return;
        }

        const float tw = juce::MathConstants<float>::twoPi;
        juce::Random rng (7);
        std::array<float, 7> ph {};
        for (auto& p : ph) p = rng.nextFloat();
        auto wave = [&] (float x) -> float   // x en periodes
        {
            const float f = x - std::floor (x);
            switch (type)
            {
                case Choices::OscVA:
                {
                    const float pw = 0.5f + 0.45f * (float) P (PulseWidth) / 127.0f;
                    switch (P (VaWave))
                    {
                        case Choices::WSaw:  return 1.0f - 2.0f * f;
                        case Choices::WSqr:  return f < pw ? 0.9f : -0.9f;
                        case Choices::WRamp: return 2.0f * f - 1.0f;
                        case Choices::WJuno: return (f < pw ? 0.45f : -0.45f) + 0.5f - f;
                        case Choices::WSin:  return std::sin (tw * f);
                        case Choices::WSin2: return std::sin (tw * f) * std::abs (std::sin (tw * f));
                        case Choices::WTri2: { const float t = 1.0f - 4.0f * std::abs (f - 0.5f); return t * t * t; }
                        case Choices::WTri3: return juce::jlimit (-0.8f, 0.8f, 1.6f - 6.4f * std::abs (f - 0.5f));
                        default:             return 1.0f - 4.0f * std::abs (f - 0.5f);
                    }
                }
                case Choices::OscSuperSaw:
                {
                    float s = 0.0f;
                    const float det = 0.12f * (float) P (SsawDetune) / 127.0f;
                    for (int i = 0; i < 7; ++i) { const float q = x * (1.0f + det * (float) (i - 3)) + ph[(size_t) i]; s += 1.0f - 2.0f * (q - std::floor (q)); }
                    return s * 0.24f;
                }
                case Choices::OscFM:
                {
                    const float ix = 6.0f * (float) P (FmIndex) / 127.0f;
                    return std::sin (tw * x + ix * std::sin (tw * x * fmRatioValues[P (FmRatio)]));
                }
                case Choices::OscWT: return dsp::WavetableBank::get().read (P (WtTable), (float) P (WtPos) / 127.0f, (double) f, 0.002f);
                case Choices::OscPluck:
                    return std::exp (-x * (1.6f - 1.4f * (float) P (PlkDecay) / 127.0f)) * (std::sin (tw * x * 3.0f) + 0.6f * (float) P (PlkBright) / 127.0f * std::sin (tw * x * 9.0f + 1.0f)) * 0.7f;
                case Choices::OscMetal:
                {
                    const float inh = 1.0f + 0.4f * (float) P (MetInharm) / 127.0f;
                    return std::exp (-x * (1.3f - 1.1f * (float) P (MetDecay) / 127.0f))
                         * (std::sin (tw * x * 2.0f) + std::sin (tw * x * 5.51f * inh + (float) P (MetModel)) * 0.7f
                            + std::sin (tw * x * 11.3f * inh) * (float) P (MetBright) / 127.0f) * 0.42f;
                }
                default: return 0.0f;
            }
        };
        juce::Path line;
        bool begun = false;
        float brown = 0.0f;
        for (float x = 0.0f; x <= area.getWidth(); x += 1.0f)
        {
            float y;
            if (type == Choices::OscNoise)
            {
                const float n = rng.nextFloat() * 2.0f - 1.0f;
                const int col = P (NoiseColor);
                brown = juce::jlimit (-1.0f, 1.0f, brown * 0.96f + n * 0.25f);
                y = col == Choices::NoiseWhite ? n * 0.8f : col == Choices::NoiseCrackle ? (std::abs (n) > 0.94f ? n : n * 0.04f) : col == Choices::NoiseMetal ? n * std::sin (x * 1.3f) : col == Choices::NoiseBrown ? brown : (n + brown) * 0.5f;
            }
            else y = wave (x / area.getWidth() * 2.0f);
            const float py = area.getCentreY() - juce::jlimit (-1.05f, 1.05f, y) * area.getHeight() * 0.45f;
            if (! begun) { line.startNewSubPath (area.getX() + x, py); begun = true; } else line.lineTo (area.getX() + x, py);
        }
        g.setColour (Colours::accent);
        g.strokePath (line, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved));
    }

    // ===================================================================== LFO et LFO a pas
    void LfoView::watch (std::vector<int>& v)
    {
        const int t = ed.control.lfoTab.load();
        v.push_back (t);
        const int b = t < 2 ? PartialP::L1Wave + t * PartialP::kLfoStride : PartialP::S1Len + (t - 2) * PartialP::kStepStride;
        for (int i = 0; i < (t < 2 ? PartialP::kLfoStride : PartialP::kStepStride); ++i) v.push_back (ed.control.shown ({ R::Part, b + i }));
    }

    void LfoView::paint (juce::Graphics& g)
    {
        background (g);
        const int t = ed.control.lfoTab.load();
        const float W = (float) getWidth(), H = (float) getHeight();
        g.setColour (Colours::panelEdge);
        g.drawHorizontalLine ((int) (H * 0.5f), 4.0f, W - 4.0f);
        if (t >= 2)
        {
            const int b = PartialP::S1Len + (t - 2) * PartialP::kStepStride;
            const int len = ed.control.shown ({ R::Part, b });
            const float w = (W - 8.0f) / 16.0f;
            for (int i = 0; i < 16; ++i)
            {
                const float v = (float) ed.control.shown ({ R::Part, b + 7 + i }) / 72.0f;
                const float x = 4.0f + (float) i * w;
                g.setColour (i % 4 == 0 ? Colours::panelEdge : Colours::panel);
                g.fillRect (x + 1.0f, 4.0f, w - 2.0f, H - 8.0f);
                g.setColour (i < len ? Colours::accent : Colours::textFaint.withAlpha (0.4f));
                const float y = H * 0.5f - v * (H * 0.5f - 5.0f);
                g.fillRect (x + 1.0f, juce::jmin (y, H * 0.5f - 1.0f), w - 2.0f, juce::jmax (2.0f, std::abs (y - H * 0.5f)));
            }
            return;
        }
        const int wave = ed.control.shown ({ R::Part, PartialP::L1Wave + t * PartialP::kLfoStride });
        juce::Path line;
        bool begun = false;
        juce::Random rng (3);
        float hold = 0.6f, next = -0.5f;
        for (float x = 0.0f; x <= W - 12.0f; x += 1.0f)
        {
            const float ph = x / (W - 12.0f) * 3.0f, f = ph - std::floor (ph);
            float y = 0.0f;
            const int seg = (int) (ph * 4.0f);
            if (x > 0.0f && seg != (int) ((x - 1.0f) / (W - 12.0f) * 12.0f)) { hold = next; next = rng.nextFloat() * 2.0f - 1.0f; }
            switch (wave)
            {
                case Choices::LSin:   y = std::sin (f * juce::MathConstants<float>::twoPi); break;
                case Choices::LTri:   y = 1.0f - 4.0f * std::abs (f - 0.5f); break;
                case Choices::LSawUp: y = 2.0f * f - 1.0f; break;
                case Choices::LSawDw: y = 1.0f - 2.0f * f; break;
                case Choices::LSqr:   y = f < 0.5f ? 1.0f : -1.0f; break;
                case Choices::LRnd:   y = hold + (next - hold) * (ph * 4.0f - (float) seg); break;
                default:              y = hold; break;
            }
            const float py = H * 0.5f - y * (H * 0.5f - 10.0f);
            if (! begun) { line.startNewSubPath (6.0f + x, py); begun = true; } else line.lineTo (6.0f + x, py);
        }
        g.setColour (Colours::gold);
        g.strokePath (line, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved));
    }

    void LfoView::grab (juce::Point<float> m, bool)
    {
        const int t = ed.control.lfoTab.load();
        if (t < 2) return;
        const int i = juce::jlimit (0, 15, (int) ((m.x - 4.0f) / (((float) getWidth() - 8.0f) / 16.0f)));
        const float H = (float) getHeight();
        const int v = (int) std::lround (juce::jlimit (-1.0f, 1.0f, (H * 0.5f - m.y) / (H * 0.5f - 5.0f)) * 72.0f);
        ed.control.setUser ({ R::Part, PartialP::S1Len + (t - 2) * PartialP::kStepStride + 7 + i }, v);
    }

    // ===================================================================== sample
    const SampleData* SampleView::sample() const
    {
        auto& tr = ed.track (ed.selTrack());
        if (kind == Layer) return tr.insts[(size_t) ed.selInst()].layers[(size_t) ed.control.selLayer.load()].sample.load();
        if (kind == Sampler) return tr.smpSample.load();
        return ed.currentClip (ed.selTrack()).loop.load();
    }

    void SampleView::watch (std::vector<int>& v)
    {
        auto* s = sample();
        v.push_back ((int) (juce::pointer_sized_int) s);
        if (kind == Layer) { v.push_back (ed.control.shown ({ R::Layer, LayerP::Start })); v.push_back (ed.control.shown ({ R::Layer, LayerP::End })); }
        if (kind == Sampler) for (int i : { (int) SamplerP::Start, (int) SamplerP::End, (int) SamplerP::Mode, (int) SamplerP::Slices }) v.push_back (ed.control.shown ({ R::Smp, i }));
        if (kind == Loop) v.push_back (ed.engine.playing.load() ? (int) (ed.engine.position.load() * 24.0) : -1);
    }

    void SampleView::paint (juce::Graphics& g)
    {
        background (g);
        auto* s = sample();
        const auto area = getLocalBounds().toFloat().reduced (6.0f, 8.0f);
        if (s == nullptr)
        {
            g.setColour (Colours::textDim);
            g.setFont (panelFont (14.0f));
            g.drawFittedText (kind == Loop ? "Pas de boucle dans ce clip : ENREGISTRER, CHARGER, ou glisse un WAV ici." : "Vide : CHARGER, ou glisse un WAV ici.",
                              getLocalBounds().reduced (10), juce::Justification::centred, 2);
            return;
        }
        drawPeaks (g, s->buffer, area, kind == Loop ? Colours::gold : Colours::accent);
        g.setColour (Colours::text);
        g.setFont (panelFont (12.0f, true));
        g.drawText (s->name, area.reduced (4.0f, 0.0f), juce::Justification::topLeft);
        if (kind == Loop)
        {
            if (ed.engine.playing.load())
            {
                const double q = 4.0 * juce::jmax (1, ed.currentClip (ed.selTrack()).settings.get (ClipP::LoopBars));
                const double p = std::fmod (ed.engine.position.load(), q) / q;
                g.fillRect (area.getX() + (float) p * area.getWidth(), area.getY(), 2.0f, area.getHeight());
            }
            return;
        }
        const auto sc = kind == Layer ? R::Layer : R::Smp;
        const float a = (float) ed.control.shown ({ sc, kind == Layer ? (int) LayerP::Start : (int) SamplerP::Start }) / 1000.0f;
        const float b = (float) ed.control.shown ({ sc, kind == Layer ? (int) LayerP::End : (int) SamplerP::End }) / 1000.0f;
        const float xa = area.getX() + a * area.getWidth(), xb = area.getX() + b * area.getWidth();
        g.setColour (screenBg.withAlpha (0.72f));
        g.fillRect (area.getX(), area.getY(), xa - area.getX(), area.getHeight());
        g.fillRect (xb, area.getY(), area.getRight() - xb, area.getHeight());
        if (kind == Sampler && ed.control.shown ({ R::Smp, SamplerP::Mode }) == Choices::SmpSlice)
        {
            const int n = 4 << ed.control.shown ({ R::Smp, SamplerP::Slices });
            g.setFont (panelFont (11.0f, true));
            for (int i = 0; i < n; ++i)
            {
                const float x = xa + (xb - xa) * (float) i / (float) n;
                g.setColour (Colours::gold.withAlpha (0.8f));
                g.fillRect (x, area.getY(), 1.0f, area.getHeight());
                g.drawText (juce::String (i + 1), juce::Rectangle<float> (x + 3.0f, area.getBottom() - 16.0f, 24.0f, 14.0f), juce::Justification::centredLeft);
            }
        }
        g.setColour (Colours::text);
        g.fillRect (xa - 1.0f, area.getY() - 4.0f, 3.0f, area.getHeight() + 8.0f);
        g.fillRect (xb - 1.0f, area.getY() - 4.0f, 3.0f, area.getHeight() + 8.0f);
    }

    void SampleView::grab (juce::Point<float> m, bool first)
    {
        if (kind == Loop || sample() == nullptr) return;
        const auto sc = kind == Layer ? R::Layer : R::Smp;
        const R ra (sc, kind == Layer ? (int) LayerP::Start : (int) SamplerP::Start), rb (sc, kind == Layer ? (int) LayerP::End : (int) SamplerP::End);
        const int v = juce::jlimit (0, 1000, (int) std::lround ((m.x - 6.0f) / ((float) getWidth() - 12.0f) * 1000.0f));
        const int a = ed.control.get (ra), b = ed.control.get (rb);
        if (first) held = std::abs (v - a) <= std::abs (v - b) ? 0 : 1;
        if (held == 0) ed.control.setUser (ra, juce::jmin (v, b - 5));
        else           ed.control.setUser (rb, juce::jmax (v, a + 5));
    }

    // ===================================================================== partiels 1-4
    namespace
    {
        class PartialTabs : public juce::Component, public juce::SettableTooltipClient
        {
        public:
            explicit PartialTabs (MCR7Editor& e) : ed (e)
            { setTooltip ("Un son de synthe = 4 couches (partiels). Clic = regler cette couche. Pastille = l'allumer ou l'eteindre. Clic droit = copier ses reglages."); }
            void paint (juce::Graphics& g) override
            {
                auto& tone = ed.track (ed.selTrack()).tone;
                for (int i = 0; i < kNumPartials; ++i)
                {
                    const bool sel = ed.control.selPartial.load() == i, on = tone.getP (i, PartialP::Switch) == 1;
                    auto c = cell (i);
                    drawBox (g, c.toFloat(), sel ? Colours::accent : Colours::buttonOff, sel ? Colours::accent : Colours::buttonEdge);
                    g.setColour (on ? Colours::gold : Colours::panelEdge);
                    const auto d = juce::Rectangle<float> ((float) c.getX() + 8.0f, (float) c.getCentreY() - 6.0f, 12.0f, 12.0f);
                    g.fillEllipse (d);
                    g.setColour (Colours::textDim);
                    g.drawEllipse (d, 1.0f);
                    ParamDef def = partialDefs[PartialP::OscType];
                    g.setColour (sel ? juce::Colours::white : on ? Colours::text : Colours::textFaint);
                    g.setFont (panelFont (12.5f, true));
                    g.drawFittedText (juce::String (i + 1) + "  " + (on ? formatParam (def, tone.getP (i, PartialP::OscType)) : juce::String ("eteint")),
                                      c.withTrimmedLeft (26), juce::Justification::centredLeft, 1, 0.6f);
                }
            }
            void mouseDown (const juce::MouseEvent& e) override
            {
                auto& tone = ed.track (ed.selTrack()).tone;
                for (int i = 0; i < kNumPartials; ++i)
                {
                    auto c = cell (i);
                    if (! c.contains (e.getPosition())) continue;
                    if (e.mods.isPopupMenu())
                    {
                        juce::PopupMenu pm;
                        pm.addSectionHeader ("Partiel " + juce::String (i + 1));
                        for (int d = 0; d < kNumPartials; ++d) if (d != i) pm.addItem (d + 1, "Copier ses reglages vers le partiel " + juce::String (d + 1));
                        auto* t = &tone;
                        pm.showMenuAsync ({}, [t, i] (int r) { if (r > 0) t->partials[(size_t) (r - 1)].copyFrom (t->partials[(size_t) i]); });
                        return;
                    }
                    if (e.x < c.getX() + 26)
                    {
                        const bool on = tone.getP (i, PartialP::Switch) == 1;
                        tone.setP (i, PartialP::Switch, on ? 0 : 1);
                        ed.commitAudition (true);
                    }
                    ed.control.selPartial.store (i);
                    ed.refreshAll();
                }
            }
            juce::String state() const
            {
                juce::String s;
                auto& tone = ed.track (ed.selTrack()).tone;
                for (int i = 0; i < kNumPartials; ++i) s << tone.getP (i, PartialP::Switch) << tone.getP (i, PartialP::OscType);
                return s;
            }
        private:
            juce::Rectangle<int> cell (int i) const { const int w = getWidth() / kNumPartials; return { i * w + 2, 0, w - 4, getHeight() }; }
            MCR7Editor& ed;
        };

        // les 16 instruments du kit
        class InstGrid : public juce::Component, public juce::SettableTooltipClient
        {
        public:
            explicit InstGrid (MCR7Editor& e) : ed (e) { setTooltip ("Clic = choisir l'instrument et l'entendre. Glisse un ou plusieurs WAV sur une case pour les charger."); }
            void paint (juce::Graphics& g) override
            {
                auto& tr = ed.track (ed.selTrack());
                for (int i = 0; i < kDrumInsts; ++i)
                {
                    const bool sel = ed.selInst() == i;
                    auto c = cell (i);
                    drawBox (g, c.toFloat(), sel ? Colours::accent : Colours::buttonOff, sel ? Colours::accent : Colours::buttonEdge);
                    auto* s = tr.insts[(size_t) i].firstSample();
                    g.setColour (sel ? juce::Colours::white.withAlpha (0.8f) : Colours::textFaint);
                    g.setFont (panelFont (11.0f, true));
                    g.drawText (juce::String (i + 1), c.reduced (6, 0).withWidth (18), juce::Justification::centredLeft);
                    g.setColour (sel ? juce::Colours::white : s != nullptr ? Colours::text : Colours::textFaint);
                    g.setFont (panelFont (12.5f, true));
                    g.drawFittedText (s != nullptr ? s->name : juce::String ("(vide)"), c.withTrimmedLeft (24).withTrimmedRight (4), juce::Justification::centredLeft, 1, 0.6f);
                }
            }
            void mouseDown (const juce::MouseEvent& e) override
            {
                for (int i = 0; i < kDrumInsts; ++i)
                    if (cell (i).contains (e.getPosition())) { ed.engine.selectedInst[(size_t) ed.selTrack()].store (i); held = i; ed.playNote (i, 110, true); ed.refreshAll(); }
            }
            void mouseUp (const juce::MouseEvent&) override { if (held >= 0) ed.playNote (held, 0, false); held = -1; }
            juce::Rectangle<int> cell (int i) const { const int w = getWidth() / 8, h = getHeight() / 2; return { (i % 8) * w + 2, (i / 8) * h + 2, w - 4, h - 4 }; }
        private:
            MCR7Editor& ed;
            int held = -1;
        };
    }

    // ===================================================================== SON
    juce::String SoundPage::makeSignature()
    {
        const int t = ed.selTrack();
        auto& tr = ed.track (t);
        juce::String s;
        s << t << "." << tr.type.load() << "." << getWidth() << "." << ed.control.fxSlot().type.load();
        if (tr.type.load() == Choices::TrackTone)
            s << "." << ed.control.selPartial.load() << "." << tr.tone.getP (ed.control.selPartial.load(), PartialP::OscType)
              << "." << tr.tone.getP (ed.control.selPartial.load(), PartialP::FltModel)
              << "." << ed.control.lfoTab.load() << "." << ed.control.voiceTab.load()
              << "." << tr.tone.getP (ed.control.selPartial.load(), PartialP::L1Wave + 1) << tr.tone.getP (ed.control.selPartial.load(), PartialP::L1Wave + 1 + PartialP::kLfoStride);
        if (tr.type.load() == Choices::TrackDrum) s << "." << ed.control.selLayer.load();
        return s;
    }

    int SoundPage::instAt (juce::Point<int> p) const
    {
        for (auto* c : extras)
            if (auto* ig = dynamic_cast<const InstGrid*> (c))
                for (int i = 0; i < kDrumInsts; ++i)
                    if (ig->cell (i).contains (p - ig->getPosition())) return i;
        return -1;
    }

    void SoundPage::tick()
    {
        for (auto* c : extras)
        {
            if (auto* gr = dynamic_cast<Graph*> (c)) gr->refresh();
            else if (auto* pt = dynamic_cast<PartialTabs*> (c)) { const auto st = pt->state(); if (st != pt->getComponentID()) { pt->setComponentID (st); pt->repaint(); } }
            else if (auto* ig = dynamic_cast<InstGrid*> (c)) { const auto st = juce::String (ed.selInst()) + ed.track (ed.selTrack()).kitName; if (st != ig->getComponentID()) { ig->setComponentID (st); ig->repaint(); } }
        }
        const int t = ed.selTrack();
        if (nameButton != nullptr) nameButton->setText (ed.soundName (t));
        if (keepButton != nullptr) keepButton->setState (ed.audition[(size_t) t].active, true);
    }

    void SoundPage::build()
    {
        nameButton = keepButton = nullptr;
        auto r = getLocalBounds();
        header (r.removeFromTop (34));
        r.removeFromTop (6);
        switch (ed.track (ed.selTrack()).type.load())
        {
            case Choices::TrackDrum:    buildDrum (r); break;
            case Choices::TrackSampler: buildSampler (r); break;
            case Choices::TrackLooper:  buildLooper (r); break;
            default:                    buildTone (r); break;
        }
    }

    void SoundPage::header (juce::Rectangle<int> r)
    {
        const int type = ed.track (ed.selTrack()).type.load();
        auto btn = [&] (int w, const juce::String& txt, std::function<void()> f, const juce::String& help)
        { auto* b = addButton (r.removeFromLeft (w), txt, std::move (f), help); r.removeFromLeft (4); return b; };
        btn (34, "<", [this] { ed.browserStep (1, -1); }, "Son precedent : on l'entend tout de suite.")->symbol = "left";
        nameButton = btn (230, ed.soundName (ed.selTrack()), [this] { ed.setView (MCR7Editor::View::Files); }, "Le son de la piste. Clic = ouvrir la banque.");
        nameButton->fontSize = 16.0f;
        btn (34, ">", [this] { ed.browserStep (1, 1); }, "Son suivant : on l'entend tout de suite.")->symbol = "right";
        keepButton = btn (84, "GARDER", [this] { ed.commitAudition(); }, "Garder le son ecoute (ENTER). Changer d'onglet ou de piste sans garder remet le son d'origine.");
        if (type == Choices::TrackTone)
        {
            btn (110, "ENREGISTRER", [this] { ed.saveToneFile(); }, "Ranger ce son dans MES SONS (Documents/RMC7/Tones).");
            btn (84, "SON VIDE", [this] { ed.commitAudition (true); ed.track (ed.selTrack()).tone.reset(); ed.popup ("SON", "remis a zero", 800); }, "Repartir d'un son vide.");
            r.removeFromLeft (10);
            addView (new PartialTabs (ed), r);
        }
        else if (type == Choices::TrackDrum)
        {
            btn (110, "ENREGISTRER", [this] { ed.saveKitFile(); }, "Ranger ce kit dans MES KITS (Documents/RMC7/Kits).");
            btn (150, "COPIER VERS TOUS", [this]
            {
                auto& tr = ed.track (ed.selTrack());
                const auto& src = tr.insts[(size_t) ed.selInst()].p;
                for (int i = 0; i < kDrumInsts; ++i) if (i != ed.selInst()) tr.insts[(size_t) i].p.copyFrom (src);
                ed.commitAudition (true);
                ed.popup ("KIT", "reglages copies sur les 16 pads", 900);
            }, "Copier les reglages de l'instrument choisi sur tout le kit (pas les samples).");
        }
        else if (type == Choices::TrackSampler)
            btn (150, "CHARGER UN WAV", [this] { ed.chooseSamplerFile(); }, "Choisir le sample de la piste. On peut aussi le glisser sur la fenetre.");
    }

    void SoundPage::effectBlock (juce::Rectangle<int> r, int cols, int rows)
    {
        auto in = addBlock ("EFFET", "fx", r);
        // le nom de l'effet prend deux cases, ses reglages le reste
        const int cw = in.getWidth() / cols, ch = in.getHeight() / rows;
        addDial (juce::Rectangle<int> (in.getX(), in.getY(), cw * 2, ch).reduced (1), { { R::FxType, 0 }, "TYPE" });
        const auto slots = ed.control.fxSlots (false);
        for (int i = 0; i < (int) slots.size(); ++i)
        {
            const int c = i + 2;
            if (c >= cols * rows) break;
            addDial (juce::Rectangle<int> (in.getX() + (c % cols) * cw, in.getY() + (c / cols) * ch, cw, ch).reduced (1), slots[(size_t) i], Colours::gold);
        }
    }

    void SoundPage::buildTone (juce::Rectangle<int> r)
    {
        using namespace PartialP;
        const int gap = 6;
        const int h = (r.getHeight() - gap * 2) / 3;
        auto row1 = r.removeFromTop (h); r.removeFromTop (gap);
        auto row2 = r.removeFromTop (h); r.removeFromTop (gap);
        auto row3 = r;

        // ---- rangee 1 : OSCILLATEUR > HAUTEUR > FILTRE
        {
            auto in = addBlock ("OSCILLATEUR " + juce::String (ed.control.selPartial.load() + 1), "osc", row1.removeFromLeft (542));
            row1.removeFromLeft (gap);
            auto left = in.removeFromLeft (140);
            addDial (left.removeFromTop (44), { { R::Part, OscType }, "TYPE" });
            auto* v = addView (new OscView (ed), left.reduced (0, 2));
            v->setTooltip ("La forme de l'onde. Pour un oscillateur PCM : glisse un WAV sur la fenetre.");
            in.removeFromLeft (6);
            auto slots = ed.control.oscSlots();
            while (slots.size() < 6) slots.push_back ({});
            const bool pcm = ed.track (ed.selTrack()).tone.getP (ed.control.selPartial.load(), OscType) == Choices::OscPCM;
            slots.push_back ({ { R::Part, OscGain }, "GAIN" });
            slots.push_back ({ { R::Part, AmpLevel }, "NIVEAU" });
            slots.push_back ({ { R::Part, AmpPan }, "PAN" });
            slots.push_back ({ { R::Part, AmpVelSens }, "VELOCITE" });
            slots.push_back ({ { R::Part, DriveType }, "SATURATION" });
            slots.push_back ({ { R::Part, Drive }, "DRIVE" });
            addDials (in, slots, 6, 2);
            if (pcm) addButton (juce::Rectangle<int> (in.getX() + in.getWidth() / 2 + 4, in.getY() + 18, in.getWidth() / 2 - 8, 28), "CHARGER UN WAV", [this] { ed.choosePcm (ed.selTrack(), ed.control.selPartial.load()); }, "Le sample joue par cet oscillateur.");
        }
        {
            auto in = addBlock ("HAUTEUR", "pitch", row1.removeFromLeft (142));
            row1.removeFromLeft (gap);
            addDials (in, { { { R::Part, Coarse }, "DEMI-TON" }, { { R::Part, Fine }, "FIN" }, { { R::Part, PenvDepth }, "ENV" }, { { R::Part, PenvVelSens }, "VELO > ENV" } }, 2, 2, envColour (0));
        }
        {
            auto in = addBlock ("FILTRE", "filter", row1);
            auto* fg = addView (new FilterGraph (ed, "filter", R::Part), in.removeFromLeft (230).reduced (0, 2));
            fg->setTooltip ("Tire le point : gauche/droite = cutoff, haut/bas = resonance.");
            in.removeFromLeft (6);
            const bool vcf = ed.track (ed.selTrack()).tone.getP (ed.control.selPartial.load(), FltModel) == Choices::ModelVCF;
            addDials (in, { { { R::Part, Cutoff }, "CUTOFF" }, { { R::Part, Reso }, "RESO" }, { { R::Part, FenvDepth }, "ENV" }, { { R::Part, FenvVelSens }, "VELO > ENV" }, { { R::Part, Keyfollow }, "CLAVIER" },
                            { { R::Part, FltModel }, "MODELE" }, { { R::Part, vcf ? VcfType : TvfType }, "TYPE" }, { { R::Part, FltSlope }, "PENTE" }, { { R::Part, HpfCutoff }, "COUPE-BAS" },
                            { { R::Tone, ToneP::DriveOfs }, "DRIVE SON" } }, 5, 2);
        }

        // ---- rangee 2 : les trois enveloppes
        const int ew = (row2.getWidth() - gap * 2) / 3;
        auto env = [&] (int i, const juce::String& title, const juce::String& page, std::vector<EnvGraph::Pt> pts, int start, bool bip, std::vector<KSlot> slots)
        {
            auto b = i == 2 ? row2 : row2.removeFromLeft (ew);
            if (i < 2) row2.removeFromLeft (gap);
            auto in = addBlock (title, page, b);
            auto* gr = addView (new EnvGraph (ed, page, R::Part, std::move (pts), start, 2, bip), in.removeFromLeft (188).reduced (0, 2));
            gr->setColour (juce::Slider::trackColourId, envColour (i));
            gr->setTooltip ("Tire les points : gauche/droite = temps, haut/bas = niveau.");
            in.removeFromLeft (4);
            addDials (in, slots, 4, 2, envColour (i));
        };
        env (0, "ENV HAUTEUR", "pitch", { { PenvT1, PenvL1 }, { PenvT2, PenvL2 }, { PenvT3, PenvL3 }, { PenvT4, PenvL4 } }, PenvL0, true,
             { { { R::Part, PenvT1 }, "ATTACK" }, { { R::Part, PenvT2 }, "DECAY" }, { { R::Part, PenvT3 }, "DECAY 2" }, { { R::Part, PenvT4 }, "RELEASE" },
               { { R::Part, PenvL0 }, "DEPART" }, { { R::Part, PenvL1 }, "SOMMET" }, { { R::Part, PenvL2 }, "PALIER" }, { { R::Part, PenvL3 }, "SUSTAIN" } });
        env (1, "ENV FILTRE", "fenv", { { FenvT1, FenvL1 }, { FenvT2, FenvL2 }, { FenvT3, FenvL3 }, { FenvT4, FenvL4 } }, FenvL0, false,
             { { { R::Part, FenvT1 }, "ATTACK" }, { { R::Part, FenvT2 }, "DECAY" }, { { R::Part, FenvT3 }, "DECAY 2" }, { { R::Part, FenvT4 }, "RELEASE" },
               { { R::Part, FenvL0 }, "DEPART" }, { { R::Part, FenvL1 }, "SOMMET" }, { { R::Part, FenvL2 }, "PALIER" }, { { R::Part, FenvL3 }, "SUSTAIN" } });
        env (2, "ENV VOLUME", "aenv", { { AenvT1, AenvL1 }, { AenvT2, AenvL2 }, { AenvT3, AenvL3 }, { AenvT4, -1, 0.0f } }, -1, false,
             { { { R::Part, AenvT1 }, "ATTACK" }, { { R::Part, AenvT2 }, "DECAY" }, { { R::Part, AenvT3 }, "DECAY 2" }, { { R::Part, AenvT4 }, "RELEASE" },
               { { R::Part, AenvL1 }, "SOMMET" }, { { R::Part, AenvL2 }, "PALIER" }, { { R::Part, AenvL3 }, "SUSTAIN" } });

        // ---- rangee 3 : LFO, VOIX, EFFET
        {
            auto in = addBlock ("LFO", "lfo", row3.removeFromLeft (440));
            row3.removeFromLeft (gap);
            addTabs ({ "LFO 1", "LFO 2", "PAS 1", "PAS 2" }, [this] { return ed.control.lfoTab.load(); }, [this] (int i) { ed.control.lfoTab.store (i); });
            auto* lv = addView (new LfoView (ed), in.removeFromLeft (170).reduced (0, 2));
            lv->setTooltip ("PAS 1 et PAS 2 : dessine les 16 hauteurs a la souris.");
            in.removeFromLeft (4);
            addDials (in, ed.control.lfoSlots(), 4, 2, Colours::gold);
        }
        {
            auto in = addBlock ("VOIX", "voice", row3.removeFromLeft (476));
            row3.removeFromLeft (gap);
            addTabs ({ "SON", "UNISON", "MELANGE", "MATRICE", "ZONES", "TOUT" }, [this] { return ed.control.voiceTab.load(); }, [this] (int i) { ed.control.voiceTab.store (i); });
            auto slots = ed.control.voiceSlots();
            const int n = (int) slots.size();
            addDials (in, slots, n > 12 ? 7 : n > 8 ? 6 : 4, 2);
        }
        effectBlock (row3, 6, 2);
    }

    void SoundPage::buildDrum (juce::Rectangle<int> r)
    {
        using namespace DrumP;
        const int gap = 6;
        addView (new InstGrid (ed), r.removeFromTop (72));
        r.removeFromTop (gap);
        const int h = (r.getHeight() - gap) / 2;
        auto row1 = r.removeFromTop (h); r.removeFromTop (gap);
        auto row2 = r;
        {
            auto in = addBlock ("SAMPLE", "sample", row1.removeFromLeft (760));
            row1.removeFromLeft (gap);
            addTabs ({ "COUCHE 1", "COUCHE 2", "COUCHE 3" }, [this] { return ed.control.selLayer.load(); }, [this] (int i) { ed.control.selLayer.store (i); });
            auto top = in.removeFromLeft (330);
            auto bts = top.removeFromBottom (28);
            auto* sv = addView (new SampleView (ed, SampleView::Layer), top.reduced (0, 2));
            sv->setTooltip ("Tire les deux barres : debut et fin du sample.");
            addButton (bts.removeFromLeft (110).reduced (1), "CHARGER", [this] { ed.chooseSample (ed.selTrack(), ed.selInst(), ed.control.selLayer.load()); }, "Charger un WAV dans cette couche.");
            addButton (bts.removeFromLeft (90).reduced (1), "VIDER", [this] { ed.project.clearDrumSample (ed.selTrack(), ed.selInst(), ed.control.selLayer.load()); ed.commitAudition (true); }, "Retirer le sample de cette couche.");
            in.removeFromLeft (6);
            addDials (in, { { { R::Layer, LayerP::Switch }, "MARCHE" }, { { R::Layer, LayerP::Level }, "NIVEAU" }, { { R::Layer, LayerP::Coarse }, "HAUTEUR" }, { { R::Layer, LayerP::Fine }, "FIN" }, { { R::Layer, LayerP::Pan }, "PAN" }, { { R::Layer, LayerP::Gain }, "GAIN" },
                            { { R::Layer, LayerP::Start }, "DEBUT" }, { { R::Layer, LayerP::End }, "FIN SAMPLE" }, { { R::Layer, LayerP::Reverse }, "ENVERS" }, { { R::Layer, LayerP::VelLo }, "VELO MIN" }, { { R::Layer, LayerP::VelHi }, "VELO MAX" }, { { R::Layer, LayerP::VelFade }, "FONDU VELO" } }, 6, 2);
        }
        {
            auto in = addBlock ("SON DU PAD", "main", row1);
            addDials (in, { { { R::Drum, Coarse }, "PITCH" }, { { R::Drum, Level }, "GAIN" }, { { R::Drum, Drive }, "DRIVE" }, { { R::Drum, Tone }, "TONE" }, { { R::Drum, Variation }, "VARIATION" },
                            { { R::Drum, Fine }, "FIN" }, { { R::Drum, Pan }, "PAN" }, { { R::Drum, VelSens }, "VELOCITE" }, { { R::Drum, MuteGrp }, "SE COUPENT" }, { { R::Drum, VoiceMode }, "VOIX" } }, 5, 2);
        }
        {
            auto in = addBlock ("ENVELOPPE", "aenv", row2.removeFromLeft (330));
            row2.removeFromLeft (gap);
            auto* gr = addView (new EnvGraph (ed, "aenv", R::Drum, { { AenvA, -1, 1.0f }, { AenvD, AenvS }, { AenvR, -1, 0.0f } }, -1, 1, false), in.removeFromLeft (120).reduced (0, 2));
            gr->setColour (juce::Slider::trackColourId, envColour (2));
            in.removeFromLeft (4);
            addDials (in, { { { R::Drum, AenvA }, "ATTACK" }, { { R::Drum, AenvD }, "DECAY" }, { { R::Drum, EnvMode }, "MODE" }, { { R::Drum, AenvS }, "SUSTAIN" }, { { R::Drum, AenvR }, "RELEASE" } }, 3, 2, envColour (2));
        }
        {
            auto in = addBlock ("CHUTE DE HAUTEUR", "main", row2.removeFromLeft (200));
            row2.removeFromLeft (gap);
            addDials (in, { { { R::Drum, PenvDepth }, "CHUTE" }, { { R::Drum, PenvD }, "TEMPS" }, { { R::Drum, PenvA }, "ATTACK" } }, 2, 2, envColour (0));
        }
        {
            auto in = addBlock ("FILTRE", "filter", row2.removeFromLeft (430));
            row2.removeFromLeft (gap);
            auto* fg = addView (new FilterGraph (ed, "filter", R::Drum), in.removeFromLeft (170).reduced (0, 2));
            fg->setTooltip ("Tire le point : gauche/droite = cutoff, haut/bas = resonance.");
            in.removeFromLeft (4);
            addDials (in, { { { R::Drum, Cutoff }, "CUTOFF" }, { { R::Drum, Reso }, "RESO" }, { { R::Drum, FltType }, "TYPE" }, { { R::Drum, FltSlope }, "PENTE" },
                            { { R::Drum, FenvDepth }, "ENV" }, { { R::Drum, FenvD }, "DECAY" }, { { R::Drum, FenvA }, "ATTACK" } }, 4, 2);
        }
        effectBlock (row2, 6, 2);
    }

    void SoundPage::buildSampler (juce::Rectangle<int> r)
    {
        using namespace SamplerP;
        const int gap = 6;
        {
            auto in = addBlock ("SAMPLE", "sample", r.removeFromTop (240));
            r.removeFromTop (gap);
            auto kn = in.removeFromBottom (74);
            auto* sv = addView (new SampleView (ed, SampleView::Sampler), in.reduced (0, 2));
            sv->setTooltip ("Tire les deux barres : debut et fin du sample.");
            addDials (kn.withWidth (820), { { { R::Smp, Mode }, "MODE" }, { { R::Smp, Slices }, "TRANCHES" }, { { R::Smp, Root }, "NOTE ORIG." }, { { R::Smp, Start }, "DEBUT" }, { { R::Smp, End }, "FIN" }, { { R::Smp, Loop }, "BOUCLE" }, { { R::Smp, Reverse }, "ENVERS" } }, 7, 1);
        }
        auto row1 = r.removeFromTop ((r.getHeight() - gap) / 2 + 20);
        r.removeFromTop (gap);
        {
            auto in = addBlock ("SON", "main", row1.removeFromLeft (400));
            row1.removeFromLeft (gap);
            addDials (in, { { { R::Smp, Coarse }, "PITCH" }, { { R::Smp, Fine }, "FIN" }, { { R::Smp, Gain }, "GAIN" }, { { R::Smp, Drive }, "DRIVE" }, { { R::Smp, Tone }, "TONE" }, { { R::Smp, Pan }, "PAN" }, { { R::Smp, VelSens }, "VELOCITE" } }, 4, 2);
        }
        {
            auto in = addBlock ("ENVELOPPE", "aenv", row1.removeFromLeft (420));
            row1.removeFromLeft (gap);
            auto* gr = addView (new EnvGraph (ed, "aenv", R::Smp, { { AenvA, -1, 1.0f }, { AenvD, AenvS }, { AenvR, -1, 0.0f } }, -1, 1, false), in.removeFromLeft (230).reduced (0, 2));
            gr->setColour (juce::Slider::trackColourId, envColour (2));
            in.removeFromLeft (4);
            addDials (in, { { { R::Smp, AenvA }, "ATTACK" }, { { R::Smp, AenvD }, "DECAY" }, { { R::Smp, AenvS }, "SUSTAIN" }, { { R::Smp, AenvR }, "RELEASE" } }, 2, 2, envColour (2));
        }
        {
            auto in = addBlock ("FILTRE", "filter", row1);
            addView (new FilterGraph (ed, "filter", R::Smp), in.removeFromLeft (230).reduced (0, 2));
            in.removeFromLeft (4);
            addDials (in, { { { R::Smp, Cutoff }, "CUTOFF" }, { { R::Smp, Reso }, "RESO" }, { { R::Smp, FltType }, "TYPE" }, { { R::Smp, FenvDepth }, "ENV" }, { { R::Smp, FenvD }, "DECAY ENV" } }, 3, 2);
        }
        effectBlock (r, 12, 1);
    }

    void SoundPage::buildLooper (juce::Rectangle<int> r)
    {
        const int gap = 6;
        {
            auto in = addBlock ("BOUCLE DU CLIP " + juce::String (ed.track (ed.selTrack()).currentClip.load() + 1), "main", r.removeFromTop (300));
            r.removeFromTop (gap);
            auto bar = in.removeFromBottom (34);
            addView (new SampleView (ed, SampleView::Loop), in.reduced (0, 2));
            auto btn = [&] (int w, const juce::String& t, std::function<void()> f, const juce::String& help) { addButton (bar.removeFromLeft (w).reduced (1, 2), t, std::move (f), help); bar.removeFromLeft (4); };
            btn (150, "ENREGISTRER", [this] { ed.control.action ("act.rec", true); }, "Enregistre une boucle a la prochaine mesure (comme REC en haut).");
            btn (150, "CHARGER UN WAV", [this] { ed.chooseLoopFile(); }, "Choisir une boucle WAV pour ce clip.");
            btn (110, "EFFACER", [this] { ed.currentClip (ed.selTrack()).loop.store (nullptr); ed.popup ("BOUCLE", "clip vide", 800); }, "Retirer la boucle du clip.");
            btn (110, "DOSSIER", [this] { ed.userFolder ("Loops").revealToUser(); }, "Ouvrir Documents/RMC7/Loops.");
            for (int d = 0; d < kNumTracks; ++d)
                if (d != ed.selTrack() && Project::trackTypeAllowed (d, Choices::TrackDrum))
                    btn (190, "DECOUPER > PISTE " + juce::String (d + 1), [this, d] { ed.sliceLoop (ed.selTrack(), d); }, "Coupe la boucle en 16 tranches sur les pads de cette piste, avec le motif qui la rejoue.");
        }
        auto row = r.removeFromTop (juce::jmin (180, r.getHeight()));
        {
            auto in = addBlock ("LECTURE ET ENREGISTREMENT", "main", row.removeFromLeft (560));
            row.removeFromLeft (gap);
            addDials (in, { { { R::Clp, ClipP::LoopBars }, "MESURES" }, { { R::Clp, ClipP::LoopPlay }, "LECTURE" }, { { R::Clp, ClipP::LoopPitch }, "HAUTEUR" }, { { R::Trk, TrackP::LoopSrc }, "SOURCE" }, { { R::Trk, TrackP::LoopRecMode }, "ENREG." } }, 5, 1);
        }
        effectBlock (row, 6, 2);
    }

    // ===================================================================== SEQUENCE
    SequencePage::SequencePage (MCR7Editor& e) : BlockPage (e)
    {
        grid = std::make_unique<SeqGrid> (e);
        locks = std::make_unique<LockList> (e);
        addAndMakeVisible (*grid);
        addAndMakeVisible (*locks);
    }

    SequencePage::~SequencePage() = default;

    juce::String SequencePage::makeSignature()
    {
        return juce::String (ed.track (ed.selTrack()).type.load()) + "." + juce::String (getWidth());
    }

    void SequencePage::build()
    {
        scopeButtons.clear();
        auto r = getLocalBounds();
        const bool looper = ed.isLooper (ed.selTrack());
        // ---- barre d'edition
        auto bar = r.removeFromTop (32);
        static const char* scopes[] = { "PAS", "LIGNE", "PISTE", "SCENE" };
        static const char* scopeHelp[] = { "Copier, coller, effacer : sur le pas choisi.", "...sur la ligne de l'instrument choisi (ou tout le clip d'un synthe).",
                                           "...sur tout le clip de la piste.", "...sur la scene en cours." };
        for (int i = 0; i < 4; ++i)
            scopeButtons.push_back (addButton (bar.removeFromLeft (72).reduced (1, 1), scopes[i], [this, i] { ed.editScope = i; }, scopeHelp[i]));
        bar.removeFromLeft (14);
        auto act = [&] (int w, const juce::String& t, int a, const juce::String& help) { return addButton (bar.removeFromLeft (w).reduced (1, 1), t, [this, a] { ed.editAction (a); }, help); };
        act (84, "COPIER", 0, "Ctrl+C");
        act (84, "COLLER", 1, "Ctrl+V");
        act (84, "EFFACER", 2, "Suppr");
        bar.removeFromLeft (14);
        act (40, "<", 4, "Decaler d'un pas vers la gauche.");
        act (40, ">", 5, "Decaler d'un pas vers la droite.");
        act (92, "INVERSER", 6, "Jouer a l'envers.");
        act (92, "DOUBLER", 7, "Doubler la longueur du clip en recopiant les pas.");
        act (110, "VIDER LE CLIP", 3, "Effacer tous les pas, mouvements et LOCKS du clip.");
        bar.removeFromLeft (14);
        addButton (bar.removeFromLeft (110).reduced (1, 1), "GENERER...", [this] { ed.showGenerateMenu(); }, "Rythmes euclidiens, hasard, accidents, velocites... Ctrl+Z pour revenir.");
        fillButton = addButton (bar.removeFromLeft (76).reduced (1, 1), "FILL", [this] { ed.control.action ("act.fill", true); }, "Tenir : joue les pas a condition FILL. Clic droit = controleur.");
        fillButton->onRelease = [this] { ed.control.action ("act.fill", false); };
        fillButton->actionId = "act.fill";
        fillButton->onRight = [this] { ed.showActionMenu ("act.fill", "FILL"); };
        r.removeFromTop (6);

        // ---- colonne de droite : pas choisi, LOCKS, clip
        auto right = r.removeFromRight (296);
        r.removeFromRight (6);
        grid->setBounds (r);
        locks->setVisible (! looper);
        if (! looper)
        {
            auto in = addBlock ("PAS CHOISI", {}, right.removeFromTop (172));
            right.removeFromTop (6);
            const int cw = in.getWidth() / 4, ch = in.getHeight() / 2;
            for (int i = 0; i < 8; ++i)
            {
                auto* d = new StepDial (ed, i);
                d->setBounds (juce::Rectangle<int> (in.getX() + (i % 4) * cw, in.getY() + (i / 4) * ch, cw, ch).reduced (1));
                d->setTooltip ("Reglage du pas choisi : glisser haut/bas, molette, double-clic = valeur d'origine.");
                dials.add (d);
                addAndMakeVisible (d);
            }
            auto cb = right.removeFromBottom (172);
            right.removeFromBottom (6);
            auto lk = addBlock ("LOCKS", {}, right);
            lockButton = addButton (juce::Rectangle<int> (right.getRight() - 116, right.getY() + 3, 110, 20), "LOCKS", [this] { ed.toggleLocks(); },
                                    "Allume : tous les potards (y compris le controleur) ne reglent plus que le pas choisi.");
            lockButton->ledColour = Colours::gold;
            lockButton->fontSize = 11.0f;
            locks->setBounds (lk);
            auto ci = addBlock ("CLIP", {}, cb);
            addDials (ci, { { { R::Clp, ClipP::StepLen }, "LONGUEUR" }, { { R::Clp, ClipP::FirstStep }, "DEPART" }, { { R::Clp, ClipP::Scale }, "VITESSE" }, { { R::Clp, ClipP::Mode }, "SENS" },
                            { { R::Clp, ClipP::Shuffle }, "SHUFFLE" }, { { R::Clp, ClipP::Transpose }, "TRANSPOSE" }, { { R::Clp, ClipP::Motion }, "MOUVEMENTS" }, { { R::Trk, TrackP::SoundSrc }, "SON PAR" } }, 4, 2);
        }
        else
        {
            lockButton = nullptr;
            auto ci = addBlock ("CLIP", {}, right.removeFromTop (172));
            addDials (ci, { { { R::Clp, ClipP::LoopBars }, "MESURES" }, { { R::Clp, ClipP::LoopPlay }, "LECTURE" }, { { R::Clp, ClipP::LoopPitch }, "HAUTEUR" } }, 3, 1);
        }
    }

    void SequencePage::tick()
    {
        for (int i = 0; i < (int) scopeButtons.size(); ++i) scopeButtons[(size_t) i]->setState (ed.editScope == i);
        if (fillButton != nullptr) fillButton->setState (ed.engine.fill.load());
        if (lockButton != nullptr)
        {
            lockButton->setState (ed.lockMode);
            lockButton->setText (ed.lockMode ? "ALLUME" : "ETEINT");
        }
        for (auto& b : blocks)
            if (b.title.startsWith ("PAS CHOISI") || b.title.startsWith ("PAS "))
            {
                const juce::String t = ed.gridStep >= 0 ? "PAS " + juce::String (ed.gridStep + 1) : juce::String ("PAS CHOISI");
                if (b.title != t) { b.title = t; repaint (b.r); }
            }
        grid->repaint();
        locks->repaint();
    }

    // ===================================================================== MIXER
    juce::String MixerPage::makeSignature() { return juce::String (getWidth()) + "." + juce::String (ed.project.globalMfx.type.load()); }

    juce::Rectangle<int> MixerPage::column (int t) const
    {
        const int w = 146;
        return { t * (w + 6), 0, w, getHeight() };
    }

    void MixerPage::build()
    {
        mutes.clear(); solos.clear(); meters.clear();
        for (int t = 0; t < kNumTracks; ++t)
        {
            auto c = column (t);
            blocks.push_back ({ {}, {}, c, {}, {}, {}, {} });
            auto in = c.reduced (6, 4);
            in.removeFromTop (42);
            const auto col = Colours::track (t);
            auto touch = [this, t] { ed.selectTrack (t); ed.setKPage ("mix"); };
            auto row = [&] (std::vector<KSlot> s, int h)
            {
                const int first = dials.size();
                addDials (in.removeFromTop (h), s, (int) s.size(), 1, col);
                for (int i = first; i < dials.size(); ++i) dials[i]->onTouch = touch;
            };
            row ({ { { R::Trk, TrackP::Pan, t }, "PAN" }, { { R::Trk, TrackP::RevSend, t }, "REVERB" } }, 66);
            row ({ { { R::Trk, TrackP::DlySend, t }, "DELAY" }, { { R::Trk, TrackP::ScatterSw, t }, "SCATTER" } }, 66);
            in.removeFromTop (4);
            row ({ { { R::Trk, TrackP::CompSw, t }, "COMP" }, { { R::Trk, TrackP::CompThresh, t }, "SEUIL" }, { { R::Trk, TrackP::CompRatio, t }, "TAUX" } }, 60);
            row ({ { { R::Trk, TrackP::CompAttack, t }, "ATT" }, { { R::Trk, TrackP::CompRelease, t }, "REL" }, { { R::Trk, TrackP::CompGain, t }, "GAIN" } }, 60);
            in.removeFromTop (4);
            auto bts = in.removeFromBottom (28);
            auto* s = addButton (bts.removeFromLeft (bts.getWidth() / 2).reduced (2), "SOLO", [this, t] { ed.control.toggleSolo (t); }, "Ecouter cette piste seule.");
            auto* m = addButton (bts.reduced (2), "MUTE", [this, t] { ed.control.toggleMute (t); }, "Couper la piste.");
            s->ledColour = m->ledColour = Colours::gold;
            for (auto* b : { s, m })
            {
                b->actionId = (b == s ? "act.solo." : "act.mute.") + juce::String (t);
                const juce::String id = b->actionId, nm = (b == s ? "SOLO " : "MUTE ") + juce::String (t + 1);
                b->onRight = [this, id, nm] { ed.showActionMenu (id, nm); };
            }
            solos.push_back (s); mutes.push_back (m);
            auto fr = in.reduced (0, 2);
            auto* f = addDial (fr.withTrimmedLeft (26).withTrimmedRight (40), { { R::Trk, TrackP::Level, t }, "VOLUME" }, col);
            f->look = Dial::Look::Fader;
            f->onTouch = touch;
            f->setTooltip ("Volume de la piste. Clic droit = l'assigner a un fader du controleur.");
            meters.push_back (juce::Rectangle<int> (fr.getRight() - 32, fr.getY() + 9, 10, fr.getHeight() - 36));
        }

        // ---- a droite : effet general et bus
        auto r = getLocalBounds().withTrimmedLeft (column (kNumTracks - 1).getRight() + 8);
        const int gap = 6;
        {
            auto in = addBlock ("EFFET GENERAL", "gfx", r.removeFromTop (170));
            r.removeFromTop (gap);
            const int cw = in.getWidth() / 7, ch = in.getHeight() / 2;
            addDial (juce::Rectangle<int> (in.getX(), in.getY(), cw, ch).reduced (1), { { R::GFxOn, 0 }, "MARCHE" });
            addDial (juce::Rectangle<int> (in.getX() + cw, in.getY(), cw * 2, ch).reduced (1), { { R::GFxType, 0 }, "TYPE" });
            const auto s = ed.control.fxSlots (true);
            for (int i = 0; i < (int) s.size() && i < 11; ++i)
                addDial (juce::Rectangle<int> (in.getX() + ((i + 3) % 7) * cw, in.getY() + ((i + 3) / 7) * ch, cw, ch).reduced (1), s[(size_t) i], Colours::gold);
        }
        const int h = (r.getHeight() - gap * 2) / 3;
        {
            auto row = r.removeFromTop (h);
            r.removeFromTop (gap);
            auto in = addBlock ("REVERB", "master", row.removeFromLeft ((row.getWidth() - gap) / 2));
            row.removeFromLeft (gap);
            addDials (in.withSizeKeepingCentre (in.getWidth(), juce::jmin (76, in.getHeight())), { { { R::Glob, GlobalP::RevLevel }, "NIVEAU" }, { { R::Glob, GlobalP::RevTime }, "DUREE" }, { { R::Glob, GlobalP::RevDamp }, "SOMBRE" }, { { R::Glob, GlobalP::RevWidth }, "LARGEUR" } }, 4, 1);
            in = addBlock ("DELAY", "master", row);
            addDials (in.withSizeKeepingCentre (in.getWidth(), juce::jmin (76, in.getHeight())), { { { R::Glob, GlobalP::DlyLevel }, "NIVEAU" }, { { R::Glob, GlobalP::DlyTime }, "TEMPS" }, { { R::Glob, GlobalP::DlyFeedback }, "RETOUR" }, { { R::Glob, GlobalP::DlyHfDamp }, "SOMBRE" } }, 4, 1);
        }
        {
            auto in = addBlock ("COMPRESSEUR GENERAL", "master", r.removeFromTop (h));
            r.removeFromTop (gap);
            addDials (in.withSizeKeepingCentre (in.getWidth(), juce::jmin (76, in.getHeight())), { { { R::Glob, GlobalP::MCompSw }, "MARCHE" }, { { R::Glob, GlobalP::MCompThresh }, "SEUIL" }, { { R::Glob, GlobalP::MCompRatio }, "TAUX" }, { { R::Glob, GlobalP::MCompAttack }, "ATTACK" },
                            { { R::Glob, GlobalP::MCompRelease }, "RELEASE" }, { { R::Glob, GlobalP::MCompGain }, "GAIN" }, { { R::Glob, GlobalP::ProjLevel }, "MASTER" } }, 7, 1);
        }
        {
            auto in = addBlock ("EQ GENERAL", "master", r);
            addDials (in.withSizeKeepingCentre (in.getWidth(), juce::jmin (76, in.getHeight())), { { { R::Glob, GlobalP::MEqSw }, "MARCHE" }, { { R::Glob, GlobalP::MEqLowGain }, "GRAVE" }, { { R::Glob, GlobalP::MEqLowFreq }, "FREQ" }, { { R::Glob, GlobalP::MEqMidGain }, "MEDIUM" },
                            { { R::Glob, GlobalP::MEqMidFreq }, "FREQ" }, { { R::Glob, GlobalP::MEqMidQ }, "LARGEUR" }, { { R::Glob, GlobalP::MEqHighGain }, "AIGU" }, { { R::Glob, GlobalP::MEqHighFreq }, "FREQ" } }, 8, 1);
        }
    }

    void MixerPage::tick()
    {
        bool playing[kNumTracks];
        int n = 0;
        for (int t = 0; t < kNumTracks; ++t) { playing[t] = ed.track (t).running.load(); n += playing[t] ? 1 : 0; }
        for (int t = 0; t < (int) mutes.size(); ++t)
        {
            mutes[(size_t) t]->setState (! playing[t]);
            solos[(size_t) t]->setState (playing[t] && n == 1);
        }
        for (auto& m : meters) repaint (m);
        repaint (0, 0, column (kNumTracks - 1).getRight(), 46);
    }

    void MixerPage::paint (juce::Graphics& g)
    {
        BlockPage::paint (g);
        for (int t = 0; t < kNumTracks; ++t)
        {
            auto c = column (t);
            const bool sel = t == ed.selTrack();
            if (sel) { g.setColour (juce::Colour (0xff2a1418)); g.fillRoundedRectangle (c.withHeight (44).toFloat().reduced (1.0f), 3.0f); }
            g.setColour (Colours::track (t));
            g.fillRect (c.getX() + 2, c.getY() + 2, c.getWidth() - 4, 4);
            g.setColour (Colours::text);
            g.setFont (panelFont (14.0f, true));
            g.drawFittedText (two (t + 1) + "  " + ed.soundName (t), c.getX() + 6, c.getY() + 8, c.getWidth() - 12, 20, juce::Justification::centred, 1, 0.6f);
            g.setColour (Colours::textDim);
            g.setFont (panelFont (11.0f));
            g.drawText (ed.typeName (t), c.getX(), c.getY() + 27, c.getWidth(), 14, juce::Justification::centred);
            if (t < (int) meters.size())
            {
                auto m = meters[(size_t) t].toFloat();
                g.setColour (screenBg);
                g.fillRect (m);
                const float lv = juce::jlimit (0.0f, 1.0f, ed.engine.meter[(size_t) t].load() * 1.6f);
                g.setColour (lv > 0.95f ? Colours::accent : Colours::gold);
                g.fillRect (m.withTop (m.getBottom() - m.getHeight() * lv));
            }
        }
    }

    void MixerPage::mouseDown (const juce::MouseEvent& e)
    {
        for (int t = 0; t < kNumTracks; ++t)
            if (column (t).contains (e.getPosition())) { ed.selectTrack (t); ed.setKPage ("mix"); return; }
        BlockPage::mouseDown (e);
    }

    // ===================================================================== FICHIERS
    juce::Rectangle<int> FilesPage::bankArea() const { return getLocalBounds().withWidth (230).withTrimmedTop (kHead + 4).reduced (6, 4); }
    juce::Rectangle<int> FilesPage::listArea() const { return getLocalBounds().withTrimmedLeft (236).withTrimmedRight (226).withTrimmedTop (kHead + 4).reduced (6, 4); }

    juce::String FilesPage::makeSignature() { return juce::String (getWidth()) + "." + juce::String (ed.track (ed.selTrack()).type.load()); }

    void FilesPage::build()
    {
        auto r = getLocalBounds();
        addBlock ("BANQUES", {}, r.removeFromLeft (230));
        r.removeFromLeft (6);
        auto right = r.removeFromRight (220);
        r.removeFromRight (6);
        addBlock ("CLIC = ECOUTER     2E CLIC, ENTER OU GARDER = LE PRENDRE", {}, r);
        auto in = addBlock ("FICHIERS", {}, right);
        auto btn = [&] (const juce::String& t, std::function<void()> f, const juce::String& help) { auto* b = addButton (in.removeFromTop (38).reduced (0, 3), t, std::move (f), help); return b; };
        keep = btn ("GARDER CE SON", [this] { ed.commitAudition(); }, "Garder le son ecoute (ENTER).");
        btn ("REMETTRE L'ORIGINAL", [this] { ed.cancelAllAuditions(); }, "Revenir au son d'avant l'ecoute.");
        in.removeFromTop (12);
        const int type = ed.track (ed.selTrack()).type.load();
        if (type == Choices::TrackTone)
        {
            btn ("ENREGISTRER LE SON", [this] { ed.saveToneFile(); }, "Il apparait ensuite dans MES SONS.");
            btn ("OUVRIR UN SON...", [this] { ed.loadToneFile(); }, "Fichier .mcr7tone");
            btn ("DOSSIER DES SONS", [this] { ed.userFolder ("Tones").revealToUser(); }, "Documents/RMC7/Tones");
        }
        else if (type == Choices::TrackDrum)
        {
            btn ("ENREGISTRER LE KIT", [this] { ed.saveKitFile(); }, "Il apparait ensuite dans MES KITS.");
            btn ("OUVRIR UN KIT...", [this] { ed.loadKitFile(); }, "Fichier .mcr7kit");
            btn ("DOSSIER DES KITS", [this] { ed.userFolder ("Kits").revealToUser(); }, "Documents/RMC7/Kits");
        }
        else if (type == Choices::TrackSampler)
        {
            btn ("CHARGER UN WAV...", [this] { ed.chooseSamplerFile(); }, "WAV, AIFF ou FLAC");
            btn ("DOSSIER SAMPLES", [this] { ed.userFolder ("Samples").revealToUser(); }, "Documents/RMC7/Samples : tes WAV mis ici apparaissent dans la banque.");
        }
        else
        {
            btn ("CHARGER UNE BOUCLE...", [this] { ed.chooseLoopFile(); }, "WAV, AIFF ou FLAC");
            btn ("DOSSIER DES BOUCLES", [this] { ed.userFolder ("Loops").revealToUser(); }, "Documents/RMC7/Loops");
        }
        btn ("RELIRE LES DOSSIERS", [this] { ed.brBanksType = -1; ed.rebuildBrowser(); lastPaint.clear(); }, "Si tu viens d'ajouter des fichiers.");
    }

    void FilesPage::tick()
    {
        const int t = ed.selTrack();
        if (keep != nullptr) keep->setState (ed.audition[(size_t) t].active, true);
        ed.rebuildBrowser();
        const auto now = juce::String (t) + "." + juce::String (ed.brView[(size_t) t]) + "." + juce::String (ed.brPage[(size_t) t]) + "." + juce::String (ed.brLoadedBank[(size_t) t])
                       + "." + juce::String (ed.brLoadedItem[(size_t) t]) + "." + juce::String ((int) ed.brBanks.size()) + ed.soundName (t) + juce::String (bankScroll);
        if (now != lastPaint) { lastPaint = now; repaint(); }
    }

    void FilesPage::paint (juce::Graphics& g)
    {
        BlockPage::paint (g);
        bankCells.clear(); itemCells.clear(); pageCells.clear();
        const int t = ed.selTrack();
        auto ba = bankArea();
        const int rowH = 26, vis = ba.getHeight() / rowH;
        bankScroll = juce::jlimit (0, juce::jmax (0, (int) ed.brBanks.size() - vis), bankScroll);
        for (int i = bankScroll; i < (int) ed.brBanks.size() && i < bankScroll + vis; ++i)
        {
            auto c = ba.removeFromTop (rowH).reduced (0, 1);
            const bool view = i == ed.brView[(size_t) t], has = i == ed.brLoadedBank[(size_t) t];
            drawBox (g, c.toFloat(), view ? Colours::accent : Colours::buttonOff, view ? Colours::accent : Colours::buttonEdge, 2.5f);
            g.setColour (view ? juce::Colours::white : has ? Colours::gold : Colours::text);
            g.setFont (panelFont (13.0f, true));
            g.drawFittedText (ed.brBanks[(size_t) i].name, c.reduced (8, 0).withTrimmedRight (34), juce::Justification::centredLeft, 1, 0.7f);
            g.setColour (view ? juce::Colours::white.withAlpha (0.8f) : Colours::textFaint);
            g.setFont (panelFont (11.0f));
            g.drawText (juce::String ((int) ed.brBanks[(size_t) i].items.size()), c.reduced (8, 0), juce::Justification::centredRight);
            bankCells.push_back ({ i, c });
        }

        auto la = listArea();
        auto foot = la.removeFromBottom (30);
        const int b = ed.brView[(size_t) t];
        if (! juce::isPositiveAndBelow (b, (int) ed.brBanks.size()))
        {
            g.setColour (Colours::textDim);
            g.setFont (panelFont (14.0f));
            g.drawFittedText ("Rien ici pour l'instant. Mets tes WAV dans le dossier (bouton a droite) ou glisse-les sur la fenetre.", la, juce::Justification::centred, 3);
            return;
        }
        const auto& items = ed.brBanks[(size_t) b].items;
        const int per = itemsPerPage(), pages = juce::jmax (1, ((int) items.size() + per - 1) / per);
        int& page = ed.brPage[(size_t) t];
        page = juce::jlimit (0, pages - 1, page);
        const float cw = (float) la.getWidth() / (float) kCols, ch = (float) la.getHeight() / (float) kRows;
        for (int k = 0; k < per && page * per + k < (int) items.size(); ++k)
        {
            const int i = page * per + k;
            auto c = juce::Rectangle<float> ((float) la.getX() + (float) (k / kRows) * cw + 1.0f, (float) la.getY() + (float) (k % kRows) * ch + 1.0f, cw - 2.0f, ch - 2.0f);
            const bool on = b == ed.brLoadedBank[(size_t) t] && i == ed.brLoadedItem[(size_t) t];
            const bool listening = on && ed.audition[(size_t) t].active;
            drawBox (g, c, listening ? Colours::gold : on ? Colours::accent : Colours::buttonOff, on ? (listening ? Colours::gold : Colours::accent) : Colours::buttonEdge, 2.5f);
            g.setColour (listening ? juce::Colour (0xff111111) : on ? juce::Colours::white : Colours::text);
            g.setFont (panelFont (13.0f, true));
            g.drawFittedText (items[(size_t) i].name, c.reduced (8.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.65f);
            itemCells.push_back ({ i, c.toNearestInt() });
        }
        for (int p = 0; p < pages && pages > 1; ++p)
        {
            auto c = foot.removeFromLeft (44).reduced (2, 3);
            drawSmallButton (g, c, juce::String (p + 1), p == page);
            pageCells.push_back ({ p, c });
        }
    }

    void FilesPage::mouseDown (const juce::MouseEvent& e)
    {
        const int t = ed.selTrack();
        const auto p = e.getPosition();
        for (auto& [i, c] : bankCells) if (c.contains (p)) { ed.brView[(size_t) t] = i; ed.brPage[(size_t) t] = 0; repaint(); return; }
        for (auto& [i, c] : pageCells) if (c.contains (p)) { ed.brPage[(size_t) t] = i; repaint(); return; }
        for (auto& [i, c] : itemCells)
            if (c.contains (p))
            {
                const int b = ed.brView[(size_t) t];
                if (ed.brLoadedBank[(size_t) t] == b && ed.brLoadedItem[(size_t) t] == i && ed.audition[(size_t) t].active) ed.commitAudition();
                else ed.browserLoad (b, i);
                repaint();
                return;
            }
    }

    void FilesPage::mouseDoubleClick (const juce::MouseEvent&) {}

    void FilesPage::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
    {
        const int d = w.deltaY > 0.0f ? -1 : w.deltaY < 0.0f ? 1 : 0;
        if (bankArea().contains (e.getPosition())) bankScroll += d;
        else if (std::abs (w.deltaY) > 0.05f) ed.browserStep (2, d);
        repaint();
    }

    // ===================================================================== CONTROLEUR
    juce::String ControlPanel::makeSignature() { return juce::String (getWidth()) + "." + juce::String (ed.control.mapGeneration) + (ed.control.learning() ? "L" : "") + juce::String (ed.engine.drumChannel.load()); }

    void ControlPanel::build()
    {
        auto r = getLocalBounds();
        auto left = r.removeFromLeft (620);
        r.removeFromLeft (6);
        auto in = addBlock ("CONTROLEUR MIDI", {}, left);
        addBlock ("COMMANDES ASSIGNEES", {}, r);
        in.removeFromTop (92);      // texte (dessine dans paint)
        auto btn = [&] (const juce::String& t, std::function<void()> f, const juce::String& help) { auto* b = addButton (in.removeFromTop (44).reduced (0, 4).withWidth (430), t, std::move (f), help); b->fontSize = 14.0f; return b; };
        const bool lk = ed.control.learnK >= 0;
        auto* k = btn (lk ? "ANNULER L'APPRENTISSAGE" : "APPRENDRE LES 8 POTARDS (K1 a K8)", [this] { if (ed.control.learning()) ed.control.cancelLearn(); else ed.control.beginLearnK(); },
                       "Tourne ensuite les 8 potards de ton controleur, un par un, dans l'ordre.");
        k->lit = lk;
        btn ("REGLAGE TOUT FAIT : AKAI MIDImix", [this] { ed.control.loadProfileMidiMix(); ed.popup ("CONTROLEUR", "MIDImix pret", 1200); }, "Remplace les commandes par le reglage du MIDImix.");
        const int ch = ed.engine.drumChannel.load();
        auto* d = btn (ch > 0 ? "PADS (CANAL 10) : JOUENT LA BATTERIE" : "PADS (CANAL 10) : JOUENT LA PISTE CHOISIE", [this] { ed.engine.drumChannel.store (ed.engine.drumChannel.load() > 0 ? 0 : 10); ed.control.save(); },
                       "Allume : les pads jouent toujours la piste 1, pendant que le clavier joue la piste choisie.");
        d->lit = ch > 0;
        btn ("TOUT OUBLIER", [this] { ed.control.forgetAll(); ed.popup ("CONTROLEUR", "commandes oubliees", 1000); }, "Efface toutes les commandes assignees.");
        in.removeFromTop (8);
        // boutons assignables qui n'ont pas de place ailleurs
        auto rowT = in.removeFromTop (20);
        juce::ignoreUnused (rowT);
        struct A { const char* t; const char* id; };
        static const A acts[] = { { "PLAY", "act.play" }, { "STOP", "act.stop" }, { "REC", "act.rec" }, { "TAP", "act.tap" }, { "FILL", "act.fill" },
                                  { "PISTE -", "act.tprev" }, { "PISTE +", "act.tnext" }, { "PAGE K -", "act.kprev" }, { "PAGE K +", "act.knext" }, { "EFFET GEN.", "act.gfx" } };
        const int w = in.getWidth() / 5;
        int i = 0;
        for (auto& a : acts)
        {
            auto* b = addButton (juce::Rectangle<int> (in.getX() + (i % 5) * w, in.getY() + (i / 5) * 38, w, 38).reduced (2), a.t,
                                 [this, id = juce::String (a.id)] { ed.control.beginLearn (id); }, "Clic ici, puis appuie sur le bouton ou le pad de ton controleur.");
            b->actionId = a.id;
            const juce::String id (a.id), nm (a.t);
            b->onRight = [this, id, nm] { ed.showActionMenu (id, nm); };
            ++i;
        }
        addButton (juce::Rectangle<int> (left.getX() + 10, left.getBottom() - 46, 200, 36), "FERMER", [this] { ed.showControlPanel (false); }, "Revenir a l'ecran (Echap).");
    }

    void ControlPanel::paint (juce::Graphics& g)
    {
        g.fillAll (Colours::panel);
        BlockPage::paint (g);
        if (blocks.size() < 2) return;
        auto& c = ed.control;
        auto in = blocks[0].r.withTrimmedTop (kHead).reduced (12, 4);
        auto txt = in.removeFromTop (88);
        g.setFont (panelFont (14.0f));
        if (c.learnK >= 0)
        {
            g.setColour (Colours::gold);
            g.setFont (panelFont (24.0f, true));
            g.drawFittedText ("Tourne le potard K" + juce::String (c.learnK + 1), txt.removeFromTop (44), juce::Justification::centredLeft, 1);
        }
        else if (c.learnTarget.isNotEmpty())
        {
            g.setColour (Colours::gold);
            g.setFont (panelFont (20.0f, true));
            g.drawFittedText ("Bouge ou appuie sur la commande pour : " + ed.targetName (c.learnTarget), txt.removeFromTop (44), juce::Justification::centredLeft, 2);
        }
        else
        {
            g.setColour (Colours::text);
            g.drawFittedText ("Clic droit sur n'importe quel potard, fader ou bouton de la RMC7, puis bouge la commande de ton controleur : c'est assigne et garde pour tous tes projets.",
                              txt.removeFromTop (44), juce::Justification::topLeft, 3);
        }
        const bool fresh = juce::Time::getMillisecondCounterHiRes() - c.lastActivity < 400.0 && c.lastActivity > 0.0;
        auto line = txt.removeFromTop (30);
        g.setColour (fresh ? Colours::gold : Colours::panelEdge);
        g.fillEllipse (line.removeFromLeft (14).withSizeKeepingCentre (12, 12).toFloat());
        g.setColour (Colours::textDim);
        g.setFont (panelFont (13.0f));
        g.drawText (c.lastMessage.isNotEmpty() ? "Recu : " + c.lastMessage : juce::String ("Aucune commande assignee recue pour l'instant"), line.withTrimmedLeft (8), juce::Justification::centredLeft);

        // titre des boutons
        g.setColour (Colours::textDim);
        g.setFont (panelFont (12.5f, true));
        g.drawText ("BOUTONS : clic ici, puis appuie sur ton controleur", blocks[0].r.getX() + 10, blocks[0].r.getY() + kHead + 2 + 92 + 44 * 4 + 8, 500, 20, juce::Justification::centredLeft);

        removeAreas.clear(); relAreas.clear();
        auto r = blocks[1].r.withTrimmedTop (kHead + 4).reduced (10, 4);
        if (c.maps.empty())
        {
            g.setColour (Colours::textDim);
            g.setFont (panelFont (14.0f));
            g.drawFittedText ("Rien d'assigne pour l'instant.\nCommence par APPRENDRE LES 8 POTARDS : ils suivent tout seuls le bloc sur lequel tu cliques.", r.reduced (10), juce::Justification::centredTop, 4);
            return;
        }
        const int rowH = 27, vis = r.getHeight() / rowH;
        scroll = juce::jlimit (0, juce::jmax (0, (int) c.maps.size() - vis), scroll);
        for (int i = scroll; i < (int) c.maps.size() && i < scroll + vis; ++i)
        {
            const auto& m = c.maps[(size_t) i];
            auto row = r.removeFromTop (rowH).reduced (0, 1);
            drawBox (g, row.toFloat(), Colours::buttonOff, Colours::buttonEdge, 2.5f);
            auto x = row.removeFromRight (30);
            g.setColour (Colours::text);
            g.setFont (panelFont (14.0f, true));
            g.drawText ("x", x, juce::Justification::centred);
            removeAreas.push_back ({ i, x });
            if (! m.note && ! m.target.startsWith ("act."))
            {
                auto rl = row.removeFromRight (100).reduced (2, 3);
                drawSmallButton (g, rl, "SANS FIN", m.relative, true, 11.0f);
                relAreas.push_back ({ i, rl });
            }
            g.setColour (Colours::gold);
            g.setFont (panelFont (13.0f, true));
            g.drawText (ControlSurface::describeSource (m), row.removeFromLeft (180).reduced (10, 0), juce::Justification::centredLeft);
            g.setColour (Colours::text);
            g.drawFittedText (ed.targetName (m.target), row.reduced (6, 0), juce::Justification::centredLeft, 1, 0.7f);
        }
    }

    void ControlPanel::mouseDown (const juce::MouseEvent& e)
    {
        auto& c = ed.control;
        for (auto& [i, a] : removeAreas)
            if (a.contains (e.getPosition()) && i < (int) c.maps.size()) { c.maps.erase (c.maps.begin() + i); c.changed(); return; }
        for (auto& [i, a] : relAreas)
            if (a.contains (e.getPosition()) && i < (int) c.maps.size()) { c.maps[(size_t) i].relative = ! c.maps[(size_t) i].relative; c.changed(); return; }
    }

    void ControlPanel::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) { scroll += w.deltaY > 0.0f ? -2 : 2; repaint(); }

    // ===================================================================== bande de jeu
    bool PlayBand::pads() const
    {
        const int t = ed.selTrack();
        return scatter || ed.isDrum (t) || (ed.isSampler (t) && ed.track (t).smp.get (SamplerP::Mode) == Choices::SmpSlice);
    }

    int PlayBand::lowNote() const
    {
        return juce::jlimit (0, 127 - 36, 48 + 12 * ed.project.global.get (GlobalP::NoteOctave) + ed.project.global.get (GlobalP::NoteTranspose));
    }

    int PlayBand::padAt (juce::Point<int> p) const
    {
        if (! getLocalBounds().contains (p) || ! pads()) return -1;
        const int n = scatter ? kNumScatterTypes : 16;
        return juce::jlimit (0, n - 1, p.x * n / juce::jmax (1, getWidth()));
    }

    static const int kWhiteSemis[7] = { 0, 2, 4, 5, 7, 9, 11 };
    static const int kBlackAfter[7] = { 1, 1, 0, 1, 1, 1, 0 };   // une touche noire apres cette blanche ?

    int PlayBand::noteAt (juce::Point<int> p) const
    {
        const float w = (float) getWidth() / (float) kWhite;
        const int white = juce::jlimit (0, kWhite - 1, (int) ((float) p.x / w));
        if (p.y < getHeight() * 6 / 10)
            for (int k : { white - 1, white })
                if (k >= 0 && kBlackAfter[k % 7] && std::abs ((float) p.x - (float) (k + 1) * w) < w * 0.32f)
                    return lowNote() + 12 * (k / 7) + kWhiteSemis[k % 7] + 1;
        return lowNote() + 12 * (white / 7) + kWhiteSemis[white % 7];
    }

    void PlayBand::paint (juce::Graphics& g)
    {
        const int t = ed.selTrack();
        if (ed.isLooper (t) && ! scatter)
        {
            drawBox (g, getLocalBounds().toFloat(), Colours::panelLight, Colours::panelEdge);
            g.setColour (Colours::textDim);
            g.setFont (panelFont (14.0f));
            g.drawFittedText ("Piste LOOPER : REC enregistre une boucle, les clips a gauche la lancent.", getLocalBounds().reduced (10), juce::Justification::centred, 2);
            return;
        }
        if (pads())
        {
            const int n = scatter ? kNumScatterTypes : 16;
            const float w = (float) getWidth() / (float) n;
            auto& tr = ed.track (t);
            const int step = ed.engine.playStep[(size_t) t].load();
            for (int i = 0; i < n; ++i)
            {
                auto c = juce::Rectangle<float> ((float) i * w + 2.0f, 2.0f, w - 4.0f, (float) getHeight() - 4.0f);
                bool on = held == i, sel = false;
                juce::String name;
                if (scatter)
                {
                    name = scatterTypeNames[i];
                    on = ed.project.scatterOn.load() && ed.project.global.get (GlobalP::ScatterType) == i;
                }
                else if (ed.isDrum (t))
                {
                    auto* s = tr.insts[(size_t) i].firstSample();
                    name = s != nullptr ? s->name : juce::String ("(vide)");
                    sel = ed.selInst() == i;
                    if (ed.engine.playing.load() && step >= 0 && step < kMaxSteps && ed.currentClip (t).drum[(size_t) step][(size_t) i].vel.load() > 0) on = true;
                }
                else name = "TRANCHE";
                drawBox (g, c, on ? Colours::accent : Colours::buttonOff, sel ? Colours::gold : Colours::buttonEdge, 4.0f);
                if (sel) { g.setColour (Colours::gold); g.drawRoundedRectangle (c.reduced (1.0f), 4.0f, 2.0f); }
                g.setColour (on ? juce::Colours::white : Colours::textFaint);
                g.setFont (panelFont (12.0f, true));
                g.drawText (juce::String (i + 1), c.reduced (7.0f, 5.0f), juce::Justification::topLeft);
                g.setColour (on ? juce::Colours::white : Colours::text);
                g.setFont (panelFont (12.5f, true));
                g.drawFittedText (name, c.reduced (4.0f, 20.0f).toNearestInt(), juce::Justification::centred, 2, 0.6f);
            }
            return;
        }
        // ---- piano
        const float w = (float) getWidth() / (float) kWhite, H = (float) getHeight();
        const int low = lowNote();
        auto lit = [&] (int note)
        {
            if (note == held) return true;
            if (! ed.engine.playing.load()) return false;
            const int s = ed.engine.playStep[(size_t) t].load();
            if (s < 0 || s >= kMaxSteps) return false;
            for (auto& n : ed.currentClip (t).tone[(size_t) s].note) if (n.load() == note) return true;
            return false;
        };
        for (int k = 0; k < kWhite; ++k)
        {
            const int note = low + 12 * (k / 7) + kWhiteSemis[k % 7];
            auto c = juce::Rectangle<float> ((float) k * w + 1.0f, 1.0f, w - 2.0f, H - 2.0f);
            g.setColour (lit (note) ? Colours::accent : juce::Colour (0xffcfc7b8));
            g.fillRoundedRectangle (c, 3.0f);
            if (k % 7 == 0 || note % 12 == 0)
            {
                g.setColour (juce::Colour (0xff3a3630));
                g.setFont (panelFont (12.0f, true));
                g.drawText (juce::MidiMessage::getMidiNoteName (note, true, true, 4), c.removeFromBottom (18.0f), juce::Justification::centred);
            }
        }
        for (int k = 0; k < kWhite - 1; ++k)
        {
            if (! kBlackAfter[k % 7]) continue;
            const int note = low + 12 * (k / 7) + kWhiteSemis[k % 7] + 1;
            auto c = juce::Rectangle<float> ((float) (k + 1) * w - w * 0.3f, 0.0f, w * 0.6f, H * 0.6f);
            g.setColour (lit (note) ? Colours::accent : juce::Colour (0xff17161a));
            g.fillRoundedRectangle (c, 2.5f);
            g.setColour (Colours::buttonEdge);
            g.drawRoundedRectangle (c.reduced (0.5f), 2.5f, 1.0f);
        }
    }

    void PlayBand::press (int note, int vel)
    {
        if (note == held) return;
        release();
        held = note;
        heldTrack = ed.selTrack();
        const bool slice = ed.isSampler (heldTrack) && pads();
        ed.playNote (slice ? note + SamplerEngine::kSliceBaseNote : note, vel, true);
        ed.stepEnter (slice ? note + SamplerEngine::kSliceBaseNote : note, vel);
        repaint();
    }

    void PlayBand::release()
    {
        if (held < 0) return;
        const bool slice = ed.isSampler (heldTrack) && ed.track (heldTrack).smp.get (SamplerP::Mode) == Choices::SmpSlice;
        UiEvent e; e.kind = UiEvent::NoteOff; e.track = (int8_t) heldTrack; e.a = (int16_t) (slice ? held + SamplerEngine::kSliceBaseNote : held);
        ed.engine.push (e);
        held = -1;
        repaint();
    }

    void PlayBand::mouseDown (const juce::MouseEvent& e)
    {
        const int t = ed.selTrack();
        if (scatter)
        {
            const int p = padAt (e.getPosition());
            if (p < 0) return;
            const juce::String id = "act.scatter." + juce::String (p);
            if (e.mods.isPopupMenu()) ed.showActionMenu (id, "SCATTER " + juce::String (scatterTypeNames[p]));
            else ed.control.action (id, true);
            repaint();
            return;
        }
        if (ed.isLooper (t) || e.mods.isPopupMenu()) return;
        const int velo = ed.project.global.get (GlobalP::PadVelo);
        if (pads())
        {
            const int p = padAt (e.getPosition());
            if (p < 0) return;
            if (ed.isDrum (t)) ed.engine.selectedInst[(size_t) t].store (p);
            press (p, velo);
        }
        else press (noteAt (e.getPosition()), velo);
    }

    void PlayBand::mouseDrag (const juce::MouseEvent& e)
    {
        if (scatter || held < 0 || pads() || ! getLocalBounds().contains (e.getPosition())) return;
        press (noteAt (e.getPosition()), ed.project.global.get (GlobalP::PadVelo));   // glisser sur le clavier
    }

    void PlayBand::mouseUp (const juce::MouseEvent&) { release(); }
}
