// Copyright (c) Johan Plus Kei, Kazufumi Nishida
// Processor-level tests: T1 bit-exact at defaults, latency 0, bypass, T8 mode snapshot + state round trip, locks, guide lamps, demo level, calibration.
#include "PluginProcessor.h"
#include <cstdio>
#include <random>
#include <string>

static int fails = 0;
#define CHECK(c, msg) do { const bool ok_ = (c); std::printf("  %-66s %s\n", msg, ok_ ? "OK" : "FAIL"); if (! ok_) ++fails; } while (0)

static void setP (ColorProcessor& p, const char* id, float plain)
{
    auto* q = p.apvts.getParameter (id);
    q->setValueNotifyingHost (q->convertTo0to1 (plain));
}
static juce::AudioBuffer<float> noise (int n, float amp, unsigned seed)
{
    std::mt19937 g (seed); std::uniform_real_distribution<float> d (-1.0f, 1.0f);
    juce::AudioBuffer<float> b (2, n);
    for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) b.setSample (c, i, d (g) * amp);
    return b;
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    const double fs = 48000.0;
    juce::MidiBuffer midi;
    auto process = [&] (ColorProcessor& p, juce::AudioBuffer<float>& io) { for (int pos = 0; pos + 256 <= io.getNumSamples(); pos += 256) { juce::AudioBuffer<float> blk (io.getArrayOfWritePointers(), 2, pos, 256); p.processBlock (blk, midi); } };

    std::printf ("T1 defaults are bit exact\n");
    {
        ColorProcessor p; p.setPlayConfigDetails (2, 2, fs, 256); p.prepareToPlay (fs, 256);
        auto in = noise (256 * 40, 0.5f, 1); auto out = in; process (p, out);
        bool same = true; for (int c = 0; c < 2; ++c) for (int i = 0; i < in.getNumSamples(); ++i) same &= (in.getSample (c, i) == out.getSample (c, i));
        CHECK (same, "drive 0, trim 0: output == input");
        CHECK (p.getLatencySamples() == 0, "latency 0");
    }
    std::printf ("Drive, mix and trim\n");
    {
        ColorProcessor p; p.setPlayConfigDetails (2, 2, fs, 256); p.prepareToPlay (fs, 256);
        setP (p, pid::drive, 12.0f);
        auto in = noise (48000 * 8, 0.25f, 2); auto out = in; process (p, out);
        const auto r = p.reading();
        CHECK (r.valid && r.addedDb > -25.0f, "added distortion is measured with drive on");
        setP (p, pid::trim, 6.0f); auto a = in; process (p, a); setP (p, pid::trim, 0.0f); auto b = in; process (p, b);
        const float d = juce::Decibels::gainToDecibels (a.getRMSLevel (0, 48000 * 6, 48000) / b.getRMSLevel (0, 48000 * 6, 48000));
        std::printf ("    trim +6 dB gives %.2f dB\n", d);
    }
    std::printf ("Bypass and mono input\n");
    {
        ColorProcessor p; p.setPlayConfigDetails (1, 2, fs, 256); p.prepareToPlay (fs, 256);
        setP (p, pid::drive, 24.0f); setP (p, pid::bypass, 1.0f);
        auto in = noise (256, 0.5f, 3); juce::AudioBuffer<float> io (2, 256); io.clear();
        for (int k = 0; k < 20; ++k) { io.copyFrom (0, 0, in, 0, 0, 256); p.processBlock (io, midi); }
        bool same = true; for (int i = 0; i < 256; ++i) same &= (io.getSample (0, i) == in.getSample (0, i));
        CHECK (same, "bypass passes the input unchanged");
    }
    std::printf ("T8 mode snapshot and state\n");
    {
        ColorProcessor p; p.setPlayConfigDetails (2, 2, fs, 256); p.prepareToPlay (fs, 256);
        setP (p, pid::drive, 9.0f); setP (p, pid::mix, 70.0f); setP (p, pid::type, 1.0f);
        p.setMode (jpk::lab::Mode::Lessons);
        CHECK (std::abs (p.apvts.getRawParameterValue (pid::drive)->load()) < 1e-3f, "Lessons starts at mission 9-1 start values (drive 0)");
        setP (p, pid::drive, 4.0f);
        p.setMode (jpk::lab::Mode::MyMix);
        CHECK (std::abs (p.apvts.getRawParameterValue (pid::drive)->load() - 9.0f) < 0.11f && std::abs (p.apvts.getRawParameterValue (pid::mix)->load() - 70.0f) < 0.2f
            && p.apvts.getRawParameterValue (pid::type)->load() > 0.5f, "My Mix values come back after Lessons");
        juce::MemoryBlock mb; p.setMode (jpk::lab::Mode::Lessons); p.getStateInformation (mb);
        ColorProcessor q; q.setPlayConfigDetails (2, 2, fs, 256); q.prepareToPlay (fs, 256);
        q.setStateInformation (mb.getData(), (int) mb.getSize());
        CHECK (q.isMyMix(), "a saved Lessons session opens in My Mix (DAW)");
        CHECK (std::abs (q.apvts.getRawParameterValue (pid::drive)->load() - 9.0f) < 0.11f, "and your values are restored");
    }
    std::printf ("Guide lamps\n");
    {
        ColorProcessor p; p.setPlayConfigDetails (2, 2, fs, 256); p.prepareToPlay (fs, 256);
        auto g0 = p.guideItems();
        CHECK (! g0.empty() && g0[0].lamp == jpk::lab::Lamp::Off, "drive 0: no lamp");
        setP (p, pid::drive, 30.0f);
        auto in = noise (48000 * 8, 0.5f, 4); process (p, in);
        auto g1 = p.guideItems();
        CHECK (g1[0].lamp == jpk::lab::Lamp::Red, "heavy drive: added distortion lamp red");
    }

    std::printf ("Lessons\n");
    auto runSec = [&] (ColorProcessor& p, double sec) { juce::AudioBuffer<float> b (2, 256); for (int k = 0; k < (int) (sec * fs / 256); ++k) { b.clear(); p.processBlock (b, midi); } return b; };
    auto fresh = [&] (ColorProcessor& p, int mission) { p.setPlayConfigDetails (2, 2, fs, 256); p.prepareToPlay (fs, 256); p.setMode (jpk::lab::Mode::Lessons); p.setMission (mission); };
    {
        ColorProcessor p; fresh (p, 0);
        CHECK (runSec (p, 0.2).getMagnitude (0, 256) == 0.0f, "stopped: silence");
        p.setPlaying (true); CHECK (runSec (p, 8.0).getNumChannels() == 2 && p.reading().valid, "playing: meter has numbers");
        CHECK (! p.toolFree (pid::type) && p.toolFree (pid::drive) && ! p.toolFree (pid::mix), "9-1: type and mix locked, drive free");
        auto ad = [&] (float typeParam) { ColorProcessor q; fresh (q, 0); setP (q, pid::drive, 9.0f); setP (q, pid::type, typeParam); q.setPlaying (true); runSec (q, 8.0); return q.reading().addedDb; };
        CHECK (std::abs (ad (0.0f) - ad (1.0f)) < 1.0e-4f, "locked type cannot be changed");
    }
    // Demo level: every mission x style stays under peak -6 dBFS and average -18 dBFS (measured on the processed-off input)
    {
        float worstPk = -99.0f, worstAvg = -99.0f;
        for (int mi = 0; mi < 4; ++mi) for (int st = 0; st < 5; ++st)
        {
            ColorProcessor p; fresh (p, mi); p.setStyle (st); p.setPlaying (true); setP (p, pid::bypass, 1.0f);
            jpk::lab::demolevel::Meter m (fs); juce::AudioBuffer<float> b (2, 256);
            for (int k = 0; k < (int) (fs * 12 / 256); ++k) { b.clear(); p.processBlock (b, midi); if (k > (int) (fs * 1 / 256)) for (int i = 0; i < 256; ++i) m.push (b.getSample (0, i), b.getSample (1, i)); }
            worstPk = std::max (worstPk, m.peakDb()); worstAvg = std::max (worstAvg, m.rmsDb());
        }
        std::printf ("    worst peak %.2f dBFS, worst average %.2f dBFS\n", worstPk, worstAvg);
        CHECK (worstPk <= -5.9f && worstAvg <= -17.9f, "Demo level rule (peak <= -6, average <= -18 dBFS)");
    }
    // calibration sweeps: drive -> added distortion / level diff (printed)
    for (int mi = 0; mi < 4; ++mi)
    {
        std::printf ("  sweep mission %s: drive -> added dB / level diff dB / even-odd / dry match (Mix per mission start)\n", cm::missionAt (mi).code);
        for (int st = 0; st < 5; ++st)
        {
            ColorProcessor p; fresh (p, mi); p.setStyle (st); p.setLevel (2); p.setPlaying (true);
            std::string row = "    style " + std::to_string (st) + ":";
            for (float d : { 3.0f, 6.0f, 9.0f, 12.0f, 18.0f, 24.0f })
            {
                if (p.toolFree (pid::drive)) setP (p, pid::drive, d);
                runSec (p, 9.0); const auto r = p.reading();
                char b[96]; std::snprintf (b, sizeof b, "  %.0f:%.1f/%.1f/%.0f/%.3f", d, r.addedDb, p.levelDiffDb(), p.evenOddDb(), r.corr); row += b;
            }
            std::printf ("%s\n", row.c_str());
        }
    }
    std::printf ("Calibration: every mission has an answer (advanced tolerance) and the start state does not pass\n");
    for (int mi = 0; mi < 4; ++mi)
    {
        const auto& ms = cm::missionAt (mi);
        for (int st = 0; st < 5; ++st)
        {
            ColorProcessor p; fresh (p, mi); p.setStyle (st); p.setLevel (2); p.setPlaying (true);
            runSec (p, 12.0);
            const auto s0 = p.currentScore();
            const bool startPasses = s0.valid && s0.passed;
            float best = 0.0f; juce::String how;
            setP (p, pid::bypass, 1.0f); runSec (p, 1.0); setP (p, pid::bypass, 0.0f);   // the Bypass comparison counts as done
            auto tryNow = [&] (const juce::String& d)
            {   // trim is chosen so that the level difference is 0 (the answer's last step), then judged
                runSec (p, 9.0);
                const float ld = p.levelDiffDb(); if (p.toolFree (pid::trim)) { setP (p, pid::trim, juce::jlimit (-12.0f, 12.0f, -ld + p.apvts.getRawParameterValue (pid::trim)->load())); runSec (p, 10.0); }
                const auto s = p.currentScore(); if (s.valid && s.score > best) { best = s.score; how = d + " trim " + juce::String (p.apvts.getRawParameterValue (pid::trim)->load(), 1); }
            };
            if (mi == 2) { for (float mx : { 100.0f, 80.0f, 60.0f, 50.0f, 40.0f, 30.0f, 20.0f }) { setP (p, pid::mix, mx); tryNow ("mix " + juce::String (mx, 0)); } }
            else for (float d = 2.0f; d <= 24.0f; d += 2.0f) { setP (p, pid::drive, d); tryNow ("drive " + juce::String (d, 0)); }
            std::printf ("    %s style %d: start passes=%d, best %.0f (%s)\n", ms.code, st, (int) startPasses, best, how.toRawUTF8());
            CHECK (! startPasses && best >= 60.0f, (juce::String (ms.code) + " style " + juce::String (st) + ": start fails, an answer passes").toRawUTF8());
        }
    }
    std::printf (fails == 0 ? "\nALL OK\n" : "\n%d FAILED\n", fails);
    return fails == 0 ? 0 : 1;
}
