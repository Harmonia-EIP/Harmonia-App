/**
 * @file SectionPanel.h
 * @brief Styled container panel used to group synthesizer controls.
 *
 * SectionPanel provides a reusable visual container
 * with:
 * - Title rendering
 * - Accent color support
 * - Decorative LED indicator
 * - Gradient backgrounds
 * - Content margin helpers
 */
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include "../themes/HarmoniaPalette.h"
#include "LockableControl.h"

/**
 * @class SectionPanel
 * @brief Visual container for synthesizer UI sections.
 *
 * This component is used to visually separate
 * synthesizer modules such as:
 * - Oscillators
 * - Filters
 * - Envelopes
 * - LFOs
 *
 * It provides a hardware-inspired interface style.
 */
class SectionPanel : public juce::Component,
                     public juce::TooltipClient
{
public:
    /** Verrouillage de toute la section (mode Refine) : point en haut à droite du panneau. */
    enum class LockState { None, Some, All };
    SectionPanel (const juce::String& titleText,
                  juce::Colour tintCol = HarmoniaPalette::accent)
        : title (titleText), tint (tintCol)
    {
    }

    void setAccentColour (juce::Colour newColour)
    {
        tint = newColour;
        repaint();
    }

    static constexpr int shadowMargin = 6;

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced ((float) shadowMargin);
        const float corner = 10.0f;

        {
            juce::Path shadowPath;
            shadowPath.addRoundedRectangle (r.translated (0.0f, 1.5f), corner);
            juce::DropShadow ds (juce::Colours::black.withAlpha (0.30f), 5, { 0, 2 });
            ds.drawForPath (g, shadowPath);
        }

        juce::ColourGradient bg (HarmoniaPalette::panelTop, r.getX(), r.getY(),
                                 HarmoniaPalette::panel,    r.getX(), r.getBottom(), false);
        g.setGradientFill (bg);
        g.fillRoundedRectangle (r, corner);

        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawLine (r.getX() + corner, r.getY() + 1.0f,
                    r.getRight() - corner, r.getY() + 1.0f, 1.0f);

        g.setColour (HarmoniaPalette::border);
        g.drawRoundedRectangle (r, corner, 1.0f);

        const auto titleArea = juce::Rectangle<int> (16, 9, getWidth() - 32, 14);

        const float ledR = 3.0f;
        const float ledX = (float) titleArea.getX();
        const float ledY = (float) titleArea.getCentreY();

        g.setColour (tint.withAlpha (0.40f));
        g.fillEllipse (ledX - ledR * 1.6f, ledY - ledR * 1.6f, ledR * 3.2f, ledR * 3.2f);
        g.setColour (tint);
        g.fillEllipse (ledX - ledR, ledY - ledR, ledR * 2.0f, ledR * 2.0f);

        g.setColour (tint);
        g.setFont (juce::Font (juce::FontOptions (10.0f).withStyle ("Bold"))
                       .withExtraKerningFactor (0.20f));
        g.drawText (title.toUpperCase(),
                    titleArea.withTrimmedLeft (12),
                    juce::Justification::centredLeft);

        // trait sous le titre : 3 px plus bas qu'avant, pour respirer sous le titre et le cadenas
        g.setColour (tint.withAlpha (0.30f));
        g.fillRect (juce::Rectangle<float> (16.0f, 27.0f,
                                            (float) getWidth() - 32.0f, 1.0f));

        if (sectionLockVisible)
            paintSectionLock (g);
    }

    /** Cadenas de section (mode Refine), un peu plus grand que ceux des paramètres :
        - rien de gardé  : ouvert, discret ;
        - une partie     : ouvert, corps rempli à moitié ;
        - tout gardé     : fermé, plein (comme le cadenas d'un paramètre verrouillé). */
    void paintSectionLock (juce::Graphics& g) const
    {
        const auto area = getSectionLockBounds().withSizeKeepingCentre (10.0f, 12.0f);

        if (lockState == LockState::All)
        {
            LockableControl::drawPadlock (g, area, true, HarmoniaPalette::textPrimary);
            return;
        }

        const auto colour = lockState == LockState::Some ? HarmoniaPalette::textPrimary
                                                         : HarmoniaPalette::textMuted.withAlpha (0.55f);
        LockableControl::drawPadlock (g, area, false, colour);

        if (lockState == LockState::Some)
        {
            // même géométrie que le corps dessiné par drawPadlock (45 % du haut = anse)
            const float bodyTop = area.getY() + area.getHeight() * 0.45f;
            const juce::Rectangle<float> body (area.getX(), bodyTop, area.getWidth(), area.getBottom() - bodyTop);

            g.setColour (colour);
            g.fillRoundedRectangle (body.withTrimmedTop (body.getHeight() * 0.5f).reduced (0.6f), 1.2f);
        }
    }

    juce::Rectangle<int> getContentBounds() const
    {
        return getLocalBounds()
            .withTrimmedTop (32)
            .withTrimmedLeft (12)
            .withTrimmedRight (12)
            .withTrimmedBottom (12);
    }

    juce::Colour getTint() const noexcept { return tint; }

    //==========================================================================
    // Point de section (mode Refine) : un clic garde / libère tous les paramètres du panneau.
    // Le panneau ne connaît pas ses contrôles : le MainComponent calcule l'état et réagit.

    /** Clic sur le point : le parent verrouille tout (ou libère tout si tout est déjà gardé). */
    std::function<void()> onSectionLockClicked;

    /** Visible en mode Refine seulement, et si la section a des paramètres verrouillables. */
    void setSectionLockVisible (bool visible)
    {
        if (sectionLockVisible == visible)
            return;

        sectionLockVisible = visible;
        if (! visible)
            setMouseCursor (juce::MouseCursor::NormalCursor);
        repaint();
    }

    bool isSectionLockVisible() const noexcept { return sectionLockVisible; }

    void setSectionLockState (LockState s)
    {
        if (lockState == s)
            return;

        lockState = s;
        repaint();
    }

    LockState getSectionLockState() const noexcept { return lockState; }

    /** Zone cliquable du point (un peu plus grande que le point lui-même). */
    juce::Rectangle<float> getSectionLockBounds() const
    {
        return juce::Rectangle<float> (16.0f, 16.0f)
                   .withCentre ({ (float) getWidth() - 22.0f, 16.0f });
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (sectionLockVisible && getSectionLockBounds().contains (e.position) && onSectionLockClicked)
            onSectionLockClicked();
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        setMouseCursor (sectionLockVisible && getSectionLockBounds().contains (e.position)
                            ? juce::MouseCursor::PointingHandCursor
                            : juce::MouseCursor::NormalCursor);
    }

    juce::String getTooltip() override
    {
        if (! sectionLockVisible || ! getSectionLockBounds().contains (getMouseXYRelative().toFloat()))
            return {};

        return lockState == LockState::All ? "Release every parameter of this section"
                                           : "Keep every parameter of this section (Refine)";
    }

private:
    juce::String title;
    juce::Colour tint;

    bool sectionLockVisible = false;
    LockState lockState = LockState::None;
};
