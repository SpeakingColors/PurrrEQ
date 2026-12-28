// Every knob: id, range, how it reads, info bubble. Texts are the mockup's.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "EqEngine.h"
namespace par
{
using juce::String;
inline String trim0(String s) { return s.containsChar('.') ? s.trimCharactersAtEnd("0").trimCharactersAtEnd(".") : s; }
inline String hz(float v) { return v < 999.5f ? (v < 100 ? trim0(String(v, 1)) : String(juce::roundToInt(v))) + " Hz" : trim0(String(v / 1000, v < 10000 ? 2 : 1)) + " kHz"; }
inline String db(float v) { return (v > .049f ? "+" : "") + String(std::abs(v) < .05f ? 0.f : v, 1) + " dB"; }
inline String ms(float v) { return (v < 10 ? String(v, 1) : String(juce::roundToInt(v))) + " ms"; } inline String pct(float v) { return String(juce::roundToInt(v)) + "%"; }
struct Def { const char *id, *name, *label; float min, max, def; bool log, bipolar; String (*show)(float); const char* tip; float mid = 0; /* the value in the middle of the knob */ };
inline const std::vector<Def>& band()
{
    static const std::vector<Def> d {
        { "f", "Freq", "Freq", 10, 22000, 1000, true, false, hz, "Frequency of this band. Drag up or down, Shift for fine steps, double click for default. You can also drag its dot on the display." },
        { "g", "Gain", "Gain", -30, 30, 0, false, true, db, "How much this band lifts or cuts." },
        { "q", "Q", "Q", .1f, 40, 1, true, false, [](float v) { return String(v, v < 10 ? 2 : 1); }, "Width of this band. Low is wide, high is narrow. The mouse wheel on a dot does the same." },
        { "thr", "Threshold", "Threshold", -70, 0, -30, false, false, [](float v) { return String(v, 1) + " dB"; }, "The level of this range where the band starts to move." },
        { "range", "Range", "Range", -30, 30, -6, false, true, db, "The most this band may move. Down is a compressor, up is an expander. Ctrl drag a dot on the display does the same." },
        { "ratio", "Ratio", "Ratio", 1.1f, 20, 3, true, false, [](float v) { return String(v, 1) + ":1"; }, "How strongly it reacts. 2:1 is gentle, 10:1 nearly holds the level still." },
        { "atk", "Attack", "Attack", .1f, 300, 10, true, false, ms, "How fast it reacts." }, { "rel", "Release", "Release", 5, 2000, 120, true, false, ms, "How fast it lets go." },
        { "drive", "Drive", "Drive", 0, 100, 0, false, false, [](float v) { return v < .5f ? String("Off") : pct(v); }, "Adds harmonics to this range only. The level is matched, so you hear more colour and not more volume." },
        { "mix", "Mix", "Mix", 0, 100, 100, false, false, pct, "How much of the harmonics is added." },
        { "width", "Width", "Width", 0, 200, 100, false, false, pct, "How wide this range is. 0 is mono, 100 is as it was, 200 is extra wide. Only this range changes." },
        { "turbo", "Turbo", "Turbo", 0, 30, 0, false, false, [](float v) { return v < .05f ? String("Off") : String(v, 1) + " ms"; }, "Stereo Turbo for this range, up to 30 ms. Haas: the right side comes a little later, so it opens up very wide. Spread: widens mono sounds too and stays safe in mono. Above about 12 ms, short hits can start to sound double.", 12 } };
    return d;
}
inline const std::vector<Def>& global()
{
    static const std::vector<Def> d { { "in", "Input", "Input", -24, 24, 0, false, true, db, "Level going into the EQ. More input drives the coloured EQ types, Drive and Dynamics harder." }, { "scale", "Amount", "Amount", 0, 200, 100, false, false, pct, "Scales the gain of every band at once. 0 is flat, 100 is as set, 200 is double." }, { "out", "Output", "Out", -24, 24, 0, false, true, db, "Output level after the EQ." } };
    return d;
}
inline juce::StringArray turbos() { return { "Haas", "Spread" }; } inline constexpr const char* turboTip = "How Turbo widens. Haas: the right side comes later. Very wide, but it thins out in mono, so watch the mono check. Spread: a smeared copy goes to the sides only. It widens mono sounds too, and in mono you hear exactly the sound without it.";
inline const Def& of(const String& id) { for (auto* v : { &band(), &global() }) for (auto& d : *v) if (id == d.id) return d; jassertfalse; return band()[0]; }
inline juce::StringArray shapes() { return { "Bell", "Low shelf", "High shelf", "Low cut", "High cut", "Notch", "Band pass", "Tilt" }; } inline juce::StringArray sides() { return { "Stereo", "Left", "Right", "Mid", "Side" }; } inline juce::StringArray dyns() { return { "Off", "Above", "Below" }; } inline juce::StringArray sats() { return { "Tape", "Tube", "Crunch", "Fold" }; } inline juce::StringArray kinds() { juce::StringArray s; for (auto& m : eq::kModels) s.add(m.name); return s; }
inline constexpr int kSlopes[] { 6, 12, 18, 24, 36, 48, 72, 96 }; inline juce::StringArray slopes() { juce::StringArray s; for (int v : kSlopes) s.add(String(v)); return s; } inline int slopeIndex(int db) { for (int i = 0; i < 8; ++i) if (kSlopes[i] == db) return i; return 1; }
inline const std::array<const char*, 9>& words() { static const std::array<const char*, 9> w { "used", "on", "type", "slope", "ch", "dyn", "sat", "md", "tm" }; return w; }
inline String id(int slot, const char* what) { return "b" + String(slot + 1) + what; }
}
