#include <catch2/catch_test_macros.hpp>

#include "PluginProcessor.h"
#include "MainComponent.h"
#include "backend/BackendTypes.h"
#include "components/ParticleField.h"
#include "sections/header_components/ModelPicker.h"

#include <atomic>
#include <thread>

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>
 #include <psapi.h>
#endif

// Robustesse : notes longues et nombreuses, patchs extrêmes, tailles de blocs et fréquences
// hostiles, valeurs non finies, audio pendant que l'interface s'ouvre / se ferme, fuites
// mémoire, objets détruits pendant qu'un menu ou une requête est en cours.
// (Retours d'ATP : crash après des notes tenues longtemps à plusieurs, fuite mémoire,
//  crash d'un menu une fois connecté.)

namespace
{
    UserSession guest()
    {
        UserSession g;
        g.isGuest = true;
        g.pseudo  = "Guest";
        return g;
    }

    void pump (int ms = 30)
    {
        juce::MessageManager::getInstance()->runDispatchLoopUntil (ms);
    }

    void setNorm (HarmoniaAudioProcessor& p, const char* id, float norm)
    {
        p.getAPVTS().getParameter (id)->setValueNotifyingHost (norm);
    }

    /** Toutes les valeurs du buffer sont finies et dans [-1, 1] (le limiteur ne dépasse jamais 0 dBFS). */
    bool isSane (const juce::AudioBuffer<float>& b, int numSamples)
    {
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
        {
            const float* d = b.getReadPointer (ch);
            for (int i = 0; i < numSamples; ++i)
                if (! std::isfinite (d[i]) || std::abs (d[i]) > 1.0f)
                    return false;
        }
        return true;
    }

    /** Rend `blocks` blocs ; notes envoyées au premier bloc. false au premier échantillon fou. */
    bool render (HarmoniaAudioProcessor& p, int blocks, int blockSize,
                 std::initializer_list<int> notesOn = {}, std::initializer_list<int> notesOff = {},
                 int channels = 2)
    {
        juce::AudioBuffer<float> buffer (channels, juce::jmax (1, blockSize));

        for (int b = 0; b < blocks; ++b)
        {
            juce::MidiBuffer midi;
            if (b == 0)
            {
                for (const int n : notesOff) midi.addEvent (juce::MidiMessage::noteOff (1, n), 0);
                for (const int n : notesOn)  midi.addEvent (juce::MidiMessage::noteOn (1, n, 1.0f), 0);
            }

            buffer.setSize (channels, blockSize, false, false, true);
            p.processBlock (buffer, midi);

            if (! isSane (buffer, blockSize))
                return false;
        }
        return true;
    }

    std::initializer_list<int> bigChord() { static const auto c = { 36, 43, 48, 52, 55, 60, 64, 67, 72, 76, 79, 84, 88, 91, 96, 100 }; return c; }

   #if JUCE_WINDOWS
    double privateMegabytes()
    {
        PROCESS_MEMORY_COUNTERS_EX pmc {};
        GetProcessMemoryInfo (GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*) &pmc, sizeof (pmc));
        return (double) pmc.PrivateUsage / (1024.0 * 1024.0);
    }
   #endif
}

// ============================================================
// Audio : notes longues, nombreuses, patchs extrêmes
// ============================================================

TEST_CASE ("Stress : 16 notes tenues 10 s sur le patch le plus lourd, sans crash ni valeur folle", "[stress]")
{
    HarmoniaAudioProcessor p;
    p.prepareToPlay (48000.0, 512);

    // le pire cas : unisson max, résonance, distorsion, écho et réverbération à fond
    for (const char* id : { "unison_voices", "unison_detune", "filter_resonance", "distortion_mix",
                            "delay_mix", "delay_feedback", "reverb_mix", "reverb_size", "chorus_mix",
                            "amp_sustain", "amp_release", "fm_amount", "ring_mod" })
        setNorm (p, id, 1.0f);

    // 16 notes pour 8 voix : vol de voix en continu
    CHECK (render (p, 48000 * 10 / 512, 512, bigChord()));
    CHECK (render (p, 48000 * 6 / 512, 512, {}, bigChord()));   // relâchées : longue queue de réverbération
    CHECK (p.getNonFiniteRecoveries() == 0);
}

TEST_CASE ("Stress : notes répétées très vite (vol de voix permanent)", "[stress]")
{
    HarmoniaAudioProcessor p;
    p.prepareToPlay (44100.0, 128);

    juce::AudioBuffer<float> buffer (2, 128);
    juce::Random rng (7);

    for (int b = 0; b < 4000; ++b)
    {
        juce::MidiBuffer midi;
        for (int k = 0; k < 6; ++k)
        {
            const int note = 24 + rng.nextInt (80);
            midi.addEvent (rng.nextBool() ? juce::MidiMessage::noteOn (1, note, rng.nextFloat())
                                          : juce::MidiMessage::noteOff (1, note), rng.nextInt (128));
        }
        p.processBlock (buffer, midi);
        REQUIRE (isSane (buffer, 128));
    }
}

TEST_CASE ("Stress : 40 patchs entièrement aléatoires (toute la charte), accords tenus", "[stress]")
{
    HarmoniaAudioProcessor p;
    p.prepareToPlay (48000.0, 256);
    auto& a = p.getAPVTS();
    juce::Random rng (2026);

    for (int run = 0; run < 40; ++run)
    {
        // chaque paramètre de la charte, moteur compris : bien pire que le bouton aléatoire
        for (const auto& spec : HarmoniaCharter::params)
            a.getParameter (HarmoniaParams::toJuce (spec.id))->setValueNotifyingHost (rng.nextFloat());

        INFO ("patch " << run << (a.getRawParameterValue ("engine")->load() > 0.5f ? " (DX7)" : " (analog)"));
        REQUIRE (render (p, 48000 / 2 / 256, 256, { 40, 52, 60, 64, 67, 79 }));
        REQUIRE (render (p, 48000 / 4 / 256, 256, {}, { 40, 52, 60, 64, 67, 79 }));
    }
}

TEST_CASE ("Stress : mode DX7, 16 notes tenues 8 s", "[stress]")
{
    HarmoniaAudioProcessor p;
    p.prepareToPlay (48000.0, 512);
    setNorm (p, "engine", 1.0f);

    CHECK (render (p, 48000 * 8 / 512, 512, bigChord()));
    CHECK (render (p, 48000 * 3 / 512, 512, {}, bigChord()));
}

// ============================================================
// Hôtes hostiles : blocs, fréquences, ordre des appels
// ============================================================

TEST_CASE ("Robustesse : audio avant prepareToPlay", "[stress]")
{
    HarmoniaAudioProcessor p;
    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, 60, 1.0f), 0);

    p.processBlock (buffer, midi);   // ne doit pas planter (effets non préparés, pas encore de voix)
    CHECK (isSane (buffer, 512));
}

TEST_CASE ("Robustesse : blocs plus grands que prévu, minuscules ou vides", "[stress]")
{
    HarmoniaAudioProcessor p;
    p.prepareToPlay (48000.0, 64);   // l'hôte annonce 64...

    for (const int size : { 64, 1, 7, 513, 4096, 8192, 0, 3 })   // ... puis envoie n'importe quoi
    {
        INFO ("bloc de " << size);
        CHECK (render (p, 20, size, { 48, 60, 72 }));
    }
}

TEST_CASE ("Robustesse : changements de fréquence et de taille de bloc pendant que des notes jouent", "[stress]")
{
    HarmoniaAudioProcessor p;

    for (const auto& [rate, block] : { std::pair<double, int> { 44100.0, 512 }, { 22050.0, 32 }, { 96000.0, 2048 },
                                       { 192000.0, 128 }, { 48000.0, 1024 }, { 8000.0, 16 } })
    {
        INFO (rate << " Hz / " << block);
        p.prepareToPlay (rate, block);
        CHECK (render (p, 40, block, { 36, 60, 84 }));
        p.releaseResources();
    }
}

TEST_CASE ("Robustesse : sortie mono", "[stress]")
{
    HarmoniaAudioProcessor p;
    p.prepareToPlay (48000.0, 256);
    setNorm (p, "reverb_mix", 1.0f);
    setNorm (p, "delay_mix", 1.0f);

    CHECK (render (p, 200, 256, { 48, 60, 67 }, {}, 1));
    CHECK (render (p, 200, 777, {}, {}, 1));   // plus grand que le tampon de travail mono
}

// ============================================================
// Valeurs non finies : jamais en sortie, et le son repart
// ============================================================

TEST_CASE ("Robustesse : une valeur NaN est interceptée et le plugin repart", "[stress]")
{
    CHECK (harmonia::output::sanitize (std::numeric_limits<float>::quiet_NaN()) == 0.0f);
    CHECK (harmonia::output::sanitize (std::numeric_limits<float>::infinity()) == 0.0f);
    CHECK (harmonia::output::sanitize (0.5f) == 0.5f);

    HarmoniaAudioProcessor p;
    p.prepareToPlay (48000.0, 256);
    auto* cutoff = p.getAPVTS().getRawParameterValue ("filter_cutoff");
    const float saved = cutoff->load();

    // on force un NaN dans le moteur (ce qu'aucune interface ne permet, mais un bug pourrait)
    cutoff->store (std::numeric_limits<float>::quiet_NaN());
    CHECK (render (p, 50, 256, { 60 }));   // la sortie reste saine...
    CHECK (p.getNonFiniteRecoveries() > 0); // ... parce que le NaN a été intercepté

    // valeur normale : le son revient, sans NaN resté coincé dans la réverbération ou l'écho
    cutoff->store (saved);
    const int before = p.getNonFiniteRecoveries();
    juce::AudioBuffer<float> buffer (2, 256);
    float peak = 0.0f;
    for (int b = 0; b < 100; ++b)
    {
        juce::MidiBuffer midi;
        if (b == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 60, 1.0f), 0);
        p.processBlock (buffer, midi);
        REQUIRE (isSane (buffer, 256));
        peak = juce::jmax (peak, buffer.getMagnitude (0, 256));
    }
    CHECK (p.getNonFiniteRecoveries() == before);
    CHECK (peak > 0.01f);
}

// ============================================================
// Audio et interface en même temps
// ============================================================

TEST_CASE ("Concurrence : l'audio tourne pendant que l'interface s'ouvre et se ferme 25 fois", "[stress][ui]")
{
    HarmoniaAudioProcessor p;
    p.prepareToPlay (48000.0, 256);

    std::atomic<bool> stop { false };
    std::atomic<int> blocks { 0 };
    std::atomic<bool> insane { false };

    std::thread audio ([&]
    {
        juce::AudioBuffer<float> buffer (2, 256);
        int n = 0;
        while (! stop.load())
        {
            juce::MidiBuffer midi;
            if (n++ % 50 == 0)
                midi.addEvent (juce::MidiMessage::noteOn (1, 48 + (n % 24), 1.0f), 0);
            p.processBlock (buffer, midi);   // pousse aussi dans l'oscilloscope s'il est attaché
            if (! isSane (buffer, 256))
                insane = true;
            ++blocks;
        }
    });

    for (int i = 0; i < 25; ++i)
    {
        auto ui = std::make_unique<MainComponent> (p, p.getBackend(), guest());
        ui->setSize (AppConfig::DefaultWidth, AppConfig::DefaultHeight);
        pump (20);
        ui.reset();   // détache l'oscilloscope pendant que l'audio écrit dedans
    }

    stop = true;
    audio.join();

    CHECK (blocks.load() > 0);
    CHECK_FALSE (insane.load());
}

// ============================================================
// Fuites mémoire
// ============================================================

TEST_CASE ("Mémoire : ouvrir / fermer l'interface 40 fois ne fait pas grossir le process", "[stress][memory]")
{
   #if JUCE_WINDOWS
    HarmoniaAudioProcessor p;
    p.prepareToPlay (48000.0, 512);

    auto cycle = [&]
    {
        auto ui = std::make_unique<MainComponent> (p, p.getBackend(), guest());
        ui->setSize (AppConfig::DefaultWidth, AppConfig::DefaultHeight);
        pump (10);
        render (p, 4, 512, { 60 }, { 60 });
    };

    for (int i = 0; i < 5; ++i) cycle();   // échauffement : caches, polices, allocations uniques
    pump (100);
    const double before = privateMegabytes();

    for (int i = 0; i < 40; ++i) cycle();
    pump (200);
    const double growth = privateMegabytes() - before;

    INFO ("croissance : " << growth << " Mo pour 40 ouvertures");
    CHECK (growth < 40.0);   // une vraie fuite (quelques Mo par ouverture) dépasserait largement
   #else
    SKIP ("mesure mémoire du process : Windows uniquement");
   #endif
}

TEST_CASE ("Mémoire : 60 s d'audio à 16 notes n'allouent rien qui reste", "[stress][memory]")
{
   #if JUCE_WINDOWS
    HarmoniaAudioProcessor p;
    p.prepareToPlay (48000.0, 512);
    setNorm (p, "unison_voices", 1.0f);
    setNorm (p, "reverb_mix", 1.0f);

    render (p, 200, 512, bigChord());   // échauffement
    const double before = privateMegabytes();

    for (int s = 0; s < 6; ++s)
        render (p, 48000 * 10 / 512, 512, (s % 2 == 0) ? bigChord() : std::initializer_list<int> {},
                (s % 2 == 1) ? bigChord() : std::initializer_list<int> {});

    const double growth = privateMegabytes() - before;
    INFO ("croissance : " << growth << " Mo pour 60 s d'audio");
    CHECK (growth < 5.0);
   #else
    SKIP ("mesure mémoire du process : Windows uniquement");
   #endif
}

TEST_CASE ("Mémoire : les particules restent bornées même en agitant tout très vite", "[stress][memory]")
{
    ParticleField particles;
    particles.setSize (900, 750);

    for (int i = 0; i < 100000; ++i)
        particles.emitBurst ({ 450.0f, 300.0f }, 6);

    CHECK (particles.getNumBursts() <= ParticleField::maxBursts);
}

// ============================================================
// Objets détruits pendant qu'un menu ou une requête est en cours
// ============================================================

TEST_CASE ("Robustesse : le menu des modèles ouvert puis l'écran détruit (déconnexion)", "[stress][ui]")
{
    auto picker = std::make_unique<ModelPicker>();
    picker->addItem ("Model A", 1);
    picker->addItem ("Model B", 2);
    picker->setSelectedId (1);
    picker->setInteractive (true);
    picker->setSize (160, 36);
    picker->addToDesktop (0);
    picker->setVisible (true);
    pump (50);

    const juce::Point<float> pos (20.0f, 18.0f);
    const auto now = juce::Time::getCurrentTime();
    picker->mouseDown (juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), pos, juce::ModifierKeys(),
                                         0.0f, 0.0f, 0.0f, 0.0f, 0.0f, picker.get(), picker.get(), now, pos, now, 1, false));

    // vérifié tout de suite : sur la CI (fenêtre jamais au premier plan), JUCE referme le menu
    // dès la boucle de messages suivante. Le cas à tester est la destruction menu ouvert.
    CHECK (picker->isMenuOpen());

    picker->removeFromDesktop();
    picker.reset();   // menu encore affiché : il ne doit pas dessiner avec un look-and-feel détruit
    pump (300);
    SUCCEED ("pas de crash");
}

TEST_CASE ("Robustesse : le backend survit au plugin tant qu'une requête le tient", "[stress]")
{
    auto p = std::make_unique<HarmoniaAudioProcessor>();
    auto held = p->getBackend().shared_from_this();   // ce que garde un thread de requête

    p.reset();   // plugin retiré de la piste pendant la requête

    CHECK (held->getApiUrl().isNotEmpty());   // toujours valide : pas d'accès à de la mémoire libérée
    CHECK (held.use_count() == 1);
}

// ============================================================
// Notes tenues plusieurs minutes (retour d'ATP : crash après des notes tenues longtemps)
// ============================================================

namespace
{
    /** Rend `seconds` de notes tenues ; vérifie chaque bloc, et que le rendu ne ralentit pas
        avec le temps (dénormaux, accumulation...). */
    void holdForMinutes (HarmoniaAudioProcessor& p, double seconds, std::initializer_list<int> chord)
    {
        constexpr int block = 512;
        constexpr double rate = 48000.0;
        p.prepareToPlay (rate, block);

        juce::AudioBuffer<float> buffer (2, block);
        const int blocks = (int) (seconds * rate / block);
        const int window = (int) (10.0 * rate / block);   // 10 s

        double firstWindowMs = 0.0, lastWindowMs = 0.0;

        for (int b = 0; b < blocks; ++b)
        {
            juce::MidiBuffer midi;
            if (b == 0)
                for (const int n : chord)
                    midi.addEvent (juce::MidiMessage::noteOn (1, n, 0.9f), 0);

            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            p.processBlock (buffer, midi);
            const auto dt = juce::Time::getMillisecondCounterHiRes() - t0;

            if (b < window)            firstWindowMs += dt;
            if (b >= blocks - window)  lastWindowMs  += dt;

            if (! isSane (buffer, block))
            {
                FAIL ("valeur folle au bout de " << (b * block / rate) << " s");
                return;
            }
        }

        INFO ("10 premières s : " << firstWindowMs << " ms de calcul, 10 dernières : " << lastWindowMs << " ms");
        CHECK (lastWindowMs < firstWindowMs * 3.0 + 50.0);   // pas d'effondrement des performances
        CHECK (p.getNonFiniteRecoveries() == 0);
    }
}

TEST_CASE ("Notes longues : 16 notes tenues 3 minutes sur le patch le plus lourd", "[stress][long]")
{
    HarmoniaAudioProcessor p;
    for (const char* id : { "unison_voices", "unison_detune", "filter_resonance", "distortion_mix",
                            "delay_mix", "delay_feedback", "reverb_mix", "reverb_size", "chorus_mix",
                            "amp_sustain", "lfo_to_pitch", "lfo_to_cutoff", "fm_amount" })
        setNorm (p, id, 1.0f);

    holdForMinutes (p, 180.0, bigChord());
}

TEST_CASE ("Notes longues : mode DX7, 16 notes tenues 3 minutes", "[stress][long]")
{
    HarmoniaAudioProcessor p;
    setNorm (p, "engine", 1.0f);
    holdForMinutes (p, 180.0, bigChord());
}

TEST_CASE ("Notes longues : pédale de sustain enfoncée 2 minutes, notes rejouées sans arrêt", "[stress][long]")
{
    HarmoniaAudioProcessor p;
    p.prepareToPlay (48000.0, 256);
    setNorm (p, "amp_release", 1.0f);
    setNorm (p, "reverb_mix", 1.0f);

    juce::AudioBuffer<float> buffer (2, 256);
    juce::Random rng (64);
    const int blocks = 120 * 48000 / 256;

    for (int b = 0; b < blocks; ++b)
    {
        juce::MidiBuffer midi;
        if (b == 0)
            midi.addEvent (juce::MidiMessage::controllerEvent (1, 64, 127), 0);   // sustain enfoncée

        if (b % 8 == 0)   // une note toutes les ~40 ms, jamais vraiment relâchée (sustain)
        {
            const int note = 24 + rng.nextInt (84);
            midi.addEvent (juce::MidiMessage::noteOn (1, note, 0.8f), 0);
            midi.addEvent (juce::MidiMessage::noteOff (1, note), 100);
        }

        p.processBlock (buffer, midi);
        REQUIRE (isSane (buffer, 256));
    }

    // pédale relâchée : tout doit pouvoir s'éteindre proprement
    juce::MidiBuffer up;
    up.addEvent (juce::MidiMessage::controllerEvent (1, 64, 0), 0);
    p.processBlock (buffer, up);
    CHECK (render (p, 48000 * 20 / 256, 256));
}
