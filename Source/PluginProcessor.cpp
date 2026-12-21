// Copyright (c) Johan Plus Kei, Kazufumi Nishida
#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

ColorProcessor::ColorProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    modeA = (int) jpk::lab::ModePrefs::startMode (wrapperType == wrapperType_Standalone);
    uiState.setProperty ("mode", modeA.load(), nullptr);
}

APVTS::ParameterLayout ColorProcessor::createLayout()
{
    using namespace juce;
    APVTS::ParameterLayout l;
    auto lab = [] (const char* u) { return AudioParameterFloatAttributes().withLabel (u); };
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::drive, 1 }, "Drive", NormalisableRange<float> (0.0f, 36.0f, 0.1f), 0.0f, lab ("dB")));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { pid::type, 1 }, "Type", StringArray { "Tape", "Tube" }, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::mix, 1 }, "Mix", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, lab ("%")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::trim, 1 }, "Trim", NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f, lab ("dB")));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { pid::bypass, 1 }, "Bypass", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { pid::matchLvl, 1 }, "Match Level", true));
    return l;
}

bool ColorProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && (l.getMainInputChannelSet() == juce::AudioChannelSet::stereo() || l.getMainInputChannelSet() == juce::AudioChannelSet::mono());
}

bool ColorProcessor::toolFree (const char* id) const
{
    if (isMyMix()) return true;
    const auto& m = mission(); const juce::String s (id);
    if (s == pid::drive) return m.freeDrive;
    if (s == pid::type)  return m.freeType;
    if (s == pid::mix)   return m.freeMix;
    if (s == pid::trim)  return m.freeTrim;
    return true;
}

// the value the audio uses: in Lessons a locked tool is held at the mission value, whatever the host or the knob says
float ColorProcessor::effective (const char* id) const
{
    const float v = apvts.getRawParameterValue (id)->load();
    if (isMyMix()) return v;
    const auto& m = mission(); const juce::String s (id);
    if (s == pid::drive && ! m.freeDrive) return m.drive;
    if (s == pid::type  && ! m.freeType)  return (float) m.type;
    if (s == pid::mix   && ! m.freeMix)   return m.mix;
    if (s == pid::trim  && ! m.freeTrim)  return m.trim;
    return v;
}

void ColorProcessor::computeDemoGains()
{
    // Demo level rule (DemoLevel.h): average -18 dBFS and peak -6 dBFS at most, per style and per stem combination used by the missions.
    for (int v = 0; v < StemSynth::kNumVariations; ++v)
    {
        synth.setVariation (v); synth.resetPosition();
        const int len = synth.loopLength();
        for (const auto& m : cm::missions())
        {
            jpk::lab::demolevel::Meter dm (sr);
            float l[4], r[4];
            for (int i = 0; i < len; ++i)
            {
                synth.getSampleFrame (i, l, r);
                float sl = 0.0f, sr_ = 0.0f;
                for (int s = 0; s < 4; ++s) if (m.stems & (1u << s)) { sl += l[s]; sr_ += r[s]; }
                dm.push (sl, sr_);
            }
            demoGain[(size_t) v][m.stems] = dm.gain();
        }
    }
    synth.setVariation (getStyle()); synth.resetPosition();
}

void ColorProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    for (auto* v : { &vuOutL, &vuOutR, &vuInL, &vuInR }) v->prepare (sampleRate);
    sr = sampleRate;
    core = std::make_unique<jpk::sat::Core> (sr);
    core->set ((jpk::sat::Type) (int) effective (pid::type), effective (pid::drive), effective (pid::mix));
    addMeter = jpk::sat::AddedMeter (sr);
    window = {}; blocks.fill ({}); blockPos = 0; blockCount = 0;
    lm.prepare (sr);
    anIn.prepare (sr, 0.5); anOut.prepare (sr, 0.5);
    const int n = std::max (16, samplesPerBlock);
    inBuf.setSize (2, n); outBuf.setSize (2, n); demoBuf.setSize (2, n);
    monoIn.assign ((size_t) n, 0.0f); monoOut.assign ((size_t) n, 0.0f);
    trimGain = juce::Decibels::decibelsToGain (effective (pid::trim));
    synth.prepare (sr); synth.setVariation (getStyle());
    computeDemoGains();
    ringA.assign ((size_t) (sr * 6.5), 0.0); ringB.assign ((size_t) (sr * 6.5), 0.0);
    for (int c = 0; c < 2; ++c) { kwIn[c].prepare (sr); kwOut[c].prepare (sr); }
    resetLoopLevel();
    fade = 0.0f; bypassUsed = false; sinceReading = 0;
}

void ColorProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int nCh = buffer.getNumChannels();
    if (core == nullptr || n > inBuf.getNumSamples()) return;   // host sent a bigger block than announced: stay safe and pass through

    const bool lessons = ! isMyMix();
    {   // host transport (AUTO): the host starts playing -> stop the demo and listen to the track
        bool hp = false;
        if (auto* ph = getPlayHead()) if (auto pos = ph->getPosition()) hp = pos->getIsPlaying();
        hostPlaying = hp;
        if (hp && ! hostWasPlaying.load() && lessons && autoSrc.load()) { playing = false; trackSrc = true; }
        hostWasPlaying = hp;
    }
    const bool useDemo = lessons && ! trackSrc.load();
    if (useDemo)
    {
        renderDemo (n);
        if (! playing.load() && fade <= 0.0f) { buffer.clear(); return; }
        for (int c = 0; c < 2; ++c) inBuf.copyFrom (c, 0, demoBuf, c, 0, n);
    }
    else
    {   // mono in is duplicated to both sides
        inBuf.copyFrom (0, 0, buffer, 0, 0, n);
        inBuf.copyFrom (1, 0, buffer, nCh > 1 ? 1 : 0, 0, n);
    }

    const bool bypass = apvts.getRawParameterValue (pid::bypass)->load() > 0.5f;
    if (lessons && bypass) bypassUsed = true;
    for (int c = 0; c < 2; ++c) outBuf.copyFrom (c, 0, inBuf, c, 0, n);
    if (! bypass)
    {
        core->set ((jpk::sat::Type) (int) effective (pid::type), effective (pid::drive), effective (pid::mix));
        core->process (outBuf.getWritePointer (0), outBuf.getWritePointer (1), n);
        // trim: 20 ms one-pole smoothing; exactly 1.0 (no multiplication) when it is 0 dB
        const float target = juce::Decibels::decibelsToGain (effective (pid::trim));
        const float a = (float) std::exp (-1.0 / (0.020 * sr));
        if (trimGain != 1.0f || target != 1.0f)
        {
            auto* l = outBuf.getWritePointer (0); auto* r = outBuf.getWritePointer (1);
            for (int i = 0; i < n; ++i) { trimGain = target + a * (trimGain - target); l[i] *= trimGain; r[i] *= trimGain; }
            if (std::abs (trimGain - target) < 1.0e-6f) trimGain = target;
        }
    }

    pushLevels (n);
    sinceReading += n;
    if (sinceReading >= (int) (sr * 0.1))
    {
        sinceReading = 0;
        const auto s = addMeter.take();
        window += s; window -= blocks[(size_t) blockPos]; blocks[(size_t) blockPos] = s; blockPos = (blockPos + 1) % 64;
        // (the ring holds 64 blocks ≈ 6.4 s; the oldest is dropped as the newest comes in)
        blockCount = std::min (64, blockCount + 1);
        Reading r; r.valid = window.valid() && ! bypass; r.addedDb = (float) window.addedDb(); r.lowDiffDb = (float) window.lowDiffDb(); r.corr = (float) window.correlation();
        const juce::SpinLock::ScopedTryLockType tl (readLock);
        if (tl.isLocked()) lastReading = r;
    }
    if (lessons && bypass) resetLoopLevel();
    else if (lessons) measureLoopLevel (n);

    if (compareHeld.load() && ! bypass && ! lessons)   // the input, brought to the loudness of the output so that "louder" does not win
    {
        lm.measure (outBuf, inBuf, 2, n);
        lm.apply (inBuf, 2, n, apvts.getRawParameterValue (pid::matchLvl)->load() > 0.5f);
        for (int c = 0; c < nCh; ++c) buffer.copyFrom (c, 0, inBuf, std::min (c, 1), 0, n);
    }
    else
        for (int c = 0; c < nCh; ++c) buffer.copyFrom (c, 0, outBuf, std::min (c, 1), 0, n);
}

static const std::initializer_list<const char*> kToolIds { pid::drive, pid::type, pid::mix, pid::trim, pid::bypass };

void ColorProcessor::pushLevels (int n)
{
    auto* il = inBuf.getReadPointer (0); auto* ir = inBuf.getReadPointer (1);
    auto* ol = outBuf.getReadPointer (0); auto* orr = outBuf.getReadPointer (1);
    const double kSlow = 1.0 - std::exp (-1.0 / (0.300 * sr));
    for (int i = 0; i < n; ++i)
    {
        const double pi = 0.5 * ((double) il[i] * il[i] + (double) ir[i] * ir[i]), po = 0.5 * ((double) ol[i] * ol[i] + (double) orr[i] * orr[i]);
        msIn += (pi - msIn) * kSlow; msOut += (po - msOut) * kSlow;
        vuInL.process (il[i]); vuInR.process (ir[i]); vuOutL.process (ol[i]); vuOutR.process (orr[i]);
        addMeter.push (il[i], ol[i]); addMeter.push (ir[i], orr[i]);
        monoIn[(size_t) i] = 0.5f * (il[i] + ir[i]); monoOut[(size_t) i] = 0.5f * (ol[i] + orr[i]);
    }
    anIn.push (monoIn.data(), n); anOut.push (monoOut.data(), n);
    auto toDb = [] (double ms) { return ms > 1.0e-9 ? (float) (10.0 * std::log10 (ms)) : -90.0f; };
    inRms.store (toDb (msIn)); outRms.store (toDb (msOut)); 
    auto vuDbOf = [] (const meter::VU& l, const meter::VU& r)
    {
        const double a = std::sqrt (0.5 * (l.value() * l.value() + r.value() * r.value()));
        return a > 3.2e-5 ? (float) (20.0 * std::log10 (a)) : -90.0f;
    };
    vuLevel.store (vuDbOf (vuOutL, vuOutR)); vuInLevel.store (vuDbOf (vuInL, vuInR));
}

void ColorProcessor::measureLoopLevel (int n)
{
    const int len = std::min ((int) ringA.size(), synth.loopLength());
    for (int i = 0; i < n; ++i)
    {
        double ea = 0.0, eb = 0.0;
        for (int c = 0; c < 2; ++c)
        {
            const double ya = kwIn[c].process (inBuf.getSample (c, i)), yb = kwOut[c].process (outBuf.getSample (c, i));
            ea += ya * ya; eb += yb * yb;
        }
        if (ringPos >= len) ringPos = 0;
        sumA += ea - ringA[(size_t) ringPos]; sumB += eb - ringB[(size_t) ringPos];
        ringA[(size_t) ringPos] = ea; ringB[(size_t) ringPos] = eb; ++ringPos;
    }
    levelFilled = std::min (len, levelFilled.load() + n);
    if (levelFilled.load() >= len && sumA > 1.0e-9 && sumB > 1.0e-9)
        levelDiff = (float) (10.0 * std::log10 (std::max (1.0e-12, sumB) / std::max (1.0e-12, sumA)));
}

void ColorProcessor::refreshTone() const
{
    const float d = effective (pid::drive); const int t = (int) effective (pid::type);
    const int key = t * 100000 + juce::roundToInt (d * 10.0f);
    if (key == toneKey) return;
    toneKey = key;
    if (d < 0.5f) { toneH.assign (7, -120.0); toneEO = 0.0f; return; }
    toneH = jpk::sat::Core::harmonics ((jpk::sat::Type) t, (double) d, 100.0, 48000.0);
    toneEO = (float) std::clamp (jpk::sat::Core::evenMinusOdd (toneH), -40.0, 40.0);
}

void ColorProcessor::resetTools()
{
    const auto& m = mission();
    auto put = [this] (const char* id, float plain) { if (auto* q = apvts.getParameter (id)) q->setValueNotifyingHost (q->convertTo0to1 (plain)); };
    put (pid::drive, m.drive); put (pid::type, (float) m.type); put (pid::mix, m.mix); put (pid::trim, m.trim);
    if (auto* q = apvts.getParameter (pid::bypass)) q->setValueNotifyingHost (0.0f);
    hints.reset(); hasJudged = judgedStale = revealed = false; judgePendingAt = 0.0; bypassUsed = false; resetPending = true;
}

void ColorProcessor::setMode (jpk::lab::Mode m)
{
    if (m == getMode()) return;
    compareHeld = false;
    if (m == jpk::lab::Mode::Lessons)
    {
        jpk::lab::MyMixSnapshot::save (apvts, uiState, kToolIds);
        modeA = 1; uiState.setProperty ("mode", 1, nullptr);
        resetTools();
    }
    else
    {
        modeA = 0; uiState.setProperty ("mode", 0, nullptr);
        playing = false; hasJudged = false;
        jpk::lab::MyMixSnapshot::restore (apvts, uiState);
    }
}

void ColorProcessor::setMission (int idx)
{
    idx = juce::jlimit (0, (int) cm::missions().size() - 1, idx);
    uiState.setProperty ("mission", idx, nullptr); missionA = idx;
    resetTools();
}

void ColorProcessor::setStyle (int s)
{
    s = juce::jlimit (0, StemSynth::kNumVariations - 1, s);
    uiState.setProperty ("style", s, nullptr); styleA = s;
    resetTools();
}

void ColorProcessor::retry() { resetTools(); }

void ColorProcessor::openHint()
{
    if (! hints.canOpenMore()) return;
    progress.noteHints (mission().code, hints.openNext());
}

// ---- demo source (audio thread): the mission's stems at the Demo level (DemoLevel.h: average -18, peak -6 dBFS at most)
void ColorProcessor::renderDemo (int n)
{
    if (restartDemo.exchange (false) || resetPending.exchange (false) || synth.currentVariation() != styleA.load())
    {
        synth.setVariation (styleA.load()); synth.resetPosition(); addMeter.reset(); window = {}; blocks.fill ({}); blockCount = 0; lm.reset(); resetLoopLevel(); fade = 0.0f;
    }
    const unsigned mask = mission().stems;
    const float scale = demoGain[(size_t) styleA.load()][mask];
    const float step = 1.0f / (float) (0.020 * sr), tgt = playing.load() ? 1.0f : 0.0f;
    auto* dl = demoBuf.getWritePointer (0); auto* dr = demoBuf.getWritePointer (1);
    float l[4], r[4];
    for (int i = 0; i < n; ++i)
    {
        fade += juce::jlimit (-step, step, tgt - fade);
        synth.getSampleFrame (i, l, r);
        float sl = 0.0f, sr_ = 0.0f;
        for (int s = 0; s < 4; ++s) if (mask & (1u << s)) { sl += l[s]; sr_ += r[s]; }
        dl[i] = sl * scale * fade; dr[i] = sr_ * scale * fade;
    }
    if (playing.load() || fade > 0.0f) synth.advance (n);
}

jpk::lab::ScoreResult ColorProcessor::currentScore() const
{
    using namespace jpk::lab;
    const auto r = reading(); const auto& m = mission();
    const float s = toleranceScale (getLevel());
    const bool bypass = apvts.getRawParameterValue (pid::bypass)->load() > 0.5f;
    std::vector<Criterion> c; bool valid = r.valid;
    for (const auto& g : m.goals)
    {
        Criterion k; k.name = g.name; k.unit = g.unit; k.reference = g.ref; k.tolerance = g.tol * s;
        switch (g.m)
        {
            case cm::Metric::Added:     k.yours = r.addedDb; break;
            case cm::Metric::LevelDiff: k.yours = levelDiffDb(); valid = valid && ! bypass && levelDiffValid(); break;
            case cm::Metric::EvenOdd:   k.yours = evenOddDb();   valid = valid && evenOddValid(); break;
            case cm::Metric::Corr:      k.yours = r.corr; break;
        }
        c.push_back (k);
    }
    if (m.needsBypass)
    {
        Criterion k; k.name = { "Bypassで聴き比べた", "Compared with Bypass" }; k.unit = ""; k.reference = 1.0f; k.tolerance = 0.5f;
        k.yours = bypassUsed.load() ? 1.0f : 0.0f; c.push_back (k);
    }
    return ScoreResult::from (c, valid);
}

void ColorProcessor::judge()
{
    const auto sc = currentScore();
    judgePendingAt = 0.0;
    if (! sc.valid) { hasJudged = false; return; }
    judged = sc; hasJudged = true; judgedStale = false;
    if (judged.valid && judged.passed) progress.markPassed (mission().code);
}

std::vector<jpk::lab::GuideItem> ColorProcessor::guideItems() const
{
    using jpk::lab::GuideItem; using jpk::lab::Lamp; using T = jpk::lab::Text;
    std::vector<GuideItem> g;
    const auto r = reading(); const bool ok = r.valid;
    const float drive = apvts.getRawParameterValue (pid::drive)->load();
    auto num = [] (float v, int d, const char* u) { return juce::String (v, d) + (u[0] ? juce::String (" ") + u : juce::String()); };
    {   // added distortion (provisional thresholds)
        GuideItem it { T { "足された倍音", "Added distortion" }, ok ? num (r.addedDb, 1, "dB") : juce::String(), Lamp::Off, {} };
        if (drive < 0.05f) it.reason = T { "Drive 0 は何もしていません", "Drive 0 does nothing" };
        else if (ok)
        {
            if (r.addedDb > -8.0f)       { it.lamp = Lamp::Red;    it.reason = T { "かけすぎ。音がつぶれて、輪郭がなくなります", "Too much: the sound is squashed and loses its outline" }; }
            else if (r.addedDb > -14.0f) { it.lamp = Lamp::Yellow; it.reason = T { "強めです。Bypass と聴き比べる", "Strong. Compare with Bypass" }; }
            else                         { it.lamp = Lamp::Green; }
        }
        g.push_back (it);
    }
    {   // louder = better illusion
        const float d = outRmsDb() - inRmsDb();
        GuideItem it { T { "音量差", "Level diff" }, ok ? num (d, 1, "dB") : juce::String(), Lamp::Off, {} };
        if (ok && drive >= 0.05f)
        {
            if (std::abs (d) > 3.0f)      { it.lamp = Lamp::Red;    it.reason = T { "音量が3 dB以上違います。大きいだけで良く聞こえます", "Over 3 dB different: louder sounds better" }; }
            else if (std::abs (d) > 1.5f) { it.lamp = Lamp::Yellow; it.reason = T { "Trim で音量をそろえて聴き比べる", "Match the level with Trim, then compare" }; }
            else                          { it.lamp = Lamp::Green; }
        }
        g.push_back (it);
    }
    {   // low end swelling
        GuideItem it { T { "低域の変化", "Low-band change" }, ok ? num (r.lowDiffDb, 1, "dB") : juce::String(), Lamp::Off, {} };
        if (ok && drive >= 0.05f && r.lowDiffDb > 3.0f) { it.lamp = Lamp::Yellow; it.reason = T { "低域が膨らんでいます。にごりに注意", "The low end swells. Watch for mud" }; }
        else if (ok && drive >= 0.05f) it.lamp = Lamp::Green;
        g.push_back (it);
    }
    return g;
}

void ColorProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::ValueTree root ("MSN050Color");
    root.appendChild (apvts.copyState(), nullptr);
    root.appendChild (uiState.createCopy(), nullptr);
    if (auto xml = root.createXml()) copyXmlToBinary (*xml, dest);
}

void ColorProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr) return;
    auto root = juce::ValueTree::fromXml (*xml);
    auto p = root.getChildWithName (apvts.state.getType());
    if (p.isValid()) apvts.replaceState (p);
    auto ui = root.getChildWithName ("UI");
    if (ui.isValid()) uiState.copyPropertiesFrom (ui, nullptr);
    // My Mix is what a DAW session opens in (also when it was saved in Lessons: your values come back from the snapshot).
    const auto startMode = jpk::lab::ModePrefs::startMode (wrapperType == wrapperType_Standalone);
    modeA = (int) startMode; uiState.setProperty ("mode", (int) startMode, nullptr);
    compareHeld = false; playing = false; trackSrc = false;
    autoSrc = (bool) uiState.getProperty ("autoSrc", true);
    missionA = juce::jlimit (0, 3, (int) uiState.getProperty ("mission", 0));
    styleA = juce::jlimit (0, StemSynth::kNumVariations - 1, (int) uiState.getProperty ("style", 0));
    if (startMode == jpk::lab::Mode::MyMix) jpk::lab::MyMixSnapshot::restore (apvts, uiState);
    else if (! jpk::lab::MyMixSnapshot::has (uiState)) jpk::lab::MyMixSnapshot::save (apvts, uiState, kToolIds);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ColorProcessor(); }
