#pragma once

#include <functional>
#include <juce_gui_basics/juce_gui_basics.h>
#include "LookAndFeel.h"
#include "Core/Control.h"

// Elements de facade du RMC7 (v0.14.1) : boutons, potards (souris et controleur), blocs.

namespace mcr7::ui
{
    class MCR7Editor;

    void drawBox (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill, juce::Colour edge, float radius = 3.0f);
    void drawSmallButton (juce::Graphics& g, juce::Rectangle<int> b, const juce::String& text, bool on, bool enabled = true, float font = 12.0f);

    // ------------------------------------------------------------------ bouton
    class PanelButton : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit PanelButton (juce::String text = {}) : label (std::move (text)) {}

        bool lit = false, blink = false;
        juce::Colour ledColour { Colours::accent };
        juce::String label;
        juce::String symbol;                 // dessin a la place du texte : play, stop, rec, left, right
        juce::String actionId;               // "act.xxx" : assignable au controleur par clic droit
        float fontSize = 12.5f;
        std::function<void()> onClick, onRight, onRelease;
        bool mapped = false, learning = false;

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void setState (bool on, bool blinking = false) { if (lit != on || blink != blinking || blinking) { lit = on; blink = blinking; repaint(); } }
        void setText (const juce::String& s) { if (label != s) { label = s; repaint(); } }
        static bool blinkPhase;
    private:
        bool down = false;
    };

    // ------------------------------------------------------------------ potard / choix / interrupteur / fader
    struct DialInfo
    {
        bool valid = false;
        int min = 0, max = 127, def = 0, value = 0;
        juce::String label, text;
        const char* const* choices = nullptr;
        bool locked = false, motion = false, mapped = false, learning = false;
        int k = -1;              // numero du potard K qui pilote ce reglage
        float ghost = -1.0f;     // position du potard physique qui attend la reprise
        bool operator== (const DialInfo& o) const
        {
            return valid == o.valid && min == o.min && max == o.max && value == o.value && label == o.label && text == o.text
                && choices == o.choices && locked == o.locked && motion == o.motion && mapped == o.mapped && learning == o.learning
                && k == o.k && ghost == o.ghost;
        }
    };

    class Dial : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        enum class Look { Knob, Big, Fader };
        Look look = Look::Knob;
        juce::Colour accent { Colours::accent };
        std::function<void()> onTouch;       // clic : le bloc devient celui des 8 potards

        virtual DialInfo fetch() = 0;
        virtual void apply (int v) = 0;
        virtual void begin() {}              // debut d'un geste (annuler)
        virtual void menu() {}               // clic droit

        void refresh();
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    protected:
        DialInfo info;
    private:
        void paintKnob (juce::Graphics&, juce::Rectangle<float> area);
        void paintChoice (juce::Graphics&, juce::Rectangle<float> area);
        void chooseMenu();
        bool toggle() const { return info.choices != nullptr && info.max - info.min == 1; }
        double dragValue = 0.0;
        int lastY = 0, dragPx = 0;
        bool dragging = false;
        float wheelAcc = 0.0f;
        juce::uint32 lastWheel = 0;
    };

    // un reglage de la machine (ou le potard K1-K8 si kIndex >= 0)
    class ParamDial : public Dial
    {
    public:
        ParamDial (MCR7Editor& e, KSlot s) : ed (e), slot (std::move (s)) {}
        ParamDial (MCR7Editor& e, int k) : ed (e), kIndex (k) { look = Look::Big; }
        DialInfo fetch() override;
        void apply (int v) override;
        void begin() override;
        void menu() override;
    private:
        MCR7Editor& ed;
        KSlot slot;
        int kIndex = -1;
        ParamRef ref() const;
        juce::String target() const;
        int mapGen = -1;
        ParamRef mapRef;
        bool mappedCache = false;
        juce::String targetCache;
    };

    // un reglage du pas choisi (velocite, probabilite, condition...)
    class StepDial : public Dial
    {
    public:
        StepDial (MCR7Editor& e, int i) : ed (e), index (i) { accent = Colours::gold; }
        DialInfo fetch() override;
        void apply (int v) override;
        void begin() override;
    private:
        MCR7Editor& ed;
        int index;
    };

    // ------------------------------------------------------------------ page faite de blocs
    class BlockPage : public juce::Component
    {
    public:
        explicit BlockPage (MCR7Editor& e) : ed (e) {}
        void refresh();
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void resized() override { signature.clear(); }

    protected:
        struct Block
        {
            juce::String title, pageId;
            juce::Rectangle<int> r;
            juce::StringArray tabs;
            std::function<int()> getTab;
            std::function<void (int)> setTab;
            std::vector<juce::Rectangle<int>> tabRects;
        };
        MCR7Editor& ed;
        std::vector<Block> blocks;
        juce::OwnedArray<Dial> dials;
        juce::OwnedArray<juce::Component> extras;
        juce::String signature;

        virtual juce::String makeSignature() = 0;
        virtual void build() = 0;
        virtual void tick() {}
        static constexpr int kHead = 24;

        // renvoie l'interieur du bloc (sous le titre)
        juce::Rectangle<int> addBlock (const juce::String& title, const juce::String& pageId, juce::Rectangle<int> r);
        void addTabs (juce::StringArray names, std::function<int()> get, std::function<void (int)> set);
        void addDials (juce::Rectangle<int> area, const std::vector<KSlot>& slots, int cols, int rows, juce::Colour c = Colours::accent);
        ParamDial* addDial (juce::Rectangle<int> area, const KSlot& slot, juce::Colour c = Colours::accent);
        PanelButton* addButton (juce::Rectangle<int> area, const juce::String& text, std::function<void()> click, const juce::String& help = {});
        template <typename T> T* addView (T* v, juce::Rectangle<int> area)
        {
            extras.add (v);
            v->setBounds (area);
            addAndMakeVisible (v);
            return v;
        }
    };
}
