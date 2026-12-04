#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <atomic>
#include <functional>
#include <memory>

#include "UpdateChecker.h"

/**
 * Pop-up de mise à jour, au milieu de l'écran, par-dessus toute l'interface (fond assombri).
 *
 *   [icône]  A new version is available
 *            1.4.0  ->  1.5.2
 *   Texte (mise à jour recommandée)
 *   WHAT'S NEW : notes du CHANGELOG (titres Added / Changed / Fixed + puces)
 *   Indication (l'app redémarre / fermer le DAW)
 *   Skip this version                  [Later] [Update now]
 *
 * Téléchargement : barre de progression + [Cancel]. Échec : message + [Try again].
 * Obligatoire (version trop ancienne) : ni « Later » ni « Skip ».
 * Standalone : installation silencieuse, l'app se ferme puis est relancée.
 */
class UpdateDialog : public juce::Component,
                     private juce::Timer
{
public:
    explicit UpdateDialog (UpdateChecker::Info info);
    ~UpdateDialog() override;

    std::function<void()> onClose;   // Later / Close
    std::function<void()> onSkip;    // Skip this version

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;   // clic hors de la carte = Later

    /** Bouton pilule dessiné (plus lisible que le TextButton par défaut). */
    class PillButton : public juce::Button
    {
    public:
        enum class Style { Primary, Secondary, Link };

        PillButton (Style s) : juce::Button ({}), style (s)
        {
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
        }

        void setAccent (juce::Colour c) { accent = c; repaint(); }
        int  getIdealWidth() const;

        void paintButton (juce::Graphics&, bool highlighted, bool down) override;

    private:
        Style style;
        juce::Colour accent;
    };

private:
    enum class State { Ready, Downloading, Failed, Launched };

    /** Notes du CHANGELOG mises en forme, dans une zone qui défile si besoin. */
    class NotesView : public juce::Component
    {
    public:
        void setNotes (const juce::String& notes, juce::Colour accent, int width);
        int  getContentHeight() const { return contentH; }
        void paint (juce::Graphics&) override;

    private:
        juce::TextLayout layout;
        int contentH = 0;
    };

    void setState (State s, const juce::String& message = {});
    void startDownload();
    void downloadFinished (const UpdateChecker::DownloadResult& result);
    void install();
    void timerCallback() override;

    void computeLayout();
    bool canDismiss() const;
    juce::Colour accent() const;

    UpdateChecker::Info info;
    State state = State::Ready;
    juce::String status;
    juce::File installer;
    bool standalone = false;

    std::shared_ptr<std::atomic<float>> progress = std::make_shared<std::atomic<float>> (0.0f);
    std::shared_ptr<std::atomic<bool>>  cancel   = std::make_shared<std::atomic<bool>> (false);

    // zones calculées dans computeLayout()
    juce::Rectangle<int> card, iconArea, titleArea, versionArea, introArea,
                         notesLabelArea, notesBox, hintArea, statusArea;
    juce::TextLayout introLayout;

    NotesView notes;
    juce::Viewport notesViewport;
    PillButton primaryButton { PillButton::Style::Primary },
               laterButton   { PillButton::Style::Secondary },
               skipButton    { PillButton::Style::Link };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UpdateDialog)
};
