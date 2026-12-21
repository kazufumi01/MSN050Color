// Copyright (c) Johan Plus Kei, Kazufumi Nishida
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "MeterDSP.h"
#include "SatCore.h"
#include "SpectrumAnalyzer.h"
#include "DemoLevel.h"
#include "LevelMatch.h"
#include "LabMission.h"
#include "MyMix.h"
#include "StemSynth.h"
#include "Missions.h"

namespace pid
{
static const char* drive    = "drive";
static const char* type     = "type";
static const char* mix      = "mix";
static const char* trim     = "trim";
static const char* bypass   = "bypass";
static const char* matchLvl = "matchLvl";
}

class ColorProcessor : public juce::AudioProcessor
{
public:
    ColorProcessor();
    ~ColorProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    juce::ValueTree uiState { "UI" };

    // My Mix = a real saturator on your own track. Lessons = the 4 missions on a built-in demo loop.
    jpk::lab::Mode getMode() const { return modeA.load() == 0 ? jpk::lab::Mode::MyMix : jpk::lab::Mode::Lessons; }
    bool isMyMix() const { return modeA.load() == 0; }
    void setMode (jpk::lab::Mode m);
    int getRole() const { return (int) uiState.getProperty ("role", 0); }
    void setRole (int r) { uiState.setProperty ("role", juce::jlimit (0, jpk::lab::kNumRoles - 1, r), nullptr); }
    std::vector<jpk::lab::GuideItem> guideItems() const;
    std::atomic<bool> compareHeld { false };

    bool isJapanese() const { return (bool) uiState.getProperty ("ja", true); }
    void setJapanese (bool ja) { uiState.setProperty ("ja", ja, nullptr); }

    // ---- Lessons ----
    int getMission() const { return missionA.load(); }
    void setMission (int idx);
    int getStyle() const { return styleA.load(); }
    void setStyle (int s);
    void retry();
    int getLevel() const { return jpk::lab::clampLevel ((int) uiState.getProperty ("level", 0)); }
    void setLevel (int l) { uiState.setProperty ("level", jpk::lab::clampLevel (l), nullptr); hasJudged = false; }
    bool isPlaying() const { return playing.load(); }
    // SOURCE (Lessons): DEMO = the built-in loop, TRACK = the DAW input. AUTO: when the host starts playing, the demo stops and TRACK is used.
    // The host play state comes from AudioPlayHead::getPosition()->getIsPlaying(). Not verified in Ableton Live yet.
    bool isTrackSource() const { return trackSrc.load(); }
    void setTrackSource (bool t) { if (t) playing = false; trackSrc = t; hasJudged = false; }
    bool isAutoSource() const { return autoSrc.load(); }
    void setAutoSource (bool a) { autoSrc = a; uiState.setProperty ("autoSrc", a, nullptr); }
    bool isHostPlaying() const { return hostPlaying.load(); }
    void setPlaying (bool p) { if (p) trackSrc = false; if (p && ! playing.load()) restartDemo = true; playing = p; }   // pressing PLAY means DEMO
    const cm::Mission& mission() const { return cm::missionAt (getMission()); }
    bool toolFree (const char* id) const;
    jpk::lab::ScoreResult currentScore() const;
    void judge();
    jpk::lab::ScoreResult judged; bool hasJudged = false;
    bool judgedStale = false, revealed = false;
    double judgePendingAt = 0.0, lastToolChange = 0.0;
    bool isLiveScore() const { return (bool) uiState.getProperty ("liveScore", false); }
    void setLiveScore (bool b) { uiState.setProperty ("liveScore", b, nullptr); }
    jpk::lab::HintLadder hints;
    void openHint();
    jpk::lab::Progress& getProgress() { return progress; }
    bool bypassWasUsed() const { return bypassUsed.load(); }
    float levelDiffDb() const { return levelDiff.load(); }   // dB, out − in, K-weighted, over exactly one loop of the demo
    bool levelDiffValid() const { return levelFilled.load() >= synth.loopLength(); }
    float effective2 (const char* id) const { return effective (id); }   // the value the audio uses (locks applied)

    /** Message thread: the latest numbers (about 10 per second, over the last 6 s). */
    struct Reading { bool valid = false; float addedDb = -120.0f, lowDiffDb = 0.0f, corr = 1.0f; };
    Reading reading() const
    {
        Reading r; { const juce::SpinLock::ScopedLockType sl (readLock); r = lastReading; }
        if (r.valid && ! signalInWindow()) r.valid = false;
        return r;
    }
    bool signalInWindow() const { return inRms.load() > -70.0f; }
    float inRmsDb() const { return inRms.load(); }
    float outRmsDb() const { return outRms.load(); }
    float vuDb() const { return vuLevel.load(); }
    float vuInDb() const { return vuInLevel.load(); }
    /** Test-tone harmonics (H2..H8 in dB re H1) and Even − Odd (dB) for the current Type and Drive (cached; message thread). */
    const std::vector<double>& toneHarmonics() const { refreshTone(); return toneH; }
    float evenOddDb() const { refreshTone(); return toneEO; }
    bool evenOddValid() const { return effective (pid::drive) >= 0.5f; }
    static constexpr int kPts = jpk::SpectrumAnalyzer::kPoints;
    void copySpectra (std::array<float, kPts>& in, std::array<float, kPts>& out) const { anIn.points (in); anOut.points (out); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    float effective (const char* id) const;
    void resetTools();
    void renderDemo (int n);
    void pushLevels (int n);
    void refreshTone() const;
    void measureLoopLevel (int n);
    void computeDemoGains();

    std::atomic<int> modeA { 0 }, missionA { 0 }, styleA { 0 };
    double sr = 48000.0;
    std::unique_ptr<jpk::sat::Core> core;
    jpk::sat::AddedMeter addMeter { 48000.0 };
    std::array<jpk::sat::Sums, 64> blocks {}; int blockPos = 0; jpk::sat::Sums window; int blockCount = 0;
    jpk::LevelMatch lm;
    juce::AudioBuffer<float> inBuf, outBuf, demoBuf;
    float trimGain = 1.0f;
    int sinceReading = 0;
    mutable juce::SpinLock readLock;
    Reading lastReading;
    std::atomic<float> inRms { -90.0f }, outRms { -90.0f }, vuLevel { -90.0f }, vuInLevel { -90.0f };
    double msIn = 0.0, msOut = 0.0;
    meter::VU vuOutL, vuOutR, vuInL, vuInR;   // needle: 300 ms mechanical VU model (MeterDSP)
    jpk::SpectrumAnalyzer anIn, anOut; std::vector<float> monoIn, monoOut;
    StemSynth synth;
    std::array<std::array<float, 16>, StemSynth::kNumVariations> demoGain {};   // per style, per stem mask: the Demo level rule (DemoLevel.h)
    std::atomic<bool> trackSrc { false }, autoSrc { true }, hostPlaying { false }, hostWasPlaying { false };
    std::atomic<bool> playing { false }, restartDemo { false }, bypassUsed { false }, resetPending { false };
    float fade = 0.0f;
    std::vector<double> ringA, ringB; double sumA = 0.0, sumB = 0.0; int ringPos = 0;
    std::atomic<int> levelFilled { 0 }; std::atomic<float> levelDiff { 0.0f };
    meter::KWeighting kwIn[2], kwOut[2];
    void resetLoopLevel() { std::fill (ringA.begin(), ringA.end(), 0.0); std::fill (ringB.begin(), ringB.end(), 0.0); sumA = sumB = 0.0; ringPos = 0; levelFilled = 0; levelDiff = 0.0f; for (int c = 0; c < 2; ++c) { kwIn[c].reset(); kwOut[c].reset(); } }
    mutable int toneKey = -1; mutable std::vector<double> toneH; mutable float toneEO = 0.0f;
    jpk::lab::Progress progress { uiState, "MSN050Color" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ColorProcessor)
};
