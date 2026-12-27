// The controls and displays of the window, drawn like the mockup.
#pragma once
#include <juce_dsp/juce_dsp.h>
#include "Processor.h"
#include "kit/Shell.h"
using juce::Colour; using juce::Graphics; using juce::String; using RF = juce::Rectangle<float>; using RI = juce::Rectangle<int>; using Just = juce::Justification; using Pt = juce::Point<float>;
namespace hue { constexpr juce::uint32 hot = 0xffFF1383, good = 0xff02EBBA, sky = 0xff6CC9F5, lav = 0xffCD92FE, pur = 0xffA43DFF, yel = 0xffFFD100, org = 0xffFFA600, grey = 0xff6b6890, dark = 0xff07081a; }
inline Colour bandCol(int slot) { static constexpr juce::uint32 c[] { 0xffFF1383, 0xffFFA600, 0xffFFD100, 0xff02EBBA, 0xff6CC9F5, 0xffA43DFF, 0xffCD92FE, 0xffFE91E8 }; return Colour(c[(slot < 0 ? 3 : slot) % 8]); }
inline void well(Graphics& g, RF r, const kit::Look& L, float rad) { r = r.reduced(.5f); g.setColour(juce::Colours::black.withAlpha(.28f)); g.fillRoundedRectangle(r, rad); g.setColour(L.ln); g.drawRoundedRectangle(r, rad, 1); }
inline void card(Graphics& g, RF r, const kit::Look& L) { g.setColour(juce::Colours::black.withAlpha(.22f)); g.fillRoundedRectangle(r.translated(0, 2), 12); r = r.reduced(.5f); g.setColour(L.pn); g.fillRoundedRectangle(r, 12); g.setGradientFill({ juce::Colours::white.withAlpha(.04f), 0, r.getY(), juce::Colours::transparentWhite, 0, r.getCentreY(), false }); g.fillRoundedRectangle(r, 12); g.setColour(L.ln); g.drawRoundedRectangle(r, 12, 1); }
/** Text on a base line, like a canvas draws it. */
inline void say(Graphics& g, const String& t, float x, float y, const juce::Font& f, Colour c, int j = -1) { g.setFont(f); g.setColour(c); juce::GlyphArrangement a; a.addLineOfText(f, t, 0, 0); const float w = juce::GlyphArrangement::getStringWidth(f, t); a.draw(g, juce::AffineTransform::translation(x - (j == 0 ? w * .5f : j > 0 ? w : 0), y)); }
inline String noteName(double f) { const int m = juce::roundToInt(12 * std::log2(f / 440) + 69); static const char* const n[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }; return String(n[((m % 12) + 12) % 12]) + String((int) std::floor(m / 12.) - 1); }

/** Knob with its name above and its value in a pill below; the arc has the colour of the band. */
class EqKnob : public kit::ValueCtl
{
public:
    EqKnob(kit::Ui& u, juce::RangedAudioParameter& p, const par::Def& d, bool tightOne, int slot) : kit::ValueCtl(u, p, d.label, d.tip, { d.show, {} }), tight(tightOne), bip(d.bipolar), band(slot) { setTitle(d.name); }
    void paint(Graphics& g) override
    {
        const auto& L = ui.L(); const float s = 46, lw = 4, cx = (float) getWidth() * .5f, cy = 20 + s * .5f, r = s * .5f - lw * .5f - 1, a0 = juce::MathConstants<float>::pi * 1.25f, a1 = juce::MathConstants<float>::pi * 2.75f, av = a0 + (a1 - a0) * norm(), am = bip ? (a0 + a1) * .5f : a0;
        g.setColour(L.ttl); g.setFont(kit::fBold(14, 0)); g.drawText(name, -4, 0, getWidth() + 8, 18, Just::centred, false); const juce::PathStrokeType st(lw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded); auto arc = [&](float f, float t, Colour c) { juce::Path q; q.addCentredArc(cx, cy, r, r, 0, f, t, true); g.setColour(c); g.strokePath(q, st); };
        arc(a0, a1, juce::Colours::white.withAlpha(.09f)); if (std::abs(av - am) > .002f) arc(juce::jmin(av, am), juce::jmax(av, am), band < 0 ? L.acc : bandCol(band)); const float br = r - lw - 2; const Colour top(ui.look == 2 ? 0xff3d3d3d : ui.look == 1 ? 0xff32333c : 0xff3b3d78), bot(ui.look == 2 ? 0xff151515 : ui.look == 1 ? 0xff121317 : 0xff17183a);
        g.setGradientFill({ top, 0, cy - br, bot, 0, cy + br, false }); g.fillEllipse(cx - br, cy - br, 2 * br, 2 * br); { juce::Path q; q.addCentredArc(cx, cy, br - .5f, br - .5f, 0, -1.2f, 1.2f, true); g.setColour(juce::Colours::white.withAlpha(.16f)); g.strokePath(q, juce::PathStrokeType(1)); }
        const Pt c { cx, cy }; g.setColour(juce::Colours::white); g.drawLine({ c.getPointOnCircumference(br * .3f, av), c.getPointOnCircumference(br * .8f, av) }, 2.2f);
        auto t = shown(); if (tight && t.length() > 7) t = t.removeCharacters(" "); const auto f = kit::fMono(tight ? 10.5f : 12.f); const float w = tight ? 51.f : juce::jmin((float) getWidth(), juce::jmax(56.f, juce::GlyphArrangement::getStringWidth(f, t) + 10)); const RF pill(cx - w * .5f, 70, w, 22); well(g, pill, L, 6); if (hasKeyboardFocus(true)) { g.setColour(L.selbd); g.drawRoundedRectangle(pill.reduced(.5f), 6, 1); } g.setColour(L.val); g.setFont(f); g.drawText(t, pill, Just::centred, false);
    }
private:
    bool tight, bip; int band;
};
/** A few words in a dark frame, one of them chosen. */
class Choice : public kit::Tipped
{
public:
    Choice(kit::Ui& u, juce::RangedAudioParameter& p, const String& title, const juce::StringArray& names, const String& tip) : ui(u), at(p, [this](float v) { for (int i = 0; i < b.size(); ++i) b[i]->setToggleState(i == juce::roundToInt(v), juce::dontSendNotification); })
    {
        setTooltip(tip); setTitle(title); for (int i = 0; i < names.size(); ++i) { auto* k = b.add(new kit::Btn(u, names[i])); k->setTitle(title + " " + names[i]); k->setTooltip(tip); k->flat = true; k->h = 13.5f; addAndMakeVisible(k); k->onClick = [this, i] { at.setValueAsCompleteGesture((float) i); }; } at.sendInitialUpdate();
    }
    void resized() override { const auto r = getLocalBounds().reduced(3); const int n = b.size(); float sum = 0, x = (float) r.getX(); auto text = [](kit::Btn* k) { return juce::GlyphArrangement::getStringWidth(k->softFont(), k->text); }; for (auto* k : b) sum += text(k); const float more = ((float) (r.getWidth() - 2 * (n - 1)) - sum) / (float) n; for (auto* k : b) { const float w = text(k) + more; k->setBounds(juce::Rectangle<float>(x, (float) r.getY(), w, (float) r.getHeight()).toNearestInt()); x += w + 2; } }
    void paint(Graphics& g) override { well(g, getLocalBounds().toFloat(), ui.L(), 10); }
private:
    kit::Ui& ui; juce::OwnedArray<kit::Btn> b; juce::ParameterAttachment at;
};
/** The eight shapes with their little curves. */
class Shapes : public juce::Component
{
public:
    Shapes(kit::Ui& u, juce::RangedAudioParameter& p); void resized() override { for (int i = 0; i < b.size(); ++i) b[i]->setBounds(i % 4 * 49, i / 4 * 46, 45, 42); }
private:
    struct One : juce::Button { One(kit::Ui&, int); void paintButton(Graphics&, bool, bool) override; kit::Ui& ui; juce::Path icon; String word; }; juce::OwnedArray<One> b; juce::ParameterAttachment at;
};
/** The round band numbers. */
class BandChip : public juce::Button
{
public:
    BandChip(kit::Ui& u, int i) : juce::Button("Band " + String(i + 1)), ui(u), n(i) { setTitle("Band " + String(i + 1)); setMouseCursor(juce::MouseCursor::PointingHandCursor); } bool chosen = false, live = true;
    void paintButton(Graphics& g, bool hi, bool) override
    {
        const auto r = getLocalBounds().toFloat().withSizeKeepingCentre(24, 24); const float al = live ? 1.f : .35f; const auto c = bandCol(n); if (chosen && live) { g.setGradientFill({ c.withAlpha(.45f), r.getCentreX(), r.getCentreY(), c.withAlpha(0.f), r.getCentreX() + 16, r.getCentreY(), true }); g.fillEllipse(getLocalBounds().toFloat()); }
        g.setColour((chosen ? c : juce::Colours::black.withAlpha(hi ? .1f : .28f)).withMultipliedAlpha(al)); g.fillEllipse(r); g.setColour(c.withMultipliedAlpha(al)); g.drawEllipse(r, 2); g.setColour((chosen ? Colour(0xff100a20) : ui.L().tx).withMultipliedAlpha(al)); g.setFont(kit::fMono(11).boldened()); g.drawText(String(n + 1), getLocalBounds(), Just::centred, false);
    }
private:
    kit::Ui& ui; int n;
};

/** What the displays show: spectra, levels and what every band does right now. */
struct Feed
{
    static constexpr int NP = 320; static constexpr double LO = 10, HI = 22000; using Row = std::array<double, NP>; static const Row& fr() { static const Row r = [] { Row q {}; for (int i = 0; i < NP; ++i) q[(size_t) i] = LO * std::pow(HI / LO, i / (NP - 1.)); return q; }(); return r; }
    explicit Feed(EqProcessor& q) : p(q) { in.fill(-120); out.fill(-120); avg.fill(-120); }
    EqProcessor& p; Row in, out, avg; int avN = 0; bool frozen = false, live = false; struct Peak { double f, v; float a; double born, seen; bool hit; }; std::vector<Peak> tops; bool peaks = false, peakOut = true; float mono = 1; float lv[4] { -90, -90, -90, -90 }, pk[2] { -90, -90 }, makeup = 0; bool clip[2] {}; std::array<float, eq::kBands> dg {}, level {}; double phase = 0;
    void tick(double dt);
private:
    void spectrum(std::vector<std::atomic<float>>& ring, unsigned at, std::vector<float>& smooth, Row& to, bool learn, double k); void findTops(); void setSize(int order); std::unique_ptr<juce::dsp::FFT> fft; std::vector<juce::dsp::Complex<float>> a, b; std::vector<float> win, sI, sO; unsigned seen = 0; double quiet = 1; int size = 0;
};

/** The big display with the dots. */
class Display : public kit::Tipped
{
public:
    Display(kit::Ui& u, Feed& f) : ui(u), feed(f) { setTitle("Display"); }
    bool showIn = true, showOut = true; int sel = -1, range = 12, vis = 1; std::function<void(int)> onSelect, onRemove, onSwitch; std::function<void(double, double, int, int)> onAdd; void note(const String& t) { text = t; textEnd = juce::Time::getMillisecondCounterHiRes() + 4500; }
    void paint(Graphics&) override; void mouseDown(const juce::MouseEvent&) override; void mouseDrag(const juce::MouseEvent&) override; void mouseUp(const juce::MouseEvent&) override; void mouseMove(const juce::MouseEvent&) override; void mouseExit(const juce::MouseEvent&) override { hover = -1; mouse = { -1, -1 }; } void mouseDoubleClick(const juce::MouseEvent&) override; void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    Pt dotAt(int slot) const { const auto q = feed.p.params(); return { X(q.b[(size_t) slot].f), dotY(q.b[(size_t) slot], q.scale) }; } bool dragging() const { return drag >= 0; }
private:
    static constexpr float PL = 36, PR = 38, PT = 44, KH = 16; float W() const { return (float) getWidth(); } float PB() const { return (float) getHeight() - 22 - KH; } float span() const { return W() - PL - PR; } float X(double f) const { return PL + (float) (std::log(f / Feed::LO) / std::log(Feed::HI / Feed::LO)) * span(); } double Fx(float x) const { return Feed::LO * std::pow(Feed::HI / Feed::LO, (double) ((x - PL) / span())); }
    float Y0() const { return (PT + PB()) * .5f; } float unit() const { return (PB() - PT) * .46f / (float) range; } float Yg(double g) const { return Y0() - (float) g * unit(); } double Gy(float y) const { return -(y - Y0()) / unit(); } float Ys(double d) const { return PT + (float) juce::jlimit(0., 1., (-6 - d) / 84) * (PB() - PT); } float dotY(const eq::Band&, double scale) const;
    int hit(Pt) const; void put(int slot, const char* what, double v); void curves(const eq::Params&); static void curve(const eq::Band&, double g, double dg, double sr, Feed::Row&); template <class F> juce::Path line(const Feed::Row& r, F y) const { juce::Path s; const auto& f = Feed::fr(); s.preallocateSpace(3 * Feed::NP + 12); for (int i = 0; i < Feed::NP; ++i) { const float yy = y(r[(size_t) i]); if (i) s.lineTo(X(f[(size_t) i]), yy); else s.startNewSubPath(X(f[0]), yy); } return s; }
    void glow(Graphics& g, const juce::Path& s, Colour c, Colour halo, float w, float size) const { if (vis) for (const auto& [m, a] : { std::pair<float, float> { 1.f, .08f }, { .45f, .2f } }) { g.setColour(halo.withMultipliedAlpha(a)); g.strokePath(s, juce::PathStrokeType(w + size * m)); } g.setColour(c); g.strokePath(s, juce::PathStrokeType(w)); }
    void bubble(Graphics&, float x, float y, const juce::StringArray&, Colour) const;
    kit::Ui& ui; Feed& feed; int drag = -1, hover = -1; Pt mouse { -1, -1 }, last, at, off; juce::StringArray held; String text; double textEnd = 0, sr = 0;
    struct Seen { eq::Band b; double scale = -1; bool shown = false; }; std::array<Seen, eq::kBands> seen; std::array<Feed::Row, eq::kBands> cs {}, ghost {}; Feed::Row tot {}; bool any = false;
};
/** In and out meters with their dB scale. */
class Meters : public kit::Tipped
{
public:
    Meters(kit::Ui& u, Feed& f) : ui(u), feed(f) { setTitle("Meters"); setTooltip("In and out peak meters in dB (blue safe, purple near 0 dB, pink clip). Under them what Auto gain does. Click to reset the peaks."); }
    void mouseDown(const juce::MouseEvent&) override { feed.pk[0] = feed.pk[1] = -90; feed.clip[0] = feed.clip[1] = false; repaint(); } void paint(Graphics&) override;
private:
    kit::Ui& ui; Feed& feed;
};
/** Mono check of the whole sound. */
class MonoView : public kit::Tipped { public: MonoView(Feed& f) : feed(f) { setTitle("Mono check"); setTooltip("Mono check of the whole sound: right is safe, left means it gets thinner when everything is played in mono."); } void paint(Graphics&) override; private: Feed& feed; float v = 0; bool on = false; };
/** How strong Sniff works: a small bar to drag. */
class Strength : public kit::Tipped
{
public:
    Strength(kit::Ui& u) : ui(u) { setTitle("Sniff strength"); setTooltip("How strong Sniff works. Drag it before or after: the cuts it made follow. 0 is off, 100 is normal, 200 is deep and picky. Double click for 100."); setMouseCursor(juce::MouseCursor::LeftRightResizeCursor); setWantsKeyboardFocus(true); }
    float value = 100; std::function<void(float from, float to)> onChange; void to(float v) { v = (float) juce::roundToInt(juce::jlimit(0.f, 200.f, v)); if (v == value) return; const float o = value; value = v; repaint(); if (onChange) onChange(o, v); }
    void mouseDown(const juce::MouseEvent& e) override { mouseDrag(e); } void mouseDrag(const juce::MouseEvent& e) override { to(e.position.x / (float) getWidth() * 200); } void mouseDoubleClick(const juce::MouseEvent&) override { to(100); } void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { if (w.deltaY != 0) to(value + (w.deltaY > 0 ? 5.f : -5.f)); }
    bool keyPressed(const juce::KeyPress& k) override { if (k == juce::KeyPress::rightKey || k == juce::KeyPress::upKey) { to(value + 5); return true; } if (k == juce::KeyPress::leftKey || k == juce::KeyPress::downKey) { to(value - 5); return true; } return false; }
    void paint(Graphics& g) override { const auto& L = ui.L(); const auto r = getLocalBounds().toFloat().reduced(.5f); juce::Path c; c.addRoundedRectangle(r, 7); g.setColour(L.pn2); g.fillPath(c); { juce::Graphics::ScopedSaveState s(g); g.reduceClipRegion(c); const float x = r.getWidth() * value / 200; g.setColour(L.selbg); g.fillRect(r.withWidth(x)); g.setColour(L.selbd); g.fillRect(r.getX() + x - 1, r.getY(), 1.f, r.getHeight()); } g.setColour(hasKeyboardFocus(true) ? L.selbd : L.ln); g.strokePath(c, juce::PathStrokeType(1)); g.setColour(L.tx); g.setFont(kit::fSemi(12.5f, 0)); g.drawText("Strength " + String(juce::roundToInt(value)) + "%", getLocalBounds(), Just::centred, false); }
private:
    kit::Ui& ui;
};
/** The little picture of an EQ type, 22 x 16. */
juce::Path kindIcon(int kind);
/** How far the chosen band moves, and the shape of its saturation. */
class DynView : public kit::Tipped { public: DynView(Feed& f) : feed(f) { setTitle("Band movement"); setTooltip("How much this band moves right now: pink pulls down, mint pushes up. The yellow line is its level, the white mark the threshold."); } int sel = -1; void paint(Graphics&) override; private: Feed& feed; };
class SatView : public kit::Tipped { public: SatView(Feed& f) : feed(f) { setTitle("Saturation shape"); setTooltip("The shape that bends the sound of this band. The dot shows how hard it is driven."); } int sel = -1; void paint(Graphics&) override; private: Feed& feed; };
