#include "Control.h"
#include "DSP/Dsp.h"

namespace mcr7
{
    namespace
    {
        const char* const scopeNames[] = { "", "tone", "part", "drum", "layer", "smp", "trk", "clip", "glo",
                                           "fx", "fxtype", "gfx", "gfxtype", "gfxon" };
        const char* const offOnNames[] = { "OFF", "ON" };

        const ParamDef* defsFor (ParamRef::Scope s, int& count)
        {
            switch (s)
            {
                case ParamRef::Tone:  count = ToneP::Count;    return toneDefs;
                case ParamRef::Part:  count = PartialP::Count; return partialDefs;
                case ParamRef::Drum:  count = DrumP::Count;    return drumDefs;
                case ParamRef::Layer: count = LayerP::Count;   return layerDefs;
                case ParamRef::Smp:   count = SamplerP::Count; return samplerDefs;
                case ParamRef::Trk:   count = TrackP::Count;   return trackDefs;
                case ParamRef::Clp:   count = ClipP::Count;    return clipDefs;
                case ParamRef::Glob:  count = GlobalP::Count;  return globalDefs;
                default: count = 0; return nullptr;
            }
        }
        size_t capIndex (bool note, int ch, int num) { return (size_t) ((note ? 2048 : 0) + ch * 128 + num); }
        using R = ParamRef;
    }

    ControlSurface::ControlSurface (Project& p, MachineEngine& e) : project (p), engine (e)
    {
        for (auto& c : captured) c.store (0);
        kGhost.fill (-1.0f);
        scratch.ensureSize (4096);
        startTimer (10);
    }

    ControlSurface::~ControlSurface() { stopTimer(); }

    MfxSlot& ControlSurface::fxSlot() noexcept
    {
        auto& t = trk (track());
        return t.type.load() == Choices::TrackDrum ? t.kitMfx : t.tone.mfx;
    }

    // ===================================================================== reglages
    bool ControlSurface::describe (const ParamRef& r, ParamDef& out)
    {
        int n = 0;
        if (auto* d = defsFor (r.scope, n))
        {
            if (! juce::isPositiveAndBelow (r.idx, n)) return false;
            out = d[r.idx];
            return true;
        }
        switch (r.scope)
        {
            case R::Fx:
            case R::GFx:
            {
                const auto& ti = Mfx::info ((r.scope == R::Fx ? fxSlot() : project.globalMfx).type.load());
                if (! juce::isPositiveAndBelow (r.idx, ti.numParams)) return false;
                out = ti.params[r.idx];
                return true;
            }
            case R::FxType:
            case R::GFxType:
                out = { "type", "Effet", "MFX", 0, Mfx::NumTypes - 1, 0, Fmt::Choice, Mfx::typeNames() };
                return true;
            case R::GFxOn:
                out = { "on", "Marche", "MFX", 0, 1, 0, Fmt::Choice, offOnNames };
                return true;
            default: return false;
        }
    }

    MotionLane* ControlSurface::activeLock (const ParamRef& r)
    {
        int k, p, i;
        if (! engine.playing.load() || ! motionTarget (r, k, p, i)) return nullptr;
        auto* l = findLock (clipOf (track()), k, p, i, false);
        return l != nullptr && l->lockActive.load() && l->base.load() != Motion::kEmpty ? l : nullptr;
    }

    bool ControlSurface::movedByClip (const ParamRef& r)
    {
        int k, p, i;
        return hasMotion (r) || (motionTarget (r, k, p, i) && findLock (clipOf (track()), k, p, i, false) != nullptr);
    }

    int ControlSurface::get (const ParamRef& r)
    {
        // pendant qu'un LOCK joue, la vraie valeur du reglage est celle qu'il va retrouver au pas suivant
        if (auto* l = activeLock (r)) return l->base.load();
        const int t = track();
        auto& tr = trk (t);
        switch (r.scope)
        {
            case R::Tone:    return tr.tone.common.get (r.idx);
            case R::Part:    return tr.tone.getP (selPartial.load(), r.idx);
            case R::Drum:    return tr.insts[(size_t) inst()].p.get (r.idx);
            case R::Layer:   return tr.insts[(size_t) inst()].layers[(size_t) selLayer.load()].p.get (r.idx);
            case R::Smp:     return tr.smp.get (r.idx);
            case R::Trk:     return trk (r.sub >= 0 ? r.sub : t).mix.get (r.idx);
            case R::Clp:     return clipOf (t).settings.get (r.idx);
            case R::Glob:    return project.global.get (r.idx);
            case R::Fx:      return fxSlot().get (r.idx);
            case R::FxType:  return fxSlot().type.load();
            case R::GFx:     return project.globalMfx.get (r.idx);
            case R::GFxType: return project.globalMfx.type.load();
            case R::GFxOn:   return project.globalMfxOn.load() ? 1 : 0;
            default:         return 0;
        }
    }

    void ControlSurface::set (const ParamRef& r, int v)
    {
        ParamDef d;
        if (! describe (r, d)) return;
        v = juce::jlimit (d.min, d.max, v);
        const int t = track();
        auto& tr = trk (t);
        switch (r.scope)
        {
            case R::Tone:    tr.tone.set (r.idx, v); break;
            case R::Part:    tr.tone.setP (selPartial.load(), r.idx, v); break;
            case R::Drum:    tr.insts[(size_t) inst()].p.set (drumDefs, r.idx, v); break;
            case R::Layer:   tr.insts[(size_t) inst()].layers[(size_t) selLayer.load()].p.set (layerDefs, r.idx, v); break;
            case R::Smp:     tr.smp.set (samplerDefs, r.idx, v); break;
            case R::Trk:
            {
                const int tt = r.sub >= 0 ? r.sub : t;
                // un son par clip : chaque clip part du son actuel de la piste
                if (r.idx == TrackP::SoundSrc && v == Choices::SrcClip && trk (tt).mix.get (r.idx) != v) project.initClipSounds (tt);
                trk (tt).mix.set (trackDefs, r.idx, v);
                break;
            }
            case R::Clp:     clipOf (t).settings.set (clipDefs, r.idx, v); break;
            case R::Glob:    project.global.set (globalDefs, r.idx, v); break;
            case R::Fx:      Mfx::setParam (fxSlot(), r.idx, v); break;
            case R::FxType:  if (v != fxSlot().type.load()) Mfx::setType (fxSlot(), v); break;
            case R::GFx:     Mfx::setParam (project.globalMfx, r.idx, v); break;
            case R::GFxType: if (v != project.globalMfx.type.load()) Mfx::setType (project.globalMfx, v); break;
            case R::GFxOn:   project.globalMfxOn.store (v != 0); break;
            default: break;
        }
    }

    void ControlSurface::reset (const ParamRef& r)
    {
        ParamDef d;
        if (describe (r, d)) setUser (r, d.def);
    }

    juce::String ControlSurface::text (const ParamRef& r)
    {
        return format (r, shown (r));
    }

    juce::String ControlSurface::format (const ParamRef& r, int v)
    {
        ParamDef d;
        if (! describe (r, d)) return "-";
        bool hz = false, time = false;
        const int i = r.idx;
        if (r.scope == R::Part)
        {
            using namespace PartialP;
            hz = i == Cutoff || i == HpfCutoff;
            time = (i >= PenvT1 && i <= PenvT4) || (i >= FenvT1 && i <= FenvT4) || (i >= AenvT1 && i <= AenvT4) || i == FmDecay;
            if (i == L1Wave + 2 || i == L1Wave + 2 + kLfoStride)
            {
                const float f = dsp::lfoHzFrom1023 (v);
                return juce::String (f, f < 10.0f ? 2 : 1) + " Hz";
            }
        }
        else if (r.scope == R::Drum)
        {
            using namespace DrumP;
            hz = i == Cutoff;
            time = i == PenvA || i == PenvD || i == FenvA || i == FenvD || i == AenvA || i == AenvD || i == AenvR;
        }
        else if (r.scope == R::Smp)
        {
            hz = i == SamplerP::Cutoff;
            time = i == SamplerP::AenvA || i == SamplerP::AenvD || i == SamplerP::AenvR || i == SamplerP::FenvD;
        }
        if (hz)
        {
            const float f = dsp::cutoffHzFrom1023 ((float) v);
            return f < 1000.0f ? juce::String ((int) std::lround (f)) + " Hz" : juce::String (f / 1000.0f, 1) + " kHz";
        }
        if (time)
        {
            const float s = dsp::timeFrom1023 (v);
            return s < 1.0f ? juce::String ((int) std::lround (s * 1000.0f)) + " ms" : juce::String (s, 1) + " s";
        }
        return formatParam (d, v);
    }

    juce::String ControlSurface::toId (const ParamRef& r) const
    {
        juce::String s (scopeNames[(int) r.scope]);
        if (r.scope == R::None) return {};
        if (r.sub >= 0) s << "." << r.sub;
        int n = 0;
        if (auto* d = defsFor (r.scope, n)) return s + "." + d[r.idx].id;
        return s + "." + juce::String (r.idx);
    }

    ParamRef ControlSurface::fromId (const juce::String& id)
    {
        auto parts = juce::StringArray::fromTokens (id, ".", "");
        if (parts.size() < 2) return {};
        for (int s = 1; s < R::NumScopes; ++s)
        {
            if (parts[0] != scopeNames[s]) continue;
            ParamRef r ((R::Scope) s, 0);
            if (parts.size() == 3) r.sub = juce::jlimit (0, kNumTracks - 1, parts[1].getIntValue());
            const auto last = parts[parts.size() - 1];
            int n = 0;
            if (auto* d = defsFor (r.scope, n))
            {
                for (int i = 0; i < n; ++i) if (last == d[i].id) { r.idx = i; return r; }
                return {};
            }
            r.idx = last.getIntValue();
            return r;
        }
        return {};
    }

    // ===================================================================== LOCKS et MOTION
    bool ControlSurface::motionTarget (const ParamRef& r, int& kind, int& param, int& in)
    {
        param = r.idx;
        in = 0;
        switch (r.scope)
        {
            case R::Tone: kind = Motion::ToneCommon; return true;
            case R::Part: kind = Motion::Partial; in = selPartial.load(); return true;
            case R::Drum: kind = Motion::DrumInst; in = inst(); return true;
            case R::Smp:  kind = Motion::SamplerP; return true;
            case R::Trk:  if (r.sub >= 0 && r.sub != track()) return false;
                          if (r.idx > TrackP::DlySend) return false;
                          kind = Motion::TrackMix; return true;
            case R::Fx:   kind = trk (track()).type.load() == Choices::TrackDrum ? Motion::KitMfx : Motion::ToneMfx; return true;
            default: return false;
        }
    }

    MotionLane* ControlSurface::findLock (Clip& c, int kind, int param, int in, bool create)
    {
        for (auto& l : c.motion)
            if (l.lock.load() && l.kind.load() == kind && l.param.load() == param
                && ((kind != Motion::DrumInst && kind != Motion::Partial) || l.inst.load() == in)) return &l;
        if (! create) return nullptr;
        for (auto& l : c.motion)
            if (l.kind.load() == Motion::None)
            {
                l.clear();
                l.param.store (param);
                l.inst.store (in);
                l.lock.store (true);
                l.kind.store (kind);
                return &l;
            }
        return nullptr;
    }

    int ControlSurface::shown (const ParamRef& r)
    {
        const int s = lockStep.load();
        int k, p, i;
        if (s >= 0 && s < kMaxSteps && motionTarget (r, k, p, i))
            if (auto* l = findLock (clipOf (track()), k, p, i, false))
            {
                const int v = l->v[(size_t) s].load();
                if (v != Motion::kEmpty) return v;
            }
        return get (r);
    }

    void ControlSurface::setUser (const ParamRef& r, int v)
    {
        ParamDef d;
        if (! describe (r, d)) return;
        v = juce::jlimit (d.min, d.max, v);
        const int s = lockStep.load();
        int k = 0, p = 0, i = 0;
        const bool canMove = motionTarget (r, k, p, i);
        if (s >= 0 && s < kMaxSteps && canMove)
        {
            if (auto* l = findLock (clipOf (track()), k, p, i, true)) l->v[(size_t) s].store ((int16_t) v);
            return;
        }
        // MOTION : REC arme pendant la lecture, le geste s'inscrit sur le pas en cours
        if (canMove && engine.recArmed.load() && engine.playing.load())
        {
            const int step = engine.playStep[(size_t) track()].load();
            if (step >= 0)
                if (auto* lane = clipOf (track()).findOrCreateLane (k, p, i)) lane->v[(size_t) step].store ((int16_t) v);
        }
        if (auto* l = activeLock (r)) l->base.store (v);   // un LOCK joue : le reglage prendra la valeur juste apres
        else set (r, v);
        if (onUserEdit && (r.scope <= R::Smp || r.scope == R::Fx || r.scope == R::FxType)) onUserEdit();
    }

    bool ControlSurface::motionShape (const ParamRef& r, int shape, int len)
    {
        ParamDef d;
        int k, p, i;
        if (! describe (r, d) || ! motionTarget (r, k, p, i)) return false;
        auto& clip = clipOf (track());
        auto* lane = clip.findOrCreateLane (k, p, i);
        if (lane == nullptr) return false;
        const int L = clip.settings.get (ClipP::StepLen);
        juce::Random rng;
        for (int s = 0; s < L; ++s)
        {
            const float ph = (float) (s % len) / (float) len;
            float w = 0.0f;
            switch (shape)
            {
                case 0: w = 0.5f - 0.5f * std::cos (ph * juce::MathConstants<float>::twoPi); break;
                case 1: w = 1.0f - std::abs (2.0f * ph - 1.0f); break;
                case 2: w = (float) (s % len) / (float) juce::jmax (1, len - 1); break;
                case 3: w = 1.0f - (float) (s % len) / (float) juce::jmax (1, len - 1); break;
                case 4: w = ph < 0.5f ? 1.0f : 0.0f; break;
                default: w = rng.nextFloat(); break;
            }
            lane->v[(size_t) s].store ((int16_t) std::lround ((float) d.min + (float) (d.max - d.min) * w));
        }
        clip.settings.set (clipDefs, ClipP::Motion, 1);
        return true;
    }

    bool ControlSurface::hasMotion (const ParamRef& r)
    {
        int k, p, i;
        if (! motionTarget (r, k, p, i)) return false;
        for (auto& l : clipOf (track()).motion)
            if (! l.lock.load() && l.kind.load() == k && l.param.load() == p && l.inst.load() == i) return true;
        return false;
    }

    void ControlSurface::motionClear (const ParamRef& r)
    {
        int k, p, i;
        if (! motionTarget (r, k, p, i)) return;
        for (auto& l : clipOf (track()).motion)
            if (! l.lock.load() && l.kind.load() == k && l.param.load() == p && l.inst.load() == i) l.clear();
    }

    // ===================================================================== K1-K8
    std::vector<KSlot> ControlSurface::oscSlots()
    {
        using namespace PartialP;
        std::vector<KSlot> v;
        switch (trk (track()).tone.getP (selPartial.load(), OscType))
        {
            case Choices::OscVA:       v = { { { R::Part, VaWave }, "ONDE" }, { { R::Part, PulseWidth }, "LARGEUR" }, { { R::Part, PwmDepth }, "PWM" } }; break;
            case Choices::OscPCM:      v = { { { R::Part, PcmRoot }, "NOTE ORIG." }, { { R::Part, PcmStart }, "DEPART" }, { { R::Part, PcmLoop }, "BOUCLE" } }; break;
            case Choices::OscSuperSaw: v = { { { R::Part, SsawDetune }, "DESACCORD" } }; break;
            case Choices::OscNoise:    v = { { { R::Part, NoiseColor }, "COULEUR" } }; break;
            case Choices::OscFM:       v = { { { R::Part, FmRatio }, "RATIO" }, { { R::Part, FmIndex }, "FM" }, { { R::Part, FmFeedback }, "FEEDBACK" },
                                             { { R::Part, FmEnvDepth }, "ENV FM" }, { { R::Part, FmDecay }, "DECAY FM" }, { { R::Part, FmFine }, "FINESSE" } }; break;
            case Choices::OscWT:       v = { { { R::Part, WtTable }, "TABLE" }, { { R::Part, WtPos }, "POSITION" }, { { R::Part, WtLfo }, "LFO > POS" }, { { R::Part, WtEnv }, "ENV > POS" } }; break;
            case Choices::OscPluck:    v = { { { R::Part, PlkExcite }, "ATTAQUE" }, { { R::Part, PlkBright }, "BRILLANCE" }, { { R::Part, PlkDecay }, "DUREE" }, { { R::Part, PlkStiff }, "RAIDEUR" } }; break;
            case Choices::OscMetal:    v = { { { R::Part, MetModel }, "MODELE" }, { { R::Part, MetDecay }, "DUREE" }, { { R::Part, MetBright }, "BRILLANCE" }, { { R::Part, MetInharm }, "INHARMO." } }; break;
            default: break;
        }
        return v;
    }

    std::vector<KSlot> ControlSurface::lfoSlots()
    {
        using namespace PartialP;
        const int tab = lfoTab.load();
        if (tab < 2)
        {
            const int b = L1Wave + tab * kLfoStride;
            const bool sync = trk (track()).tone.getP (selPartial.load(), b + 1) == 1;
            return { { { R::Part, b }, "FORME" }, { { R::Part, sync ? b + 3 : b + 2 }, "VITESSE" }, { { R::Part, b + 1 }, "TEMPO" }, { { R::Part, b + 4 }, "RETARD" },
                     { { R::Part, b + 5 }, "> HAUTEUR" }, { { R::Part, b + 6 }, "> FILTRE" }, { { R::Part, b + 7 }, "> VOLUME" }, { { R::Part, b + 8 }, "> PAN" } };
        }
        const int b = S1Len + (tab - 2) * kStepStride;
        return { { { R::Part, b }, "LONGUEUR" }, { { R::Part, b + 1 }, "VITESSE" }, { { R::Part, b + 2 }, "COURBE" },
                 { { R::Part, b + 3 }, "> HAUTEUR" }, { { R::Part, b + 4 }, "> FILTRE" }, { { R::Part, b + 5 }, "> VOLUME" }, { { R::Part, b + 6 }, "> PAN" } };
    }

    std::vector<KSlot> ControlSurface::voiceSlots()
    {
        using namespace ToneP;
        switch (voiceTab.load())
        {
            case 1: return { { { R::Tone, UnisonSw }, "UNISON" }, { { R::Tone, UnisonSize }, "VOIX" }, { { R::Tone, UnisonDetune }, "DESACCORD" }, { { R::Tone, UnisonSpread }, "LARGEUR" },
                             { { R::Part, PartialP::EqLow }, "EQ GRAVE" }, { { R::Part, PartialP::EqMid }, "EQ MEDIUM" }, { { R::Part, PartialP::EqHigh }, "EQ AIGU" } };
            case 2: return { { { R::Tone, Struct12 }, "PARTIELS 1-2" }, { { R::Tone, Ring12 }, "RING 1-2" }, { { R::Tone, Xmod12 }, "XMOD 1-2" },
                             { { R::Tone, Struct34 }, "PARTIELS 3-4" }, { { R::Tone, Ring34 }, "RING 3-4" }, { { R::Tone, Xmod34 }, "XMOD 3-4" } };
            case 3: return { { { R::Tone, Mx1Src }, "SOURCE 1" }, { { R::Tone, Mx1Dst }, "CIBLE 1" }, { { R::Tone, Mx1Sens }, "FORCE 1" },
                             { { R::Tone, Mx2Src }, "SOURCE 2" }, { { R::Tone, Mx2Dst }, "CIBLE 2" }, { { R::Tone, Mx2Sens }, "FORCE 2" },
                             { { R::Tone, Mx3Src }, "SOURCE 3" }, { { R::Tone, Mx3Dst }, "CIBLE 3" }, { { R::Tone, Mx3Sens }, "FORCE 3" },
                             { { R::Tone, Mx4Src }, "SOURCE 4" }, { { R::Tone, Mx4Dst }, "CIBLE 4" }, { { R::Tone, Mx4Sens }, "FORCE 4" } };
            case 5: return { { { R::Tone, LfoRateOfs }, "LFO VITESSE" }, { { R::Tone, LfoPitchOfs }, "LFO > HAUT." }, { { R::Tone, LfoFilterOfs }, "LFO > FILTRE" }, { { R::Tone, LfoAmpOfs }, "LFO > VOL." },
                             { { R::Tone, CutoffOfs }, "CUTOFF" }, { { R::Tone, ResoOfs }, "RESO" }, { { R::Tone, FenvDepthOfs }, "ENV FILTRE" }, { { R::Tone, DriveOfs }, "DRIVE" },
                             { { R::Tone, AttackOfs }, "ATTACK" }, { { R::Tone, DecayOfs }, "DECAY" }, { { R::Tone, SustainOfs }, "SUSTAIN" }, { { R::Tone, ReleaseOfs }, "RELEASE" }, { { R::Tone, ToneOfs }, "TONE" } };
            case 4: return { { { R::Part, PartialP::KeyLo }, "NOTE MIN" }, { { R::Part, PartialP::KeyHi }, "NOTE MAX" },
                             { { R::Part, PartialP::VelLo }, "VELO MIN" }, { { R::Part, PartialP::VelHi }, "VELO MAX" } };
            default: return { { { R::Tone, Level }, "VOLUME" }, { { R::Tone, Pan }, "PAN" }, { { R::Tone, Octave }, "OCTAVE" }, { { R::Tone, ToneP::Coarse }, "DEMI-TON" },
                              { { R::Tone, ToneP::Fine }, "ACCORD FIN" }, { { R::Tone, MonoPoly }, "MONO/POLY" }, { { R::Tone, PortaSw }, "GLISSE" }, { { R::Tone, PortaTime }, "TEMPS GL." },
                              { { R::Tone, AnalogFeel }, "ANALOGIQUE" }, { { R::Tone, BendRange }, "BEND" } };
        }
    }

    std::vector<KSlot> ControlSurface::fxSlots (bool global)
    {
        std::vector<KSlot> v;
        const auto& ti = Mfx::info ((global ? project.globalMfx : fxSlot()).type.load());
        for (int i = 0; i < ti.numParams; ++i)
            v.push_back ({ { global ? R::GFx : R::Fx, i }, juce::String (ti.params[i].name).toUpperCase() });
        return v;
    }

    std::vector<KPage> ControlSurface::pages()
    {
        std::vector<KPage> v;
        auto first8 = [] (std::vector<KSlot> s) { if (s.size() > 8) s.resize (8); return s; };
        const int type = trk (track()).type.load();
        if (type == Choices::TrackTone)
        {
            using namespace PartialP;
            v.push_back ({ "main", "PRINCIPAL", { { { R::Tone, ToneP::CutoffOfs }, "CUTOFF" }, { { R::Tone, ToneP::ResoOfs }, "RESO" }, { { R::Tone, ToneP::FenvDepthOfs }, "ENV FILTRE" },
                                                  { { R::Tone, ToneP::DriveOfs }, "DRIVE" }, { { R::Tone, ToneP::AttackOfs }, "ATTACK" }, { { R::Tone, ToneP::DecayOfs }, "DECAY" },
                                                  { { R::Tone, ToneP::ReleaseOfs }, "RELEASE" }, { { R::Tone, ToneP::ToneOfs }, "TONE" } } });
            auto o = oscSlots();
            o.push_back ({ { R::Part, OscGain }, "GAIN" });
            o.push_back ({ { R::Part, AmpLevel }, "NIVEAU" });
            if (o.size() < 8) o.push_back ({ { R::Part, DriveType }, "SATURATION" });
            if (o.size() < 8) o.push_back ({ { R::Part, Drive }, "DRIVE" });
            if (o.size() < 8) o.push_back ({ { R::Part, AmpPan }, "PAN" });
            v.push_back ({ "osc", "OSCILLATEUR", first8 (o) });
            v.push_back ({ "pitch", "HAUTEUR", { { { R::Part, Coarse }, "DEMI-TON" }, { { R::Part, Fine }, "FIN" }, { { R::Part, PenvDepth }, "ENV" }, { { R::Part, PenvT1 }, "ATTACK" },
                                                 { { R::Part, PenvT2 }, "DECAY" }, { { R::Part, PenvL0 }, "DEPART" }, { { R::Part, PenvL1 }, "SOMMET" }, { { R::Part, PenvT4 }, "RELEASE" } } });
            v.push_back ({ "filter", "FILTRE", { { { R::Part, Cutoff }, "CUTOFF" }, { { R::Part, Reso }, "RESO" }, { { R::Part, FenvDepth }, "ENV" }, { { R::Part, Keyfollow }, "CLAVIER" },
                                                 { { R::Part, HpfCutoff }, "COUPE-BAS" }, { { R::Part, FenvVelSens }, "VELO > ENV" },
                                                 { { R::Part, trk (track()).tone.getP (selPartial.load(), FltModel) == Choices::ModelVCF ? VcfType : TvfType }, "TYPE" }, { { R::Part, FltSlope }, "PENTE" } } });
            v.push_back ({ "aenv", "ENV VOLUME", { { { R::Part, AenvT1 }, "ATTACK" }, { { R::Part, AenvT2 }, "DECAY" }, { { R::Part, AenvT3 }, "DECAY 2" }, { { R::Part, AenvL3 }, "SUSTAIN" },
                                                   { { R::Part, AenvT4 }, "RELEASE" }, { { R::Part, AmpVelSens }, "VELOCITE" }, { { R::Part, AenvL1 }, "SOMMET" }, { { R::Part, AenvL2 }, "PALIER" } } });
            v.push_back ({ "fenv", "ENV FILTRE", { { { R::Part, FenvT1 }, "ATTACK" }, { { R::Part, FenvT2 }, "DECAY" }, { { R::Part, FenvT3 }, "DECAY 2" }, { { R::Part, FenvL3 }, "SUSTAIN" },
                                                   { { R::Part, FenvT4 }, "RELEASE" }, { { R::Part, FenvDepth }, "QUANTITE" }, { { R::Part, FenvL1 }, "SOMMET" }, { { R::Part, FenvL2 }, "PALIER" } } });
            v.push_back ({ "lfo", "LFO", first8 (lfoSlots()) });
            v.push_back ({ "voice", "VOIX", first8 (voiceSlots()) });
        }
        else if (type == Choices::TrackDrum)
        {
            using namespace DrumP;
            v.push_back ({ "main", "SON", { { { R::Drum, Coarse }, "PITCH" }, { { R::Drum, Level }, "GAIN" }, { { R::Drum, Drive }, "DRIVE" }, { { R::Drum, Tone }, "TONE" },
                                            { { R::Drum, PenvDepth }, "CHUTE" }, { { R::Drum, PenvD }, "TEMPS CH." }, { { R::Drum, Pan }, "PAN" }, { { R::Drum, Variation }, "VARIATION" } } });
            v.push_back ({ "aenv", "ENVELOPPE", { { { R::Drum, AenvA }, "ATTACK" }, { { R::Drum, AenvD }, "DECAY" }, { { R::Drum, AenvS }, "SUSTAIN" }, { { R::Drum, AenvR }, "RELEASE" },
                                                  { { R::Drum, EnvMode }, "MODE" }, { { R::Drum, VelSens }, "VELOCITE" }, { { R::Drum, PenvA }, "ATT. CHUTE" }, { { R::Drum, Fine }, "FIN" } } });
            v.push_back ({ "filter", "FILTRE", { { { R::Drum, Cutoff }, "CUTOFF" }, { { R::Drum, Reso }, "RESO" }, { { R::Drum, FenvDepth }, "ENV" }, { { R::Drum, FenvD }, "DECAY ENV" },
                                                 { { R::Drum, FenvA }, "ATT. ENV" }, { { R::Drum, FltType }, "TYPE" }, { { R::Drum, FltSlope }, "PENTE" } } });
            v.push_back ({ "sample", "SAMPLE", { { { R::Layer, LayerP::Level }, "NIVEAU" }, { { R::Layer, LayerP::Coarse }, "HAUTEUR" }, { { R::Layer, LayerP::Start }, "DEBUT" }, { { R::Layer, LayerP::End }, "FIN" },
                                                 { { R::Layer, LayerP::Pan }, "PAN" }, { { R::Layer, LayerP::Fine }, "FIN" }, { { R::Layer, LayerP::Gain }, "GAIN" }, { { R::Layer, LayerP::Reverse }, "ENVERS" } } });
        }
        else if (type == Choices::TrackSampler)
        {
            using namespace SamplerP;
            v.push_back ({ "main", "SON", { { { R::Smp, Coarse }, "PITCH" }, { { R::Smp, Gain }, "GAIN" }, { { R::Smp, Drive }, "DRIVE" }, { { R::Smp, Tone }, "TONE" },
                                            { { R::Smp, Fine }, "FIN" }, { { R::Smp, Pan }, "PAN" }, { { R::Smp, VelSens }, "VELOCITE" } } });
            v.push_back ({ "sample", "SAMPLE", { { { R::Smp, Start }, "DEBUT" }, { { R::Smp, End }, "FIN" }, { { R::Smp, Root }, "NOTE ORIG." }, { { R::Smp, Mode }, "MODE" },
                                                 { { R::Smp, Slices }, "TRANCHES" }, { { R::Smp, Loop }, "BOUCLE" }, { { R::Smp, Reverse }, "ENVERS" } } });
            v.push_back ({ "aenv", "ENVELOPPE", { { { R::Smp, AenvA }, "ATTACK" }, { { R::Smp, AenvD }, "DECAY" }, { { R::Smp, AenvS }, "SUSTAIN" }, { { R::Smp, AenvR }, "RELEASE" } } });
            v.push_back ({ "filter", "FILTRE", { { { R::Smp, Cutoff }, "CUTOFF" }, { { R::Smp, Reso }, "RESO" }, { { R::Smp, FenvDepth }, "ENV" }, { { R::Smp, FenvD }, "DECAY ENV" }, { { R::Smp, FltType }, "TYPE" } } });
        }
        else
            v.push_back ({ "main", "BOUCLE", { { { R::Clp, ClipP::LoopBars }, "MESURES" }, { { R::Clp, ClipP::LoopPlay }, "LECTURE" }, { { R::Clp, ClipP::LoopPitch }, "HAUTEUR" },
                                               { { R::Trk, TrackP::LoopSrc }, "SOURCE" }, { { R::Trk, TrackP::LoopRecMode }, "ENREG." } } });

        auto fx = fxSlots (false);
        fx.insert (fx.begin(), { { R::FxType, 0 }, "EFFET" });
        v.push_back ({ "fx", "EFFET", first8 (fx) });
        v.push_back ({ "mix", "PISTE", { { { R::Trk, TrackP::Level }, "VOLUME" }, { { R::Trk, TrackP::Pan }, "PAN" }, { { R::Trk, TrackP::RevSend }, "REVERB" }, { { R::Trk, TrackP::DlySend }, "DELAY" },
                                         { { R::Trk, TrackP::CompSw }, "COMP" }, { { R::Trk, TrackP::CompThresh }, "SEUIL" }, { { R::Trk, TrackP::CompRatio }, "TAUX" }, { { R::Trk, TrackP::CompGain }, "GAIN COMP" } } });
        auto gf = fxSlots (true);
        gf.insert (gf.begin(), { { R::GFxOn, 0 }, "MARCHE" });
        v.push_back ({ "gfx", "EFFET GENERAL", first8 (gf) });
        v.push_back ({ "master", "MASTER", { { { R::Glob, GlobalP::MCompThresh }, "SEUIL" }, { { R::Glob, GlobalP::MCompRatio }, "TAUX" }, { { R::Glob, GlobalP::MCompGain }, "GAIN COMP" }, { { R::Glob, GlobalP::MEqLowGain }, "EQ GRAVE" },
                                             { { R::Glob, GlobalP::MEqMidGain }, "EQ MEDIUM" }, { { R::Glob, GlobalP::MEqHighGain }, "EQ AIGU" }, { { R::Glob, GlobalP::RevLevel }, "REVERB" }, { { R::Glob, GlobalP::DlyLevel }, "DELAY" } } });
        return v;
    }

    KPage ControlSurface::page()
    {
        auto v = pages();
        for (auto& p : v) if (p.id == pageId) return p;
        return v.front();
    }

    void ControlSurface::stepPage (int d)
    {
        auto v = pages();
        int cur = 0;
        for (int i = 0; i < (int) v.size(); ++i) if (v[(size_t) i].id == pageId) cur = i;
        pageId = v[(size_t) ((cur + d + (int) v.size()) % (int) v.size())].id;
    }

    KSlot ControlSurface::kSlot (int n)
    {
        auto p = page();
        ParamDef d;
        if (juce::isPositiveAndBelow (n, (int) p.slots.size()) && describe (p.slots[(size_t) n].ref, d)) return p.slots[(size_t) n];
        return {};
    }

    int ControlSurface::kIndexOf (const ParamRef& r)
    {
        auto p = page();
        for (int i = 0; i < juce::jmin (8, (int) p.slots.size()); ++i) if (p.slots[(size_t) i].ref == r) return i;
        return -1;
    }

    // ===================================================================== commandes
    void ControlSurface::tapTempo()
    {
        const double now = juce::Time::getMillisecondCounterHiRes();
        if (! tapTimes.empty() && now - tapTimes.back() > 2000.0) tapTimes.clear();
        tapTimes.push_back (now);
        if (tapTimes.size() > 5) tapTimes.erase (tapTimes.begin());
        if (tapTimes.size() >= 2)
        {
            const double avg = (tapTimes.back() - tapTimes.front()) / (double) (tapTimes.size() - 1);
            if (avg > 1.0) project.global.set (globalDefs, GlobalP::Bpm, (int) std::lround (60000.0 / avg));
        }
    }

    void ControlSurface::toggleMute (int t)
    {
        UiEvent e; e.kind = UiEvent::ToggleTrack; e.track = (int8_t) t;
        engine.push (e);
    }

    void ControlSurface::toggleSolo (int t)
    {
        bool alone = trk (t).running.load();
        for (int o = 0; o < kNumTracks; ++o) if (o != t && trk (o).running.load()) alone = false;
        for (int o = 0; o < kNumTracks; ++o)
        {
            const bool want = alone ? true : (o == t);   // deuxieme clic : tout le monde rejoue
            if (trk (o).running.load() != want) toggleMute (o);
        }
    }

    void ControlSurface::launchClip (int t, int c)
    {
        auto& tr = trk (t);
        UiEvent e;
        e.track = (int8_t) t;
        if (c == tr.currentClip.load() && tr.running.load() && tr.queuedClip.load() == -1)
            e.kind = UiEvent::ToggleTrack;   // re-clic sur le clip en cours : arret de la piste
        else { e.kind = UiEvent::QueueClip; e.a = (int16_t) c; }
        engine.push (e);
    }

    void ControlSurface::selectTrack (int t) { engine.selectedTrack.store (juce::jlimit (0, kNumTracks - 1, t)); }

    void ControlSurface::action (const juce::String& id, bool down)
    {
        if (id == "act.fill") { engine.fill.store (down); return; }
        if (! down) return;
        UiEvent e;
        const int n = id.fromLastOccurrenceOf (".", false, false).getIntValue();
        if (id == "act.play")            { e.kind = UiEvent::TogglePlay; engine.push (e); }
        else if (id == "act.stop")       { e.kind = UiEvent::Stop; engine.push (e); }
        else if (id == "act.rec")
        {
            const int t = track();
            if (trk (t).type.load() == Choices::TrackLooper)
            {
                const int st = engine.loopState.load();
                const bool busy = st == MachineEngine::LoopArmed || st == MachineEngine::LoopRecording;
                e.kind = busy ? UiEvent::LoopCancel : UiEvent::LoopRec;
                e.track = (int8_t) t;
                e.a = (int16_t) trk (t).currentClip.load();
                engine.push (e);
            }
            else engine.recArmed.store (! engine.recArmed.load());
        }
        else if (id == "act.tap")        tapTempo();
        else if (id == "act.gfx")        project.globalMfxOn.store (! project.globalMfxOn.load());
        else if (id == "act.kprev")      stepPage (-1);
        else if (id == "act.knext")      stepPage (1);
        else if (id == "act.tprev")      selectTrack (track() - 1);
        else if (id == "act.tnext")      selectTrack (track() + 1);
        else if (id.startsWith ("act.track."))  selectTrack (n);
        else if (id.startsWith ("act.mute."))   toggleMute (juce::jlimit (0, kNumTracks - 1, n));
        else if (id.startsWith ("act.solo."))   toggleSolo (juce::jlimit (0, kNumTracks - 1, n));
        else if (id.startsWith ("act.clip."))   launchClip (track(), juce::jlimit (0, kClipsPerTrack - 1, n));
        else if (id.startsWith ("act.scene."))
        {
            if (juce::isPositiveAndBelow (n, kNumScenes) && project.scenes[(size_t) n].used.load())
            { e.kind = UiEvent::SceneRecall; e.a = (int16_t) n; engine.push (e); }
        }
        else if (id.startsWith ("act.scatter."))
        {
            const bool same = project.global.get (GlobalP::ScatterType) == n && project.scatterOn.load();
            project.global.set (globalDefs, GlobalP::ScatterType, n);
            project.scatterOn.store (! same);
        }
        if (onAction) onAction (id);
    }

    // ===================================================================== controleur
    juce::String ControlSurface::describeSource (const Mapping& m)
    {
        return (m.note ? juce::String ("Note ") + juce::MidiMessage::getMidiNoteName (m.num, true, true, 4) : juce::String ("CC ") + juce::String (m.num))
             + "  canal " + juce::String (m.ch + 1);
    }

    void ControlSurface::beginLearn (const juce::String& target) { learnK = -1; learnTarget = target; captureAll.store (true); }
    void ControlSurface::beginLearnK()
    {
        learnTarget.clear();
        for (int i = 0; i < 8; ++i) forget ("k." + juce::String (i));
        learnK = 0;
        captureAll.store (true);
    }
    void ControlSurface::cancelLearn() { learnTarget.clear(); learnK = -1; captureAll.store (false); }

    void ControlSurface::forget (const juce::String& target)
    {
        maps.erase (std::remove_if (maps.begin(), maps.end(), [&] (const Mapping& m) { return m.target == target; }), maps.end());
        changed();
    }

    void ControlSurface::forgetAll() { maps.clear(); changed(); }

    const ControlSurface::Mapping* ControlSurface::mappingFor (const juce::String& target) const
    {
        for (auto& m : maps) if (m.target == target) return &m;
        return nullptr;
    }

    void ControlSurface::changed()
    {
        for (auto& c : captured) c.store (0);
        for (auto& m : maps) captured[capIndex (m.note, m.ch, m.num)].store (1);
        ++mapGeneration;
        save();
    }

    void ControlSurface::loadProfileMidiMix()
    {
        // reglage d'usine de l'Akai MIDImix (canal 1)
        static const int col[8] = { 16, 20, 24, 28, 46, 50, 54, 58 };
        maps.clear();
        auto cc = [this] (int num, const juce::String& t) { Mapping m; m.num = num; m.target = t; maps.push_back (m); };
        auto nt = [this] (int num, const juce::String& t) { Mapping m; m.note = true; m.num = num; m.target = t; maps.push_back (m); };
        for (int i = 0; i < 8; ++i) cc (col[i], "k." + juce::String (i));
        for (int i = 0; i < 6; ++i)
        {
            const juce::String t (i);
            cc (col[i] + 1, "trk." + t + ".rev");
            cc (col[i] + 2, "trk." + t + ".dly");
            cc (col[i] + 3, "trk." + t + ".level");
            nt (1 + i * 3, "act.mute." + t);
            nt (2 + i * 3, "act.solo." + t);      // SOLO tenu + bouton
            nt (3 + i * 3, "act.track." + t);
        }
        cc (col[6] + 1, "gfx.0");         cc (col[7] + 1, "gfx.1");
        cc (col[6] + 2, "glo.revLevel");  cc (col[7] + 2, "glo.dlyLevel");
        cc (62, "glo.projLevel");
        nt (19, "act.play");  nt (22, "act.stop");
        nt (21, "act.fill");  nt (24, "act.rec");
        nt (25, "act.kprev"); nt (26, "act.knext");
        changed();
    }

    void ControlSurface::filterMidi (juce::MidiBuffer& midi)
    {
        if (midi.isEmpty()) return;
        const bool all = captureAll.load();
        scratch.clear();
        bool removed = false;
        for (const auto meta : midi)
        {
            const auto m = meta.getMessage();
            Msg x;
            bool take = false;
            if (m.isController())           { x = { 0, (uint8_t) (m.getChannel() - 1), (uint8_t) m.getControllerNumber(), (uint8_t) m.getControllerValue() }; take = m.getControllerNumber() < 120; }
            else if (m.isNoteOnOrOff())     { x = { 1, (uint8_t) (m.getChannel() - 1), (uint8_t) m.getNoteNumber(), (uint8_t) (m.isNoteOn() ? m.getVelocity() : 0) }; take = true; }
            const bool mapped = take && captured[capIndex (x.note != 0, x.ch, x.num)].load() != 0;
            if (take && (mapped || all))
            {
                int s1, n1, s2, n2;
                fifo.prepareToWrite (1, s1, n1, s2, n2);
                if (n1 + n2 > 0) { fifoData[(size_t) (n1 > 0 ? s1 : s2)] = x; fifo.finishedWrite (1); }
                removed = true;
            }
            else scratch.addEvent (m, meta.samplePosition);
        }
        if (removed) midi.swapWith (scratch);
    }

    void ControlSurface::pump()
    {
        int s1, n1, s2, n2;
        fifo.prepareToRead (fifo.getNumReady(), s1, n1, s2, n2);
        for (int i = 0; i < n1; ++i) handle (fifoData[(size_t) (s1 + i)]);
        for (int i = 0; i < n2; ++i) handle (fifoData[(size_t) (s2 + i)]);
        fifo.finishedRead (n1 + n2);
    }

    void ControlSurface::handle (const Msg& msg)
    {
        lastActivity = juce::Time::getMillisecondCounterHiRes();
        Mapping probe;
        probe.note = msg.note != 0; probe.ch = msg.ch; probe.num = msg.num;
        lastMessage = describeSource (probe) + "  valeur " + juce::String (msg.val);

        if (learning())
        {
            if (probe.note && msg.val == 0) return;          // relachement
            const bool isK = learnK >= 0;
            if (isK && probe.note) return;                   // un potard n'envoie pas de note
            if (isK)
                for (int i = 0; i < learnK; ++i)
                    if (auto* m = mappingFor ("k." + juce::String (i)); m != nullptr && ! m->note && m->ch == probe.ch && m->num == probe.num)
                        return;                              // on tourne encore le potard precedent
            probe.target = isK ? "k." + juce::String (learnK) : learnTarget;
            // une commande ne pilote qu'une chose, une chose n'a qu'une commande
            maps.erase (std::remove_if (maps.begin(), maps.end(), [&] (const Mapping& m)
                        { return m.target == probe.target || (m.note == probe.note && m.ch == probe.ch && m.num == probe.num); }), maps.end());
            maps.push_back (probe);
            if (isK && learnK < 7) ++learnK;
            else cancelLearn();
            changed();
            return;
        }
        for (auto& m : maps)
            if (m.note == probe.note && m.ch == probe.ch && m.num == probe.num) { apply (m, msg); return; }
    }

    void ControlSurface::apply (Mapping& m, const Msg& msg)
    {
        if (m.target.startsWith ("act."))
        {
            const bool on = m.note ? msg.val > 0 : msg.val >= 64;
            if (m.note || on != (m.last >= 64)) action (m.target, on);
            m.last = msg.val;
            return;
        }
        int k = -1;
        ParamRef ref;
        if (m.target.startsWith ("k.")) { k = juce::jlimit (0, 7, m.target.substring (2).getIntValue()); ref = kSlot (k).ref; }
        else ref = fromId (m.target);
        ParamDef d;
        if (! describe (ref, d)) { if (k >= 0) kGhost[(size_t) k] = -1.0f; return; }
        const int range = d.max - d.min;
        const int cur = shown (ref);

        if (m.note)
        {
            // un bouton sur un reglage : passe au choix suivant
            if (msg.val > 0) setUser (ref, cur >= d.max ? d.min : cur + (range > 15 ? juce::jmax (1, range / 8) : 1));
            return;
        }
        if (m.relative)
        {
            const int delta = msg.val < 64 ? msg.val : msg.val - 128;
            const int step = range > 300 ? range / 128 : 1;
            setUser (ref, cur + delta * step);
            return;
        }

        const int v = d.min + (int) std::lround ((double) range * msg.val / 127.0);
        // reprise sans saut : le potard ne prend la main que quand il passe sur la valeur affichee
        if (m.lastRef != ref || (m.caught && cur != m.lastSet && ! movedByClip (ref))) { m.caught = false; if (m.lastRef != ref) m.last = -1; }
        if (! m.caught)
        {
            const int prev = m.last >= 0 ? d.min + (int) std::lround ((double) range * m.last / 127.0) : v;
            if ((cur >= juce::jmin (prev, v) && cur <= juce::jmax (prev, v)) || std::abs (cur - v) <= juce::jmax (0, range / 40)) m.caught = true;
        }
        m.last = msg.val;
        m.lastRef = ref;
        if (m.caught)
        {
            setUser (ref, v);
            m.lastSet = shown (ref);
        }
        if (k >= 0) kGhost[(size_t) k] = m.caught ? -1.0f : (float) msg.val / 127.0f;
    }

    // ===================================================================== fichier
    void ControlSurface::load()
    {
        maps.clear();
        if (auto xml = juce::XmlDocument::parse (file))
        {
            engine.drumChannel.store (juce::jlimit (0, 16, xml->getIntAttribute ("canalBatterie", 10)));
            for (auto* e : xml->getChildWithTagNameIterator ("CMD"))
            {
                Mapping m;
                m.note = e->getBoolAttribute ("note");
                m.ch = juce::jlimit (0, 15, e->getIntAttribute ("ch"));
                m.num = juce::jlimit (0, 127, e->getIntAttribute ("num"));
                m.target = e->getStringAttribute ("cible");
                m.relative = e->getBoolAttribute ("relatif");
                if (m.target.isNotEmpty()) maps.push_back (m);
            }
        }
        for (auto& c : captured) c.store (0);
        for (auto& m : maps) captured[capIndex (m.note, m.ch, m.num)].store (1);
        ++mapGeneration;
    }

    void ControlSurface::save()
    {
        if (file == juce::File()) return;
        juce::XmlElement x ("CONTROLEUR");
        x.setAttribute ("canalBatterie", engine.drumChannel.load());
        for (auto& m : maps)
        {
            auto* e = x.createNewChildElement ("CMD");
            e->setAttribute ("note", m.note);
            e->setAttribute ("ch", m.ch);
            e->setAttribute ("num", m.num);
            e->setAttribute ("cible", m.target);
            e->setAttribute ("relatif", m.relative);
        }
        file.getParentDirectory().createDirectory();
        x.writeTo (file);
    }
}
