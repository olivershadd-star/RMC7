// Test hors ligne : programme un petit morceau, le joue 8 secondes
// et ecrit le resultat dans un fichier WAV. Verifie aussi qu'il n'y a ni
// silence, ni valeur invalide, ni saturation.

#include <juce_audio_formats/juce_audio_formats.h>
#include "Engine/Sequencer.h"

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
    Project reloaded;
    const bool ok = reloaded.loadFromFile (proj)
                 && reloaded.tracks[0].clips[0].drum[4][1].vel.load() == 110
                 && reloaded.tracks[1].clips[0].tone[3].note[0].load() == 48
                 && reloaded.tracks[0].clips[0].settings.get (ClipP::Shuffle) == 20
                 && reloaded.global.get (GlobalP::Bpm) == 124;
    std::printf ("save/load=%s\n", ok ? "OK" : "ECHEC");

    const bool pass = bad == 0 && peak > 0.05 && peak <= 1.0 && rms > 0.01 && ok
                   && project->tracks[2].currentClip.load() == 1;
    std::printf ("%s\n", pass ? "TEST OK" : "TEST ECHEC");
    return pass ? 0 : 1;
}
