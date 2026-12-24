#pragma once

#include <array>
#include "MenuSystem.h"
#include "LookAndFeel.h"
#include "Core/Config.h"

// Deux ecrans :
//   - l'ecran principal, a la place de celui du MC-101 (agrandi), style LCD ;
//   - l'ecran de detail, au-dessus de la facade, qui montre tout ce que l'ecran
//     de la machine ne peut pas afficher (listes completes, 4 pistes, partials).

namespace mcr7::ui
{
    struct HomeInfo
    {
        juce::String project, tempo, position, mode, bank;
        bool playing = false, rec = false;
        struct Track
        {
            juce::String type, clip, sound, category;
            bool selected = false, running = true;
            float meter = 0.0f;
        };
        std::array<Track, kNumTracks> tracks;
        std::array<juce::String, 4> knobNames, knobValues;
        int measure = 0, measures = 1;          // mesure affichee (SEQ)
    };

    struct StepEditInfo
    {
        bool active = false;
        juce::String title;
        std::array<juce::String, 4> names, values;
    };

    // navigateur de sons : banques a gauche, sons de la banque a droite
    struct BrowserInfo
    {
        juce::String title;
        std::vector<juce::String> banks;
        int bank = 0;                      // banque affichee
        int loadedBank = -1, loadedItem = -1;
        std::vector<juce::String> items;   // sons de la banque affichee
        int page = 0;
        juce::String empty;                // texte quand il n'y a rien a choisir
    };

    struct Chip
    {
        juce::String text;
        bool selected = false, on = false;
    };

    class Display : public juce::Component
    {
    public:
        enum class Mode { Main, Detail, Big };
        explicit Display (Mode m) : mode (m) {}

        Menu* menu = nullptr;          // nullptr = ecran d'accueil
        HomeInfo home;
        StepEditInfo stepEdit;
        std::vector<Chip> chips;       // cases cliquables (partials, couches...)
        BrowserInfo browser;
        std::vector<juce::String> nav;  // onglets de navigation (ecran Big)
        int navSel = 0;

        int browserItemsPerPage() const { return itemsPerPage; }
        // v0.14 : la zone sous les onglets peut etre occupee par une vue (SEQUENCE, MIXER)
        bool overlay = false;
        juce::String overlayTitle;          // titre a droite des onglets
        static constexpr int kTabsH = 44;
        juce::Rectangle<int> contentBounds() const { return getLocalBounds().withTrimmedTop (kTabsH).reduced (1); }
        void paintOverChildren (juce::Graphics&) override;
        void showPopup (const juce::String& title, const juce::String& value, int ms = 1100);

        std::function<void (int)> onTabClicked, onRowClicked, onChipClicked;
        std::function<void (int)> onWheel;
        std::function<void (int)> onNavClicked, onTrackClicked, onTrackRightClicked, onBankClicked, onItemClicked;
        std::function<void (int what, int delta)> onBrowseStep;   // what : 0 banque, 1 son, 2 page
        std::function<void (int row, int delta)> onRowValue;      // fleches < > d'un reglage

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    private:
        void paintMainHome (juce::Graphics&, juce::Rectangle<int>);
        void paintMainMenu (juce::Graphics&, juce::Rectangle<int>);
        void paintMainStepEdit (juce::Graphics&, juce::Rectangle<int>);
        void paintDetailHome (juce::Graphics&, juce::Rectangle<int>);
        void paintDetailMenu (juce::Graphics&, juce::Rectangle<int>);
        void paintBig (juce::Graphics&, juce::Rectangle<int>);
        void paintBrowser (juce::Graphics&, juce::Rectangle<int>);
        int itemsPerPage = 1;
        void paintCells (juce::Graphics&, juce::Rectangle<int>, const std::array<juce::String, 4>& names,
                         const std::array<juce::String, 4>& values, int selected);

        Mode mode;
        juce::String popupTitle, popupValue;
        juce::uint32 popupUntil = 0;
        float wheelAccum = 0.0f;

        std::vector<std::pair<int, juce::Rectangle<int>>> tabAreas, rowAreas, chipAreas;
        std::vector<std::pair<int, juce::Rectangle<int>>> navAreas, trackAreas, bankAreas, itemAreas, stepAreas;
        struct Arrow { int row, delta; juce::Rectangle<int> r; };
        std::vector<Arrow> arrowAreas;
        int tabScroll = 0, rowScroll = 0;

        juce::Colour ink() const;
        juce::Colour dim() const;
        juce::Colour bg() const;
        juce::Colour hi() const;     // fond d'un element choisi
        juce::Colour onHi() const;   // texte sur un element choisi
        void paintTabs (juce::Graphics&, juce::Rectangle<int>);
    };
}
