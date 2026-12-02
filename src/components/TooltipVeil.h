#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../tools/Tooltips.h"

/**
 * @class TooltipVeil
 * @brief Calque transparent posé sur un panneau désactivé, qui porte une info-bulle.
 *
 * JUCE n'affiche que l'info-bulle du composant directement sous la souris (un knob),
 * jamais celle de son parent : un panneau grisé ne peut donc pas expliquer pourquoi il
 * l'est. Ce calque, au-dessus, le fait (et bloque les clics, déjà inactifs).
 */
class TooltipVeil : public juce::Component,
                    public juce::TooltipClient
{
public:
    explicit TooltipVeil (juce::String tooltipText, Tooltips::Kind k = Tooltips::Kind::Interface)
        : text (std::move (tooltipText)), kind (k)
    {
        setInterceptsMouseClicks (true, false);
    }

    juce::String getTooltip() override { return Tooltips::filter (kind, text); }

private:
    juce::String text;
    Tooltips::Kind kind;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TooltipVeil)
};
