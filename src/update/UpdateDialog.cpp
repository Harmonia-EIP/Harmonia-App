#include "UpdateDialog.h"

#include "../themes/HarmoniaPalette.h"

namespace
{
    constexpr int maxCardW = 500, pad = 28, iconD = 46, buttonH = 40, notesMaxH = 170;

    // mêmes polices que les toasts et les pages de connexion
    juce::Font titleFont()            { return juce::Font (juce::FontOptions ("Space Grotesk", 21.0f, juce::Font::bold)); }
    juce::Font inter (float h, bool b = false)
    {
        return juce::Font (juce::FontOptions ("Inter", h, b ? juce::Font::bold : juce::Font::plain));
    }

    juce::Colour cardTop()      { return juce::Colour (0xff1b2531); }
    juce::Colour cardBottom()   { return juce::Colour (0xff111a24); }
    juce::Colour errorColour()  { return juce::Colour (0xffff5c6c); }
    juce::Colour textMain()     { return juce::Colour (0xfff2f5f9); }

    bool isSectionTitle (const juce::String& line)
    {
        static const juce::StringArray titles { "added", "changed", "fixed", "removed", "security", "deprecated" };
        return titles.contains (line.trim().trimCharactersAtEnd (":").toLowerCase());
    }
}

//==============================================================================
// Bouton pilule
//==============================================================================

int UpdateDialog::PillButton::getIdealWidth() const
{
    const auto f = style == Style::Link ? inter (13.0f) : inter (14.0f, style == Style::Primary);
    return juce::GlyphArrangement::getStringWidthInt (f, getButtonText()) + (style == Style::Link ? 8 : 44);
}

void UpdateDialog::PillButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const auto b = getLocalBounds().toFloat().reduced (0.5f);
    const float r = b.getHeight() * 0.5f;

    switch (style)
    {
        case Style::Primary:
        {
            auto fill = accent;
            if (down)             fill = fill.darker (0.15f);
            else if (highlighted) fill = fill.brighter (0.18f);

            if (highlighted && ! down)
                juce::DropShadow (accent.withAlpha (0.45f), 14, {}).drawForRectangle (g, getLocalBounds().reduced (6));

            g.setColour (fill);
            g.fillRoundedRectangle (b, r);

            g.setColour (juce::Colour (0xff0a0d11));
            g.setFont (inter (14.0f, true));
            g.drawText (getButtonText(), getLocalBounds(), juce::Justification::centred, false);
            break;
        }

        case Style::Secondary:
        {
            g.setColour (juce::Colours::white.withAlpha (down ? 0.10f : highlighted ? 0.08f : 0.04f));
            g.fillRoundedRectangle (b, r);
            g.setColour (juce::Colours::white.withAlpha (highlighted ? 0.28f : 0.16f));
            g.drawRoundedRectangle (b, r, 1.0f);

            g.setColour (textMain().withAlpha (highlighted ? 1.0f : 0.9f));
            g.setFont (inter (14.0f));
            g.drawText (getButtonText(), getLocalBounds(), juce::Justification::centred, false);
            break;
        }

        case Style::Link:
        {
            const auto f = inter (13.0f);
            g.setFont (f);
            g.setColour (highlighted ? HarmoniaPalette::textPrimary : HarmoniaPalette::textSecondary.withAlpha (0.8f));
            g.drawText (getButtonText(), getLocalBounds(), juce::Justification::centredLeft, false);

            if (highlighted)
            {
                const float w = juce::GlyphArrangement::getStringWidth (f, getButtonText());
                const float y = b.getCentreY() + f.getHeight() * 0.5f + 1.0f;
                g.fillRect (0.0f, y, w, 1.0f);
            }
            break;
        }
    }
}

//==============================================================================
// Notes de version
//==============================================================================

void UpdateDialog::NotesView::setNotes (const juce::String& text, juce::Colour accent, int width)
{
    juce::AttributedString s;
    s.setWordWrap (juce::AttributedString::byWord);
    s.setLineSpacing (3.0f);

    juce::StringArray lines;
    lines.addLines (text);
    lines.trim();
    lines.removeEmptyStrings();

    bool first = true;

    for (const auto& raw : lines)
    {
        auto line = raw.trim();

        if (! first)
            s.append ("\n", inter (8.0f));

        if (line.startsWith ("["))
        {
            // « [1.5.0] - Titre » -> « 1.5.0 · Titre »
            const auto version = line.fromFirstOccurrenceOf ("[", false, false).upToFirstOccurrenceOf ("]", false, false);
            const auto title   = line.fromFirstOccurrenceOf ("]", false, false).trim().trimCharactersAtStart ("-– ").trim();

            s.append (version + (title.isNotEmpty() ? "  ·  " + title : juce::String()),
                      inter (14.5f, true), textMain());
        }
        else if (isSectionTitle (line))
        {
            if (! first)
                s.append ("\n", inter (6.0f));

            s.append (line.trimCharactersAtEnd (":").toUpperCase(), inter (11.5f, true), accent);
        }
        else
        {
            s.append (juce::String::fromUTF8 ("•") + "  " + line.trimCharactersAtStart ("-*• "),
                      inter (13.5f), textMain().withAlpha (0.84f));
        }

        first = false;
    }

    layout.createLayout (s, (float) juce::jmax (40, width - 28));
    contentH = (int) std::ceil (layout.getHeight()) + 24;
    setSize (width, contentH);
    repaint();
}

void UpdateDialog::NotesView::paint (juce::Graphics& g)
{
    layout.draw (g, getLocalBounds().toFloat().reduced (14.0f, 12.0f));
}

//==============================================================================
// Pop-up
//==============================================================================

UpdateDialog::UpdateDialog (UpdateChecker::Info i)
    : info (std::move (i)),
      standalone (juce::JUCEApplicationBase::isStandaloneApp())
{
    setWantsKeyboardFocus (false);

    notesViewport.setViewedComponent (&notes, false);
    notesViewport.setScrollBarsShown (true, false);
    notesViewport.setScrollBarThickness (6);
    notesViewport.getVerticalScrollBar().setColour (juce::ScrollBar::thumbColourId,
                                                    juce::Colours::white.withAlpha (0.18f));
    addChildComponent (notesViewport);
    notesViewport.setVisible (info.notes.isNotEmpty());

    primaryButton.onClick = [this]
    {
        switch (state)
        {
            case State::Ready:       startDownload(); break;
            case State::Failed:      installer.existsAsFile() ? install() : startDownload(); break;
            case State::Downloading: cancel->store (true); break;
            case State::Launched:    if (onClose) onClose(); break;
        }
    };
    addAndMakeVisible (primaryButton);

    laterButton.setButtonText ("Later");
    laterButton.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (laterButton);

    skipButton.setButtonText ("Skip this version");
    skipButton.onClick = [this] { if (onSkip) onSkip(); };
    addAndMakeVisible (skipButton);

    setState (State::Ready);
}

UpdateDialog::~UpdateDialog()
{
    cancel->store (true);   // un téléchargement en cours s'arrête (il garde ses propres pointeurs)
}

juce::Colour UpdateDialog::accent() const
{
    return info.mandatory ? errorColour() : HarmoniaPalette::accent;
}

bool UpdateDialog::canDismiss() const
{
    return ! info.mandatory && state != State::Downloading;
}

void UpdateDialog::setState (State s, const juce::String& message)
{
    state  = s;
    status = message;

    switch (state)
    {
        case State::Ready:       primaryButton.setButtonText ("Update now"); break;
        case State::Downloading: primaryButton.setButtonText ("Cancel");     break;
        case State::Failed:      primaryButton.setButtonText ("Try again");  break;
        case State::Launched:    primaryButton.setButtonText ("Close");      break;
    }

    primaryButton.setAccent (accent());
    laterButton.setVisible (canDismiss() && state != State::Launched);
    skipButton.setVisible (! info.mandatory && state == State::Ready);

    if (state == State::Downloading) startTimerHz (30);
    else                             stopTimer();

    resized();
    repaint();
}

void UpdateDialog::startDownload()
{
    cancel->store (false);
    progress->store (0.0f);
    setState (State::Downloading, "Downloading Harmonia " + info.latestVersion);

    juce::Thread::launch ([safe = juce::Component::SafePointer<UpdateDialog> (this),
                           info = info, progress = progress, cancel = cancel]
    {
        const auto result = UpdateChecker::download (info, *progress, *cancel);

        juce::MessageManager::callAsync ([safe, result]
        {
            if (safe != nullptr)
                safe->downloadFinished (result);
        });
    });
}

void UpdateDialog::downloadFinished (const UpdateChecker::DownloadResult& result)
{
    if (result.cancelled)
    {
        setState (State::Ready);
        return;
    }

    if (! result.success)
    {
        setState (State::Failed, result.error);
        return;
    }

    installer = result.file;
    install();
}

void UpdateDialog::install()
{
    if (! UpdateChecker::launchInstaller (installer, standalone))
    {
        setState (State::Failed, "The installer could not start (permission refused?).");
        return;
    }

    if (standalone)
    {
        // l'installateur attend que l'app soit fermée, met à jour puis la relance
        juce::JUCEApplicationBase::quit();
        return;
    }

    setState (State::Launched, "Installer opened. Close your DAW when it asks, then reopen your project.");
}

void UpdateDialog::timerCallback()
{
    repaint (card);
}

//==============================================================================
// Mise en page
//==============================================================================

void UpdateDialog::computeLayout()
{
    const int cardW  = juce::jmin (maxCardW, getWidth() - 32);
    const int innerW = cardW - pad * 2;

    // texte d'introduction (hauteur selon le retour à la ligne)
    {
        const auto intro = info.mandatory
            ? "Your version is no longer supported. Install Harmonia " + info.latestVersion
                  + " to keep using the app."
            : "A new version of Harmonia is ready. We recommend updating to enjoy the latest "
              "features of the app.";

        juce::AttributedString s;
        s.setWordWrap (juce::AttributedString::byWord);
        s.setLineSpacing (3.0f);
        s.append (intro, inter (14.5f), textMain().withAlpha (0.86f));
        introLayout.createLayout (s, (float) innerW);
    }

    const bool hasNotes = info.notes.isNotEmpty();
    int notesH = 0;

    if (hasNotes)
    {
        notes.setNotes (info.notes, accent(), innerW - 8);
        notesH = juce::jmin (notesMaxH, notes.getContentHeight());
    }

    const bool hasStatus = state != State::Ready;
    const int introH = (int) std::ceil (introLayout.getHeight());

    int h = pad + iconD + 18 + introH + 20;
    if (hasNotes)  h += 16 + 8 + notesH + 20;
    h += 36 + 18;                              // indication (2 lignes)
    if (hasStatus) h += 34 + 16;
    h += buttonH + pad;

    card = juce::Rectangle<int> (cardW, h).withCentre (getLocalBounds().getCentre());

    auto area = card.reduced (pad);

    auto header = area.removeFromTop (iconD);
    iconArea    = header.removeFromLeft (iconD);
    header.removeFromLeft (16);
    titleArea   = header.removeFromTop (26).translated (0, 1);
    versionArea = header.removeFromTop (20);
    area.removeFromTop (18);

    introArea = area.removeFromTop (introH);
    area.removeFromTop (20);

    if (hasNotes)
    {
        notesLabelArea = area.removeFromTop (16);
        area.removeFromTop (8);
        notesBox = area.removeFromTop (notesH);
        area.removeFromTop (20);
    }
    else
    {
        notesLabelArea = notesBox = {};
    }

    hintArea = area.removeFromTop (36);
    area.removeFromTop (18);

    if (hasStatus)
    {
        statusArea = area.removeFromTop (34);
        area.removeFromTop (16);
    }
    else
    {
        statusArea = {};
    }

    auto buttons = area.removeFromTop (buttonH);

    primaryButton.setBounds (buttons.removeFromRight (juce::jmax (132, primaryButton.getIdealWidth())));
    buttons.removeFromRight (10);

    if (laterButton.isVisible())
        laterButton.setBounds (buttons.removeFromRight (juce::jmax (96, laterButton.getIdealWidth())));

    if (skipButton.isVisible())
        skipButton.setBounds (buttons.removeFromLeft (skipButton.getIdealWidth()));

    notesViewport.setBounds (notesBox.reduced (1));
}

void UpdateDialog::resized()
{
    if (getWidth() > 0)
        computeLayout();
}

//==============================================================================
// Dessin
//==============================================================================

void UpdateDialog::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.62f));

    const auto acc = accent();
    const auto c   = card.toFloat();

    // ombre + lueur d'accent, comme les toasts
    {
        juce::Path shape;
        shape.addRoundedRectangle (c, 16.0f);
        juce::DropShadow (juce::Colours::black.withAlpha (0.65f), 32, { 0, 10 }).drawForPath (g, shape);
        juce::DropShadow (acc.withAlpha (0.22f), 26, {}).drawForPath (g, shape);
    }

    g.setGradientFill (juce::ColourGradient (cardTop(), c.getX(), c.getY(),
                                             cardBottom(), c.getX(), c.getBottom(), false));
    g.fillRoundedRectangle (c, 16.0f);

    g.setColour (acc.withAlpha (0.45f));
    g.drawRoundedRectangle (c.reduced (0.5f), 16.0f, 1.2f);

    // ---- icône : flèche de téléchargement (ou « ! » si obligatoire) ----
    {
        const auto ic = iconArea.toFloat();
        g.setColour (acc.withAlpha (0.14f));
        g.fillEllipse (ic);
        g.setColour (acc.withAlpha (0.8f));
        g.drawEllipse (ic.reduced (1.0f), 1.4f);

        const auto m = ic.getCentre();
        const juce::PathStrokeType stroke (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        juce::Path p;
        g.setColour (acc);

        if (info.mandatory)
        {
            p.startNewSubPath (m.translated (0.0f, -9.0f));
            p.lineTo (m.translated (0.0f, 3.0f));
            g.strokePath (p, stroke);
            g.fillEllipse (juce::Rectangle<float> (4.2f, 4.2f).withCentre (m.translated (0.0f, 9.0f)));
        }
        else
        {
            p.startNewSubPath (m.translated (0.0f, -10.0f));
            p.lineTo (m.translated (0.0f, 4.0f));
            p.startNewSubPath (m.translated (-6.0f, -2.0f));
            p.lineTo (m.translated (0.0f, 4.0f));
            p.lineTo (m.translated (6.0f, -2.0f));
            p.startNewSubPath (m.translated (-8.0f, 10.0f));
            p.lineTo (m.translated (8.0f, 10.0f));
            g.strokePath (p, stroke);
        }
    }

    // ---- titre + versions ----
    g.setFont (titleFont());
    g.setColour (textMain());
    g.drawText (info.mandatory ? "Update required" : "A new version is available",
                titleArea, juce::Justification::centredLeft, true);

    {
        juce::AttributedString v;
        v.append ("Version " + info.currentVersion, inter (13.0f), HarmoniaPalette::textSecondary);
        v.append ("   " + juce::String::fromUTF8 ("→") + "   ", inter (13.0f), HarmoniaPalette::textMuted);
        v.append (info.latestVersion, inter (13.0f, true), acc);
        v.setJustification (juce::Justification::centredLeft);
        v.draw (g, versionArea.toFloat());
    }

    // ---- texte ----
    introLayout.draw (g, introArea.toFloat());

    // ---- notes ----
    if (! notesBox.isEmpty())
    {
        auto f = inter (11.0f, true);
        f.setExtraKerningFactor (0.12f);
        g.setFont (f);
        g.setColour (HarmoniaPalette::textSecondary.withAlpha (0.75f));
        g.drawText ("WHAT'S NEW", notesLabelArea, juce::Justification::centredLeft, false);

        g.setColour (juce::Colour (0xff0a0e13).withAlpha (0.75f));
        g.fillRoundedRectangle (notesBox.toFloat(), 10.0f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawRoundedRectangle (notesBox.toFloat().reduced (0.5f), 10.0f, 1.0f);
    }

    // ---- indication : redémarrage / DAW + autorisation Windows ----
    {
        const auto row  = hintArea.toFloat();
        const auto dot  = juce::Rectangle<float> (16.0f, 16.0f).withPosition (row.getX(), row.getY() + 1.0f);

        g.setColour (HarmoniaPalette::textSecondary.withAlpha (0.55f));
        g.drawEllipse (dot.reduced (0.6f), 1.2f);
        g.setFont (inter (10.5f, true));
        g.drawText ("i", dot, juce::Justification::centred, false);

        g.setFont (inter (12.5f));
        g.setColour (HarmoniaPalette::textSecondary.withAlpha (0.85f));
        g.drawFittedText (standalone
                              ? "Harmonia will close, update and restart on its own.\nWindows will ask for permission to install."
                              : "The installer will ask you to close your DAW.\nWindows will ask for permission to install.",
                          hintArea.withTrimmedLeft (26), juce::Justification::topLeft, 2, 1.0f);
    }

    // ---- progression / statut ----
    if (! statusArea.isEmpty())
    {
        auto s = statusArea;

        if (state == State::Downloading)
        {
            const auto bar = s.removeFromTop (8).toFloat();
            const float p  = progress->load();

            g.setColour (juce::Colours::white.withAlpha (0.07f));
            g.fillRoundedRectangle (bar, 4.0f);

            const auto filled = bar.withWidth (juce::jmax (8.0f, bar.getWidth() * p));
            g.setGradientFill (juce::ColourGradient (acc.darker (0.2f), filled.getX(), 0.0f,
                                                     acc.brighter (0.2f), filled.getRight(), 0.0f, false));
            g.fillRoundedRectangle (filled, 4.0f);

            s.removeFromTop (8);
            g.setFont (inter (12.5f));
            g.setColour (HarmoniaPalette::textSecondary);
            g.drawText (status + "...", s, juce::Justification::centredLeft, true);
            g.setColour (textMain());
            g.setFont (inter (12.5f, true));
            g.drawText (juce::String (juce::roundToInt (p * 100.0f)) + " %", s, juce::Justification::centredRight, false);
        }
        else
        {
            g.setFont (inter (13.0f, state == State::Failed));
            g.setColour (state == State::Failed ? errorColour() : HarmoniaPalette::textSecondary);
            g.drawFittedText (status, s, juce::Justification::centredLeft, 2, 1.0f);
        }
    }
}

void UpdateDialog::mouseUp (const juce::MouseEvent& e)
{
    // clic sur le fond assombri : comme « Later » (si on a le droit de fermer)
    if (! card.contains (e.getPosition()) && canDismiss() && state != State::Launched && onClose)
        onClose();
}
