#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

#include "HistoryTile.h"

//==============================================================================
// Panneau : [ History 7 | Saved 3 | Shared 2 ]   <- onglets (le fond glisse vers l'actif)
//           [ recherche ........ ] [🗑 / + / rien]
//           [ liste défilable       ]   <- hauteur adaptée au contenu (minListH..listH)
class HistoryPanel : public juce::Component,
                     public juce::TooltipClient,
                     private juce::Timer
{
public:
    static constexpr int panelW = 290;
    static constexpr int tabsH = 34;
    static constexpr int topH = tabsH + 40, bottomH = 0;
    static constexpr int listH = 310;      // hauteur MAX de la liste
    static constexpr int minListH = 60;    // hauteur MIN
    static constexpr int pad = 10, gap = 6;
    static constexpr int clearSize = 26;   // bouton poubelle

    std::function<void (int)> onSelect, onDelete;
    std::function<void()> onClear, onClosed;
    /** "+" puis ✓ (ou Entrée) dans l'onglet Enregistrés : enregistre le son actuel sous ce nom. */
    std::function<void (const juce::String&)> onSaveCurrent;

    /** Nom proposé quand on enregistre (celui du preset dans le plugin, modifiable). */
    void setDefaultSaveName (const juce::String& name) { defaultSaveName = name; }
    static constexpr int numTabs = 3;            // 0 : History, 1 : Saved, 2 : Shared
    std::function<void (int)> onTabChanged;

    /** Nombres affichés dans les onglets ; offline : l'historique affiche "!". */
    void setCounts (int historyCount, int savedCount, int sharedCount, bool historyOffline)
    {
        counts[0] = historyCount;
        counts[1] = savedCount;
        counts[2] = sharedCount;
        offline = historyOffline;
        repaint();
    }

    HistoryPanel();
    ~HistoryPanel() override;

    void setItems (const HistoryItems& newItems);

    /** Onglet actif. Enregistrés : "+" (enregistrer le son actuel) à la place de la
        poubelle ; Partagés : ni l'un ni l'autre, la recherche prend toute la largeur. */
    void setMode (int newMode, bool animate = false)
    {
        newMode = juce::jlimit (0, numTabs - 1, newMode);
        const bool changed = mode != newMode;

        if (changed)
            cancelNaming (false);   // on quitte l'onglet Enregistrés : le nom en cours est abandonné

        mode = newMode;
        savedMode = mode == 1;

        if (! animate)
            tabPos = (float) mode;
        else if (changed)
            startTimerHz (60);

        if (changed)
            resized();

        viewport.setViewPosition (0, 0);
        repaint();
    }

    juce::String getTooltip() override
    {
        if (! clearHover || ! hasAction())
            return {};

        if (savedMode)
            return naming ? "Save with this name (Enter)" : "Save the current sound";

        return "Clear history";
    }

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;
    void mouseUp   (const juce::MouseEvent& e) override;

private:
    void timerCallback() override;

    // "+" : la recherche glisse et laisse place au nom du preset (prérempli, modifiable)
    void startNaming();
    void confirmNaming();
    void cancelNaming (bool animate = true);
    void layoutEditors();
    juce::Rectangle<int> tabsBox() const;
    juce::Rectangle<int> tabBounds (int tab) const;
    int tabAt (juce::Point<int> p) const;   // -1 : aucun, sinon l'index de l'onglet
    bool hasAction() const { return mode != 2; }   // poubelle / "+" (pas en Partagés)
    void paintTabs (juce::Graphics&);

    juce::Rectangle<int> searchBox() const;
    juce::Rectangle<int> clearZone() const;

    bool matches (int i, const juce::String& q) const;
    void rebuild();
    void layoutTiles();

    HistoryItems items;
    bool clearHover = false;
    int  mode = 0;
    bool savedMode = false;
    bool offline = false;
    int  counts[numTabs] = { 0, 0, 0 };
    int  tabHover = -1;
    float tabPos = 0.0f;   // position du fond lumineux (0..2), glisse vers l'onglet actif
    int  curListH = minListH;

    juce::TextEditor search;
    juce::TextEditor nameEditor;   // remplace la recherche le temps de nommer un preset
    juce::String defaultSaveName;
    bool  naming = false;
    float nameAnim = 0.0f;         // 0 = recherche, 1 = nom (glissement + fondu)
    juce::Viewport viewport;
    juce::Component content;
    juce::OwnedArray<HistoryTile> tiles;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HistoryPanel)
};