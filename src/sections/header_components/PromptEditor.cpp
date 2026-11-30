#include "PromptEditor.h"

void PromptEditor::setHint (const juce::String& text, juce::Colour colour, bool monospace)
{
    hint = text;
    hintCol = colour;
    mono = monospace;
    repaint();
}

void PromptEditor::paint (juce::Graphics& g)
{
    juce::TextEditor::paint (g);

    if (getTotalNumChars() > 0 || hasKeyboardFocus (false))
        return;

    // même taille visuelle dans les deux modes (voir PromptFont)
    const juce::Font font = mono
        ? PromptFont::make (true)
        : juce::Font (juce::FontOptions (PromptFont::size).withStyle ("Italic")).withExtraKerningFactor (0.02f);

    g.setColour (hintCol);
    g.setFont (font);
    g.drawText (hint, getLocalBounds().withTrimmedLeft (4),
                juce::Justification::centredLeft, true);
}

void PromptEditor::focusGained (FocusChangeType t)
{
    juce::TextEditor::focusGained (t);
    if (onFocusChanged) onFocusChanged();
}

void PromptEditor::mouseDown (const juce::MouseEvent& e)
{
    juce::TextEditor::mouseDown (e);

    // Retour depuis l'hôte (clic dans REAPER puis sur le prompt) : en réactivant la fenêtre,
    // JUCE redonne le focus au dernier composant focalisé (le piano), parfois APRÈS ce clic,
    // et les lettres tapées partaient sur le piano. On prend le focus maintenant, puis une
    // seconde fois après les messages d'activation de la fenêtre.
    grabKeyboardFocus();

    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<PromptEditor> (this)]
    {
        if (safe != nullptr && safe->isShowing() && ! safe->hasKeyboardFocus (true))
            safe->grabKeyboardFocus();
    });
}

void PromptEditor::focusLost (FocusChangeType t)
{
    juce::TextEditor::focusLost (t);
    if (onFocusChanged) onFocusChanged();
}
