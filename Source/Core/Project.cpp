#include "Project.h"
#include "Presets.h"
#include "Engine/Mfx.h"

namespace mcr7
{
    // ================================================================ Clip
    Clip::Clip() : sound (std::make_unique<ClipSound>()) {}
    Clip::~Clip() = default;

    ClipSound::ClipSound()
    {
        tone.reset();
        for (auto& i : insts) i.reset();
        Mfx::setType (kitMfx, Mfx::Thru);
    }

    void copyToneParams (ToneData& d, const ToneData& s) noexcept
    {
        for (int i = 0; i < ToneP::Count; ++i) d.common.v[(size_t) i].store (s.common.get (i), std::memory_order_relaxed);
        for (int p = 0; p < kNumPartials; ++p)
        {
            for (int i = 0; i < PartialP::Count; ++i)
                d.partials[(size_t) p].v[(size_t) i].store (s.partials[(size_t) p].get (i), std::memory_order_relaxed);
            d.pcm[(size_t) p].store (s.pcm[(size_t) p].load());
        }
        d.mfx.copyFrom (s.mfx);
    }

    void copyInstParams (DrumInst& d, const DrumInst& s) noexcept
    {
        for (int i = 0; i < DrumP::Count; ++i) d.p.v[(size_t) i].store (s.p.get (i), std::memory_order_relaxed);
        for (int l = 0; l < kNumLayers; ++l)
        {
            for (int i = 0; i < LayerP::Count; ++i)
                d.layers[(size_t) l].p.v[(size_t) i].store (s.layers[(size_t) l].p.get (i), std::memory_order_relaxed);
            d.layers[(size_t) l].sample.store (s.layers[(size_t) l].sample.load());
        }
    }

    void Clip::clear()
    {
        settings.reset (clipDefs);
        loop.store (nullptr);
        for (auto& l : motion) l.clear();
        for (auto& s : tone) s.clear();
        for (auto& row : drum)
            for (auto& c : row)
                c.clear();
    }

    bool Clip::hasContent() const noexcept
    {
        if (loop.load (std::memory_order_relaxed) != nullptr)
            return true;
        for (auto& s : tone)
            if (! s.isEmpty())
                return true;
        for (auto& row : drum)
            for (auto& c : row)
                if (c.vel.load (std::memory_order_relaxed) > 0)
                    return true;
        return false;
    }

    bool Clip::hasMotion() const noexcept
    {
        for (auto& l : motion)
            if (l.kind.load() != Motion::None)
                return true;
        return false;
    }

    MotionLane* Clip::findOrCreateLane (int kind, int param, int inst) noexcept
    {
        for (auto& l : motion)
            if (! l.lock.load() && l.kind.load() == kind && l.param.load() == param
                && ((kind != Motion::DrumInst && kind != Motion::Partial) || l.inst.load() == inst))
                return &l;
        for (auto& l : motion)
            if (l.kind.load() == Motion::None)
            {
                for (auto& x : l.v) x.store (Motion::kEmpty);
                l.param.store (param);
                l.inst.store (inst);
                l.kind.store (kind);
                return &l;
            }
        return nullptr;
    }

    void Clip::copyFrom (const Clip& o) noexcept
    {
        for (size_t l = 0; l < motion.size(); ++l)
        {
            motion[l].kind.store (o.motion[l].kind.load());
            motion[l].param.store (o.motion[l].param.load());
            motion[l].inst.store (o.motion[l].inst.load());
            motion[l].lock.store (o.motion[l].lock.load());
            for (size_t k = 0; k < (size_t) kMaxSteps; ++k)
                motion[l].v[k].store (o.motion[l].v[k].load());
        }
        for (int i = 0; i < ClipP::Count; ++i)
            settings.v[(size_t) i].store (o.settings.get (i), std::memory_order_relaxed);
        loop.store (o.loop.load());
        copyToneParams (sound->tone, o.sound->tone);
        sound->tone.name = o.sound->tone.name;
        sound->kitMfx.copyFrom (o.sound->kitMfx);
        for (int i = 0; i < kDrumInsts; ++i) copyInstParams (sound->insts[(size_t) i], o.sound->insts[(size_t) i]);
        sound->kitName = o.sound->kitName;

        for (size_t s = 0; s < tone.size(); ++s)
        {
            for (size_t n = 0; n < (size_t) kNotesPerStep; ++n)
            {
                tone[s].note[n].store (o.tone[s].note[n].load());
                tone[s].vel [n].store (o.tone[s].vel [n].load());
                tone[s].len [n].store (o.tone[s].len [n].load());
            }
            tone[s].sta.store (o.tone[s].sta.load());
            tone[s].prob.store (o.tone[s].prob.load());
            tone[s].cond.store (o.tone[s].cond.load());
            tone[s].sub.store (o.tone[s].sub.load());
            tone[s].slide.store (o.tone[s].slide.load());

            for (size_t i = 0; i < (size_t) kDrumInsts; ++i)
            {
                drum[s][i].vel.store (o.drum[s][i].vel.load());
                drum[s][i].mte.store (o.drum[s][i].mte.load());
                drum[s][i].sub.store (o.drum[s][i].sub.load());
                drum[s][i].sta.store (o.drum[s][i].sta.load());
                drum[s][i].cond.store (o.drum[s][i].cond.load());
            }
        }
    }

    // ================================================================ Instruments et Tones
    void DrumInst::reset()
    {
        p.reset (drumDefs);
        for (auto& l : layers)
        {
            l.p.reset (layerDefs);
            l.sample.store (nullptr);
        }
    }

    bool DrumInst::hasSound() const noexcept { return firstSample() != nullptr; }

    const SampleData* DrumInst::firstSample() const noexcept
    {
        for (auto& l : layers)
            if (auto* s = l.sample.load (std::memory_order_relaxed))
                return s;
        return nullptr;
    }

    void ToneData::reset()
    {
        common.reset (toneDefs);
        for (int i = 0; i < kNumPartials; ++i)
        {
            partials[(size_t) i].reset (partialDefs);
            pcm[(size_t) i].store (nullptr);
        }
        partials[0].set (partialDefs, PartialP::Switch, 1);
        Mfx::setType (mfx, Mfx::Thru);
        name = "INIT TONE";
    }

    // ================================================================ Track
    void Track::resetSound()
    {
        mix.reset (trackDefs);
        tone.reset();
        for (auto& inst : insts)
            inst.reset();
        Mfx::setType (kitMfx, Mfx::Thru);
        kitName = "KIT";
        smp.reset (samplerDefs);
        smpSample.store (nullptr);
        smpName = "VIDE";
    }

    void Track::reset()
    {
        resetSound();
        for (auto& c : clips) c.clear();
        currentClip.store (0);
        queuedClip.store (-1);
        running.store (true);
    }

    // ================================================================ Project
    Project::Project()
    {
        formatManager.registerBasicFormats();
        reset();
    }

    void Project::reset()
    {
        global.reset (globalDefs);
        Mfx::setType (globalMfx, Mfx::SuperFilter);
        globalMfxOn.store (false);
        name = "INIT PROJECT";
        for (auto& sc : scenes) sc.clear();
        currentScene.store (-1);

        for (int t = 0; t < kNumTracks; ++t)
        {
            tracks[(size_t) t].reset();
            // Repartition par defaut : 1 DRUM, 2-3 TONE, puis TONE, DRUM, SAMPLER (pistes 4-6 au choix)
            const int ty = t == 0 || t == 4 ? Choices::TrackDrum : t == 5 ? Choices::TrackSampler : Choices::TrackTone;
            tracks[(size_t) t].type.store (ty);
        }

        loadDefaultKit (0);
        applyKitPreset (*this, 4, 9);   // INDUS sur la piste 5

        // Sons de depart pris dans la banque ANKS
        applyTonePreset (tracks[1].tone, findTonePreset ("ACID BASS"));
        applyTonePreset (tracks[2].tone, findTonePreset ("SQUARE LEAD"));
        applyTonePreset (tracks[3].tone, findTonePreset ("WARM PAD"));
        tracks[2].mix.set (trackDefs, TrackP::DlySend, 40);
        tracks[3].mix.set (trackDefs, TrackP::RevSend, 60);
    }

    SampleData* Project::storeSample (std::unique_ptr<SampleData> s)
    {
        auto* raw = s.get();
        sampleStore.push_back (std::move (s));
        return raw;
    }

    SampleData* Project::loadSample (const juce::File& file, juce::String& error)
    {
        std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));
        if (reader == nullptr)
        {
            error = "Format non lu";
            return nullptr;
        }

        const auto maxLen = (juce::int64) (reader->sampleRate * 120.0); // 2 min max (boucles longues)
        const int len = (int) juce::jmin (reader->lengthInSamples, maxLen);
        if (len <= 0)
        {
            error = "Fichier vide";
            return nullptr;
        }

        auto s = std::make_unique<SampleData>();
        const int ch = (int) juce::jlimit (1u, 2u, reader->numChannels);
        s->buffer.setSize (ch, len + 1);
        s->buffer.clear();
        reader->read (&s->buffer, 0, len, 0, true, ch > 1);
        s->buffer.setSize (ch, len, true);
        s->sampleRate = reader->sampleRate;
        s->name = file.getFileNameWithoutExtension().toUpperCase().substring (0, 12);
        s->path = file.getFullPathName();
        return storeSample (std::move (s));
    }

    SampleData* Project::sampleFromPath (const juce::String& path)
    {
        if (path.startsWith ("synth:"))
            return synthDrum (path.fromFirstOccurrenceOf ("synth:", false, false).getIntValue());
        if (path.isEmpty())
            return nullptr;

        juce::File f (path);
        if (! f.existsAsFile())
            return nullptr;
        juce::String err;
        return loadSample (f, err);
    }

    bool Project::loadDrumSample (int t, int inst, const juce::File& file, juce::String& error, int layer)
    {
        auto* s = loadSample (file, error);
        if (s == nullptr) return false;
        auto& in = tracks[(size_t) t].insts[(size_t) inst];
        in.layers[(size_t) juce::jlimit (0, kNumLayers - 1, layer)].sample.store (s);
        return true;
    }

    void Project::clearDrumSample (int t, int inst, int layer)
    {
        auto& in = tracks[(size_t) t].insts[(size_t) inst];
        for (int l = 0; l < kNumLayers; ++l)
            if (layer < 0 || l == layer)
                in.layers[(size_t) l].sample.store (nullptr);
    }

    bool Project::loadPcmSample (int t, int partial, const juce::File& file, juce::String& error)
    {
        auto* s = loadSample (file, error);
        if (s == nullptr) return false;
        auto& tone = tracks[(size_t) t].tone;
        tone.pcm[(size_t) partial].store (s);
        tone.setP (partial, PartialP::OscType, Choices::OscPCM);
        return true;
    }

    void Project::setSynthDrum (int t, int inst, int synthIndex)
    {
        auto& in = tracks[(size_t) t].insts[(size_t) inst];
        in.reset();
        in.layers[0].sample.store (synthDrum (synthIndex));
    }

    SampleData* Project::synthDrum (int index)
    {
        if (! juce::isPositiveAndBelow (index, kNumSynthDrums)) return nullptr;
        if ((int) synthCache.size() < kNumSynthDrums) synthCache.resize ((size_t) kNumSynthDrums, nullptr);
        auto& slot = synthCache[(size_t) index];
        if (slot == nullptr)
            if (auto s = makeSynthDrum (index, 48000.0)) slot = storeSample (std::move (s));
        return slot;
    }

    bool Project::loadSamplerSample (int t, const juce::File& file, juce::String& error)
    {
        auto* s = loadSample (file, error);
        if (s == nullptr) return false;
        auto& tr = tracks[(size_t) t];
        tr.smpSample.store (s, std::memory_order_release);
        tr.smpName = file.getFileNameWithoutExtension().toUpperCase();
        return true;
    }

    bool Project::loadLoop (int t, int c, const juce::File& file, juce::String& error)
    {
        auto* s = loadSample (file, error);
        if (s == nullptr) return false;
        auto& clip = tracks[(size_t) t].clips[(size_t) c];
        clip.loop.store (s);

        // nombre de mesures devine a partir de la duree et du tempo (1, 2, 4, 8 ou 16)
        const double seconds = s->buffer.getNumSamples() / s->sampleRate;
        const double bars = seconds * global.get (GlobalP::Bpm) / 60.0 / 4.0;
        int best = 1;
        for (int b : { 1, 2, 4, 8, 16 })
            if (std::abs (std::log2 (bars / b)) < std::abs (std::log2 (bars / best))) best = b;
        clip.settings.set (clipDefs, ClipP::LoopBars, best);
        return true;
    }

    void Project::storeScene (int sc)
    {
        if (! juce::isPositiveAndBelow (sc, kNumScenes)) return;
        auto& scene = scenes[(size_t) sc];
        for (int t = 0; t < kNumTracks; ++t)
        {
            const auto& tr = tracks[(size_t) t];
            const int q = tr.queuedClip.load();
            int c = tr.running.load() ? tr.currentClip.load() : -1;
            if (q >= 0) c = q;
            if (q == -2) c = -1;
            scene.clip[(size_t) t].store ((int8_t) c);
        }
        scene.bpm.store ((int16_t) global.get (GlobalP::Bpm));
        scene.used.store (true);
        currentScene.store (sc);
    }

    void Project::loadDefaultKit (int t)
    {
        applyKitPreset (*this, t, 0);
    }

    // ================================================================ Sauvegarde
    namespace
    {
        void writeParams (juce::ValueTree& vt, const ParamDef* defs, int n, const std::atomic<int>* values)
        {
            for (int i = 0; i < n; ++i)
                vt.setProperty (defs[i].id, values[i].load(), nullptr);
        }

        template <int N>
        void readParams (const juce::ValueTree& vt, const ParamDef* defs, ParamBlock<N>& block)
        {
            block.reset (defs);
            for (int i = 0; i < N; ++i)
                block.set (defs, i, (int) vt.getProperty (defs[i].id, defs[i].def));
        }

        void writeMfx (juce::ValueTree& vt, const MfxSlot& m)
        {
            vt.setProperty ("mfxType", m.type.load(), nullptr);
            for (int i = 0; i < kMfxParams; ++i)
                vt.setProperty ("mfxP" + juce::String (i), m.get (i), nullptr);
        }

        void readMfx (const juce::ValueTree& vt, MfxSlot& m, int defaultType = 0)
        {
            Mfx::setType (m, (int) vt.getProperty ("mfxType", defaultType));
            for (int i = 0; i < kMfxParams; ++i)
                if (vt.hasProperty ("mfxP" + juce::String (i)))
                    Mfx::setParam (m, i, (int) vt.getProperty ("mfxP" + juce::String (i)));
        }

        void writeMotion (juce::ValueTree& cv, const Clip& c)
        {
            for (int l = 0; l < kMotionLanes; ++l)
            {
                const auto& lane = c.motion[(size_t) l];
                if (lane.kind.load() == Motion::None) continue;
                juce::MemoryOutputStream out;
                for (auto& x : lane.v) out.writeShort (x.load());
                juce::ValueTree mv ("MOTION");
                mv.setProperty ("kind", lane.kind.load(), nullptr);
                mv.setProperty ("param", lane.param.load(), nullptr);
                mv.setProperty ("inst", lane.inst.load(), nullptr);
                mv.setProperty ("lock", lane.lock.load(), nullptr);
                mv.setProperty ("data", out.getMemoryBlock().toBase64Encoding(), nullptr);
                cv.appendChild (mv, nullptr);
            }
        }

        void readMotion (const juce::ValueTree& cv, Clip& c)
        {
            int l = 0;
            for (auto mv : cv)
            {
                if (! mv.hasType ("MOTION") || l >= kMotionLanes) continue;
                auto& lane = c.motion[(size_t) l++];
                lane.clear();
                juce::MemoryBlock mb;
                if (! mb.fromBase64Encoding (mv.getProperty ("data").toString())) continue;
                juce::MemoryInputStream in (mb, false);
                for (auto& x : lane.v) x.store (in.isExhausted() ? Motion::kEmpty : in.readShort());
                lane.param.store ((int) mv.getProperty ("param", 0));
                lane.inst.store ((int) mv.getProperty ("inst", 0));
                lane.lock.store ((bool) mv.getProperty ("lock", false));
                lane.kind.store (juce::jlimit (0, (int) Motion::SamplerP, (int) mv.getProperty ("kind", 0)));
            }
        }

        juce::String packClip (const Clip& c, bool drum)
        {
            juce::MemoryOutputStream out;
            for (int s = 0; s < kMaxSteps; ++s)
            {
                if (drum)
                {
                    for (int i = 0; i < kDrumInsts; ++i)
                    {
                        auto& d = c.drum[(size_t) s][(size_t) i];
                        out.writeByte ((char) d.vel.load());
                        out.writeByte ((char) d.mte.load());
                        out.writeByte ((char) d.sub.load());
                        out.writeByte ((char) d.sta.load());
                    }
                }
                else
                {
                    auto& t = c.tone[(size_t) s];
                    for (int n = 0; n < kNotesPerStep; ++n)
                    {
                        out.writeByte ((char) t.note[(size_t) n].load());
                        out.writeByte ((char) t.vel [(size_t) n].load());
                        out.writeByte ((char) t.len [(size_t) n].load());
                    }
                    out.writeByte ((char) t.sta.load());
                }
            }
            return out.getMemoryBlock().toBase64Encoding();
        }

        // reglages de pas ajoutes en v0.14 (conditions, probabilite, roulement, glisse)
        juce::String packExtra (const Clip& c)
        {
            juce::MemoryOutputStream out;
            for (int s = 0; s < kMaxSteps; ++s)
            {
                auto& t = c.tone[(size_t) s];
                out.writeByte ((char) t.prob.load());
                out.writeByte ((char) t.cond.load());
                out.writeByte ((char) t.sub.load());
                out.writeByte ((char) t.slide.load());
                for (int i = 0; i < kDrumInsts; ++i)
                    out.writeByte ((char) c.drum[(size_t) s][(size_t) i].cond.load());
            }
            return out.getMemoryBlock().toBase64Encoding();
        }

        void unpackExtra (Clip& c, const juce::String& data)
        {
            juce::MemoryBlock mb;
            if (! mb.fromBase64Encoding (data)) return;
            const auto* p = static_cast<const uint8_t*> (mb.getData());
            const size_t size = mb.getSize();
            size_t pos = 0;
            auto next = [&] (uint8_t def) -> uint8_t { return pos < size ? p[pos++] : def; };
            for (int s = 0; s < kMaxSteps; ++s)
            {
                auto& t = c.tone[(size_t) s];
                t.prob.store (juce::jmin<uint8_t> (100, next (100)));
                t.cond.store (juce::jmin<uint8_t> (Trig::kNumConds - 1, next (0)));
                t.sub.store (juce::jlimit<uint8_t> (1, 4, next (1)));
                t.slide.store (next (0) ? 1 : 0);
                for (int i = 0; i < kDrumInsts; ++i)
                    c.drum[(size_t) s][(size_t) i].cond.store (juce::jmin<uint8_t> (Trig::kNumConds - 1, next (0)));
            }
        }

        void unpackClip (Clip& c, const juce::String& data, bool drum)
        {
            juce::MemoryBlock mb;
            if (! mb.fromBase64Encoding (data))
                return;

            const auto* p = static_cast<const uint8_t*> (mb.getData());
            const size_t size = mb.getSize();
            size_t pos = 0;
            auto next = [&]() -> uint8_t { return pos < size ? p[pos++] : (uint8_t) 0; };

            for (int s = 0; s < kMaxSteps; ++s)
            {
                if (drum)
                {
                    for (int i = 0; i < kDrumInsts; ++i)
                    {
                        auto& d = c.drum[(size_t) s][(size_t) i];
                        d.vel.store (juce::jmin<uint8_t> (127, next()));
                        d.mte.store (juce::jmin<uint8_t> (100, next()));
                        d.sub.store (juce::jlimit<uint8_t> (1, 4, next()));
                        d.sta.store ((int8_t) juce::jlimit (-50, 50, (int) (int8_t) next()));
                    }
                }
                else
                {
                    auto& t = c.tone[(size_t) s];
                    for (int n = 0; n < kNotesPerStep; ++n)
                    {
                        const auto note = (int8_t) next();
                        t.note[(size_t) n].store (note < 0 ? (int8_t) -1 : note);
                        t.vel [(size_t) n].store (juce::jlimit<uint8_t> (1, 127, next()));
                        t.len [(size_t) n].store (juce::jlimit<uint8_t> (1, 128, next()));
                    }
                    t.sta.store ((int8_t) juce::jlimit (-50, 50, (int) (int8_t) next()));
                }
            }
        }
    }

    juce::ValueTree Project::toneTree (const ToneData& tone) const
    {
        juce::ValueTree sv ("TONE");
        sv.setProperty ("name", tone.name, nullptr);
        writeParams (sv, toneDefs, ToneP::Count, tone.common.v.data());
        writeMfx (sv, tone.mfx);
        for (int p = 0; p < kNumPartials; ++p)
        {
            juce::ValueTree pv ("PARTIAL");
            pv.setProperty ("index", p, nullptr);
            writeParams (pv, partialDefs, PartialP::Count, tone.partials[(size_t) p].v.data());
            if (auto* s = tone.pcm[(size_t) p].load())
                pv.setProperty ("pcm", s->path, nullptr);
            sv.appendChild (pv, nullptr);
        }
        return sv;
    }

    void Project::toneLoad (ToneData& tone, const juce::ValueTree& sv)
    {
        tone.reset();
        if (! sv.isValid()) return;

        tone.name = sv.getProperty ("name", "INIT TONE").toString();
        readParams (sv, toneDefs, tone.common);
        readMfx (sv, tone.mfx);
        for (auto pv : sv)
        {
            if (! pv.hasType ("PARTIAL")) continue;
            const int p = (int) pv.getProperty ("index", -1);
            if (! juce::isPositiveAndBelow (p, kNumPartials)) continue;
            readParams (pv, partialDefs, tone.partials[(size_t) p]);
            tone.pcm[(size_t) p].store (sampleFromPath (pv.getProperty ("pcm", "").toString()));
        }
    }

    juce::ValueTree Project::kitTree (const std::array<DrumInst, kDrumInsts>& insts, const MfxSlot& mfx, const juce::String& kitNm) const
    {
        juce::ValueTree kv ("KIT");
        kv.setProperty ("name", kitNm, nullptr);
        writeMfx (kv, mfx);
        for (int i = 0; i < kDrumInsts; ++i)
        {
            auto& inst = insts[(size_t) i];
            juce::ValueTree iv ("INST");
            iv.setProperty ("index", i, nullptr);
            writeParams (iv, drumDefs, DrumP::Count, inst.p.v.data());
            for (int l = 0; l < kNumLayers; ++l)
            {
                juce::ValueTree lv ("WAVE");
                lv.setProperty ("index", l, nullptr);
                writeParams (lv, layerDefs, LayerP::Count, inst.layers[(size_t) l].p.v.data());
                if (auto* s = inst.layers[(size_t) l].sample.load())
                    lv.setProperty ("sample", s->path, nullptr);
                iv.appendChild (lv, nullptr);
            }
            kv.appendChild (iv, nullptr);
        }
        return kv;
    }

    void Project::kitLoad (std::array<DrumInst, kDrumInsts>& insts, MfxSlot& mfx, juce::String& kitNm, const juce::ValueTree& kv)
    {
        for (auto& inst : insts) inst.reset();
        if (! kv.isValid()) return;

        kitNm = kv.getProperty ("name", "KIT").toString();
        readMfx (kv, mfx);
        for (auto iv : kv)
        {
            if (! iv.hasType ("INST")) continue;
            const int i = (int) iv.getProperty ("index", -1);
            if (! juce::isPositiveAndBelow (i, kDrumInsts)) continue;

            auto& inst = insts[(size_t) i];
            readParams (iv, drumDefs, inst.p);
            for (auto lv : iv)
            {
                if (! lv.hasType ("WAVE")) continue;
                const int l = (int) lv.getProperty ("index", -1);
                if (! juce::isPositiveAndBelow (l, kNumLayers)) continue;
                readParams (lv, layerDefs, inst.layers[(size_t) l].p);
                inst.layers[(size_t) l].sample.store (sampleFromPath (lv.getProperty ("sample", "").toString()));
            }
        }
    }

    juce::ValueTree Project::toneToValueTree (int t) const { return toneTree (tracks[(size_t) t].tone); }
    void Project::toneFromValueTree (int t, const juce::ValueTree& sv) { toneLoad (tracks[(size_t) t].tone, sv); }
    juce::ValueTree Project::kitToValueTree (int t) const
    {
        const auto& tr = tracks[(size_t) t];
        return kitTree (tr.insts, tr.kitMfx, tr.kitName);
    }
    void Project::kitFromValueTree (int t, const juce::ValueTree& kv)
    {
        auto& tr = tracks[(size_t) t];
        kitLoad (tr.insts, tr.kitMfx, tr.kitName, kv);
    }

    void Project::initClipSounds (int t)
    {
        auto& tr = tracks[(size_t) t];
        for (auto& c : tr.clips)
        {
            copyToneParams (c.sound->tone, tr.tone);
            c.sound->tone.name = tr.tone.name;
            c.sound->kitMfx.copyFrom (tr.kitMfx);
            for (int i = 0; i < kDrumInsts; ++i) copyInstParams (c.sound->insts[(size_t) i], tr.insts[(size_t) i]);
            c.sound->kitName = tr.kitName;
        }
    }

    juce::ValueTree Project::toValueTree() const
    {
        juce::ValueTree root ("MCR7");
        root.setProperty ("version", versionString(), nullptr);
        root.setProperty ("name", name, nullptr);

        juce::ValueTree g ("GLOBAL");
        writeParams (g, globalDefs, GlobalP::Count, global.v.data());
        writeMfx (g, globalMfx);
        g.setProperty ("mfxOn", globalMfxOn.load(), nullptr);
        root.appendChild (g, nullptr);

        for (int t = 0; t < kNumTracks; ++t)
        {
            auto& tr = tracks[(size_t) t];
            juce::ValueTree tv ("TRACK");
            tv.setProperty ("index", t, nullptr);
            tv.setProperty ("type", tr.type.load(), nullptr);
            tv.setProperty ("running", tr.running.load(), nullptr);
            tv.setProperty ("clip", tr.currentClip.load(), nullptr);

            juce::ValueTree mv ("MIX");
            writeParams (mv, trackDefs, TrackP::Count, tr.mix.v.data());
            tv.appendChild (mv, nullptr);
            tv.appendChild (toneToValueTree (t), nullptr);
            tv.appendChild (kitToValueTree (t), nullptr);
            {
                juce::ValueTree sm ("SAMPLER");
                writeParams (sm, samplerDefs, SamplerP::Count, tr.smp.v.data());
                sm.setProperty ("name", tr.smpName, nullptr);
                if (auto* s = tr.smpSample.load()) sm.setProperty ("sample", s->path, nullptr);
                tv.appendChild (sm, nullptr);
            }

            for (int c = 0; c < kClipsPerTrack; ++c)
            {
                auto& clip = tr.clips[(size_t) c];
                juce::ValueTree cv ("CLIP");
                cv.setProperty ("index", c, nullptr);
                writeParams (cv, clipDefs, ClipP::Count, clip.settings.v.data());
                if (clip.hasContent())
                {
                    cv.setProperty ("tone", packClip (clip, false), nullptr);
                    cv.setProperty ("drum", packClip (clip, true), nullptr);
                    cv.setProperty ("extra", packExtra (clip), nullptr);
                }
                writeMotion (cv, clip);
                if (auto* lp = clip.loop.load()) cv.setProperty ("loop", lp->path, nullptr);
                if (tr.mix.get (TrackP::SoundSrc) == Choices::SrcClip)
                {
                    // le clip en cours a son son dans la piste (c'est la qu'on l'edite)
                    juce::ValueTree cs ("CSOUND");
                    const bool cur = c == tr.currentClip.load();
                    cs.appendChild (toneTree (cur ? tr.tone : clip.sound->tone), nullptr);
                    cs.appendChild (cur ? kitTree (tr.insts, tr.kitMfx, tr.kitName)
                                        : kitTree (clip.sound->insts, clip.sound->kitMfx, clip.sound->kitName), nullptr);
                    cv.appendChild (cs, nullptr);
                }
                tv.appendChild (cv, nullptr);
            }

            root.appendChild (tv, nullptr);
        }

        juce::ValueTree sv ("SCENES");
        for (int i = 0; i < kNumScenes; ++i)
        {
            const auto& sc = scenes[(size_t) i];
            if (! sc.used.load()) continue;
            juce::ValueTree one ("SCENE");
            one.setProperty ("index", i, nullptr);
            one.setProperty ("bpm", (int) sc.bpm.load(), nullptr);
            one.setProperty ("bars", (int) sc.bars.load(), nullptr);
            juce::String clips;
            for (int t = 0; t < kNumTracks; ++t) clips << (int) sc.clip[(size_t) t].load() << (t < kNumTracks - 1 ? "," : "");
            one.setProperty ("clips", clips, nullptr);
            sv.appendChild (one, nullptr);
        }
        root.appendChild (sv, nullptr);
        return root;
    }

    void Project::fromValueTree (const juce::ValueTree& root)
    {
        if (! root.hasType ("MCR7"))
            return;

        global.reset (globalDefs);
        for (auto& tr : tracks)
            tr.reset();
        for (auto& sc : scenes) sc.clear();
        currentScene.store (-1);
        for (auto one : root.getChildWithName ("SCENES"))
        {
            const int i = (int) one.getProperty ("index", -1);
            if (! juce::isPositiveAndBelow (i, kNumScenes)) continue;
            auto& sc = scenes[(size_t) i];
            sc.used.store (true);
            sc.bpm.store ((int16_t) (int) one.getProperty ("bpm", 120));
            sc.bars.store ((int8_t) juce::jlimit (1, 64, (int) one.getProperty ("bars", 4)));
            auto parts = juce::StringArray::fromTokens (one.getProperty ("clips").toString(), ",", "");
            for (int t = 0; t < kNumTracks && t < parts.size(); ++t)
                sc.clip[(size_t) t].store ((int8_t) juce::jlimit (-1, kClipsPerTrack - 1, parts[t].getIntValue()));
        }

        name = root.getProperty ("name", "INIT PROJECT").toString();
        readParams (root.getChildWithName ("GLOBAL"), globalDefs, global);
        readMfx (root.getChildWithName ("GLOBAL"), globalMfx, Mfx::SuperFilter);
        globalMfxOn.store ((bool) root.getChildWithName ("GLOBAL").getProperty ("mfxOn", false));

        for (auto tv : root)
        {
            if (! tv.hasType ("TRACK"))
                continue;

            const int t = (int) tv.getProperty ("index", -1);
            if (! juce::isPositiveAndBelow (t, kNumTracks))
                continue;

            auto& tr = tracks[(size_t) t];
            tr.type.store (juce::jlimit (0, 3, (int) tv.getProperty ("type", 0)));
            tr.running.store ((bool) tv.getProperty ("running", true));
            tr.currentClip.store (juce::jlimit (0, kClipsPerTrack - 1, (int) tv.getProperty ("clip", 0)));
            readParams (tv.getChildWithName ("MIX"), trackDefs, tr.mix);
            toneFromValueTree (t, tv.getChildWithName ("TONE"));
            kitFromValueTree (t, tv.getChildWithName ("KIT"));
            {
                const auto sm = tv.getChildWithName ("SAMPLER");
                if (sm.isValid())
                {
                    readParams (sm, samplerDefs, tr.smp);
                    tr.smpName = sm.getProperty ("name", "VIDE").toString();
                    tr.smpSample.store (sampleFromPath (sm.getProperty ("sample", "").toString()));
                }
            }

            for (auto child : tv)
            {
                if (! child.hasType ("CLIP"))
                    continue;
                const int c = (int) child.getProperty ("index", -1);
                if (! juce::isPositiveAndBelow (c, kClipsPerTrack))
                    continue;

                auto& clip = tr.clips[(size_t) c];
                readParams (child, clipDefs, clip.settings);
                if (child.hasProperty ("tone")) unpackClip (clip, child.getProperty ("tone").toString(), false);
                if (child.hasProperty ("drum")) unpackClip (clip, child.getProperty ("drum").toString(), true);
                if (child.hasProperty ("extra")) unpackExtra (clip, child.getProperty ("extra").toString());
                readMotion (child, clip);
                auto cs = child.getChildWithName ("CSOUND");
                if (cs.isValid())
                {
                    toneLoad (clip.sound->tone, cs.getChildWithName ("TONE"));
                    kitLoad (clip.sound->insts, clip.sound->kitMfx, clip.sound->kitName, cs.getChildWithName ("KIT"));
                }
                if (child.hasProperty ("loop"))
                    clip.loop.store (sampleFromPath (child.getProperty ("loop").toString()));
            }
        }
    }

    namespace
    {
        bool writeTree (const juce::ValueTree& vt, const juce::File& f)
        {
            if (auto xml = vt.createXml())
                return xml->writeTo (f);
            return false;
        }

        juce::ValueTree readTree (const juce::File& f)
        {
            if (auto xml = juce::XmlDocument::parse (f))
                return juce::ValueTree::fromXml (*xml);
            return {};
        }
    }

    bool Project::saveToFile (const juce::File& f) const   { return writeTree (toValueTree(), f); }
    bool Project::saveTone (int t, const juce::File& f) const { return writeTree (toneToValueTree (t), f); }
    bool Project::saveKit (int t, const juce::File& f) const  { return writeTree (kitToValueTree (t), f); }

    bool Project::loadFromFile (const juce::File& f)
    {
        auto vt = readTree (f);
        if (! vt.hasType ("MCR7")) return false;
        fromValueTree (vt);
        return true;
    }

    bool Project::loadTone (int t, const juce::File& f)
    {
        auto vt = readTree (f);
        if (! vt.hasType ("TONE")) return false;
        toneFromValueTree (t, vt);
        return true;
    }

    bool Project::loadKit (int t, const juce::File& f)
    {
        auto vt = readTree (f);
        if (! vt.hasType ("KIT")) return false;
        kitFromValueTree (t, vt);
        return true;
    }

    // les sons de batterie de synthese sont dans DrumSynth.cpp
}
