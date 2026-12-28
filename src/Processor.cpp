#include "Processor.h"
#include "Editor.h"
using juce::String;

static juce::NormalisableRange<float> range(const par::Def& d)
{
    if (! d.log) { juce::NormalisableRange<float> r(d.min, d.max); if (d.mid > 0) r.setSkewForCentre(d.mid); return r; }
    return { d.min, d.max, [](float a, float b, float n) { return a * std::pow(b / a, n); }, [](float a, float b, float v) { return juce::jlimit(0.f, 1.f, std::log(v / a) / std::log(b / a)); }, [](float a, float b, float v) { return juce::jlimit(a, b, v); } };
}
static float typed(const String& t) { const auto s = t.trim().toLowerCase(); return s == "off" ? 0.f : s.getFloatValue() * (s.contains("k") ? 1000.f : 1.f); }
juce::AudioProcessorValueTreeState::ParameterLayout EqProcessor::layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l; using C = juce::AudioParameterChoice; using B = juce::AudioParameterBool; auto id = [](const String& s) { return juce::ParameterID { s, 1 }; };
    auto num = [&](const String& i, const String& name, const par::Def& d) { const auto show = d.show; return std::make_unique<juce::AudioParameterFloat>(id(i), name, range(d), d.def, juce::AudioParameterFloatAttributes().withStringFromValueFunction([show](float v, int) { return show(v); }).withValueFromStringFunction([](const String& t) { return typed(t); })); };
    for (auto& d : par::global()) l.add(num(d.id, d.name, d)); l.add(std::make_unique<B>(id("auto"), "Auto gain", false)); l.add(std::make_unique<B>(id("bypass"), "Bypass", false));
    for (int i = 0; i < eq::kBands; ++i)
    {
        const String t = "Band " + String(i + 1) + " "; auto g = std::make_unique<juce::AudioProcessorParameterGroup>("band" + String(i + 1), "Band " + String(i + 1), "|");
        g->addChild(std::make_unique<B>(id(par::id(i, "used")), t + "in use", false)); g->addChild(std::make_unique<B>(id(par::id(i, "on")), t + "on", true)); g->addChild(std::make_unique<C>(id(par::id(i, "type")), t + "shape", par::shapes(), 0)); g->addChild(std::make_unique<C>(id(par::id(i, "slope")), t + "slope", par::slopes(), 1)); g->addChild(std::make_unique<C>(id(par::id(i, "ch")), t + "side", par::sides(), 0)); g->addChild(std::make_unique<C>(id(par::id(i, "dyn")), t + "dynamics", par::dyns(), 0)); g->addChild(std::make_unique<C>(id(par::id(i, "sat")), t + "colour", par::sats(), 0)); g->addChild(std::make_unique<C>(id(par::id(i, "md")), t + "EQ type", par::kinds(), 0)); g->addChild(std::make_unique<C>(id(par::id(i, "tm")), t + "Turbo mode", par::turbos(), 0));
        for (auto& d : par::band()) g->addChild(num(par::id(i, d.id), t + d.name, d)); l.add(std::move(g));
    }
    return l;
}
const juce::StringArray& EqProcessor::keys()
{
    static const juce::StringArray k = [] { juce::StringArray s { "in", "scale", "out" }; for (int i = 0; i < eq::kBands; ++i) { for (auto* w : par::words()) s.add(par::id(i, w)); for (auto& d : par::band()) s.add(par::id(i, d.id)); } return s; }(); return k;
}
static std::vector<kit::Presets::P> factory()
{
    struct N { int type; float f; std::map<String, float> v; }; enum { Bell, Lo, Hi, LC, HC, Notch, Pass, Tilt };
    auto p = [](const char* name, std::vector<N> bands)
    {
        kit::Presets::P x; x.name = name; x.v["scale"] = 100; x.v["out"] = x.v["in"] = 0; for (int i = 0; i < eq::kBands; ++i) { const bool u = i < (int) bands.size(); x.v[par::id(i, "used")] = u ? 1.f : 0.f; if (! u) continue; const auto& n = bands[(size_t) i]; auto& v = x.v; for (auto& d : par::band()) v[par::id(i, d.id)] = d.def; for (auto* w : { "slope", "ch", "dyn", "sat", "md", "tm" }) v[par::id(i, w)] = 0; v[par::id(i, "on")] = 1; v[par::id(i, "slope")] = 1; v[par::id(i, "type")] = (float) n.type; v[par::id(i, "f")] = n.f; for (auto& [k, y] : n.v) v["b" + String(i + 1) + k] = k == "slope" ? (float) par::slopeIndex((int) y) : y; } return x;
    };
    return { p("Flat", {}), p("Clean Low End", { { LC, 30, { { "slope", 24 } } }, { Bell, 250, { { "g", -3 }, { "q", 1.2f } } } }),
             p("Vocal Shine", { { LC, 90, { { "slope", 18 } } }, { Bell, 300, { { "g", -2.5f }, { "q", 1.1f } } }, { Bell, 3000, { { "g", 2 }, { "q", .9f } } }, { Bell, 7200, { { "q", 2.2f }, { "dyn", 1 }, { "thr", -34 }, { "range", -8 }, { "ratio", 4 }, { "atk", 1 }, { "rel", 60 } } }, { Hi, 11000, { { "g", 3 }, { "slope", 6 } } } }),
             p("Lead De-harsh", { { LC, 140, { { "slope", 12 } } }, { Bell, 2800, { { "q", 2.5f }, { "dyn", 1 }, { "thr", -36 }, { "range", -7 }, { "ratio", 4 }, { "atk", 3 }, { "rel", 90 } } }, { Bell, 5200, { { "q", 3 }, { "dyn", 1 }, { "thr", -40 }, { "range", -8 }, { "ratio", 4 }, { "atk", 2 }, { "rel", 80 } } }, { Hi, 9000, { { "g", 1.5f } } } }),
             p("Lead Bite", { { Bell, 1200, { { "g", 1.5f }, { "q", .8f }, { "drive", 35 } } }, { Bell, 3400, { { "g", 2 }, { "drive", 45 }, { "sat", 1 } } }, { Hi, 9000, { { "g", 2 } } } }),
             p("Kick Punch", { { LC, 28, { { "slope", 24 } } }, { Bell, 58, { { "g", 3 }, { "q", 1.4f }, { "drive", 25 }, { "sat", 1 } } }, { Bell, 320, { { "g", -4 }, { "q", 1.1f } } }, { Bell, 3500, { { "g", 3 }, { "q", 1.2f } } } }),
             p("Bass Tame", { { LC, 30, { { "slope", 24 } } }, { Bell, 110, { { "q", 1.6f }, { "dyn", 1 }, { "thr", -28 }, { "range", -8 }, { "ratio", 4 }, { "atk", 12 }, { "rel", 140 } } }, { Bell, 800, { { "g", 2 }, { "q", .9f }, { "drive", 40 } } } }),
             p("Hat Smooth", { { LC, 300, { { "slope", 24 } } }, { Bell, 6300, { { "q", 3 }, { "dyn", 1 }, { "thr", -40 }, { "range", -9 }, { "ratio", 5 }, { "atk", .5f }, { "rel", 50 } } }, { HC, 17000, { { "slope", 12 } } } }),
             p("Side Air", { { LC, 160, { { "slope", 24 }, { "ch", 4 } } }, { Hi, 8000, { { "g", 3 }, { "slope", 6 }, { "ch", 4 } } } }),
             p("Mix Glue", { { LC, 24, { { "slope", 12 } } }, { Lo, 90, { { "g", 1 }, { "slope", 6 }, { "drive", 15 } } }, { Bell, 280, { { "g", -1 }, { "q", .7f } } }, { Bell, 3200, { { "q", .8f }, { "dyn", 1 }, { "thr", -30 }, { "range", -3 }, { "ratio", 2 }, { "atk", 20 }, { "rel", 200 } } }, { Hi, 12000, { { "g", 1.5f }, { "slope", 6 } } } }),
             p("Telephone", { { LC, 350, { { "slope", 48 } } }, { Bell, 1500, { { "g", 4 }, { "q", .8f }, { "drive", 50 }, { "sat", 2 } } }, { HC, 3200, { { "slope", 48 } } } }),
             p("Warm Tilt", { { Tilt, 900, { { "g", -3 } } }, { Lo, 120, { { "g", 1.5f }, { "drive", 30 }, { "sat", 1 }, { "slope", 6 } } } }),
             p("Three Flavours", { { LC, 32, { { "slope", 24 }, { "md", 1 } } }, { Bell, 250, { { "g", -2.5f }, { "q", 1.1f }, { "md", 2 } } }, { Bell, 1400, { { "g", 2 }, { "q", .8f }, { "md", 3 } } }, { Hi, 9000, { { "g", 3 }, { "slope", 6 }, { "md", 5 } } } }),
             p("Tube Colour", { { Bell, 180, { { "q", .6f }, { "md", 3 } } }, { Bell, 1200, { { "q", .6f }, { "md", 3 } } }, { Hi, 7000, { { "slope", 6 }, { "md", 5 } } } }), p("Butter Top", { { Hi, 8000, { { "g", 4 }, { "slope", 6 }, { "md", 5 } } }, { Bell, 3200, { { "g", -1.5f }, { "md", 5 } } } }),
             p("Passive Lift", { { Lo, 70, { { "g", 4 }, { "md", 6 } } }, { Hi, 10000, { { "g", 3.5f }, { "slope", 6 }, { "md", 6 } } } }), p("Linear Master", { { LC, 24, { { "slope", 24 }, { "md", 1 } } }, { Bell, 300, { { "g", -1 }, { "q", .7f }, { "md", 1 } } }, { Hi, 11000, { { "g", 1.2f }, { "slope", 6 }, { "md", 1 } } } }),
             p("Mono to Wide", { { Bell, 900, { { "q", .5f }, { "turbo", 12 }, { "tm", 1 } } }, { Hi, 4000, { { "g", 1 }, { "slope", 6 }, { "turbo", 18 }, { "tm", 1 } } } }), p("Wide Lead", { { LC, 150, { { "slope", 12 } } }, { Bell, 700, { { "g", -1 }, { "q", .8f } } }, { Hi, 2500, { { "g", 1.5f }, { "slope", 6 }, { "width", 135 }, { "turbo", 7 } } } }) };
}
EqProcessor::EqProcessor() : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true).withOutput("Output", juce::AudioChannelSet::stereo(), true)), apvts(*this, nullptr, "PurrrEQ", layout()), presets(apvts, "PurrrEQ", keys(), factory())
{
    engine.live = &live; for (auto* s : { "in", "scale", "out", "auto", "bypass" }) raw.push_back(apvts.getRawParameterValue(s)); for (int i = 0; i < eq::kBands; ++i) { for (auto* w : par::words()) raw.push_back(apvts.getRawParameterValue(par::id(i, w))); for (auto& d : par::band()) raw.push_back(apvts.getRawParameterValue(par::id(i, d.id))); } startTimerHz(8);
}
/** Only the linear phase kind needs time. The host hears about it from here, never from the audio thread. */
void EqProcessor::tellDelay() { const int d = params().linear() ? eq::LinFir::kDelay : 0; if (d != getLatencySamples()) setLatencySamples(d); }
bool EqProcessor::isBusesLayoutSupported(const BusesLayout& l) const { const auto o = l.getMainOutputChannelSet(); return (o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono()) && l.getMainInputChannelSet() == o; }
eq::Params EqProcessor::params() const
{
    size_t i = 0; auto v = [&] { return (double) raw[i++]->load(std::memory_order_relaxed); }; auto n = [&] { return juce::roundToInt(v()); }; eq::Params p; p.in = v(); p.scale = v(); p.out = v(); p.autoGain = v() > .5; p.bypass = v() > .5; p.solo = solo.load(std::memory_order_relaxed);
    for (auto& b : p.b) { b.used = v() > .5; b.on = v() > .5; b.type = n(); b.slope = par::kSlopes[juce::jlimit(0, 7, n())]; b.ch = n(); b.dyn = n(); b.sat = n(); b.md = n(); b.tm = v() > .5; for (double* q : { &b.f, &b.g, &b.q, &b.thr, &b.range, &b.ratio, &b.atk, &b.rel, &b.drive, &b.mix, &b.width, &b.turbo }) *q = v(); } return p;
}
void EqProcessor::prepareToPlay(double sr, int block) { rate = sr > 0 ? sr : 48000; spare.assign((size_t) juce::jmax(512, block), 0); const auto p = params(); engine.prepare(rate.load(), p); setLatencySamples(p.linear() ? eq::LinFir::kDelay : 0); }
void EqProcessor::run(juce::AudioBuffer<float>& b, bool byp)
{
    juce::ScopedNoDenormals nd; const int n = b.getNumSamples(), nc = getMainBusNumOutputChannels(); if (! n || ! nc || spare.empty()) return; auto p = params(); if (byp) p.bypass = true; engine.set(p); float* L = b.getWritePointer(0); float* R0 = nc > 1 ? b.getWritePointer(1) : nullptr; float pk[4] {}; const int step = (int) spare.size();
    for (int i = 0; i < n; i += step)
    {
        const int m = juce::jmin(step, n - i); float* x = L + i; float* y = R0 ? R0 + i : spare.data(); if (! R0) std::copy(x, x + m, y); auto top = [&](int k) { for (int q = 0; q < m; ++q) { pk[k] = juce::jmax(pk[k], std::abs(x[q])); pk[k + 1] = juce::jmax(pk[k + 1], std::abs(y[q])); } }; top(0); engine.process(x, y, m); top(2);
    }
    for (int c = 0; c < 4; ++c) if (pk[c] > peak[c].load(std::memory_order_relaxed)) peak[c].store(pk[c], std::memory_order_relaxed);
}
void EqProcessor::getStateInformation(juce::MemoryBlock& m) { if (auto x = apvts.copyState().createXml()) copyXmlToBinary(*x, m); }
void EqProcessor::setStateInformation(const void* d, int n) { if (auto x = getXmlFromBinary(d, n)) if (x->hasTagName(apvts.state.getType())) apvts.replaceState(juce::ValueTree::fromXml(*x)); }
juce::AudioProcessorEditor* EqProcessor::createEditor() { return new EqEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new EqProcessor(); }
