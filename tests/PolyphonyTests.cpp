// Beaucoup de notes à la fois sur ce que joue Harmonia V4 : instruments enregistrés et mode DX7 (unisson compris),
// pendant qu'on change de preset, de moteur, d'instrument ou de dossier d'échantillons. À lancer aussi compilé avec
// -fsanitize=address,undefined (erreurs mémoire) et -fsanitize=thread (accès concurrents).

#include <catch2/catch_test_macros.hpp>

#include "PluginProcessor.h"
#include "tools/PresetLoader.h"

#include <atomic>
#include <chrono>
#include <iostream>
#include <thread>

namespace
{
    constexpr double rate = 48000.0;

    /** Un paquet de `count` instruments de synthèse (les premiers de la charte), 1 s par enregistrement. */
    struct Pack
    {
        juce::File folder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                .getChildFile ("harmonia-polyphony-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()));

        explicit Pack (int count = 4)
        {
            folder.getChildFile ("lib").createDirectory();
            juce::WavAudioFormat format;
            juce::String instruments;
            for (int i = 0; i < count; ++i)
            {
                juce::String regions;
                for (const int key : { 36, 60, 84 })
                {
                    const auto name = "lib/i" + juce::String (i) + "_" + juce::String (key) + ".wav";
                    auto out = folder.getChildFile (name).createOutputStream();
                    REQUIRE (out != nullptr);
                    std::unique_ptr<juce::AudioFormatWriter> writer (format.createWriterFor (out.get(), 32000, 2, 16, {}, 0));
                    REQUIRE (writer != nullptr);
                    out.release();
                    juce::AudioBuffer<float> audio (2, 32000);
                    for (int n = 0; n < audio.getNumSamples(); ++n)
                        for (int ch = 0; ch < 2; ++ch)
                            audio.setSample (ch, n, 0.5f * std::sin (0.05f * (float) (n * (i + 1))) * (1.0f - (float) n / 32000.0f));
                    writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
                    regions << (regions.isEmpty() ? "" : ", ") << "{\"file\": \"" << name << "\", \"key\": " << key
                            << ", \"lokey\": " << (key == 36 ? 0 : key - 12) << ", \"hikey\": " << (key == 84 ? 127 : key + 11)
                            << ", \"lovel\": 1, \"hivel\": 127, \"round_robin\": 1, \"trigger\": \"attack\", \"frames\": 32000, \"channels\": 2}";
                }
                const auto id = HarmoniaCharter::sampleInstrumentIds[(size_t) i];
                instruments << (i == 0 ? "" : ", ") << "{\"id\": \"" << juce::String::fromUTF8 (id.data(), (int) id.size())
                            << "\", \"gain\": 1.0, \"regions\": [" << regions << "]}";
            }
            folder.getChildFile ("catalog.json").replaceWithText ("{\"version\": 1, \"instruments\": [" + instruments + "]}");
        }

        ~Pack() { folder.deleteRecursively(); }
    };

    void set (HarmoniaAudioProcessor& p, const juce::String& id, float normalised)
    {
        auto* parameter = p.getAPVTS().getParameter (id);
        REQUIRE (parameter != nullptr);
        parameter->setValueNotifyingHost (normalised);
    }

    void playInstrument (HarmoniaAudioProcessor& p, int choice, float level = 1.0f)
    {
        set (p, HarmoniaParams::IDs::engine, 0.0f);
        auto* parameter = p.getAPVTS().getParameter (HarmoniaParams::IDs::sampleInstrument);
        parameter->setValueNotifyingHost (parameter->convertTo0to1 ((float) choice));
        set (p, HarmoniaParams::IDs::sampleLevel, level);
    }

    bool sane (const juce::AudioBuffer<float>& b)
    {
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            for (int i = 0; i < b.getNumSamples(); ++i)
                if (! std::isfinite (b.getSample (ch, i)) || std::abs (b.getSample (ch, i)) > 1.0f)
                    return false;
        return true;
    }

    /** Des accords de 1 à 12 notes sur tout le clavier, relâchés au hasard, parfois avec la pédale. */
    bool playChords (HarmoniaAudioProcessor& p, int blocks, int blockSize, int seed, std::function<void (int)> everyBlock = {})
    {
        juce::Random rng (seed);
        juce::AudioBuffer<float> buffer (2, blockSize);
        std::vector<int> held;
        for (int b = 0; b < blocks; ++b)
        {
            juce::MidiBuffer midi;
            if (b % 8 == 0)
            {
                if (rng.nextInt (3) == 0)
                    midi.addEvent (juce::MidiMessage::controllerEvent (1, 64, rng.nextBool() ? 127 : 0), 0);
                for (const int n : held)
                    if (rng.nextInt (4) != 0)
                        midi.addEvent (juce::MidiMessage::noteOff (1, n), rng.nextInt (blockSize));
                held.clear();
                for (int k = rng.nextInt (12); k >= 0; --k)
                {
                    held.push_back (rng.nextInt (128));
                    midi.addEvent (juce::MidiMessage::noteOn (1, held.back(), (juce::uint8) (1 + rng.nextInt (127))), rng.nextInt (blockSize));
                }
            }
            if (everyBlock)
                everyBlock (b);
            p.processBlock (buffer, midi);
            if (! sane (buffer))
                return false;
        }
        return true;
    }
}

TEST_CASE ("Polyphonie : accords sur un instrument enregistré, plus de notes que de voix", "[polyphony]")
{
    Pack pack;
    HarmoniaAudioProcessor p;
    p.getSampleLibrary().setFolder (pack.folder);
    p.prepareToPlay (rate, 256);
    playInstrument (p, 1);
    REQUIRE (p.getSampleLibrary().waitUntilReady (1, 5000));
    CHECK (playChords (p, 3000, 256, 1));
    CHECK (p.getNonFiniteRecoveries() == 0);
}

TEST_CASE ("Polyphonie : l'instrument et le moteur changent au milieu des accords", "[polyphony]")
{
    Pack pack;
    HarmoniaAudioProcessor p;
    p.getSampleLibrary().setFolder (pack.folder);
    p.prepareToPlay (rate, 256);
    juce::Random rng (3);
    CHECK (playChords (p, 3000, 256, 2, [&] (int b)
    {
        if (b % 5 != 0)
            return;
        if (rng.nextInt (3) == 0)
            set (p, HarmoniaParams::IDs::engine, 1.0f);
        else
            playInstrument (p, rng.nextInt (6), rng.nextFloat());   // 5 n'est pas dans le paquet, 0 = aucun
    }));
}

TEST_CASE ("Polyphonie : DX7 avec 16 voix d'unisson par note", "[polyphony]")
{
    HarmoniaAudioProcessor p;
    p.prepareToPlay (rate, 256);
    set (p, HarmoniaParams::IDs::engine, 1.0f);
    for (const auto& id : { HarmoniaParams::IDs::unisonVoices, HarmoniaParams::IDs::unisonDetune, HarmoniaParams::IDs::stereoWidth,
                            HarmoniaParams::IDs::lfoToPitch, HarmoniaParams::IDs::ampRelease, HarmoniaParams::IDs::reverbMix })
        set (p, id, 1.0f);
    CHECK (playChords (p, 1200, 256, 4));
    CHECK (p.getNonFiniteRecoveries() == 0);
}

TEST_CASE ("Polyphonie : des presets se chargent depuis l'interface pendant que les accords jouent", "[polyphony]")
{
    Pack pack, other (2);
    HarmoniaAudioProcessor p;
    p.getSampleLibrary().setFolder (pack.folder);
    p.prepareToPlay (rate, 128);
    std::atomic<bool> stop { false }, ok { true };
    std::thread audio ([&]
    {
        for (int seed = 0; ! stop; ++seed)
            if (! playChords (p, 200, 128, seed))
                ok = false;
    });
    juce::Random rng (5);
    for (int i = 0; i < 250; ++i)
    {
        juce::String json = "{\"metadata\": {\"name\": \"t\", \"charter_version\": \"3.1.0\"}, \"parameters\": {\"engine\": ";
        const bool dx7 = rng.nextInt (3) == 0;
        json << (dx7 ? "1.0" : "0.0");
        for (const auto& spec : HarmoniaCharter::params)
            if (spec.engine == (dx7 ? HarmoniaCharter::Engine::Dx7 : HarmoniaCharter::Engine::Analog))
                json << ", \"" << HarmoniaParams::toJuce (spec.id) << "\": " << juce::String (rng.nextFloat(), 4);
        json << "}}";
        REQUIRE (PresetLoader::loadFromJsonString (json, p.getAPVTS(), {}, true).success);
        if (i % 3 == 0)
            playInstrument (p, 1 + rng.nextInt (4));
        if (i % 25 == 0)
            p.getSampleLibrary().setFolder (rng.nextBool() ? pack.folder : other.folder);
        juce::Thread::sleep (4);
    }
    stop = true;
    audio.join();
    CHECK (ok);
}

TEST_CASE ("Échantillons : tous les plugins du projet partagent une seule copie des instruments", "[polyphony][samples]")
{
    Pack pack;
    std::vector<std::unique_ptr<HarmoniaAudioProcessor>> tracks;
    for (int i = 0; i < 6; ++i)
    {
        tracks.push_back (std::make_unique<HarmoniaAudioProcessor>());
        tracks.back()->prepareToPlay (rate, 256);
    }
    auto& library = tracks.front()->getSampleLibrary();
    library.setFolder (pack.folder);
    for (auto& t : tracks)
    {
        CHECK (&t->getSampleLibrary() == &library);
        playInstrument (*t, 1);
    }
    REQUIRE (library.waitUntilReady (1, 5000));
    const auto one = library.loadedBytes();
    CHECK (one == 3 * 32000 * 2 * sizeof (std::int16_t));   // trois enregistrements stéréo, une fois
    for (int i = 0; i < (int) tracks.size(); ++i)
        CHECK (playChords (*tracks[(size_t) i], 200, 256, i));
    CHECK (library.loadedBytes() == one);

    // une piste passe à un autre instrument : les deux restent chargés, même après la suppression d'une autre piste
    playInstrument (*tracks.back(), 2);
    CHECK (playChords (*tracks.back(), 20, 256, 7));
    for (int i = 0; i < 200 && library.status (2) != SampleLibrary::Status::ready; ++i)
        juce::Thread::sleep (10);
    CHECK (library.status (2) == SampleLibrary::Status::ready);
    tracks.erase (tracks.begin());
    CHECK (tracks.front()->getSampleLibrary().status (1) == SampleLibrary::Status::ready);
    CHECK (playChords (*tracks.front(), 100, 256, 8));
}

TEST_CASE ("Échantillons : un instrument joué n'est jamais déchargé, même au-delà de la limite de mémoire", "[polyphony][samples]")
{
    Pack pack;
    SampleLibrary library (pack.folder, 1000);   // plus petit qu'un seul instrument
    SampleLibrary::Client a (library), b (library);
    a.want (1);
    b.want (2);
    auto ready = [&] (int choice)
    {
        for (int i = 0; i < 300 && library.status (choice) != SampleLibrary::Status::ready; ++i)
            juce::Thread::sleep (10);
        return library.status (choice) == SampleLibrary::Status::ready;
    };
    CHECK (ready (1));
    CHECK (ready (2));
    b.want (3);                       // personne ne joue plus le 2 : il laisse sa place
    CHECK (ready (3));
    CHECK (library.get (1) != nullptr);
    CHECK (library.get (2) == nullptr);
}

TEST_CASE ("Échantillons : manquer de mémoire ne ferme pas le DAW, l'instrument est réessayé plus tard", "[polyphony][samples]")
{
    Pack pack;
    SampleLibrary library (juce::File(), 1000);
    std::atomic<bool> full { true };
    library.beforeDecoding = [&] (int choice) { if (choice == 1 && full) throw std::bad_alloc(); };
    library.setFolder (pack.folder);
    CHECK_FALSE (library.waitUntilReady (1, 3000));
    CHECK (library.status (1) == SampleLibrary::Status::failed);
    CHECK (library.get (1) == nullptr);

    REQUIRE (library.waitUntilReady (2, 3000));   // la bibliothèque marche toujours
    full = false;
    REQUIRE (library.waitUntilReady (3, 3000));   // décharge le 2 : de la place s'est libérée
    CHECK (library.waitUntilReady (1, 3000));
}

// HARMONIA_REAL_SAMPLES=<dossier> : le vrai paquet, et le temps de calcul des accords les plus lourds
TEST_CASE ("Polyphonie : vrai paquet et charge processeur", "[.real]")
{
    const juce::File real (juce::SystemStats::getEnvironmentVariable ("HARMONIA_REAL_SAMPLES", {}));
    REQUIRE (real.getChildFile ("catalog.json").existsAsFile());
    HarmoniaAudioProcessor p;
    p.getSampleLibrary().setFolder (real);
    const auto t0 = std::chrono::steady_clock::now();
    p.prepareToPlay (rate, 512);
    std::cout << "prepareToPlay " << std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count() << " ms\n";

    auto load = [&] (const char* what)
    {
        juce::AudioBuffer<float> buffer (2, 512);
        juce::MidiBuffer midi;
        for (const int n : { 36, 43, 48, 52, 55, 60, 64, 67 })
            midi.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 110), 0);
        double worst = 0.0, total = 0.0;
        const int blocks = 400;
        for (int b = 0; b < blocks; ++b)
        {
            const auto t = std::chrono::steady_clock::now();
            p.processBlock (buffer, midi);
            midi.clear();
            const double used = std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count() / (512.0 / rate);
            worst = juce::jmax (worst, used);
            total += used;
        }
        std::cout << what << ": " << juce::roundToInt (100.0 * total / blocks) << " % of real time on average, "
                  << juce::roundToInt (100.0 * worst) << " % for the slowest block\n";
        for (const int n : { 36, 43, 48, 52, 55, 60, 64, 67 })
            midi.addEvent (juce::MidiMessage::noteOff (1, n), 0);
        for (int b = 0; b < 20; ++b) { p.processBlock (buffer, midi); midi.clear(); }
    };

    const auto before = std::chrono::steady_clock::now();
    playInstrument (p, 1);
    REQUIRE (p.getSampleLibrary().waitUntilReady (1, 120000));
    std::cout << "grand piano decoded in " << std::chrono::duration<double> (std::chrono::steady_clock::now() - before).count()
              << " s, " << p.getSampleLibrary().loadedBytes() / 1000000 << " MB\n";
    load ("8 notes, grand piano");
    set (p, HarmoniaParams::IDs::sampleLevel, 0.0f);
    load ("8 notes, analog, 1 voice");
    set (p, HarmoniaParams::IDs::unisonVoices, 1.0f);
    load ("8 notes, analog, 16 unison voices");
    set (p, HarmoniaParams::IDs::engine, 1.0f);
    load ("8 notes, DX7, 16 unison voices");
    set (p, HarmoniaParams::IDs::unisonVoices, 0.0f);
    load ("8 notes, DX7, 1 voice");
    CHECK (playChords (p, 500, 512, 9, [&] (int b) { if (b % 60 == 0) playInstrument (p, 1 + (b / 60) * 7); }));
}
