#include "Project.h"

namespace mcr7
{
    // ================================================================ Clip
    void Clip::clear()
    {
        settings.reset (clipDefs);
        for (auto& s : tone) s.clear();
        for (auto& row : drum)
            for (auto& c : row)
                c.clear();
    }

    bool Clip::hasContent() const noexcept
    {
        for (auto& s : tone)
            if (! s.isEmpty())
                return true;
        for (auto& row : drum)
            for (auto& c : row)
                if (c.vel.load (std::memory_order_relaxed) > 0)
                    return true;
        return false;
    }

    void Clip::copyFrom (const Clip& o) noexcept
    {
        for (int i = 0; i < ClipP::Count; ++i)
            settings.v[(size_t) i].store (o.settings.get (i), std::memory_order_relaxed);

        for (size_t s = 0; s < tone.size(); ++s)
        {
            for (size_t n = 0; n < (size_t) kNotesPerStep; ++n)
            {
                tone[s].note[n].store (o.tone[s].note[n].load());
                tone[s].vel [n].store (o.tone[s].vel [n].load());
                tone[s].len [n].store (o.tone[s].len [n].load());
            }
            tone[s].sta.store (o.tone[s].sta.load());

            for (size_t i = 0; i < (size_t) kDrumInsts; ++i)
            {
                drum[s][i].vel.store (o.drum[s][i].vel.load());
                drum[s][i].mte.store (o.drum[s][i].mte.load());
                drum[s][i].sub.store (o.drum[s][i].sub.load());
                drum[s][i].sta.store (o.drum[s][i].sta.load());
            }
        }
    }

    // ================================================================ Track
    void Track::resetSound()
    {
        mix.reset (trackDefs);
        tone.reset (toneDefs);
        for (auto& inst : insts)
        {
            inst.p.reset (drumDefs);
            inst.sample.store (nullptr);
        }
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
        name = "INIT PROJECT";

        for (int t = 0; t < kNumTracks; ++t)
        {
            tracks[(size_t) t].reset();
            // Repartition par defaut : piste 1 = batterie, les autres = synthe
            tracks[(size_t) t].type.store (t == 0 ? Choices::TrackDrum : Choices::TrackTone);
        }

        loadDefaultKit (0);

        // Sons de depart differencies pour les pistes TONE
        auto& bass = tracks[1].tone;                 // basse
        bass.set (toneDefs, ToneP::MonoPoly, 0);
        bass.set (toneDefs, ToneP::Octave, -1);
        bass.set (toneDefs, ToneP::VaWave, Choices::WSaw);
        bass.set (toneDefs, ToneP::Cutoff, 520);
        bass.set (toneDefs, ToneP::Reso, 420);
        bass.set (toneDefs, ToneP::FenvDepth, 30);
        bass.set (toneDefs, ToneP::FenvD, 380);
        bass.set (toneDefs, ToneP::AenvD, 420);
        bass.set (toneDefs, ToneP::AenvS, 700);

        auto& lead = tracks[2].tone;                 // lead
        lead.set (toneDefs, ToneP::VaWave, Choices::WSqr);
        lead.set (toneDefs, ToneP::PulseWidth, 40);
        lead.set (toneDefs, ToneP::PwmDepth, 40);
        lead.set (toneDefs, ToneP::LfoRate, 380);
        lead.set (toneDefs, ToneP::Cutoff, 700);
        tracks[2].mix.set (trackDefs, TrackP::DlySend, 40);

        auto& pad = tracks[3].tone;                  // nappe
        pad.set (toneDefs, ToneP::OscType, Choices::OscSuperSaw);
        pad.set (toneDefs, ToneP::Cutoff, 640);
        pad.set (toneDefs, ToneP::AenvA, 560);
        pad.set (toneDefs, ToneP::AenvR, 640);
        pad.set (toneDefs, ToneP::Level, 80);
        tracks[3].mix.set (trackDefs, TrackP::RevSend, 60);
    }

    SampleData* Project::storeSample (std::unique_ptr<SampleData> s)
    {
        auto* raw = s.get();
        sampleStore.push_back (std::move (s));
        return raw;
    }

    bool Project::loadDrumSample (int t, int inst, const juce::File& file, juce::String& error)
    {
        std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));
        if (reader == nullptr)
        {
            error = "Format non lu";
            return false;
        }

        const auto maxLen = (juce::int64) (reader->sampleRate * 30.0); // 30 s max
        const int len = (int) juce::jmin (reader->lengthInSamples, maxLen);
        if (len <= 0)
        {
            error = "Fichier vide";
            return false;
        }

        auto s = std::make_unique<SampleData>();
        const int ch = (int) juce::jlimit (1u, 2u, reader->numChannels);
        s->buffer.setSize (ch, len);
        reader->read (&s->buffer, 0, len, 0, true, ch > 1);
        s->sampleRate = reader->sampleRate;
        s->name = file.getFileNameWithoutExtension().toUpperCase().substring (0, 12);
        s->path = file.getFullPathName();

        tracks[(size_t) t].insts[(size_t) inst].sample.store (storeSample (std::move (s)));
        return true;
    }

    void Project::clearDrumSample (int t, int inst)
    {
        tracks[(size_t) t].insts[(size_t) inst].sample.store (nullptr);
    }

    void Project::loadDefaultKit (int t)
    {
        for (int i = 0; i < kDrumInsts; ++i)
        {
            auto s = makeSynthDrum (i, 48000.0);
            tracks[(size_t) t].insts[(size_t) i].sample.store (s != nullptr ? storeSample (std::move (s)) : nullptr);
        }

        auto& insts = tracks[(size_t) t].insts;
        insts[3].p.set (drumDefs, DrumP::MuteGrp, 1);  // CH et OH se coupent
        insts[4].p.set (drumDefs, DrumP::MuteGrp, 1);
        insts[3].p.set (drumDefs, DrumP::Pan, 12);
        insts[4].p.set (drumDefs, DrumP::Pan, 12);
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
            for (int i = 0; i < N; ++i)
                block.set (defs, i, (int) vt.getProperty (defs[i].id, defs[i].def));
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
                        d.sub.store (juce::jlimit<uint8_t> (1, 3, next()));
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

    juce::ValueTree Project::toValueTree() const
    {
        juce::ValueTree root ("MCR7");
        root.setProperty ("version", versionString(), nullptr);
        root.setProperty ("name", name, nullptr);

        juce::ValueTree g ("GLOBAL");
        writeParams (g, globalDefs, GlobalP::Count, global.v.data());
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

            juce::ValueTree sv ("TONE");
            writeParams (sv, toneDefs, ToneP::Count, tr.tone.v.data());
            tv.appendChild (sv, nullptr);

            for (int i = 0; i < kDrumInsts; ++i)
            {
                auto& inst = tr.insts[(size_t) i];
                juce::ValueTree iv ("INST");
                iv.setProperty ("index", i, nullptr);
                writeParams (iv, drumDefs, DrumP::Count, inst.p.v.data());
                if (auto* s = inst.sample.load())
                    iv.setProperty ("sample", s->path, nullptr);
                tv.appendChild (iv, nullptr);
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
                }
                tv.appendChild (cv, nullptr);
            }

            root.appendChild (tv, nullptr);
        }
        return root;
    }

    void Project::fromValueTree (const juce::ValueTree& root)
    {
        if (! root.hasType ("MCR7"))
            return;

        global.reset (globalDefs);
        for (auto& tr : tracks)
            tr.reset();

        name = root.getProperty ("name", "INIT PROJECT").toString();
        readParams (root.getChildWithName ("GLOBAL"), globalDefs, global);

        for (auto tv : root)
        {
            if (! tv.hasType ("TRACK"))
                continue;

            const int t = (int) tv.getProperty ("index", -1);
            if (! juce::isPositiveAndBelow (t, kNumTracks))
                continue;

            auto& tr = tracks[(size_t) t];
            tr.type.store (juce::jlimit (0, 1, (int) tv.getProperty ("type", 0)));
            tr.running.store ((bool) tv.getProperty ("running", true));
            tr.currentClip.store (juce::jlimit (0, kClipsPerTrack - 1, (int) tv.getProperty ("clip", 0)));
            readParams (tv.getChildWithName ("MIX"),  trackDefs, tr.mix);
            readParams (tv.getChildWithName ("TONE"), toneDefs,  tr.tone);

            for (auto child : tv)
            {
                if (child.hasType ("INST"))
                {
                    const int i = (int) child.getProperty ("index", -1);
                    if (! juce::isPositiveAndBelow (i, kDrumInsts))
                        continue;

                    auto& inst = tr.insts[(size_t) i];
                    readParams (child, drumDefs, inst.p);

                    const auto path = child.getProperty ("sample", "").toString();
                    if (path.startsWith ("synth:"))
                    {
                        auto s = makeSynthDrum (path.fromFirstOccurrenceOf ("synth:", false, false).getIntValue(), 48000.0);
                        inst.sample.store (s != nullptr ? storeSample (std::move (s)) : nullptr);
                    }
                    else if (path.isNotEmpty())
                    {
                        juce::String err;
                        juce::File f (path);
                        if (f.existsAsFile())
                            loadDrumSample (t, i, f, err);
                    }
                }
                else if (child.hasType ("CLIP"))
                {
                    const int c = (int) child.getProperty ("index", -1);
                    if (! juce::isPositiveAndBelow (c, kClipsPerTrack))
                        continue;

                    auto& clip = tr.clips[(size_t) c];
                    readParams (child, clipDefs, clip.settings);
                    if (child.hasProperty ("tone")) unpackClip (clip, child.getProperty ("tone").toString(), false);
                    if (child.hasProperty ("drum")) unpackClip (clip, child.getProperty ("drum").toString(), true);
                }
            }
        }
    }

    bool Project::saveToFile (const juce::File& f) const
    {
        if (auto xml = toValueTree().createXml())
            return xml->writeTo (f);
        return false;
    }

    bool Project::loadFromFile (const juce::File& f)
    {
        if (auto xml = juce::XmlDocument::parse (f))
        {
            auto vt = juce::ValueTree::fromXml (*xml);
            if (vt.hasType ("MCR7"))
            {
                fromValueTree (vt);
                return true;
            }
        }
        return false;
    }

    // ================================================================ Kit de synthese
    const char* synthDrumName (int i)
    {
        static const char* names[] = { "KICK", "SNARE", "CLAP", "CL HAT", "OP HAT", "LO TOM", "HI TOM", "RIM",
                                       "COWBELL", "ZAP", "NOISE", "BLIP" };
        return juce::isPositiveAndBelow (i, 12) ? names[i] : "";
    }

    std::unique_ptr<SampleData> makeSynthDrum (int index, double sr)
    {
        if (! juce::isPositiveAndBelow (index, 12))
            return nullptr;

        const double lens[] = { 0.6, 0.35, 0.4, 0.08, 0.5, 0.5, 0.4, 0.06, 0.35, 0.3, 0.6, 0.12 };
        const int n = (int) (lens[index] * sr);

        auto s = std::make_unique<SampleData>();
        s->buffer.setSize (1, n);
        s->sampleRate = sr;
        s->name = synthDrumName (index);
        s->path = "synth:" + juce::String (index);

        auto* d = s->buffer.getWritePointer (0);
        juce::Random rng (1234 + index);
        double phase = 0.0, phase2 = 0.0;
        float bp1 = 0.0f, bp2 = 0.0f, hp = 0.0f, lastNoise = 0.0f;

        for (int i = 0; i < n; ++i)
        {
            const double t = i / sr;
            const float noise = rng.nextFloat() * 2.0f - 1.0f;
            float v = 0.0f;

            switch (index)
            {
                case 0: // kick
                {
                    const double f = 45.0 + 110.0 * std::exp (-t * 28.0);
                    phase += f / sr;
                    v = (float) (std::sin (juce::MathConstants<double>::twoPi * phase) * std::exp (-t * 6.5));
                    v += (float) (0.3 * std::exp (-t * 300.0)) * noise;
                    v = std::tanh (1.6f * v);
                    break;
                }
                case 1: // snare
                {
                    const double f = 185.0 + 40.0 * std::exp (-t * 40.0);
                    phase += f / sr;
                    hp = 0.6f * (hp + noise - lastNoise);
                    lastNoise = noise;
                    v = (float) (0.55 * std::sin (juce::MathConstants<double>::twoPi * phase) * std::exp (-t * 22.0))
                      + (float) (0.7 * std::exp (-t * 14.0)) * hp;
                    break;
                }
                case 2: // clap
                {
                    double env = 0.0;
                    for (int k = 0; k < 4; ++k)
                    {
                        const double tt = t - k * 0.011;
                        if (tt >= 0.0) env = std::max (env, std::exp (-tt * (k == 3 ? 16.0 : 140.0)));
                    }
                    bp1 += 0.35f * (noise - bp1);
                    bp2 += 0.35f * (bp1 - bp2);
                    v = (float) env * (bp1 - bp2) * 2.5f;
                    break;
                }
                case 3: // closed hat
                case 4: // open hat
                {
                    hp = 0.92f * (hp + noise - lastNoise);
                    lastNoise = noise;
                    v = hp * (float) std::exp (-t * (index == 3 ? 60.0 : 7.0)) * 0.6f;
                    break;
                }
                case 5: // low tom
                case 6: // hi tom
                {
                    const double base = index == 5 ? 95.0 : 160.0;
                    const double f = base + base * 0.6 * std::exp (-t * 18.0);
                    phase += f / sr;
                    v = (float) (std::sin (juce::MathConstants<double>::twoPi * phase) * std::exp (-t * 9.0)) * 0.9f;
                    break;
                }
                case 7: // rim
                {
                    phase += 1700.0 / sr;
                    v = (float) (std::sin (juce::MathConstants<double>::twoPi * phase) * std::exp (-t * 90.0)) * 0.8f
                      + noise * (float) std::exp (-t * 300.0) * 0.3f;
                    break;
                }
                case 8: // cowbell
                {
                    phase += 540.0 / sr;
                    phase2 += 800.0 / sr;
                    const float sq1 = std::fmod (phase, 1.0) < 0.5 ? 1.0f : -1.0f;
                    const float sq2 = std::fmod (phase2, 1.0) < 0.5 ? 1.0f : -1.0f;
                    bp1 += 0.25f * ((sq1 + sq2) * 0.5f - bp1);
                    v = bp1 * (float) (std::exp (-t * 9.0)) * 0.8f;
                    break;
                }
                case 9: // zap
                {
                    const double f = 60.0 + 2400.0 * std::exp (-t * 40.0);
                    phase += f / sr;
                    v = (float) (std::sin (juce::MathConstants<double>::twoPi * phase) * std::exp (-t * 10.0)) * 0.8f;
                    break;
                }
                case 10: // noise sweep
                {
                    const float k = (float) (0.02 + 0.6 * t / lens[10]);
                    bp1 += k * (noise - bp1);
                    v = bp1 * (float) std::sin (juce::MathConstants<double>::pi * t / lens[10]) * 0.7f;
                    break;
                }
                case 11: // blip
                default:
                {
                    phase += 1200.0 / sr;
                    v = (std::fmod (phase, 1.0) < 0.5 ? 0.5f : -0.5f) * (float) std::exp (-t * 30.0);
                    break;
                }
            }

            // petits fondus pour eviter les clics
            const int fadeOut = (int) (0.004 * sr);
            if (i > n - fadeOut) v *= (float) (n - i) / (float) fadeOut;
            d[i] = v;
        }
        return s;
    }
}
