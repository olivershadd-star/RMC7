#pragma once

#include "Widgets.h"

// Les quatre onglets du grand ecran (SEQUENCE, SON, MIXER, FICHIERS), les dessins qu'on tire
// a la souris (enveloppes, filtre, onde), le panneau CONTROLEUR et la bande de jeu.

namespace mcr7::ui
{
    // ------------------------------------------------------------------ dessins
    class Graph : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Graph (MCR7Editor& e, juce::String page) : ed (e), pageId (std::move (page)) {}
        void refresh();                                  // redessine si une valeur a change
        void mouseDown (const juce::MouseEvent&) override;
    protected:
        MCR7Editor& ed;
        juce::String pageId;
        virtual void watch (std::vector<int>&) {}        // valeurs surveillees
        virtual void grab (juce::Point<float>, bool /*start*/) {}
        void mouseDrag (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) { grab (e.position, false); repaint(); } }
        void background (juce::Graphics&);
    private:
        std::vector<int> seen;
    };

    class EnvGraph : public Graph
    {
    public:
        struct Pt { int time = -1, level = -1; float fixed = 0.0f; };   // indices des reglages ; level -1 = hauteur fixe
        EnvGraph (MCR7Editor& e, juce::String page, ParamRef::Scope s, std::vector<Pt> p, int startLevel, int holdAfter, bool bipolar)
            : Graph (e, std::move (page)), scope (s), pts (std::move (p)), start (startLevel), hold (holdAfter), bip (bipolar) {}
        void paint (juce::Graphics&) override;
    protected:
        void watch (std::vector<int>&) override;
        void grab (juce::Point<float>, bool) override;
    private:
        ParamRef::Scope scope;
        std::vector<Pt> pts;
        int start, hold;
        bool bip;
        int held = -2;
        std::vector<juce::Point<float>> positions();
        float segW() const;
    };

    class FilterGraph : public Graph
    {
    public:
        FilterGraph (MCR7Editor& e, juce::String page, ParamRef::Scope s) : Graph (e, std::move (page)), scope (s) {}
        void paint (juce::Graphics&) override;
    protected:
        void watch (std::vector<int>&) override;
        void grab (juce::Point<float>, bool) override;
    private:
        ParamRef::Scope scope;
        void ids (int& cut, int& res) const;
    };

    class OscView : public Graph
    {
    public:
        explicit OscView (MCR7Editor& e) : Graph (e, "osc") {}
        void paint (juce::Graphics&) override;
    protected:
        void watch (std::vector<int>&) override;
    };

    class LfoView : public Graph
    {
    public:
        explicit LfoView (MCR7Editor& e) : Graph (e, "lfo") {}
        void paint (juce::Graphics&) override;
    protected:
        void watch (std::vector<int>&) override;
        void grab (juce::Point<float>, bool) override;
    };

    // onde d'un sample avec DEBUT et FIN qu'on tire (pad de batterie, sampler, boucle)
    class SampleView : public Graph
    {
    public:
        enum Kind { Layer, Sampler, Loop };
        SampleView (MCR7Editor& e, Kind k) : Graph (e, k == Loop ? "main" : "sample"), kind (k) {}
        void paint (juce::Graphics&) override;
    protected:
        void watch (std::vector<int>&) override;
        void grab (juce::Point<float>, bool) override;
    private:
        Kind kind;
        int held = 0;
        const SampleData* sample() const;
    };

    // ------------------------------------------------------------------ onglet SON
    class SoundPage : public BlockPage
    {
    public:
        using BlockPage::BlockPage;
        int instAt (juce::Point<int> p) const;           // case d'instrument sous la souris (glisser un WAV)
    protected:
        juce::String makeSignature() override;
        void build() override;
        void tick() override;
    private:
        void header (juce::Rectangle<int> r);
        void buildTone (juce::Rectangle<int> r);
        void buildDrum (juce::Rectangle<int> r);
        void buildSampler (juce::Rectangle<int> r);
        void buildLooper (juce::Rectangle<int> r);
        void effectBlock (juce::Rectangle<int> r, int cols, int rows);
        PanelButton* nameButton = nullptr;
        PanelButton* keepButton = nullptr;
    };

    // ------------------------------------------------------------------ onglet SEQUENCE
    class SeqGrid;
    class LockList;
    class SequencePage : public BlockPage
    {
    public:
        explicit SequencePage (MCR7Editor& e);
        ~SequencePage() override;
    protected:
        juce::String makeSignature() override;
        void build() override;
        void tick() override;
    private:
        std::unique_ptr<SeqGrid> grid;
        std::unique_ptr<LockList> locks;
        std::vector<PanelButton*> scopeButtons;
        PanelButton* fillButton = nullptr;
        PanelButton* lockButton = nullptr;
    };

    // ------------------------------------------------------------------ onglet MIXER
    class MixerPage : public BlockPage
    {
    public:
        using BlockPage::BlockPage;
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
    protected:
        juce::String makeSignature() override;
        void build() override;
        void tick() override;
    private:
        juce::Rectangle<int> column (int t) const;
        std::vector<PanelButton*> mutes, solos;
        std::vector<juce::Rectangle<int>> meters;
    };

    // ------------------------------------------------------------------ onglet FICHIERS
    class FilesPage : public BlockPage
    {
    public:
        using BlockPage::BlockPage;
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        static constexpr int kCols = 3, kRows = 17;
        static constexpr int itemsPerPage() { return kCols * kRows; }
    protected:
        juce::String makeSignature() override;
        void build() override;
        void tick() override;
    private:
        juce::Rectangle<int> bankArea() const, listArea() const;
        int bankScroll = 0;
        std::vector<std::pair<int, juce::Rectangle<int>>> bankCells, itemCells, pageCells;
        PanelButton* keep = nullptr;
        juce::String lastPaint;
    };

    // ------------------------------------------------------------------ panneau CONTROLEUR
    class ControlPanel : public BlockPage
    {
    public:
        using BlockPage::BlockPage;
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    protected:
        juce::String makeSignature() override;
        void build() override;
        void tick() override { repaint(); }
    private:
        int scroll = 0;
        std::vector<std::pair<int, juce::Rectangle<int>>> removeAreas, relAreas;
    };

    // ------------------------------------------------------------------ bande de jeu : piano, 16 pads ou SCATTER
    class PlayBand : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit PlayBand (MCR7Editor& e) : ed (e) {}
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        bool scatter = false;
        int padAt (juce::Point<int>) const;
        void release();
    private:
        MCR7Editor& ed;
        static constexpr int kWhite = 21;       // 3 octaves
        int lowNote() const;
        int noteAt (juce::Point<int>) const;
        bool pads() const;                      // 16 pads (batterie, tranches) au lieu du piano
        int held = -1, heldTrack = 0;
        void press (int note, int vel);
    };
}
