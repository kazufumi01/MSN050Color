// Copyright (c) Johan Plus Kei, Kazufumi Nishida
#pragma once
// MSN050 Color UI in the JPK "Flat Instrument" design (jpk-lab-core JpkFlat.h / JpkTokens.h, spec ~/Developer/_design/jpk-component-spec-v1.md).
//   top bar | left: mission / source / listen | centre: level graph + vertical meters, bus EQ response, dials | right: VU, readout, judge.
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "SpectrumAnalyzer.h"
#include "JpkFlat.h"
#include "ScalingEditor.h"

/** Spectrum of the material (1/6 octave): before (grey) and after (cyan). */
class SpectrumView : public juce::Component
{
public:
    explicit SpectrumView (ColorProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void update() { proc.copySpectra (inPts, outPts); repaint(); }
private:
    ColorProcessor& proc;
    std::array<float, ColorProcessor::kPts> inPts {}, outPts {};
};

/** Transfer curve (left) and the harmonics of a test tone (right: even = amber, odd = cyan). */
class CurveHarmView : public juce::Component
{
public:
    explicit CurveHarmView (ColorProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    ColorProcessor& proc;
};

class ColorView : public juce::Component, private juce::Timer
{
public:
    explicit ColorView (ColorProcessor&);
    ~ColorView() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void tickForSnapshot() { timerCallback(); }
    void previewHelp (int i) { juce::Component* t[] { &helpBtn, &matchBtn, knobs[0].get(), &judgeBtn }; help.previewFor (*t[juce::jlimit (0, 3, i)]); }   // screenshots

    ZoomButton zoom;
    std::function<void (int, int)> onBaseSizeChanged;
    static constexpr int kW = 1400, kH = 860;

private:
    void timerCallback() override;
    void refreshTexts();
    void refreshPicker();
    void applyMode();
    void judge();
    float toolsHash() const;
    bool ja() const { return proc.isJapanese(); }
    juce::String tr (const char* j, const char* e) const { return juce::String::fromUTF8 (ja() ? j : e); }
    void paintLeftLesson (juce::Graphics&);
    void paintLeftMyMix (juce::Graphics&);
    void paintVU (juce::Graphics&);
    void paintReadout (juce::Graphics&);
    void paintJudge (juce::Graphics&);
    void paintGuide (juce::Graphics&);
    void paintDialsPanel (juce::Graphics&);
    juce::String helpTextFor (const juce::String&) const;
    void setupHelp();
    juce::String criteriaName (const juce::String&) const;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    const jpk::lab::ScoreResult& shownScore() const { return proc.isLiveScore() ? score : proc.judged; }
    bool scoreVisible() const { return proc.isLiveScore() || proc.hasJudged; }

    ColorProcessor& proc;
    jpk::flat::FlatLookAndFeel lnf;   // before the child components so it outlives them
    SpectrumView spec; CurveHarmView curve;

    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using FB = jpk::flat::FlatButton;
    using AK = jpk::flat::ArcKnob;
    std::array<std::unique_ptr<AK>, 3> knobs;
    std::array<std::unique_ptr<SA>, 3> knobAtt;
    FB typeBtn[2] { { "TAPE" }, { "TUBE" } };
    FB bypassBtn { "BYPASS" }, matchBtn { "LEVEL MATCH" };
    std::unique_ptr<BA> bypassAtt;

    jpk::flat::LessonPicker picker;
    FB prevBtn { "", FB::Skin::Bar }, nextBtn { "", FB::Skin::Bar }, retryBtn { "RETRY", FB::Skin::Bar }, langBtn { "EN", FB::Skin::Bar };
    FB modeLessonBtn { "LESSON", FB::Skin::Bar }, modeMyBtn { "MY MIX", FB::Skin::Bar };
    FB levelBtn[3] { { "BEG", FB::Skin::Bar }, { "INT", FB::Skin::Bar }, { "ADV", FB::Skin::Bar } };
    FB stopBtn { "", FB::Skin::Hot }, demoBtn { "DEMO", FB::Skin::Hot }, trackBtn { "TRACK" }, songBtn { "" };
    FB hintBtn { "HINT" }, compareBtn { "HOLD: HEAR INPUT" }, roleBtn { "" };
    FB judgeBtn { "JUDGE" }, revealBtn { "ANSWER", FB::Skin::Outline }, liveBtn { "LIVE SCORE" };
    FB  helpBtn { "HELP" }, vuBtn[2] { { "IN" }, { "OUT" } };
    jpk::flat::CreditLabel credit;
    jpk::flat::HelpBubble help;

    bool curveShown = true, helpOn = true;
    int vuSrc = 1;   // vuSrc: 0 IN, 1 OUT, 2 GR
    std::vector<std::pair<juce::Rectangle<int>, juce::String>> helpCells;
    float vuShown = -72.0f;

    std::vector<jpk::lab::GuideItem> guide;
    int lastMode = -1, lastMission = -1;
    int sepX[4] {};
    // areas
    juce::Rectangle<int> barArea, cardArea, dialsArea, vuArea, readoutArea, judgeArea;
    // left card pieces (filled in resized)
    juce::Rectangle<int> codeR, titleR, missionLabelR, stepR[4], critR, sourceLabelR, autoR, listenLabelR, hintTextR, progLabelR, progBarR, roleLabelR, checkR, descR;
    ColorProcessor::Reading reading;
    jpk::lab::ScoreResult score;
    float lastHash = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ColorView)
};

class ColorEditor : public ScalingEditor<ColorView, ColorProcessor>
{
public:
    explicit ColorEditor (ColorProcessor& p) : ScalingEditor (p, ColorView::kW, ColorView::kH, "MSN050Color") {}
    void tickForSnapshot() { getView().tickForSnapshot(); }
    void previewHelp (int i) { getView().previewHelp (i); }
};
