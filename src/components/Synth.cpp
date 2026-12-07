#include "Synth.h"

#include <algorithm>
#include <cmath>

HarmoniaVoice::HarmoniaVoice (const HarmoniaPatches& sharedPatches, std::uint64_t voiceSeed, SampleLibrary* library)
    : patches (sharedPatches), samples (library), seed (voiceSeed)
{
}

void HarmoniaVoice::prepare (double sampleRate, int samplesPerBlock, int)
{
    analog.prepare (sampleRate);
    for (auto& v : dx7)
        v.prepare (sampleRate);
    left.assign ((size_t) juce::jmax (1, samplesPerBlock), 0.0f);
    right.assign ((size_t) juce::jmax (1, samplesPerBlock), 0.0f);
    sourceL.assign ((size_t) harmonia::Dx7Voice::blockSize + 1, 0.0f);
    sourceR.assign ((size_t) harmonia::Dx7Voice::blockSize + 1, 0.0f);
    mono.assign ((size_t) harmonia::Dx7Voice::blockSize, 0.0f);
}

bool HarmoniaVoice::canPlaySound (juce::SynthesiserSound* sound)
{
    return dynamic_cast<HarmoniaSound*> (sound) != nullptr;
}

void HarmoniaVoice::startNote (int midiNoteNumber, float velocity, juce::SynthesiserSound*, int)
{
    const double v = juce::jlimit (0.0f, 1.0f, velocity);
    playingDx7 = patches.dx7Mode;
    ++notesPlayed;
    if (playingDx7)
    {
        // the unison and width of the shown controls: several DX7 voices, detuned and spread as the analog
        // engine spreads its oscillators (no drift: a DX7 does not drift)
        using namespace HarmoniaCharter::analog;
        const auto& p = patches.analog;
        dx7Count = juce::jlimit (1, harmonia::AnalogVoice::maxUnison, (int) std::lround (p[(size_t) unison_voices]));
        const double width = juce::jlimit (0.0, 1.0, p[(size_t) stereo_width]);
        const double norm = 1.0 / std::sqrt ((double) dx7Count);
        for (int u = 0; u < harmonia::AnalogVoice::maxUnison; ++u)
        {
            const auto k = (size_t) u;
            if (u >= dx7Count)
            {
                dx7[k].kill();
                continue;
            }
            const double pos = dx7Count > 1 ? 2.0 * u / (dx7Count - 1) - 1.0 : 0.0;
            const double angle = (juce::jlimit (-1.0, 1.0, pos * width) + 1.0) * juce::MathConstants<double>::pi / 4.0;
            dx7GainL[k] = std::cos (angle) * std::sqrt (2.0) * norm;
            dx7GainR[k] = std::sin (angle) * std::sqrt (2.0) * norm;
            dx7Cents[k] = pos * p[(size_t) unison_detune];
            dx7[k].start (patches.dx7, midiNoteNumber, v);
        }
        lastL = lastR = 0.0f;
        analog.startExternal (patches.analog, midiNoteNumber, v, seed * 0x9E3779B97F4A7C15ULL + notesPlayed);
    }
    else
    {
        for (auto& d : dx7)
            d.kill();
        // the sample source: the recording of the patch's instrument for this note, when it is decoded already
        harmonia::SampleNote sample;
        using namespace HarmoniaCharter::analog;
        const int choice = (int) std::lround (patches.analog[(size_t) sample_instrument]);
        if (samples != nullptr && choice > 0 && patches.analog[(size_t) sample_level] > 0.0)
            sample = harmonia::SampleNote::make (samples->get (choice), midiNoteNumber, (int) std::lround (v * 127.0),
                                                 notesPlayed);
        analog.start (patches.analog, midiNoteNumber, v, seed * 0x9E3779B97F4A7C15ULL + notesPlayed, std::move (sample));
    }
}

void HarmoniaVoice::stopNote (float, bool allowTailOff)
{
    if (allowTailOff)
    {
        analog.release();
        for (auto& d : dx7)
            d.release();
    }
    else
    {
        analog.kill();
        for (auto& d : dx7)
            d.kill();
        clearCurrentNote();
    }
}

void HarmoniaVoice::renderNextBlock (juce::AudioBuffer<float>& buffer, int startSample, int numSamples)
{
    auto isActive = [this] { return playingDx7 ? dx7Playing() : analog.isActive(); };
    if (! isActive())
        return;

    const int channels = buffer.getNumChannels();
    const int chunkSize = (int) left.size();

    if (chunkSize <= 0 || numSamples <= 0)
        return;   // voix pas préparée : la boucle ci-dessous n'avancerait jamais

    for (int done = 0; done < numSamples && isActive(); done += chunkSize)
    {
        const int n = std::min (chunkSize, numSamples - done);
        std::fill (left.begin(), left.begin() + n, 0.0f);
        std::fill (right.begin(), right.begin() + n, 0.0f);
        if (playingDx7)
            renderDx7 (left.data(), right.data(), n);
        else
            analog.render (patches.analog, left.data(), right.data(), n);

        if (channels >= 2)
        {
            buffer.addFrom (0, startSample + done, left.data(), n);
            buffer.addFrom (1, startSample + done, right.data(), n);
        }
        else if (channels == 1)
        {
            buffer.addFrom (0, startSample + done, left.data(), n, 0.5f);
            buffer.addFrom (0, startSample + done, right.data(), n, 0.5f);
        }
    }

    if (! isActive())
        clearCurrentNote();
}

bool HarmoniaVoice::dx7Playing() const noexcept
{
    // the note ends with the DX7's own envelopes, or earlier when the shown Release is shorter
    if (! analog.isActive())
        return false;
    for (int u = 0; u < dx7Count; ++u)
        if (dx7[(size_t) u].isActive())
            return true;
    return false;
}

void HarmoniaVoice::renderDx7 (float* outLeft, float* outRight, int numSamples) noexcept
{
    const auto& p = patches.analog;
    for (int done = 0; done < numSamples && dx7Playing();)
    {
        // one msfa block at a time, so the LFO and the pitch envelope retune the DX7 voices as msfa reads them
        const int n = std::min (harmonia::Dx7Voice::blockSize, numSamples - done);
        const double semis = analog.pitchModulation (p);
        std::fill (sourceL.begin(), sourceL.end(), 0.0f);
        std::fill (sourceR.begin(), sourceR.end(), 0.0f);
        sourceL[0] = lastL;
        sourceR[0] = lastR;
        for (int u = 0; u < dx7Count; ++u)
        {
            auto& voice = dx7[(size_t) u];
            if (! voice.isActive())
                continue;
            voice.setTuneCents (semis * 100.0 + dx7Cents[(size_t) u]);
            std::fill (mono.begin(), mono.begin() + n, 0.0f);
            voice.renderMono (mono.data(), n);
            for (int i = 0; i < n; ++i)
            {
                sourceL[(size_t) i + 1] += (float) (mono[(size_t) i] * dx7GainL[(size_t) u]);
                sourceR[(size_t) i + 1] += (float) (mono[(size_t) i] * dx7GainR[(size_t) u]);
            }
        }
        // the voice reads sample i and halfway to i + 1: the DX7 is heard one output sample late
        analog.renderExternal (p, sourceL.data(), sourceR.data(), outLeft + done, outRight + done, n);
        lastL = sourceL[(size_t) n];
        lastR = sourceR[(size_t) n];
        done += n;
    }
    if (! dx7Playing())
    {
        analog.kill();
        for (auto& d : dx7)
            d.kill();
    }
}
