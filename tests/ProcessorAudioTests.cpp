#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include "PluginProcessor.h"
#include "MainComponent.h"   // pour UiState
#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

#include "engine/HarmoniaDx7.h"

namespace
{
    struct NonFinite { int ch = -1, idx = -1; float v = 0.0f; };

    // Position du premier échantillon NaN/Inf (ch == -1 si tout est fini)
    NonFinite firstNonFinite (const juce::AudioBuffer<float>& b)
    {
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            for (int i = 0; i < b.getNumSamples(); ++i)
                if (! std::isfinite (b.getSample (ch, i)))
                    return { ch, i, b.getSample (ch, i) };
        return {};
    }

    struct Rig
    {
        static constexpr double sr = 48000.0;
        static constexpr int    bs = 512;

        HarmoniaAudioProcessor   proc;
        juce::AudioBuffer<float> buf { 2, bs };
        juce::MidiBuffer         midi;

        Rig()
        {
            buf.clear();   // contenu indéfini à la création
            proc.setRateAndBufferSizeDetails (sr, bs);
            proc.prepareToPlay (sr, bs);
        }

        void set (const juce::String& id, float normalised)
        {
            auto* p = proc.getAPVTS().getParameter (id);
            REQUIRE (p != nullptr);
            p->setValueNotifyingHost (normalised);
        }

        // Traite n blocs (le MIDI en attente part dans le 1er), renvoie l'énergie
        double run (int blocks)
        {
            double energy = 0.0;
            for (int i = 0; i < blocks; ++i)
            {
                proc.processBlock (buf, midi);
                midi.clear();

                const auto bad = firstNonFinite (buf);
                INFO ("non fini: canal " << bad.ch << ", echantillon " << bad.idx << ", valeur " << bad.v);
                REQUIRE (bad.ch < 0);

                const double r = buf.getRMSLevel (0, 0, bs);
                energy += r * r * bs;
            }
            return energy;
        }

        void noteOn  (int note, juce::uint8 vel = 100) { midi.addEvent (juce::MidiMessage::noteOn  (1, note, vel), 0); }
        void noteOff (int note)                        { midi.addEvent (juce::MidiMessage::noteOff (1, note), 0); }
    };
}

TEST_CASE ("Paramètres: défauts et texte valides")
{
    HarmoniaAudioProcessor p;
    REQUIRE (p.getParameters().size() > 0);

    for (auto* prm : p.getParameters())
    {
        INFO (prm->getName (64).toStdString());
        REQUIRE (prm->getValue() >= 0.0f);
        REQUIRE (prm->getValue() <= 1.0f);
        REQUIRE (prm->getDefaultValue() >= 0.0f);
        REQUIRE (prm->getDefaultValue() <= 1.0f);
        REQUIRE (prm->getText (prm->getValue(), 64).isNotEmpty());
    }
}

TEST_CASE ("Layouts de bus supportés")
{
    HarmoniaAudioProcessor p;

    auto layout = [] (juce::AudioChannelSet s)
    {
        juce::AudioProcessor::BusesLayout l;
        l.outputBuses.add (s);
        return l;
    };

    REQUIRE (p.isBusesLayoutSupported (layout (juce::AudioChannelSet::stereo())));
    REQUIRE (p.isBusesLayoutSupported (layout (juce::AudioChannelSet::mono())));
    REQUIRE_FALSE (p.isBusesLayoutSupported (layout (juce::AudioChannelSet::create5point1())));
}

TEST_CASE ("Fuzz: paramètres et MIDI aléatoires restent finis et bornés")
{
    Rig r;
    juce::Random rng (42);

    for (int iter = 0; iter < 40; ++iter)
    {
        juce::String dump;

        for (auto* prm : r.proc.getParameters())
        {
            const int mode = rng.nextInt (3);
            prm->setValueNotifyingHost (mode == 0 ? 0.0f : mode == 1 ? 1.0f : rng.nextFloat());
            dump << prm->getName (32) << "=" << prm->getText (prm->getValue(), 32) << "  ";
        }

        INFO ("iter " << iter << " | " << dump.toStdString());

        for (int n = 0; n < 4; ++n)
            r.noteOn (24 + rng.nextInt (80), (juce::uint8) (1 + rng.nextInt (127)));

        for (int b = 0; b < 8; ++b)
        {
            INFO ("bloc " << b);
            r.run (1);
            REQUIRE (r.buf.getMagnitude (0, Rig::bs) < 20.0f);
        }

        r.midi.addEvent (juce::MidiMessage::allNotesOff (1), 0);
        r.run (1);
    }
}

TEST_CASE ("Polyphonie: plus de notes que de voix")
{
    Rig r;
    for (int n = 0; n < 9; ++n)
        r.noteOn (48 + n * 3);

    const double e = r.run (50);
    REQUIRE (e > 0.0);
    REQUIRE (r.buf.getMagnitude (0, Rig::bs) < 20.0f);
}

TEST_CASE ("Release: retour au silence après noteOff")
{
    Rig r;
    r.set (HarmoniaParams::IDs::reverbMix, 0.0f);
    r.set (HarmoniaParams::IDs::distortionMix, 0.0f);
    r.set (HarmoniaParams::IDs::ampRelease, 0.0f);

    r.noteOn (60);
    REQUIRE (r.run (20) > 0.0);

    r.noteOff (60);
    r.run (100);                       // ~1 s

    REQUIRE (r.run (10) < 1e-6);
}

TEST_CASE ("Reverb: queue audible seulement si reverbMix > 0")
{
    auto tailEnergy = [] (float reverbMix)
    {
        Rig r;
        r.set (HarmoniaParams::IDs::reverbMix, reverbMix);
        r.set (HarmoniaParams::IDs::ampRelease, 0.0f);
        r.noteOn (60);
        r.run (10);
        r.noteOff (60);
        r.run (20);                    // laisse la voix s'éteindre
        return r.run (20);
    };

    REQUIRE (tailEnergy (1.0f) > tailEnergy (0.0f) * 10.0 + 1e-9);
}

TEST_CASE ("Filtre: cutoff bas = moins d'énergie que cutoff haut")
{
    auto energy = [] (float cutoff)
    {
        Rig r;
        r.set (HarmoniaParams::IDs::filterCutoff, cutoff);
        r.set (HarmoniaParams::IDs::reverbMix, 0.0f);
        r.noteOn (72);
        return r.run (40);
    };

    REQUIRE (energy (0.05f) <= energy (0.95f));
}

TEST_CASE ("Vélocité: forte > faible")
{
    auto energy = [] (juce::uint8 vel)
    {
        Rig r;
        r.set (HarmoniaParams::IDs::reverbMix, 0.0f);
        r.noteOn (60, vel);
        return r.run (20);
    };

    REQUIRE (energy (127) > energy (10));
}

TEST_CASE ("prepareToPlay rappelé avec un autre sample rate")
{
    Rig r;
    r.noteOn (60);
    r.run (5);

    for (double sr : { 44100.0, 96000.0, 48000.0 })
    {
        r.proc.releaseResources();
        r.proc.setRateAndBufferSizeDetails (sr, Rig::bs);
        r.proc.prepareToPlay (sr, Rig::bs);

        r.noteOn (64);
        REQUIRE (r.run (10) > 0.0);
    }
}

TEST_CASE ("State: propriétés UI conservées, aucun secret dans le XML")
{
    HarmoniaAudioProcessor a, b;
    a.getAPVTS().state.setProperty (UiState::presetName,  "MON PRESET", nullptr);
    a.getAPVTS().state.setProperty (UiState::paletteSlot, 2, nullptr);

    juce::MemoryBlock mb;
    a.getStateInformation (mb);

    auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize());
    REQUIRE (xml != nullptr);
    const auto text = xml->toString().toLowerCase();
    REQUIRE_FALSE (text.contains ("token"));
    REQUIRE_FALSE (text.contains ("password"));

    b.setStateInformation (mb.getData(), (int) mb.getSize());
    REQUIRE (b.getAPVTS().state[UiState::presetName].toString() == "MON PRESET");
    REQUIRE ((int) b.getAPVTS().state[UiState::paletteSlot] == 2);
}

TEST_CASE ("Régression NaN: résonance 0 / cutoff modulé vers le bas")
{
    SECTION ("résonance = 0")
    {
        Rig r;
        r.set (HarmoniaParams::IDs::filterResonance, 0.0f);
        r.noteOn (60);
        r.run (4);
    }

    SECTION ("cutoff bas + env -1 + LFO au max")
    {
        Rig r;
        r.set (HarmoniaParams::IDs::filterCutoff,     0.0f);   // 20 Hz
        r.set (HarmoniaParams::IDs::filterEnvAmount,  0.0f);   // -1
        r.set (HarmoniaParams::IDs::lfoToCutoff,      1.0f);
        r.set (HarmoniaParams::IDs::lfoRate,          1.0f);
        r.noteOn (60);
        r.run (20);
    }
}
namespace
{
    // un patch DX7 (INIT VOICE : une sinus) dont les contrôles partagés sont neutres, comme au chargement
    // d'un preset DX7 (PresetLoader::dx7NeutralValue)
    void neutralDx7 (Rig& r)
    {
        r.set (HarmoniaParams::IDs::ampRelease, 1.0f);
        r.set (HarmoniaParams::IDs::velocityToAmp, 0.0f);
        r.set (HarmoniaParams::IDs::engine, 1.0f);
    }

    std::vector<float> channel (Rig& r, int blocks, int ch)
    {
        std::vector<float> out;
        for (int i = 0; i < blocks; ++i)
        {
            r.proc.processBlock (r.buf, r.midi);
            r.midi.clear();
            out.insert (out.end(), r.buf.getReadPointer (ch), r.buf.getReadPointer (ch) + Rig::bs);
        }
        return out;
    }
}

TEST_CASE ("Mode DX7 : contrôles neutres, on entend le DX7 tel quel")
{
    Rig r;
    neutralDx7 (r);
    r.noteOn (69);
    const auto played = channel (r, 20, 0);

    harmonia::Dx7Voice voice;
    voice.prepare (Rig::sr);
    voice.start (harmonia::dx7InitPatch(), 69, 100.0 / 127.0);
    std::vector<float> dryL (played.size(), 0.0f), dryR (played.size(), 0.0f);
    voice.render (dryL.data(), dryR.data(), (int) dryL.size());

    // même son au retard près (lecture d'un échantillon d'avance, décimation de la voix) et au volume de sortie
    double best = 0.0;
    for (int lag = 0; lag <= 24; ++lag)
    {
        double xy = 0.0, xx = 0.0, yy = 0.0;
        for (size_t i = 4800; i + (size_t) lag < played.size(); ++i)
        {
            xy += (double) played[i + (size_t) lag] * dryL[i];
            xx += (double) dryL[i] * dryL[i];
            yy += (double) played[i + (size_t) lag] * played[i + (size_t) lag];
        }
        if (xx > 0.0 && yy > 0.0)
            best = std::max (best, xy / std::sqrt (xx * yy));
    }
    CHECK (best > 0.999);

    r.noteOff (69);
    r.run (40);
    CHECK (r.run (20) < 1e-9);   // la voix s'arrête avec le DX7, la Release longue ne la retient pas
}

TEST_CASE ("Mode DX7 : filtre, enveloppe, effets et unisson agissent sur le DX7")
{
    auto energy = [] (std::function<void (Rig&)> tweak, int blocks = 20)
    {
        Rig r;
        neutralDx7 (r);
        tweak (r);
        r.noteOn (81);
        return r.run (blocks);
    };
    const double neutral = energy ([] (Rig&) {});
    REQUIRE (neutral > 0.0);
    CHECK (energy ([] (Rig& r) { r.set (HarmoniaParams::IDs::filterCutoff, 0.05f); }) < neutral * 0.1);
    CHECK (energy ([] (Rig& r) { r.set (HarmoniaParams::IDs::ampAttack, 1.0f); }, 2) < neutral * 0.01);

    auto tail = [] (float reverbMix)
    {
        Rig r;
        neutralDx7 (r);
        r.set (HarmoniaParams::IDs::reverbMix, reverbMix);
        r.noteOn (69);
        r.run (10);
        r.noteOff (69);
        r.run (20);
        return r.run (20);
    };
    CHECK (tail (1.0f) > tail (0.0f) * 10.0 + 1e-9);

    auto stereo = [] (float voices)
    {
        Rig r;
        neutralDx7 (r);
        r.set (HarmoniaParams::IDs::unisonVoices, voices);
        r.set (HarmoniaParams::IDs::unisonDetune, 1.0f);
        r.set (HarmoniaParams::IDs::stereoWidth, 1.0f);
        r.noteOn (69);
        r.proc.processBlock (r.buf, r.midi);
        double diff = 0.0;
        for (int b = 0; b < 10; ++b)
        {
            r.proc.processBlock (r.buf, r.midi);
            for (int i = 0; i < Rig::bs; ++i)
                diff += std::abs (r.buf.getSample (0, i) - r.buf.getSample (1, i));
        }
        return diff;
    };
    CHECK (stereo (0.0f) < 1e-6);   // une voix : mono, comme le DX7
    CHECK (stereo (0.2f) > 1.0);    // plusieurs voix désaccordées et écartées : stéréo

    auto vibrato = [] (float depth)
    {
        Rig r;
        neutralDx7 (r);
        r.set (HarmoniaParams::IDs::lfoRate, 0.6f);   // ~4 Hz
        r.set (HarmoniaParams::IDs::lfoToPitch, depth);
        r.noteOn (69);
        const auto out = channel (r, 40, 0);
        // passages par zéro par tranche de 0,1 s : constants sans LFO, variables avec
        std::vector<int> counts;
        for (size_t s = 4800; s + 4800 <= out.size(); s += 4800)
        {
            int c = 0;
            for (size_t i = s + 1; i < s + 4800; ++i)
                c += (out[i - 1] < 0.0f) != (out[i] < 0.0f);
            counts.push_back (c);
        }
        return *std::max_element (counts.begin(), counts.end()) - *std::min_element (counts.begin(), counts.end());
    };
    CHECK (vibrato (0.0f) <= 2);
    CHECK (vibrato (0.8f) > 6);   // ~430 cents
}
