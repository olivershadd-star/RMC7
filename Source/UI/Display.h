#pragma once

#include <array>
#include "MenuSystem.h"
#include "LookAndFeel.h"
#include "Core/Config.h"

namespace mcr7::ui
{
    // Ce que l'ecran d'accueil affiche (rempli par l'editeur a chaque rafraichissement)
    struct HomeInfo
    {
        juce::String project, tempo, position, mode, bank;
        bool playing = false, rec = false;
        struct Track
        {
            juce::String type, clip, sound;
            bool selected = false, running = true;
            float meter = 0.0f;
        };
        std::array<Track, kNumTracks> tracks;
        std::array<juce::String, 4> knobNames, knobValues;
    };

    struct StepEditInfo
    {
        bool active = false;
        juce::String title;
        std::array<juce::String, 4> names, values;
    };

    class Display : public juce::Component
    {
    public:
        Menu* menu = nullptr;          // nullptr = ecran d'accueil
        HomeInfo home;
        StepEditInfo stepEdit;

        void showPopup (const juce::String& title, const juce::String& value, int ms = 1100);

        std::function<void (int)> onTabClicked, onRowClicked;
        std::function<void (int)> onWheel;

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    private:
        void paintHome (juce::Graphics&, juce::Rectangle<int>);
        void paintMenu (juce::Graphics&, juce::Rectangle<int>);
        void paintStepEdit (juce::Graphics&, juce::Rectangle<int>);

        juce::String popupTitle, popupValue;
        juce::uint32 popupUntil = 0;
        float wheelAccum = 0.0f;

        // zones cliquables du menu
        std::vector<juce::Rectangle<int>> tabAreas;
        std::vector<std::pair<int, juce::Rectangle<int>>> rowAreas;
        int scroll = 0;
        int tabStart = 0;
        static constexpr int kVisibleRows = 6;
    };
}
