#pragma once

#include <functional>
#include <vector>
#include <juce_gui_basics/juce_gui_basics.h>
#include "Core/Project.h"

// Menus affiches a l'ecran, comme sur le MC-101 : un titre, des onglets,
// une liste de parametres. Le bouton VALUE change la valeur selectionnee,
// un clic sur VALUE (ENTER) lance une action.

namespace mcr7::ui
{
    struct MenuItem
    {
        juce::String label;
        std::function<juce::String()> value;        // texte de la valeur (vide pour une action)
        std::function<void (int delta)> change;     // VALUE
        std::function<void()> action;               // ENTER
        int coarseStep = 1;                         // pas quand on tourne vite
    };

    struct MenuTab
    {
        juce::String name;
        std::vector<MenuItem> items;
    };

    struct Menu
    {
        juce::String title;
        std::vector<MenuTab> tabs;
        int tab = 0, row = 0;

        MenuTab& current() { return tabs[(size_t) juce::jlimit (0, (int) tabs.size() - 1, tab)]; }
        MenuItem* selected()
        {
            auto& t = current();
            if (t.items.empty()) return nullptr;
            return &t.items[(size_t) juce::jlimit (0, (int) t.items.size() - 1, row)];
        }
        void moveRow (int d)
        {
            const int n = (int) current().items.size();
            if (n > 0) row = juce::jlimit (0, n - 1, row + d);
        }
        void setTab (int t)
        {
            tab = juce::jlimit (0, (int) tabs.size() - 1, t);
            row = 0;
        }
    };

    // Fabrique un element relie a un parametre d'un bloc
    template <int N>
    MenuItem paramItem (ParamBlock<N>& block, const ParamDef* defs, int index, juce::String label = {})
    {
        MenuItem m;
        const auto& d = defs[index];
        m.label = label.isNotEmpty() ? label : juce::String (d.name);
        m.value = [&block, defs, index] { return formatParam (defs[index], block.get (index)); };
        m.change = [&block, defs, index] (int delta) { block.set (defs, index, block.get (index) + delta); };
        m.coarseStep = (d.max - d.min) > 300 ? 16 : ((d.max - d.min) > 60 ? 4 : 1);
        return m;
    }

    // Construit une page a partir de tous les parametres d'un meme onglet
    template <int N>
    MenuTab pageFromDefs (const juce::String& page, ParamBlock<N>& block, const ParamDef* defs, const juce::String& tabName = {})
    {
        MenuTab tab;
        tab.name = tabName.isNotEmpty() ? tabName : page;
        for (int i = 0; i < N; ++i)
            if (page == defs[i].page)
                tab.items.push_back (paramItem (block, defs, i));
        return tab;
    }

    inline MenuItem actionItem (const juce::String& label, std::function<void()> fn)
    {
        MenuItem m;
        m.label = label;
        m.action = std::move (fn);
        return m;
    }

    inline MenuItem infoItem (const juce::String& label, std::function<juce::String()> value)
    {
        MenuItem m;
        m.label = label;
        m.value = std::move (value);
        return m;
    }
}
