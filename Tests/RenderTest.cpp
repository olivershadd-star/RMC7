// Test hors ligne : programme un petit morceau, le joue 8 secondes
// et ecrit le resultat dans un fichier WAV. Verifie aussi qu'il n'y a ni
// silence, ni valeur invalide, ni saturation.

#include <juce_audio_formats/juce_audio_formats.h>
#include "Engine/Sequencer.h"
#include "Core/Presets.h"
#include "Engine/Mfx.h"

using namespace mcr7;

static void setStep (Clip& c, int step, int note, int vel = 100, int len = 4)
{
    auto& s = c.tone[(size_t) step];
    for (int i = 0; i < kNotesPerStep; ++i)
        if (s.note[(size_t) i].load() < 0)
        {
            s.note[(size_t) i].store ((int8_t) note);
            s.vel [(size_t) i].store ((uint8_t) vel);
            s.len [(size_t) i].store ((uint8_t) len);
            return;
        }
}

int main (int argc, char** argv)
{
    const juce::File outFile (argc > 1 ? argv[1] : "mcr7_test.wav");

    auto project = std::make_unique<Project>();
    auto engine = std::make_unique<MachineEngine> (*project);

    const double sr = 48000.0;
    const int block = 480;
    engine->prepare (sr, block);

    // --- Batterie (piste 1)
    auto& drum = project->tracks[0].clips[0];
    for (int s = 0; s < 16; s += 4) drum.drum[(size_t) s][0].vel.store (120);           // kick
    drum.drum[4][1].vel.store (110);  drum.drum[12][1].vel.store (110);                 // snare
    for (int s = 2; s < 16; s += 4) drum.drum[(size_t) s][4].vel.store (90);            // open hat
    for (int s = 0; s < 16; ++s) if (s % 4 != 2) drum.drum[(size_t) s][3].vel.store (70); // closed hat
    drum.drum[15][2].vel.store (100); drum.drum[15][2].sub.store (3);                    // clap en triolet
    drum.settings.set (clipDefs, ClipP::Shuffle, 20);

    // --- Basse (piste 2)
    auto& bass = project->tracks[1].clips[0];
    const int line[] = { 36, -1, 36, 48, -1, 36, 39, -1, 36, -1, 43, 36, -1, 46, 36, 48 };
    for (int s = 0; s < 16; ++s) if (line[s] > 0) setStep (bass, s, line[s], 100, 2);

    // --- Lead (piste 3), clip de 32 pas en 1/8
    auto& lead = project->tracks[2].clips[0];
    lead.settings.set (clipDefs, ClipP::Scale, Choices::S8);
    lead.settings.set (clipDefs, ClipP::StepLen, 8);
    setStep (lead, 0, 72, 100, 6); setStep (lead, 3, 75, 90, 3); setStep (lead, 5, 79, 90, 8);

    // --- Nappe (piste 4) : accord de 4 notes
    auto& pad = project->tracks[3].clips[0];
    pad.settings.set (clipDefs, ClipP::StepLen, 64);
    for (int n : { 60, 63, 67, 70 }) setStep (pad, 0, n, 80, 120);
    for (int n : { 58, 62, 65, 69 }) setStep (pad, 32, n, 80, 120);

    project->global.set (globalDefs, GlobalP::Bpm, 124);
    if (argc > 2) // solo d'une piste pour mesurer son niveau
        for (int t = 0; t < kNumTracks; ++t)
            if (t != juce::String (argv[2]).getIntValue()) project->tracks[(size_t) t].running.store (false);

    // Lecture
    UiEvent play; play.kind = UiEvent::Play;
    engine->push (play);

    const int total = (int) (sr * 8.0);
    juce::AudioBuffer<float> outAll (2, total);
    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;
    HostTransport host;  // pas d'hote : horloge interne

    // A 4 s, on lance le clip 2 (vide) sur la piste 3 : il doit partir a la mesure
    bool queued = false;
    double peak = 0.0, sumSq = 0.0;
    int bad = 0;

    for (int pos = 0; pos < total; pos += block)
    {
        if (! queued && pos >= (int) (sr * 4.0))
        {
            UiEvent q; q.kind = UiEvent::QueueClip; q.track = 2; q.a = 1;
            engine->push (q);
            queued = true;
        }

        buf.clear();
        engine->process (buf, midi, host);
        const int n = juce::jmin (block, total - pos);
        for (int c = 0; c < 2; ++c)
        {
            outAll.copyFrom (c, pos, buf, c, 0, n);
            const float* d = buf.getReadPointer (c);
            for (int i = 0; i < n; ++i)
            {
                if (! std::isfinite (d[i])) ++bad;
                peak = std::max (peak, (double) std::abs (d[i]));
                sumSq += (double) d[i] * d[i];
            }
        }
    }

    const double rms = std::sqrt (sumSq / (2.0 * total));
    std::printf ("peak=%.3f rms=%.4f invalid=%d clip3=%d bpm=%.1f\n",
                 peak, rms, bad, project->tracks[2].currentClip.load(), engine->currentBpm.load());

    // Ecriture WAV
    outFile.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::FileOutputStream> stream (outFile.createOutputStream());
    if (stream != nullptr)
    {
        if (auto* w = wav.createWriterFor (stream.get(), sr, 2, 24, {}, 0))
        {
            stream.release();
            std::unique_ptr<juce::AudioFormatWriter> writer (w);
            writer->writeFromAudioSampleBuffer (outAll, 0, total);
        }
    }

    // Sauvegarde / rechargement du projet
    const juce::File proj = outFile.getSiblingFile ("mcr7_test.mcr7");
    project->saveToFile (proj);
    auto reloadedPtr = std::make_unique<Project>(); auto& reloaded = *reloadedPtr;
    const bool ok = reloaded.loadFromFile (proj)
                 && reloaded.tracks[0].clips[0].drum[4][1].vel.load() == 110
                 && reloaded.tracks[1].clips[0].tone[3].note[0].load() == 48
                 && reloaded.tracks[0].clips[0].settings.get (ClipP::Shuffle) == 20
                 && reloaded.global.get (GlobalP::Bpm) == 124;
    std::printf ("save/load=%s\n", ok ? "OK" : "ECHEC");

    // ---------------------------------------------------------- chaque son de la banque
    int presetFail = 0;
    for (int pi = 0; pi < numTonePresets(); ++pi)
    {
        auto prPtr = std::make_unique<Project>(); auto& pr = *prPtr;
        MachineEngine en (pr);
        en.prepare (sr, block);
        for (int t = 0; t < kNumTracks; ++t) pr.tracks[(size_t) t].running.store (false);
        applyTonePreset (pr.tracks[1].tone, pi);
        en.selectedTrack.store (1);

        juce::AudioBuffer<float> b (2, block);
        double pk = 0.0, sq = 0.0; int nanCount = 0; long count = 0;
        const int notes[] = { 48, 55, 60, 64 };
        for (int k = 0; k < 4 * 48000 / block; ++k)
        {
            juce::MidiBuffer m;
            if (k % 40 == 0) m.addEvent (juce::MidiMessage::noteOn (1, notes[(k / 40) % 4], (juce::uint8) 100), 0);
            if (k % 40 == 30) m.addEvent (juce::MidiMessage::noteOff (1, notes[(k / 40) % 4]), 0);
            if (k == 100) m.addEvent (juce::MidiMessage::controllerEvent (1, 1, 100), 0);
            b.clear();
            en.process (b, m, host);
            for (int c = 0; c < 2; ++c)
            {
                const float* d = b.getReadPointer (c);
                for (int i = 0; i < block; ++i)
                {
                    if (! std::isfinite (d[i])) ++nanCount;
                    pk = std::max (pk, (double) std::abs (d[i]));
                    sq += (double) d[i] * d[i]; ++count;
                }
            }
        }
        const double r = std::sqrt (sq / (double) count);
        const bool okp = nanCount == 0 && pk > 0.01 && r > 0.002 && pk < 0.99;
        if (! okp) ++presetFail;
        std::printf ("  %-14s peak=%.3f rms=%.4f %s\n", tonePresetName (pi), pk, r, okp ? "" : "<-- A VERIFIER");
    }

    // ---------------------------------------------------------- batterie : couches + velocite
    {
        auto prPtr = std::make_unique<Project>(); auto& pr = *prPtr;
        MachineEngine en (pr);
        en.prepare (sr, block);
        auto& inst = pr.tracks[0].insts[9];
        inst.layers[1].sample.store (inst.layers[0].sample.load());
        inst.layers[0].p.set (layerDefs, LayerP::VelHi, 80);
        inst.layers[1].p.set (layerDefs, LayerP::VelLo, 81);
        inst.layers[1].p.set (layerDefs, LayerP::Reverse, 1);
        inst.layers[1].p.set (layerDefs, LayerP::End, 250);
        inst.p.set (drumDefs, DrumP::EnvMode, Choices::EnvSustain);
        inst.p.set (drumDefs, DrumP::AenvS, 600);
        inst.p.set (drumDefs, DrumP::FltType, Choices::FLpf);
        inst.p.set (drumDefs, DrumP::Cutoff, 500);
        inst.p.set (drumDefs, DrumP::FenvDepth, 40);
        for (int t = 1; t < kNumTracks; ++t) pr.tracks[(size_t) t].running.store (false);
        UiEvent e; e.kind = UiEvent::NoteOn; e.track = 0; e.a = 9; e.b = 120;
        en.push (e);
        juce::AudioBuffer<float> b (2, block); juce::MidiBuffer m;
        double pk = 0.0;
        for (int k = 0; k < 40; ++k) { b.clear(); en.process (b, m, host); pk = std::max (pk, (double) b.getMagnitude (0, block)); }
        std::printf ("drum layers peak=%.3f\n", pk);
        if (! (pk > 0.01 && pk < 1.0)) ++presetFail;
    }
    // ---------------------------------------------------------- partial PCM + VCF a resonance maximale
    {
        auto prPtr = std::make_unique<Project>(); auto& pr = *prPtr;
        MachineEngine en (pr);
        en.prepare (sr, block);
        for (int t = 0; t < kNumTracks; ++t) pr.tracks[(size_t) t].running.store (false);
        auto& tone = pr.tracks[1].tone;
        tone.reset();
        tone.pcm[0].store (pr.tracks[0].insts[13].layers[0].sample.load());   // le conga en guise de sample
        tone.setP (0, PartialP::OscType, Choices::OscPCM);
        tone.setP (0, PartialP::PcmLoop, 1);
        tone.setP (1, PartialP::Switch, 1);
        tone.setP (1, PartialP::FltModel, Choices::ModelVCF);
        tone.setP (1, PartialP::VcfType, Choices::VcfM);
        tone.setP (1, PartialP::Reso, 1023);
        tone.setP (1, PartialP::Cutoff, 1000);
        tone.set (ToneP::Struct12, Choices::StructXmod2);
        en.selectedTrack.store (1);
        juce::AudioBuffer<float> b (2, block);
        double pk = 0.0; int nanc = 0;
        for (int k = 0; k < 200; ++k)
        {
            juce::MidiBuffer m;
            if (k == 0) m.addEvent (juce::MidiMessage::noteOn (1, 96, (juce::uint8) 127), 0);
            b.clear(); en.process (b, m, host);
            for (int i = 0; i < block; ++i) if (! std::isfinite (b.getSample (0, i))) ++nanc;
            pk = std::max (pk, (double) b.getMagnitude (0, block));
        }
        std::printf ("pcm+vcf stress peak=%.3f nan=%d\n", pk, nanc);
        if (nanc > 0 || pk >= 1.0 || pk < 0.01) ++presetFail;
    }
    // ---------------------------------------------------------- chaque MFX (global et sur une piste)
    for (int mt = 1; mt < Mfx::NumTypes; ++mt)
    {
        for (int where = 0; where < 2; ++where)
        {
            auto prPtr = std::make_unique<Project>(); auto& pr = *prPtr;
            MachineEngine en (pr);
            en.prepare (sr, block);
            auto& dc = pr.tracks[0].clips[0];
            for (int st = 0; st < 16; st += 2) dc.drum[(size_t) st][(size_t) (st % 4 == 0 ? 8 : 9)].vel.store (110);
            for (int st = 3; st < 16; st += 4) dc.drum[(size_t) st][0].vel.store (110);   // basse du pad 1
            auto& bc = pr.tracks[1].clips[0];
            for (int st = 0; st < 16; st += 3) setStep (bc, st, 36 + st, 100, 2);
            if (where == 0) { Mfx::setType (pr.globalMfx, mt); pr.globalMfxOn.store (true); }
            else            { Mfx::setType (pr.tracks[1].tone.mfx, mt); Mfx::setType (pr.tracks[0].kitMfx, mt); }

            UiEvent pl; pl.kind = UiEvent::Play; en.push (pl);
            juce::AudioBuffer<float> b (2, block); juce::MidiBuffer m;
            double pk = 0.0, sq = 0.0; int nanc = 0; long cnt = 0;
            for (int k = 0; k < 3 * 48000 / block; ++k)
            {
                if (k == 100 && (mt == Mfx::DjfxLooper || mt == Mfx::BpmLooper))
                {
                    // on declenche la boucle apres 1 s de musique
                    auto& slot = where == 0 ? pr.globalMfx : pr.tracks[1].tone.mfx;
                    Mfx::setParam (slot, mt == Mfx::DjfxLooper ? 2 : 1, 1);
                    if (where == 1) Mfx::setParam (pr.tracks[0].kitMfx, mt == Mfx::DjfxLooper ? 2 : 1, 1);
                }
                b.clear(); en.process (b, m, host);
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < block; ++i)
                    {
                        const float v = b.getSample (c, i);
                        if (! std::isfinite (v)) ++nanc;
                        pk = std::max (pk, (double) std::abs (v)); sq += (double) v * v; ++cnt;
                    }
            }
            const double r = std::sqrt (sq / (double) cnt);
            const bool okm = nanc == 0 && pk < 0.999 && r > 0.003;
            if (! okm) ++presetFail;
            std::printf ("  MFX %-18s %s peak=%.3f rms=%.4f %s\n", Mfx::info (mt).name, where == 0 ? "global" : "piste ",
                         pk, r, okm ? "" : "<-- A VERIFIER");
        }
    }

    // ---------------------------------------------------------- MOTION
    {
        auto prPtr = std::make_unique<Project>(); auto& pr = *prPtr;
        MachineEngine en (pr);
        en.prepare (sr, block);
        auto& bc = pr.tracks[1].clips[0];
        for (int st = 0; st < 16; ++st) setStep (bc, st, 40, 100, 2);
        auto* lane = bc.findOrCreateLane (Motion::ToneCommon, ToneP::CutoffOfs, 0);
        for (int st = 0; st < 16; ++st) lane->v[(size_t) st].store ((int16_t) (st * 4 - 30));
        UiEvent pl; pl.kind = UiEvent::Play; en.push (pl);
        juce::AudioBuffer<float> b (2, block); juce::MidiBuffer m;
        std::vector<int> seen;
        for (int k = 0; k < 2 * 48000 / block; ++k)
        {
            b.clear(); en.process (b, m, host);
            const int v = pr.tracks[1].tone.common.get (ToneP::CutoffOfs);
            if (seen.empty() || seen.back() != v) seen.push_back (v);
        }
        std::printf ("motion : %d valeurs differentes vues (cutoff offset)\n", (int) seen.size());
        if (seen.size() < 8) ++presetFail;

        const juce::File f = juce::File ("/tmp/motion_test.mcr7");
        pr.saveToFile (f);
        auto backPtr = std::make_unique<Project>(); auto& back = *backPtr;
        back.loadFromFile (f);
        const bool okMotion = back.tracks[1].clips[0].motion[0].kind.load() == Motion::ToneCommon
                           && back.tracks[1].clips[0].motion[0].v[5].load() == (int16_t) (5 * 4 - 30);
        std::printf ("motion save/load=%s\n", okMotion ? "OK" : "ECHEC");
        if (! okMotion) ++presetFail;
    }

    // ---------------------------------------------------------- chaque kit ANKS
    for (int k = 0; k < numKitPresets(); ++k)
    {
        auto prPtr = std::make_unique<Project>(); auto& pr = *prPtr;
        MachineEngine en (pr);
        en.prepare (sr, block);
        applyKitPreset (pr, 0, k);
        for (int t = 1; t < kNumTracks; ++t) pr.tracks[(size_t) t].running.store (false);
        juce::AudioBuffer<float> b (2, block); juce::MidiBuffer m;
        double pk = 0.0; int nanc = 0;
        for (int blk = 0; blk < 16 * 12; ++blk)
        {
            if (blk % 12 == 0) { UiEvent e; e.kind = UiEvent::NoteOn; e.track = 0; e.a = (int16_t) (blk / 12); e.b = 110; en.push (e); }
            b.clear(); en.process (b, m, host);
            for (int i = 0; i < block; ++i) if (! std::isfinite (b.getSample (0, i))) ++nanc;
            pk = std::max (pk, (double) b.getMagnitude (0, block));
        }
        const bool okk = nanc == 0 && pk > 0.02 && pk < 0.999;
        if (! okk) ++presetFail;
        std::printf ("  KIT %-12s peak=%.3f %s\n", kitPresetName (k), pk, okk ? "" : "<-- A VERIFIER");
    }

    // ---------------------------------------------------------- ARPEGGIO + CHORD (a l'arret, horloge propre)
    {
        auto prPtr = std::make_unique<Project>(); auto& pr = *prPtr;
        MachineEngine en (pr);
        en.prepare (sr, block);
        for (int t = 0; t < kNumTracks; ++t) pr.tracks[(size_t) t].running.store (false);
        auto& mx = pr.tracks[1].mix;
        mx.set (trackDefs, TrackP::ChordSw, 1);
        mx.set (trackDefs, TrackP::ChordType, 3);   // m7
        mx.set (trackDefs, TrackP::ArpSw, 1);
        mx.set (trackDefs, TrackP::ArpOct, 2);
        UiEvent e; e.kind = UiEvent::NoteOn; e.track = 1; e.a = 48; e.b = 100; en.push (e);
        juce::AudioBuffer<float> b (2, block); juce::MidiBuffer m;
        std::vector<int> seen;
        double pk = 0.0;
        for (int k = 0; k < 200; ++k)
        {
            b.clear(); en.process (b, m, host);
            pk = std::max (pk, (double) b.getMagnitude (0, block));
            const int ln = en.lastNote[1].load();
            if (seen.empty() || seen.back() != ln) seen.push_back (ln);
            if (k == 150) { UiEvent o; o.kind = UiEvent::NoteOff; o.track = 1; o.a = 48; en.push (o); }
        }
        double tail = 0.0;
        for (int k = 0; k < 150; ++k) { b.clear(); en.process (b, m, host); if (k > 100) tail = std::max (tail, (double) b.getMagnitude (0, block)); }
        std::printf ("arp+chord : %d notes successives, peak=%.3f, apres relache=%.4f\n", (int) seen.size(), pk, tail);
        if (seen.size() < 8 || pk < 0.02 || tail > 0.01) ++presetFail;
    }

    // ---------------------------------------------------------- FIRST STEP
    {
        auto prPtr = std::make_unique<Project>(); auto& pr = *prPtr;
        MachineEngine en (pr);
        en.prepare (sr, block);
        for (int t = 0; t < kNumTracks; ++t) pr.tracks[(size_t) t].running.store (t == 1);
        auto& c = pr.tracks[1].clips[0];
        c.clear();
        c.settings.set (clipDefs, ClipP::FirstStep, 5);
        c.settings.set (clipDefs, ClipP::StepLen, 8);
        UiEvent e; e.kind = UiEvent::Play; en.push (e);
        juce::AudioBuffer<float> b (2, block); juce::MidiBuffer m;
        int minStep = 99, maxStep = -1;
        for (int k = 0; k < 400; ++k)
        {
            b.clear(); en.process (b, m, host);
            const int ps = en.playStep[1].load();
            if (ps >= 0) { minStep = std::min (minStep, ps); maxStep = std::max (maxStep, ps); }
        }
        std::printf ("first/last step : pas joues %d..%d\n", minStep + 1, maxStep + 1);
        if (minStep != 4 || maxStep != 7) ++presetFail;
    }

    // ---------------------------------------------------------- SCATTER (10 types)
    for (int st = 0; st < kNumScatterTypes; ++st)
    {
        auto prPtr = std::make_unique<Project>(); auto& pr = *prPtr;
        MachineEngine en (pr);
        en.prepare (sr, block);
        pr.global.set (globalDefs, GlobalP::ScatterType, st);
        pr.global.set (globalDefs, GlobalP::ScatterDepth, 10);
        UiEvent e; e.kind = UiEvent::Play; en.push (e);
        juce::AudioBuffer<float> b (2, block); juce::MidiBuffer m;
        double diff = 0.0, pk = 0.0; int nanc = 0;
        // meme morceau avec et sans SCATTER : on mesure la difference
        auto refPtr = std::make_unique<Project>(); auto& ref = *refPtr; MachineEngine er (ref); er.prepare (sr, block);
        for (auto* pp : { &pr, &ref })
        {
            auto& dc = pp->tracks[0].clips[0];
            for (int s2 = 0; s2 < 16; ++s2) dc.drum[(size_t) s2][s2 % 4 == 0 ? 0 : 3].vel.store (110);
            dc.drum[4][1].vel.store (110); dc.drum[12][1].vel.store (110);
        }
        UiEvent e2; e2.kind = UiEvent::Play; er.push (e2);
        juce::AudioBuffer<float> rb (2, block);
        for (int k = 0; k < 600; ++k)
        {
            if (k == 100) pr.scatterOn.store (true);
            b.clear(); rb.clear();
            en.process (b, m, host); er.process (rb, m, host);
            for (int i = 0; i < block; ++i)
            {
                const float x = b.getSample (0, i);
                if (! std::isfinite (x)) ++nanc;
                pk = std::max (pk, (double) std::abs (x));
                if (k > 100) diff += std::abs (x - rb.getSample (0, i));
            }
        }
        const bool oks = nanc == 0 && diff > 1.0 && pk < 0.999;
        if (! oks) ++presetFail;
        std::printf ("  SCATTER %-10s difference=%.1f peak=%.3f %s\n", scatterTypeNames[st], diff, pk, oks ? "" : "<-- A VERIFIER");
    }

    // ---------------------------------------------------------- LOOPER : enregistre 1 mesure de la sortie, puis la rejoue
    {
        auto prPtr = std::make_unique<Project>(); auto& pr = *prPtr;
        MachineEngine en (pr);
        en.prepare (sr, block);
        auto& dc = pr.tracks[0].clips[0];
        for (int s2 = 0; s2 < 16; s2 += 2) dc.drum[(size_t) s2][s2 % 4 == 0 ? 0 : 3].vel.store (110);
        for (int t = 1; t < kNumTracks; ++t) pr.tracks[(size_t) t].running.store (false);
        pr.tracks[3].type.store (Choices::TrackLooper);
        pr.tracks[3].clips[0].settings.set (clipDefs, ClipP::LoopBars, 1);
        pr.tracks[3].clips[0].settings.set (clipDefs, ClipP::LoopPlay, Choices::LoopTape);
        pr.tracks[3].running.store (true);

        UiEvent e; e.kind = UiEvent::Play; en.push (e);
        UiEvent r; r.kind = UiEvent::LoopRec; r.track = 3; r.a = 0; en.push (r);
        juce::AudioBuffer<float> b (2, block); juce::MidiBuffer m;
        int blocks = 0;
        while (en.loopState.load() != MachineEngine::LoopDone && blocks < 2000) { b.clear(); en.process (b, m, host); ++blocks; }
        const int N = en.loopLength();
        float recPeak = 0.0f;
        for (int i = 0; i < N; ++i) recPeak = std::max (recPeak, std::abs (en.loopChannel (0)[i]));

        auto smp = std::make_unique<SampleData>();
        smp->buffer.setSize (2, N);
        smp->buffer.copyFrom (0, 0, en.loopChannel (0), N);
        smp->buffer.copyFrom (1, 0, en.loopChannel (1), N);
        smp->sampleRate = sr;
        pr.tracks[3].clips[0].loop.store (pr.adoptLoop (std::move (smp)));
        en.loopState.store (MachineEngine::LoopIdle);

        pr.tracks[0].running.store (false);   // seule la boucle doit sonner
        pr.tracks[3].mix.set (trackDefs, TrackP::RevSend, 0);
        double pk = 0.0;
        for (int k = 0; k < 300; ++k) { b.clear(); en.process (b, m, host); if (k > 60) pk = std::max (pk, (double) b.getMagnitude (0, block)); }
        const double expect = 4.0 * 60.0 / 120.0 * sr;
        std::printf ("looper : %d samples enregistres (attendu %.0f), crete rec=%.3f, relecture=%.3f\n", N, expect, recPeak, pk);
        if (std::abs (N - expect) > 2 || recPeak < 0.05f || std::abs (pk - recPeak) > 0.02) ++presetFail;
    }

    // ---------------------------------------------------------- SCENES + SCENE CHAIN + sauvegarde
    {
        auto prPtr = std::make_unique<Project>(); auto& pr = *prPtr;
        MachineEngine en (pr);
        en.prepare (sr, block);
        for (int t = 0; t < kNumTracks; ++t) { pr.tracks[(size_t) t].currentClip.store (0); pr.tracks[(size_t) t].running.store (true); }
        pr.storeScene (0);
        for (int t = 0; t < kNumTracks; ++t) pr.tracks[(size_t) t].currentClip.store (t == 1 ? 5 : 2);
        pr.tracks[2].running.store (false);
        pr.storeScene (1);
        pr.scenes[0].bars.store (1);
        pr.scenes[1].bars.store (1);
        pr.global.set (globalDefs, GlobalP::ChainSw, 1);
        pr.global.set (globalDefs, GlobalP::ChainStart, 1);
        pr.global.set (globalDefs, GlobalP::ChainEnd, 2);

        UiEvent e; e.kind = UiEvent::Play; en.push (e);
        juce::AudioBuffer<float> b (2, block); juce::MidiBuffer m;
        std::vector<int> seq;
        for (int k = 0; k < 1100; ++k)   // ~11 s = un peu plus de 5 mesures a 120 BPM
        {
            b.clear(); en.process (b, m, host);
            const int cs = pr.currentScene.load();
            if (seq.empty() || seq.back() != cs) seq.push_back (cs);
        }
        juce::String order;
        for (int v : seq) order << (v + 1) << " ";
        const bool chainOk = seq.size() >= 5 && seq[0] == 0 && seq[1] == 1 && seq[2] == 0
                          && pr.tracks[1].currentClip.load() == (seq.back() == 1 ? 5 : 0);

        const juce::File f ("/tmp/scene_test.mcr7");
        pr.saveToFile (f);
        auto backPtr = std::make_unique<Project>(); auto& back = *backPtr;
        back.loadFromFile (f);
        const bool saveOk = back.scenes[1].used.load() && back.scenes[1].clip[1].load() == 5
                         && back.scenes[1].clip[2].load() == -1 && ! back.scenes[2].used.load();
        std::printf ("scene chain : %s-> %s, sauvegarde=%s\n", order.toRawUTF8(), chainOk ? "OK" : "ECHEC", saveOk ? "OK" : "ECHEC");
        if (! chainOk || ! saveOk) ++presetFail;
    }

    // ---------------------------------------------------------- LOOPER : TAPE / STRETCH / PITCH
    {
        auto freqOf = [&] (int playMode, int pitch)
        {
            auto prPtr = std::make_unique<Project>(); auto& pr = *prPtr;
            MachineEngine en (pr);
            en.prepare (sr, block);
            for (int t = 0; t < kNumTracks; ++t) pr.tracks[(size_t) t].running.store (t == 3);
            pr.tracks[3].type.store (Choices::TrackLooper);
            pr.tracks[3].mix.set (trackDefs, TrackP::RevSend, 0);
            auto smp = std::make_unique<SampleData>();
            const int N = 96000;   // 1 mesure a 120 BPM
            smp->buffer.setSize (2, N);
            for (int i = 0; i < N; ++i)
                for (int ch = 0; ch < 2; ++ch)
                    smp->buffer.setSample (ch, i, 0.3f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 440.0 * i / sr));
            smp->sampleRate = sr;
            auto& c = pr.tracks[3].clips[0];
            c.loop.store (pr.adoptLoop (std::move (smp)));
            c.settings.set (clipDefs, ClipP::LoopBars, 1);
            c.settings.set (clipDefs, ClipP::LoopPlay, playMode);
            c.settings.set (clipDefs, ClipP::LoopPitch, pitch);
            pr.global.set (globalDefs, GlobalP::Bpm, 90);
            UiEvent e; e.kind = UiEvent::Play; en.push (e);
            juce::AudioBuffer<float> b (2, block); juce::MidiBuffer m;
            int crossings = 0; float prev = 0.0f; int total = 0;
            for (int k = 0; k < 200; ++k)
            {
                b.clear(); en.process (b, m, host);
                if (k < 50) continue;
                for (int i = 0; i < block; ++i)
                {
                    const float x = b.getSample (0, i);
                    if (prev <= 0.0f && x > 0.0f) ++crossings;
                    prev = x; ++total;
                }
            }
            return crossings * sr / total;
        };
        const double fTape = freqOf (Choices::LoopTape, 0);
        const double fStr  = freqOf (Choices::LoopStretch, 0);
        const double fUp   = freqOf (Choices::LoopStretch, 12);
        std::printf ("looper 440 Hz a 90 BPM : TAPE=%.0f Hz (attendu 330), STRETCH=%.0f Hz (440), PITCH +12=%.0f Hz (880)\n", fTape, fStr, fUp);
        if (std::abs (fTape - 330) > 6 || std::abs (fStr - 440) > 8 || std::abs (fUp - 880) > 16) ++presetFail;
    }

    // ---------------------------------------------------------- SOUND SRC CLIP : chaque clip a son son
    {
        auto prPtr = std::make_unique<Project>(); auto& pr = *prPtr;
        MachineEngine en (pr);
        en.prepare (sr, block);
        auto& tr = pr.tracks[1];
        applyTonePreset (tr.tone, findTonePreset ("ACID BASS"));
        pr.initClipSounds (1);
        tr.mix.set (trackDefs, TrackP::SoundSrc, Choices::SrcClip);
        applyTonePreset (tr.clips[3].sound->tone, findTonePreset ("WARM PAD"));
        const int padCut = tr.clips[3].sound->tone.getP (0, PartialP::Cutoff);
        const int acidCut = tr.tone.getP (0, PartialP::Cutoff);
        tr.tone.setP (0, PartialP::Reso, 777);   // edition du son du clip 1 en cours

        juce::AudioBuffer<float> b (2, block); juce::MidiBuffer m;
        UiEvent q; q.kind = UiEvent::QueueClip; q.track = 1; q.a = 3; en.push (q);
        b.clear(); en.process (b, m, host);
        const bool toPad = tr.tone.getP (0, PartialP::Cutoff) == padCut;
        UiEvent q2; q2.kind = UiEvent::QueueClip; q2.track = 1; q2.a = 0; en.push (q2);
        b.clear(); en.process (b, m, host);
        const bool back = tr.tone.getP (0, PartialP::Cutoff) == acidCut && tr.tone.getP (0, PartialP::Reso) == 777;

        const juce::File f ("/tmp/clipsound_test.mcr7");
        pr.saveToFile (f);
        auto rlPtr = std::make_unique<Project>(); auto& rl = *rlPtr;
        rl.loadFromFile (f);
        const bool saved = rl.tracks[1].clips[3].sound->tone.getP (0, PartialP::Cutoff) == padCut
                        && rl.tracks[1].tone.getP (0, PartialP::Reso) == 777
                        && rl.tracks[1].mix.get (TrackP::SoundSrc) == Choices::SrcClip;
        std::printf ("sound src clip : vers clip 4=%s, retour=%s, sauvegarde=%s\n", toPad ? "OK" : "ECHEC", back ? "OK" : "ECHEC", saved ? "OK" : "ECHEC");
        if (! toPad || ! back || ! saved || padCut == acidCut) ++presetFail;
    }

    // ---------------------------------------------------------- compresseurs (MASTER et piste)
    {
        auto run = [&] (bool master, bool trackC)
        {
            auto prPtr = std::make_unique<Project>(); auto& pr = *prPtr;
            MachineEngine en (pr);
            en.prepare (sr, block);
            auto& dc = pr.tracks[0].clips[0];
            for (int s2 = 0; s2 < 16; s2 += 4) dc.drum[(size_t) s2][0].vel.store (127);
            for (int t = 1; t < kNumTracks; ++t) pr.tracks[(size_t) t].running.store (false);
            if (master)
            {
                pr.global.set (globalDefs, GlobalP::MCompSw, 1);
                pr.global.set (globalDefs, GlobalP::MCompThresh, -30);
                pr.global.set (globalDefs, GlobalP::MCompRatio, 7);
                pr.global.set (globalDefs, GlobalP::MCompAttack, 0);
                pr.global.set (globalDefs, GlobalP::MCompGain, 0);
            }
            if (trackC)
            {
                auto& mx = pr.tracks[0].mix;
                mx.set (trackDefs, TrackP::CompSw, 1);
                mx.set (trackDefs, TrackP::CompThresh, -30);
                mx.set (trackDefs, TrackP::CompRatio, 7);
                mx.set (trackDefs, TrackP::CompAttack, 0);
                mx.set (trackDefs, TrackP::CompGain, 0);
            }
            UiEvent e; e.kind = UiEvent::Play; en.push (e);
            juce::AudioBuffer<float> b (2, block); juce::MidiBuffer m;
            double pk = 0.0;
            for (int k = 0; k < 300; ++k) { b.clear(); en.process (b, m, host); if (k > 20) pk = std::max (pk, (double) b.getMagnitude (0, block)); }
            return pk;
        };
        const double dry = run (false, false), mc = run (true, false), tc = run (false, true);
        std::printf ("compresseurs : sans=%.3f master=%.3f piste=%.3f\n", dry, mc, tc);
        if (! (mc < dry * 0.6 && tc < dry * 0.6)) ++presetFail;
    }

    // ---------------------------------------------------------- sons de batterie du generateur
    for (int d = 0; d < kNumSynthDrums; ++d)
    {
        auto smp = makeSynthDrum (d, sr);
        float pk = smp->buffer.getMagnitude (0, smp->buffer.getNumSamples());
        bool fin = true;
        for (int i = 0; i < smp->buffer.getNumSamples(); ++i) if (! std::isfinite (smp->buffer.getSample (0, i))) fin = false;
        const bool okd = fin && pk > 0.05f && pk <= 1.0f;
        if (! okd) ++presetFail;
        if (d >= 16 || ! okd) std::printf ("  DRUM %-12s peak=%.3f %s\n", synthDrumName (d), pk, okd ? "" : "<-- A VERIFIER");
    }

    // ---------------------------------------------------------- batterie v0.11 : ADSR, DRIVE, TONE, ENV AMOUNT
    {
        auto hit = [&] (std::function<void (DrumInst&)> tweak, double& tailOut)
        {
            auto prPtr = std::make_unique<Project>(); auto& pr = *prPtr;
            auto& in = pr.tracks[0].insts[9];   // snare
            tweak (in);
            DrumEngine de; de.prepare (sr); de.update (pr.tracks[0]);
            de.trigger (9, 120);
            std::vector<float> L ((size_t) (sr * 0.6), 0.0f), R (L.size(), 0.0f);
            de.render (L.data(), R.data(), 0, (int) L.size());
            double e = 0.0, tail = 0.0;
            for (size_t i = 0; i < L.size(); ++i) { e += L[i] * L[i]; if (i > (size_t) (sr * 0.08)) tail += L[i] * L[i]; }
            tailOut = tail;
            return std::sqrt (e / (double) L.size());
        };
        double t0, t1, t2, t3, t4, t5;
        const double base  = hit ([] (DrumInst&) {}, t0);
        const double shortD = hit ([] (DrumInst& in) { in.p.set (drumDefs, DrumP::AenvD, 250); in.p.set (drumDefs, DrumP::AenvR, 60); }, t1);
        const double drv   = hit ([] (DrumInst& in) { in.p.set (drumDefs, DrumP::Drive, 127); }, t2);
        const double dark  = hit ([] (DrumInst& in) { in.p.set (drumDefs, DrumP::Tone, -64); }, t3);
        const double fenv  = hit ([] (DrumInst& in) { in.p.set (drumDefs, DrumP::FenvDepth, 50); }, t4);
        const double susLo = hit ([] (DrumInst& in) { in.p.set (drumDefs, DrumP::AenvD, 500); in.p.set (drumDefs, DrumP::AenvS, 0); }, t5);
        std::printf ("batterie : base=%.4f decay court (queue %.4f/%.4f) drive=%.4f tone-=%.4f envAmount=%.4f sustain0 (queue %.4f)\n",
                     base, t1, t0, drv, dark, fenv, t5);
        const bool okb = t1 < t0 * 0.7 && drv > base * 1.15 && dark < base * 0.95 && std::abs (fenv - base) > base * 0.05 && t5 < t0 * 0.95;
        if (! okb) { ++presetFail; std::printf ("  BATTERIE v0.11 <-- A VERIFIER\n"); }
    }

    // ---------------------------------------------------------- SAMPLER : KEY (hauteur) et SLICE (16 tranches)
    {
        auto prPtr = std::make_unique<Project>(); auto& pr = *prPtr;
        auto sine = std::make_unique<SampleData>();
        sine->sampleRate = sr;
        sine->buffer.setSize (1, (int) sr);
        for (int i = 0; i < (int) sr; ++i) sine->buffer.setSample (0, i, 0.8f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 440.0 * i / sr));
        auto& tr = pr.tracks[3];
        tr.type.store (Choices::TrackSampler);
        tr.smpSample.store (sine.get());

        auto freqOf = [&] (int note)
        {
            SamplerEngine se; se.prepare (sr); se.update (tr);
            se.noteOn (note, 100);
            std::vector<float> L ((size_t) (sr * 0.25), 0.0f), R (L.size(), 0.0f);
            se.render (L.data(), R.data(), 0, (int) L.size());
            int zc = 0;
            for (size_t i = 1; i < L.size(); ++i) if (L[i - 1] <= 0.0f && L[i] > 0.0f) ++zc;
            return zc / 0.25;
        };
        const double f60 = freqOf (60), f72 = freqOf (72);

        tr.smp.set (samplerDefs, SamplerP::Mode, Choices::SmpSlice);
        auto sliceLen = [&] (int note)
        {
            SamplerEngine se; se.prepare (sr); se.update (tr);
            se.noteOn (note, 100);
            std::vector<float> L ((size_t) sr, 0.0f), R (L.size(), 0.0f);
            se.render (L.data(), R.data(), 0, (int) L.size());
            int last = 0;
            for (int i = 0; i < (int) L.size(); ++i) if (std::abs (L[(size_t) i]) > 1.0e-4f) last = i;
            return last / sr;
        };
        const double s0 = sliceLen (36), s15 = sliceLen (51), s16 = sliceLen (52);

        // par le sequenceur : la piste 4 en SAMPLER joue son clip
        tr.smp.set (samplerDefs, SamplerP::Mode, Choices::SmpKey);
        for (int t = 0; t < 3; ++t) pr.tracks[(size_t) t].running.store (false);
        for (int st = 0; st < 16; st += 4) setStep (tr.clips[0], st, 60 + st, 100, 2);
        MachineEngine en (pr);
        en.prepare (sr, block);
        UiEvent e; e.kind = UiEvent::Play; en.push (e);
        juce::AudioBuffer<float> b (2, block); juce::MidiBuffer m;
        double pk = 0.0;
        for (int k = 0; k < 200; ++k) { b.clear(); en.process (b, m, host); pk = std::max (pk, (double) b.getMagnitude (0, block)); }

        // sauvegarde : le reglage et le type reviennent
        tr.smp.set (samplerDefs, SamplerP::Gain, 77);
        auto p2Ptr = std::make_unique<Project>(); auto& p2 = *p2Ptr; p2.fromValueTree (pr.toValueTree());
        const bool saved = p2.tracks[3].type.load() == Choices::TrackSampler && p2.tracks[3].smp.get (SamplerP::Gain) == 77;

        std::printf ("sampler : KEY C4=%.0f Hz (440) C5=%.0f Hz (880) ; SLICE 1=%.3f s 16=%.3f s hors=%.3f s ; sequenceur crete=%.3f ; sauvegarde %s\n",
                     f60, f72, s0, s15, s16, pk, saved ? "ok" : "ECHEC");
        const bool oks = std::abs (f60 - 440) < 12 && std::abs (f72 - 880) < 20 && s0 > 0.04 && s0 < 0.08 && s15 > 0.04 && s16 == 0.0
                      && pk > 0.05 && pk < 1.0 && saved;
        if (! oks) { ++presetFail; std::printf ("  SAMPLER <-- A VERIFIER\n"); }
    }

    // ---------------------------------------------------------- v0.14 : conditions, FILL, LOCKS
    {
        auto prp = std::make_unique<Project>(); auto& pr = *prp;
        for (int t = 1; t < kNumTracks; ++t) pr.tracks[(size_t) t].running.store (false);
        auto& c = pr.tracks[0].clips[0];
        c.settings.set (clipDefs, ClipP::StepLen, 16);
        c.drum[0][8].vel.store (120);  c.drum[0][8].cond.store (5);    // 1:2 -> boucles 0, 2
        c.drum[4][8].vel.store (120);                                  // toujours
        c.drum[8][8].vel.store (120);  c.drum[8][8].cond.store (1);    // FILL seulement
        c.drum[12][8].vel.store (120);                                 // LOCK : gain 0 sur ce pas
        auto& lane = c.motion[0];
        lane.clear(); lane.param.store (DrumP::Level); lane.inst.store (8); lane.lock.store (true); lane.kind.store (Motion::DrumInst);
        lane.v[12].store (0);
        pr.tracks[0].insts[8].p.set (drumDefs, DrumP::AenvD, 180);   // coup court : pas de queue d'un pas sur l'autre
        pr.tracks[0].insts[8].p.set (drumDefs, DrumP::AenvR, 20);
        const int levelBefore = pr.tracks[0].insts[8].p.get (DrumP::Level);

        MachineEngine en (pr);
        en.prepare (sr, block);
        UiEvent e; e.kind = UiEvent::Play; en.push (e);
        const double bpm = pr.global.get (GlobalP::Bpm);
        const double stepSec = 60.0 / bpm / 4.0;
        const int total = (int) (4 * 16 * stepSec * sr) + block;
        std::vector<float> outL ((size_t) total + block, 0.0f);
        juce::AudioBuffer<float> b (2, block); juce::MidiBuffer m;
        int pos = 0;
        bool levelDuring = false;
        while (pos < total)
        {
            b.clear();
            en.process (b, m, host);
            for (int i = 0; i < block; ++i) outL[(size_t) (pos + i)] = b.getSample (0, i);
            pos += block;
            if (pr.tracks[0].insts[8].p.get (DrumP::Level) == 0) levelDuring = true;
        }
        auto peakAt = [&] (int loop, int step)
        {
            const int s0 = (int) ((loop * 16 + step) * stepSec * sr);
            float pk = 0.0f;
            for (int i = s0; i < s0 + (int) (stepSec * sr * 0.8) && i < (int) outL.size(); ++i) pk = std::max (pk, std::abs (outL[(size_t) i]));
            return pk;
        };
        const float a0 = peakAt (0, 0), a1 = peakAt (1, 0), a2 = peakAt (2, 0), a3 = peakAt (3, 0);
        const float always = peakAt (1, 4), fillStep = peakAt (1, 8), locked = peakAt (1, 12);
        UiEvent st; st.kind = UiEvent::Stop; en.push (st);
        b.clear(); en.process (b, m, host);
        const int levelAfter = pr.tracks[0].insts[8].p.get (DrumP::Level);
        std::printf ("conditions : 1:2 -> %.2f %.2f %.2f %.2f ; toujours %.2f ; FILL (non tenu) %.3f ; LOCK gain 0 %.3f ; gain %d -> %d apres arret\n",
                     a0, a1, a2, a3, always, fillStep, locked, levelBefore, levelAfter);
        const bool okc = a0 > 0.05f && a1 < a0 * 0.1f && a2 > 0.05f && a3 < a0 * 0.1f && always > 0.05f && fillStep < always * 0.1f
                      && locked < always * 0.1f && levelDuring && levelAfter == levelBefore;
        if (! okc) { ++presetFail; std::printf ("  CONDITIONS / LOCKS <-- A VERIFIER\n"); }

        // sauvegarde des nouveaux reglages de pas
        auto p2 = std::make_unique<Project>();
        p2->fromValueTree (pr.toValueTree());
        const auto& c2 = p2->tracks[0].clips[0];
        const bool saved = c2.drum[0][8].cond.load() == 5 && c2.motion[0].lock.load() && c2.motion[0].v[12].load() == 0;
        std::printf ("sauvegarde conditions / locks : %s\n", saved ? "ok" : "ECHEC");
        if (! saved) ++presetFail;
    }

    // ---------------------------------------------------------- charge processeur : 6 pistes, 8 notes tenues chacune
    {
        auto prPtr = std::make_unique<Project>(); auto& pr = *prPtr;
        MachineEngine en (pr);
        en.prepare (sr, block);
        const char* heavy[] = { "BLACK HOLE", "GONG", "DRONE STRING", "FM DRONE", "BLACK HOLE", "GONG" };
        static_assert (kNumTracks <= 6, "ajouter des sons lourds");
        for (int t = 0; t < kNumTracks; ++t)
        {
            pr.tracks[(size_t) t].type.store (Choices::TrackTone);
            pr.tracks[(size_t) t].running.store (false);
            applyTonePreset (pr.tracks[(size_t) t].tone, findTonePreset (heavy[t]));
            for (int k = 0; k < 8; ++k) { UiEvent e; e.kind = UiEvent::NoteOn; e.track = (int8_t) t; e.a = (int16_t) (48 + k * 3); e.b = 100; en.push (e); }
        }
        juce::AudioBuffer<float> b (2, block); juce::MidiBuffer m;
        const int blocks = (int) (10.0 * sr / block);
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        for (int k = 0; k < blocks; ++k) { b.clear(); en.process (b, m, host); }
        const double ms = juce::Time::getMillisecondCounterHiRes() - t0;
        std::printf ("charge processeur : 10 s d'audio (6 pistes x 8 notes, sons lourds) calculees en %.0f ms (%.0f %% du temps reel)\n",
                     ms, ms / 100.0);
    }

    std::printf ("sons a verifier : %d\n", presetFail);

    const bool pass = presetFail == 0 && bad == 0 && peak > 0.05 && peak <= 1.0 && rms > 0.01 && ok
                   && project->tracks[2].currentClip.load() == 1;
    std::printf ("%s\n", pass ? "TEST OK" : "TEST ECHEC");
    return pass ? 0 : 1;
}
