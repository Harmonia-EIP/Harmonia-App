#include <catch2/catch_test_macros.hpp>

#include "themes/PaletteSelector.h"

// Thème : sélecteur de couleur de la palette (pastilles du header).

namespace
{
    void pump (int ms = 30)
    {
        juce::MessageManager::getInstance()->runDispatchLoopUntil (ms);
    }
}

TEST_CASE ("Thème : le champ HEX suit le sélecteur de couleur en direct", "[theme]")
{
    juce::Colour received;
    PaletteSelector::Picker picker (juce::Colour (0xFF00D4FF), [&] (juce::Colour c) { received = c; });

    CHECK (picker.getHexEditor().getText() == "#00D4FF");

    // comme un glissement dans le carré de couleur (notification asynchrone)
    picker.getSelector().setCurrentColour (juce::Colour (0xFF7B8CFF));
    pump();

    CHECK (picker.getHexEditor().getText() == "#7B8CFF");
    CHECK (received == juce::Colour (0xFF7B8CFF));

    // deuxième changement : le champ suit encore
    picker.getSelector().setCurrentColour (juce::Colour (0xFF112233));
    pump();
    CHECK (picker.getHexEditor().getText() == "#112233");
}

TEST_CASE ("Thème : ce que l'utilisateur tape dans le champ HEX n'est pas réécrit", "[theme]")
{
    juce::Colour received;
    PaletteSelector::Picker picker (juce::Colour (0xFF000000), [&] (juce::Colour c) { received = c; });

    // forme courte tapée : appliquée, mais le texte reste "#0af"
    picker.getHexEditor().setText ("#0af", true);
    pump();

    CHECK (received == juce::Colour (0xFF00AAFF));
    CHECK (picker.getHexEditor().getText() == "#0af");

    // texte incomplet : rien n'est appliqué, rien n'est réécrit
    picker.getHexEditor().setText ("#12", true);
    pump();
    CHECK (received == juce::Colour (0xFF00AAFF));
    CHECK (picker.getHexEditor().getText() == "#12");
}
