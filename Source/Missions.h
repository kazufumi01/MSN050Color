// Copyright (c) Johan Plus Kei, Kazufumi Nishida
#pragma once
#include "LabMission.h"
#include <array>
#include <vector>

// MSN050 Color: the 4 missions of v0.1 (Study Note beginner 9 "Color", saturation part only).
// All numbers are PROVISIONAL until calibrated on the demo loops (test/proc_test.cpp "Calibration").
// Tolerances are the "advanced" ones; jpk::lab::toleranceScale() widens them for intermediate and beginner.
namespace cm
{
using jpk::lab::Text;

enum class Metric { Added, LevelDiff, EvenOdd, Corr };

struct Goal { Metric m; Text name; const char* unit; float ref, tol; int decimals; };

struct Mission
{
    const char* code;
    Text title, task;
    unsigned stems;                    // bit mask of StemSynth stems (0 kick, 1 bass, 2 snare+shaker, 3 lead)
    bool freeType, freeDrive, freeMix, freeTrim;
    int type; float drive, mix, trim;  // start values (also the locked values)
    bool needsBypass;
    std::vector<Goal> goals;
    std::array<Text, 3> hints;
};

inline const std::array<Mission, 4>& missions()
{
    using M = Metric;
    const Goal lv { M::LevelDiff, { "音量差（処理後−処理前）", "Level diff (out − in)" }, "dB", 0.0f, 1.0f, 1 };
    static const std::array<Mission, 4> t { {
        { "9-1", { "太くする：Tape でベースに倍音を足す", "Thicken: add harmonics to the bass with Tape" },
          { "ベースに Tape で倍音を足して太くします。Drive だけを動かし、足した倍音は −22 dB 前後（入力の線形成分に対して）。音量が上がっただけにならないよう、Trim で音量差を 0 に。", "Add harmonics to the bass with Tape. Move Drive only, until the added distortion is about −22 dB (re the linear part). Use Trim to bring the level difference to 0 so it is not just louder." },
          1u << 1, false, true, false, true, 0, 0.0f, 100.0f, 0.0f, false,
          { { M::Added, { "足された倍音（Added distortion）", "Added distortion" }, "dB", -22.0f, 4.0f, 1 }, lv },
          { { { "Drive 0 は素通しです。上げるほど倍音が増え、波形の角が丸まります。", "Drive 0 passes the sound untouched. More Drive = more harmonics and a more rounded waveform." },
              { "Drive を上げると音量も上がります。Trim で出力を下げ、Bypass と同じ音量にしてから聴き比べる。", "Drive also makes it louder. Pull Trim down so the level matches Bypass, then compare." },
              { "Drive 6〜12 dB あたりから探す。", "Try Drive 6 to 12 dB." } } } },
        { "9-2", { "温かさ：Tube で偶数次の倍音を足す", "Warmth: add even harmonics with Tube" },
          { "リードに Tube で温かさを足します。Tube は偶数次の倍音（2次・4次）が多く出ます。偶数次が奇数次より多い状態（Even − Odd がプラス）で、足した倍音は −20 dB 前後。", "Add warmth to the lead with Tube. Tube makes more even harmonics (2nd, 4th). Keep Even − Odd positive and the added distortion near −20 dB." },
          1u << 3, false, true, false, true, 1, 0.0f, 100.0f, 0.0f, false,
          { { M::Added, { "足された倍音（Added distortion）", "Added distortion" }, "dB", -20.0f, 4.0f, 1 }, { M::EvenOdd, { "偶数次−奇数次（テストトーン）", "Even − Odd (test tone)" }, "dB", 10.0f, 8.0f, 1 }, lv },
          { { { "Tape は奇数次中心、Tube は偶数次中心。右のグラフで棒の色を見る。", "Tape is odd-heavy, Tube is even-heavy. Look at the colour of the bars on the right." },
              { "Drive を上げるほど偶数次も増えます。音量は Trim でそろえる。", "More Drive also means more even harmonics. Keep the level with Trim." },
              { "Drive 6〜10 dB あたりから探す。", "Try Drive 6 to 10 dB." } } } },
        { "9-3", { "混ぜる：輪郭を残して温かさだけ足す", "Blend: keep the outline, add only the warmth" },
          { "リードが最初から強くかかっています。Mix（または Drive）を下げて、元の波形の輪郭を残したまま、足した倍音を −26 dB 前後にします。", "The lead starts too heavily coloured. Lower Mix (or Drive) so the original outline stays and the added distortion is about −26 dB." },
          1u << 3, false, true, true, true, 1, 12.0f, 100.0f, 0.0f, false,
          { { M::Added, { "足された倍音（Added distortion）", "Added distortion" }, "dB", -26.0f, 3.0f, 1 }, { M::Corr, { "元の波形との似かた", "Match with the dry waveform" }, "", 0.995f, 0.004f, 3 }, lv },
          { { { "Mix は、元の音と歪んだ音を混ぜる割合です。", "Mix is the blend between the original and the distorted sound." },
              { "Mix を 40〜60 % にすると、輪郭を残したまま倍音だけ足せる。", "Mix at 40 to 60 % keeps the outline and still adds harmonics." },
              { "Drive 12 のまま Mix 40 % を試す。", "Try Mix 40 % with Drive 12." } } } },
        { "9-4", { "まとめ：かけすぎに気づく", "Wrap-up: notice when it is too much" },
          { "全部入りのミックスが、最初から Tape で強くかかっています。Bypass と聴き比べて、足した倍音が −16 dB 前後、音量差 0 になるまで戻す。", "The full mix starts with Tape pushed hard. Compare with Bypass and bring it back to about −16 dB of added distortion with no level difference." },
          (1u << 0) | (1u << 1) | (1u << 2) | (1u << 3), true, true, true, true, 0, 24.0f, 100.0f, 0.0f, true,
          { { M::Added, { "足された倍音（Added distortion）", "Added distortion" }, "dB", -16.0f, 3.0f, 1 }, lv },
          { { { "かけすぎると、キックの頭が丸まり、全体がつぶれた音になります。", "Too much rounds off the kick and squashes everything." },
              { "Bypass と何度も聴き比べる。「良くなった」のは音量のせいではないか。", "Compare with Bypass again and again. Is it better, or only louder?" },
              { "Drive 6〜10 dB、Tape でも Tube でもよい。", "Drive 6 to 10 dB; Tape or Tube both work." } } } },
    } };
    return t;
}
inline Text answerAt (int i)
{
    static const Text a[4] {
        { "例：Tape、Drive 6〜10 dB、Trim −1〜−3 dB。", "Example: Tape, Drive 6 to 10 dB, Trim −1 to −3 dB." },
        { "例：Tube、Drive 6〜10 dB、Trim で音量をそろえる。", "Example: Tube, Drive 6 to 10 dB, Trim to match the level." },
        { "例：Tube、Drive 12 dB のまま Mix 40 %前後。", "Example: Tube, Drive 12 dB with Mix around 40 %." },
        { "例：Drive 6〜10 dB、Mix 100 %、Trim で音量差を 0 に。", "Example: Drive 6 to 10 dB, Mix 100 %, Trim for zero level difference." } };
    return a[(size_t) juce::jlimit (0, 3, i)];
}
// Flat Instrument: one line per step (** = bold: the control name), and the English short name for the lesson selector.
struct Steps { std::array<Text, 4> s; };
inline const Steps& stepsAt (int i)
{
    static const Steps t[4] {
        { { { { "**Tape** を選ぶ（**固定**）・素材はベース", "**Tape** selected (**fixed**) · bass" },
               { "**DRIVE** だけを動かす", "Move **DRIVE** only" },
               { "足した倍音を −22 dB 前後に、**TRIM** で音量差を 0 に", "Added distortion about −22 dB; **TRIM** for 0 level difference" },
               { "**JUDGE** を押す", "Press **JUDGE**" } } } },
        { { { { "**Tube** を選ぶ（**固定**）・素材はリード", "**Tube** selected (**fixed**) · lead" },
               { "**DRIVE** で足した倍音を −20 dB 前後に", "**DRIVE** to about −20 dB of added distortion" },
               { "**Even − Odd** がプラスなのを確かめる", "Check **Even − Odd** is positive" },
               { "**JUDGE** を押す", "Press **JUDGE**" } } } },
        { { { { "**DRIVE 12** から始まる・強すぎる", "Starts at **DRIVE 12**: too strong" },
               { "**MIX** を下げて輪郭を残す", "Lower **MIX** to keep the outline" },
               { "足した倍音を −26 dB 前後に", "Added distortion about −26 dB" },
               { "**JUDGE** を押す", "Press **JUDGE**" } } } },
        { { { { "全部入りのミックス・最初から強くかかっている", "Full mix, pushed hard from the start" },
               { "**BYPASS** と聴き比べながら戻す", "Back off while comparing with **BYPASS**" },
               { "足した倍音 −16 dB 前後・音量差 0", "Added about −16 dB, level difference 0" },
               { "**JUDGE** を押す", "Press **JUDGE**" } } } }
    };
    return t[juce::jlimit (0, 3, i)];
}
inline const char* shortName (int i)
{
    static const char* n[4] { "BASS / TAPE", "LEAD / TUBE", "LEAD / MIX BLEND", "FULL MIX / TOO MUCH" };
    return n[juce::jlimit (0, 3, i)];
}
inline const Mission& missionAt (int i) { return missions()[(size_t) juce::jlimit (0, (int) missions().size() - 1, i)]; }
}
