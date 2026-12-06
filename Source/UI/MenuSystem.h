#pragma once

#include <functional>
#include <vector>
#include <juce_gui_basics/juce_gui_basics.h>
#include "Core/Project.h"

// Menus a la maniere du MC-101 :
//   un menu = des sections (COMMON, OSC, FILTER...) ; chaque section est decoupee
//   en pages de 4 reglages, pilotes par les boutons C1-C4.
//   MEASURE < > : page precedente / suivante ; SHIFT + < > : section precedente / suivante.
//   VALUE : regle le reglage selectionne ; clic sur VALUE (ENTER) : lance une action.

namespace mcr7::ui
{
    struct MenuItem
    {
        juce::String label;
        std::function<juce::String()> value;        // texte de la valeur (vide pour une action)
        std::function<void (int delta)> change;     // VALUE (relatif)
        std::function<void()> action;               // ENTER
        std::function<int()> get;                   // valeur brute (pour C1-C4)
        std::function<void (int)> set;
        int min = 0, max = 0;
        int coarseStep = 1;                         // pas quand on tourne vite

        bool isEditable() const { return (bool) change; }
    };

    struct MenuTab
    {
        juce::String name;
        std::vector<MenuItem> items;
    };

    struct Menu
    {
        static constexpr int kPerPage = 4;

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

        int numPages() const
        {
            const auto& t = tabs[(size_t) juce::jlimit (0, (int) tabs.size() - 1, tab)];
            return juce::jmax (1, ((int) t.items.size() + kPerPage - 1) / kPerPage);
        }
        int page() const { return row / kPerPage; }
        int pageFirst() const { return page() * kPerPage; }

        // reglage n (0..3) de la page en cours, ou nullptr
        MenuItem* onPage (int n)
        {
            auto& t = current();
            const int i = pageFirst() + n;
            return juce::isPositiveAndBelow (i, (int) t.items.size()) ? &t.items[(size_t) i] : nullptr;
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

        // page suivante / precedente, en passant d'une section a l'autre
        void nextPage (int d)
        {
            const int p = page() + d;
            if (p >= 0 && p < numPages()) { row = p * kPerPage; return; }
            if (d > 0 && tab < (int) tabs.size() - 1) { setTab (tab + 1); return; }
            if (d < 0 && tab > 0) { setTab (tab - 1); row = (numPages() - 1) * kPerPage; }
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
        m.get = [&block, index] { return block.get (index); };
        m.set = [&block, defs, index] (int v) { block.set (defs, index, v); };
        m.min = d.min; m.max = d.max;
        m.coarseStep = (d.max - d.min) > 300 ? 16 : ((d.max - d.min) > 60 ? 4 : 1);
        return m;
    }

    // Element dont la cible change (partial, instrument ou couche choisis) : on passe des accesseurs
    inline MenuItem dynItem (const ParamDef& d, std::function<int()> get, std::function<void (int)> set, juce::String label = {})
    {
        MenuItem m;
        m.label = label.isNotEmpty() ? label : juce::String (d.name);
        const ParamDef* dp = &d;
        m.value = [dp, get] { return formatParam (*dp, get()); };
        m.change = [get, set] (int delta) { set (get() + delta); };
        m.get = get;
        m.set = set;
        m.min = d.min; m.max = d.max;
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

    // Selecteur (partial, instrument, couche...) : relatif, avec plage
    inline MenuItem pickerItem (const juce::String& label, int mn, int mx,
                                std::function<int()> get, std::function<void (int)> set,
                                std::function<juce::String (int)> fmt)
    {
        MenuItem m;
        m.label = label;
        m.value = [get, fmt] { return fmt (get()); };
        m.change = [get, set, mn, mx] (int d) { set (juce::jlimit (mn, mx, get() + d)); };
        m.get = get;
        m.set = [set, mn, mx] (int v) { set (juce::jlimit (mn, mx, v)); };
        m.min = mn; m.max = mx;
        return m;
    }
}
