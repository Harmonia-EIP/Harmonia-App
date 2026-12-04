#pragma once

#include "HeaderIncludes.h"
#include "HistoryItem.h"

#include <functional>

class HistoryOverlay;

//==============================================================================
// Capsule à trois modes :
//   historique des générations   (cartes empilées + nombre)
//   presets enregistrés           (disquette + nombre)
//   presets partagés avec moi     (personne + nombre)
// Un clic ouvre la liste dans un calque attaché à la fenêtre racine. En haut de cette
// liste, trois onglets History / Saved / Shared : changer d'onglet fait passer la capsule
// au mode choisi par un fondu.
// Figé (setInteractive (false)) : invité.
class HistoryPicker : public juce::Component,
                      public juce::SettableTooltipClient,
                      private juce::Timer
{
public:
    enum class ListMode { History, Saved, Shared };

    HistoryPicker();
    ~HistoryPicker() override;

    // Titres nettoyés ici ; date et modèle sont déjà formatés par le header.
    void setItems (const HistoryItems& newItems);
    void setSavedItems (const HistoryItems& newItems);
    void setSharedItems (const HistoryItems& newItems);

    ListMode getListMode() const noexcept { return listMode; }

    /** Change de mode (le cube pivote) ; si la liste est ouverte, elle suit. */
    void setListMode (ListMode m, bool notify = true);

    /** Le mode a changé (onglet du menu) : le header met à jour l'info-bulle. */
    std::function<void (ListMode)> onListModeChanged;

    void setInteractive (bool shouldBeInteractive);

    /** Serveur injoignable : l'historique affiche "!" à la place du nombre. */
    void setUnavailable (bool shouldBeUnavailable);
    bool isUnavailable() const noexcept { return unavailable; }

    std::function<void()> onUnavailableClick;
    std::function<void()> onMenuOpened;   // la liste s'ouvre : le parent resynchronise
    std::function<void()> onMenuClosed;   // la liste se ferme (Échap, clic dehors...) : le parent rend le clavier

    std::function<void (int)> onSelect;
    std::function<void (int)> onDelete;
    std::function<void()> onClear;
    std::function<void (const juce::String&)> onSaveCurrent;   // "+" puis ✓ de l'onglet Enregistrés

    /** Nom proposé quand on enregistre (le nom du preset dans le plugin). */
    void setDefaultSaveName (const juce::String& name);

    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { startTimerHz (60); }
    void mouseExit  (const juce::MouseEvent&) override { startTimerHz (60); }
    void mouseDown  (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    void showMenu();
    void closeMenu();
    void refreshPanel (bool animateTabs);
    void removeEntry (int index);
    void clearAll();

    static juce::String clean (const juce::String& s);

    HistoryItems& listFor (ListMode m)
    {
        return m == ListMode::Saved ? savedItems : m == ListMode::Shared ? sharedItems : items;
    }

    const HistoryItems& listFor (ListMode m) const
    {
        return m == ListMode::Saved ? savedItems : m == ListMode::Shared ? sharedItems : items;
    }

    HistoryItems& current() { return listFor (listMode); }
    const HistoryItems& current() const { return listFor (listMode); }

    /** Contenu d'une face (icône + nombre), dessiné à plat dans face. */
    void paintFaceContent (juce::Graphics&, juce::Rectangle<float> face, ListMode mode, float lit, float alpha) const;

    HistoryItems items, savedItems, sharedItems;
    juce::String defaultSaveName;
    ListMode listMode = ListMode::History;
    ListMode previousMode = ListMode::History;   // pendant le fondu : le mode qui s'efface
    float fadeT = 1.0f;     // 0 -> 1 pendant la bascule, 1 = au repos
    float animClock = 0.0f; // secondes, avance liste ouverte (et au survol de la disquette)

    juce::Component::SafePointer<HistoryOverlay> overlay;

    bool menuOpen = false;
    bool interactive = true;
    bool unavailable = false;
    float hoverAnim = 0.0f;
    float openAnim = 0.0f;
};
