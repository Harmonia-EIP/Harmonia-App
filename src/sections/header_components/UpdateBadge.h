#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

#include "../../themes/HarmoniaPalette.h"

//==============================================================================
// Pastille « Update x.y.z » du header, visible seulement quand une mise à jour existe.
// Pulse doucement quelques secondes à l'apparition, puis reste fixe. Rouge si obligatoire.
class UpdateBadge : public juce::Component,
                    public juce::SettableTooltipClient,
                    private juce::Timer
{
public:
    UpdateBadge()
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setVisible (false);
    }

    void show (const juce::String& version, const juce::String& current, bool isMandatory)
    {
        mandatory = isMandatory;
        text = mandatory ? juce::String ("Update required") : "Update " + version;
        setTooltip (mandatory ? "This version (" + current + ") is no longer supported: install " + version
                              : "Harmonia " + version + " is available (you have " + current + "). Click to install.");
        pulseTime = 0.0f;
        setVisible (true);
        startTimerHz (30);
        repaint();
    }

    void hide()
    {
        stopTimer();
        setVisible (false);
    }

    int getIdealWidth() const { return juce::GlyphArrangement::getStringWidthInt (font(), text) + 32; }

    std::function<void()> onClick;

    void paint (juce::Graphics& g) override
    {
        const auto b   = getLocalBounds().toFloat().reduced (0.5f);
        const auto col = mandatory ? juce::Colour (0xffe5534b) : HarmoniaPalette::accent;
        const float r  = b.getHeight() * 0.5f;

        // pulsation : 3 respirations à l'apparition
        const float pulse = pulseTime < pulseDuration
                                ? 0.5f - 0.5f * std::cos (pulseTime * juce::MathConstants<float>::twoPi * 3.0f / pulseDuration)
                                : 0.0f;

        g.setColour (col.withAlpha (0.13f + 0.10f * pulse + (hover ? 0.08f : 0.0f)));
        g.fillRoundedRectangle (b, r);
        g.setColour (col.withAlpha (hover ? 0.95f : 0.6f + 0.3f * pulse));
        g.drawRoundedRectangle (b, r, 1.0f);

        // flèche vers le bas dans un trait (télécharger)
        const auto ic = juce::Rectangle<float> (10.0f, 11.0f).withCentre ({ b.getX() + 13.0f, b.getCentreY() });
        juce::Path arrow;
        arrow.startNewSubPath (ic.getCentreX(), ic.getY());
        arrow.lineTo (ic.getCentreX(), ic.getBottom() - 3.0f);
        arrow.startNewSubPath (ic.getX() + 1.5f, ic.getBottom() - 6.5f);
        arrow.lineTo (ic.getCentreX(), ic.getBottom() - 3.0f);
        arrow.lineTo (ic.getRight() - 1.5f, ic.getBottom() - 6.5f);
        arrow.startNewSubPath (ic.getX(), ic.getBottom());
        arrow.lineTo (ic.getRight(), ic.getBottom());

        g.setColour (col.brighter (hover ? 0.4f : 0.15f));
        g.strokePath (arrow, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        g.setFont (font());
        g.setColour (HarmoniaPalette::textPrimary.withAlpha (hover ? 1.0f : 0.88f));
        g.drawText (text, b.withTrimmedLeft (22.0f).withTrimmedRight (8.0f), juce::Justification::centredLeft, false);
    }

    void mouseEnter (const juce::MouseEvent&) override { hover = true;  repaint(); }
    void mouseExit  (const juce::MouseEvent&) override { hover = false; repaint(); }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (getLocalBounds().contains (e.getPosition()) && onClick)
            onClick();
    }

private:
    static juce::Font font() { return juce::Font (juce::FontOptions (11.5f).withStyle ("Bold")); }

    void timerCallback() override
    {
        pulseTime += 1.0f / 30.0f;

        if (pulseTime >= pulseDuration)
            stopTimer();

        repaint();
    }

    static constexpr float pulseDuration = 4.5f;

    juce::String text;
    bool mandatory = false;
    bool hover = false;
    float pulseTime = 0.0f;
};
