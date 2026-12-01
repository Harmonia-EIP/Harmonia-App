#pragma once

#include "HeaderIncludes.h"
#include "HistoryItem.h"

#include <functional>

class HistoryOverlay;

//==============================================================================
// Capsule "cartes empilées + nombre de générations". Un clic ouvre le panneau
// d'historique dans un calque attaché à la fenêtre racine (pas de CallOutBox).
// Figée (setInteractive (false)) : invité, ou historique vide.
class HistoryPicker : public juce::Component,
                      public juce::SettableTooltipClient,
                      private juce::Timer
{
public:
    HistoryPicker();
    ~HistoryPicker() override;

    // Titres nettoyés ici ; date et modèle sont déjà formatés par le header.
    void setItems (const HistoryItems& newItems);

    void setInteractive (bool shouldBeInteractive);

    /** Serveur injoignable : la capsule affiche une icône "hors ligne" à la place du nombre,
        et un clic appelle onUnavailableClick (le header affiche le message). */
    void setUnavailable (bool shouldBeUnavailable);
    bool isUnavailable() const noexcept { return unavailable; }

    std::function<void()> onUnavailableClick;

    std::function<void (int)> onSelect;
    std::function<void (int)> onDelete;
    std::function<void()> onClear;

    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { startTimerHz (60); }
    void mouseExit  (const juce::MouseEvent&) override { startTimerHz (60); }
    void mouseDown  (const juce::MouseEvent&) override
    {
        if (unavailable)
        {
            if (onUnavailableClick)
                onUnavailableClick();
        }
        else if (interactive)
        {
            showMenu();
        }
    }

private:
    void timerCallback() override;
    void showMenu();
    void closeMenu();
    void removeEntry (int index);
    void clearAll();
    juce::String getValueText() const;

    static juce::String clean (const juce::String& s);

    HistoryItems items;

    juce::Component::SafePointer<HistoryOverlay> overlay;

    std::function<void (const HistoryItems&)> pushToPanel;

    bool menuOpen = false;
    bool interactive = true;
    bool unavailable = false;
    float hoverAnim = 0.0f;
    float openAnim  = 0.0f;
};