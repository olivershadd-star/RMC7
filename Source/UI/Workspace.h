#pragma once

#include "PluginEditor.h"

// Elements de l'atelier du RMC7 (v0.14) : grille du sequenceur, bandes de pistes,
// clips, scenes, liste des LOCKS du pas, tempo.

namespace mcr7::ui
{
    class MCR7Editor;

    // ------------------------------------------------------------------ grille du sequenceur
    // DRUM : une ligne par pad ; TONE / SAMPLER : piano roll
    class SeqGrid : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit SeqGrid (MCR7Editor& e) : ed (e) {}
        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

        static constexpr int kRows = 16;

    private:
        MCR7Editor& ed;
        juce::Rectangle<int> head, grid, vel, foot;
        static constexpr int kLabelW = 132, kRightW = 60;
        float colW() const { return (float) grid.getWidth() / 16.0f; }
        float rowH() const { return (float) grid.getHeight() / (float) kRows; }
        int colAt (int x) const;      // -1 hors grille
        int rowAt (int y) const;
        int stepOfCol (int col) const;
        int pitchOfRow (int row) const;
        bool findNote (int pitch, int step, int& startStep, int& slot) const;

        enum class Drag { None, Paint, Erase, Resize, Vel };
        Drag drag = Drag::None;
        int resizeStep = -1, resizeSlot = -1;
        int auditionInst = -1;
        std::vector<std::pair<int, juce::Rectangle<int>>> footBtns, rowBtns, labelAreas;
        void footAction (int code, bool right);
        void setVelAt (juce::Point<int>);
        void paintAt (juce::Point<int>);
    };

    // ------------------------------------------------------------------ une piste (colonne de gauche)
    class TrackStrip : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        TrackStrip (MCR7Editor& e, int track) : ed (e), t (track) {}
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
    private:
        MCR7Editor& ed;
        int t;
        juce::Rectangle<int> sBox, mBox;
    };

    // ------------------------------------------------------------------ les 16 clips de la piste choisie
    class ClipGrid : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit ClipGrid (MCR7Editor& e) : ed (e) {}
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
    private:
        MCR7Editor& ed;
        juce::Rectangle<int> cell (int i) const;
        void menu (int clip);
    };

    // ------------------------------------------------------------------ LOCKS du pas choisi
    class LockList : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit LockList (MCR7Editor& e) : ed (e) {}
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
    private:
        MCR7Editor& ed;
        std::vector<std::pair<int, juce::Rectangle<int>>> removeAreas;   // indice de la ligne de MOTION
    };

    // ------------------------------------------------------------------ les 16 scenes
    class SceneGrid : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit SceneGrid (MCR7Editor& e) : ed (e) {}
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
    private:
        MCR7Editor& ed;
        juce::Rectangle<int> cell (int i) const;
        void menu (int scene);
    };

    // ------------------------------------------------------------------ tempo (glisser, molette, double-clic)
    class BpmBox : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit BpmBox (MCR7Editor& e) : ed (e) {}
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    private:
        MCR7Editor& ed;
        int startBpm = 120;
        float wheelAcc = 0.0f;
        void setBpm (int v);
    };
}
