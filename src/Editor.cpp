#include "Editor.h"
#include "BinaryData.h"
namespace kit
{
Fonts& fonts()
{
    static Fonts f = [] { auto t = [](const char* d, int n) { return juce::Typeface::createSystemTypefaceFor(d, (size_t) n); }; return Fonts { t(BinaryData::BarlowCondensedMedium_ttf, BinaryData::BarlowCondensedMedium_ttfSize), t(BinaryData::BarlowCondensedSemiBold_ttf, BinaryData::BarlowCondensedSemiBold_ttfSize), t(BinaryData::BarlowCondensedBold_ttf, BinaryData::BarlowCondensedBold_ttfSize), t(BinaryData::JetBrainsMonoRegular_ttf, BinaryData::JetBrainsMonoRegular_ttfSize) }; }();
    return f;
}
}
static kit::Product product()
{
    kit::Product q; q.name = "PurrrEQ"; q.pinkFrom = 5; q.repo = "PurrrEQ"; q.version = JucePlugin_VersionString; q.about = "An equaliser with dynamics and saturation in every band."; q.w = 1300; q.h = 700; q.base = 1; q.cheek = 30; q.headH = 56; q.soft = true; q.sub = String::fromUTF8("Studio 87 \xc2\xb7 everything in one EQ"); q.logoSvg = BinaryData::purrreq_svg; q.wide = true; q.history = true; q.barX = 256; q.choices = { { "Visuals", "vis", { "Calm", "Pretty" }, 1 } };
    q.guide = { "Double click the display to add a band. Drag its dot: sideways for the frequency, up and down for the gain. The mouse wheel sets the width.", "Pick a shape and, for shelves and cuts, how steep it is.", "Dynamics makes a band move with the sound: set Above, a threshold and a range down, and it only cuts while that range is too loud.", "Saturation adds harmonics to that range only, without making it louder.", "Solo plays only that range: drag the dot to hunt for an ugly tone.", "Sniff listens to your sound and suggests soft dynamic cuts where something sticks out. Undo removes them again.", "Keep Auto gain on to judge the tone and not the level.",
                "Display: mint is the sound going in, sky is what comes out. The thick line is the whole EQ, the thin moving line is what it does right now.", "Keys: A Auto gain, B Bypass, F Freeze, S Sniff, Delete removes the band, Ctrl Z undo, Shift drag for fine steps, Ctrl drag a dot sets its dynamic range, Alt click turns a band off, double click a knob for its default." };
    return q;
}
kit::Btn* EqBody::btn(const String& t, const String& title, const String& tip, std::function<void()> f, juce::uint32 col) { auto* b = own(new kit::Btn(ui, t, tip)); b->setTitle(title); b->h = 15; b->hue = col; b->onClick = std::move(f); return b; }
kit::Btn* EqBody::tab(const String& t, const String& tip, std::function<void()> f, int x, int w) { auto* b = btn(t, t, tip, std::move(f)); b->h = 14; b->flat = true; b->setBounds(x, 76, w, 24); return b; }
EqBody::EqBody(EqProcessor& pr) : kit::Shell(product(), pr.presets), feed(pr), p(pr)
{
    p.presets.rescan(); disp = own(new Display(ui, feed)); disp->setBounds(38, 64, 1104, 390); disp->onSelect = [this](int i) { select(i); }; disp->onRemove = [this](int i) { removeBand(i); }; disp->onSwitch = [this](int i) { flip(par::id(i, "on")); }; disp->onAdd = [this](double f, double g, int t, int s) { addBand(f, g, t, s); }; meters = own(new Meters(ui, feed)); meters->setBounds(1150, 64, 112, 628);
    disp->showIn = setting("in", 1) != 0; disp->showOut = setting("out", 1) != 0; disp->range = setting("rng", 12); if (disp->range != 3 && disp->range != 6 && disp->range != 30) disp->range = 12;
    tIn = tab("In", "Show the sound going in (mint).", [this] { disp->showIn = ! disp->showIn; set("in", disp->showIn ? 1 : 0); refresh(); }, 52, 32); tOut = tab("Out", "Show the sound coming out (sky).", [this] { disp->showOut = ! disp->showOut; set("out", disp->showOut ? 1 : 0); refresh(); }, 86, 38); tFrz = tab("Freeze", "Freeze: holds the spectrum. Shortcut F.", [this] { feed.frozen = ! feed.frozen; refresh(); }, 126, 55);
    tab("Sniff", "Sniff: listens to the last seconds, finds the ranges that stick out, and adds soft dynamic cuts for them. Undo removes them again. Shortcut S.", [this] { sniff(); }, 183, 45); tab("Clear", "Remove every band. Undo brings them back.", [this] { clearAll(); }, 230, 47);
    { const int r[] { 3, 6, 12, 30 }, x[] { 985, 1015, 1045, 1079 }, w[] { 28, 28, 32, 49 }; for (int i = 0; i < 4; ++i) { const int v = r[i]; scales[i] = tab(String(v) + (v == 30 ? " dB" : ""), "Scale of the curve: " + String(v) + " dB up and down.", [this, v] { disp->range = v; set("rng", v); refresh(); }, x[i], w[i]); scales[i]->setTitle("Scale " + String(v)); } }
    for (int i = 0; i < eq::kBands; ++i) { chips[i] = own(new BandChip(ui, i)); chips[i]->onClick = [this, i] { select(i); }; } addB = btn({}, "Add band", "Add a band (up to 24). Double click an empty spot on the display also adds one.", [this] { addBand(1000, 0); }); addB->sign = 2; addB->setBounds(1063, 468, 30, 28); delB = btn({}, "Remove band", "Remove this band. Double click its dot on the display does the same.", [this] { removeBand(sel); }); delB->sign = 3; delB->setBounds(1101, 468, 30, 28);
    soloB = btn("Solo", "Solo", "Solo: hear only the range this band works on. Drag the dot while it is on to find a tone.", [this] { if (used(sel)) p.solo = p.solo == sel ? -1 : sel; refresh(); }, hue::hot); soloB->h = 13; soloB->setBounds(445, 518, 40, 22);
    dynV = own(new DynView(feed)); dynV->setBounds(635, 521, 150, 16); satV = own(new SatView(feed)); satV->setBounds(905, 518, 58, 22); int x = 996; for (auto& d : par::global()) { auto* k = own(new EqKnob(ui, q(d.id), d, false, -1)); k->setBounds(x, 552, 64, 92); x += 69; }
    autoB = btn("Auto gain", "Auto gain", "Auto gain: keeps the sound as loud as before the EQ, so you judge the tone and not the level. Shortcut A.", [this] { flip("auto"); }, hue::good); autoB->setBounds(993, 656, 67, 28); bypB = btn("Bypass", "Bypass", "Bypass: compare with the untouched sound. Shortcut B.", [this] { flip("bypass"); }, hue::hot); bypB->setBounds(1065, 656, 66, 28);
    prev.setTitle("Previous preset"); next.setTitle("Next preset"); name.setTitle("Preset list"); zoom.setTitle("Window size"); setWantsKeyboardFocus(true); int first = -1; for (int i = eq::kBands; --i >= 0;) if (used(i)) first = i; select(first);
    onTravel = [this] { p.solo = -1; refresh(); }; onSettings = [this] { disp->vis = juce::jlimit(0, 1, setting("vis", 1)); startTimerHz(ui.power ? 15 : 30); repaint(); }; bubbles.toFront(false); onSettings(); timerCallback();
}
int EqBody::count() const { int n = 0; for (int i = 0; i < eq::kBands; ++i) n += used(i); return n; }
void EqBody::put(const String& id, float v) { auto& a = q(id); const float to = a.convertTo0to1(v); if (a.getValue() == to) return; a.beginChangeGesture(); a.setValueNotifyingHost(to); a.endChangeGesture(); }
void EqBody::select(int i)
{
    if (i == sel && ! bandParts.isEmpty()) return; sel = disp->sel = dynV->sel = satV->sel = i; if (p.solo >= 0) p.solo = i; const int s = juce::jmax(0, i); kn.clear(); bandParts.clear(); auto add = [this](auto* c, int x, int y, int w, int h) { bandParts.add(c); addAndMakeVisible(c); c->setBounds(x, y, w, h); return c; }; auto id = [&](const char* w) -> juce::RangedAudioParameter& { return q(par::id(s, w)); };
    shapes = add(new Shapes(ui, id("type")), 49, 554, 204, 88); slopes = add(new Choice(ui, id("slope"), "Slope", par::slopes(), "Slope: how steep the shelf or cut is, in dB per octave. 6 is very soft, 96 is almost a wall."), 49, 656, 204, 28); side = add(new Choice(ui, id("ch"), "Side", par::sides(), "Where this band works: both sides, only left, only right, only the middle or only the sides of the stereo image."), 283, 656, 202, 28);
    dyn = add(new Choice(ui, id("dyn"), "Dynamics", par::dyns(), "Off: a normal EQ band. Above: acts when this range gets louder than the threshold (range down = compressor, range up = expander). Below: acts when it gets quieter (range up lifts quiet parts, range down makes them quieter still)."), 515, 656, 270, 28); sat = add(new Choice(ui, id("sat"), "Saturation", par::sats(), "Tape: soft and round. Tube: warm, adds even harmonics. Crunch: hard edge. Fold: bright and synthetic."), 815, 656, 148, 28);
    onB = add(new kit::Toggle(ui, id("on"), "On", "This band on or off. Alt click a dot does the same."), 410, 518, 32, 22); onB->h = 13; onB->hue = hue::good; onB->setTitle("Band on"); const std::pair<const char*, int> at[] { { "f", 285 }, { "g", 352 }, { "q", 420 }, { "thr", 515 }, { "range", 569 }, { "ratio", 623 }, { "atk", 677 }, { "rel", 731 }, { "drive", 820 }, { "mix", 894 } }; for (auto& [k, x] : at) { const bool tight = x > 500 && x < 800; kn[k] = add(new EqKnob(ui, id(k), par::of(k), tight, s), x, 552, tight ? 53 : 64, 92); }
    bubbles.toFront(false); sig = {}; disp->repaint();
}
int EqBody::addBand(double f, double g, int type, int slope)
{
    int i = 0; while (i < eq::kBands && used(i)) ++i; if (i == eq::kBands) { disp->note("All 24 bands are in use"); return -1; } for (auto& d : par::band()) put(par::id(i, d.id), d.def); for (auto* w : { "ch", "dyn", "sat" }) put(par::id(i, w), 0); put(par::id(i, "on"), 1); put(par::id(i, "type"), (float) type); put(par::id(i, "slope"), (float) par::slopeIndex(slope)); put(par::id(i, "f"), (float) f); put(par::id(i, "g"), (float) g); put(par::id(i, "used"), 1); select(i); refresh(); return i;
}
void EqBody::removeBand(int i) { if (! used(i)) return; put(par::id(i, "used"), 0); p.solo = -1; int to = i; while (to < eq::kBands && ! used(to)) ++to; if (to == eq::kBands) { to = i; while (to >= 0 && ! used(to)) --to; } select(to); refresh(); }
void EqBody::clearAll() { mark(); p.solo = -1; for (int i = 0; i < eq::kBands; ++i) put(par::id(i, "used"), 0); select(-1); refresh(); mark(); }
void EqBody::sniff()
{
    constexpr int NP = Feed::NP; const auto& fr = Feed::fr(); if (feed.avN < 20) { disp->note("Play your sound for a few seconds first"); return; } mark(); std::array<double, NP> th {}, ex {};      // wider than one note, so it finds ringing ranges and not melody notes
    for (int i = 0; i < NP; ++i) { double a = 0, n = 0; for (int k = -7; k <= 7; ++k) { const int j = i + k; if (j < 0 || j >= NP) continue; const double w = 1 - std::abs(k) / 8.; a += w * std::pow(10., feed.avg[(size_t) j] / 10); n += w; } th[(size_t) i] = 10 * std::log10(a / n + 1e-13); }
    for (int i = 0; i < NP; ++i) { double a = 0; int n = 0; for (int k = -40; k <= 40; ++k) { const int j = i + k; if (j >= 0 && j < NP) { a += th[(size_t) j]; ++n; } } const double f = fr[(size_t) i]; ex[(size_t) i] = f < 90 || f > 14000 ? -9 : th[(size_t) i] - a / n; }
    struct Got { int i; double q, e; }; std::vector<Got> got; std::array<int, NP> ord; for (int i = 0; i < NP; ++i) ord[(size_t) i] = i; std::stable_sort(ord.begin(), ord.end(), [&](int a, int b) { return ex[(size_t) a] > ex[(size_t) b]; });
    for (int i : ord) { const double e = ex[(size_t) i]; if (got.size() >= 4 || e < 3) break; bool near = false; for (auto& g : got) near = near || std::abs(g.i - i) < 16; if (near) continue; int a = i, b = i; while (a > 0 && ex[(size_t) a] > e / 2) --a; while (b < NP - 1 && ex[(size_t) b] > e / 2) ++b; got.push_back({ i, juce::jlimit(.8, 4., fr[(size_t) i] / (fr[(size_t) b] - fr[(size_t) a] + 1)), e }); }
    std::sort(got.begin(), got.end(), [](auto& a, auto& b) { return a.i < b.i; }); if (got.empty()) { disp->note("Nothing sticks out, this sounds even"); return; } listening.clear(); juce::StringArray where;
    for (auto& g : got) { const double f = fr[(size_t) g.i]; const int s = addBand(f, 0); if (s < 0) break; put(par::id(s, "q"), (float) g.q); put(par::id(s, "dyn"), 1); put(par::id(s, "thr"), (float) juce::jlimit(-60., -6., feed.avg[(size_t) g.i] - 4.5 * std::log2(f / 1000) - 6 + 4)); put(par::id(s, "range"), (float) -juce::jlimit(3., 9., g.e * .8)); put(par::id(s, "ratio"), 4); put(par::id(s, "atk"), 4); put(par::id(s, "rel"), 100); listening.push_back({ s, {} }); where.add(par::hz((float) f)); }
    listenLeft = 45; const int n = (int) listening.size(); if (n) disp->note("Added " + String(n) + " dynamic cut" + (n > 1 ? "s" : "") + ": " + where.joinIntoString(", ") + ". Undo removes " + (n > 1 ? "them" : "it")); refresh(); mark();
}
bool EqBody::keyPressed(const juce::KeyPress& k)
{
    const auto m = k.getModifiers(); const int c = juce::CharacterFunctions::toLowerCase((juce::juce_wchar) k.getKeyCode()); if (m.isCommandDown() || m.isCtrlDown()) { if (c == 'z') { travel(m.isShiftDown() ? 1 : -1); return true; } if (c == 'y') { travel(1); return true; } return false; } if (m.isAltDown()) return false; if (k.isKeyCode(juce::KeyPress::deleteKey) || k.isKeyCode(juce::KeyPress::backspaceKey)) { if (sel < 0) return false; removeBand(sel); return true; }
    switch (juce::CharacterFunctions::toLowerCase(k.getTextCharacter())) { case 'a': flip("auto"); return true; case 'b': flip("bypass"); return true; case 'f': feed.frozen = ! feed.frozen; refresh(); return true; case 's': sniff(); return true; default: return false; }
}
void EqBody::paint(Graphics& g)
{
    kit::Shell::paint(g); const auto& L = ui.L(); const bool has = sel >= 0; card(g, { 38, 462, 1104, 40 }, L); g.setColour(Colour(hue::sky)); g.setFont(kit::fSemi(14, 0)); g.drawText("Bands", 49, 473, 36, 17, Just::centredLeft, false);
    struct C { int x, w; const char* t; }; const C cards[] { { 38, 226, "Shape" }, { 272, 224, "Band" }, { 504, 292, "Dynamics" }, { 804, 170, "Saturation" }, { 982, 160, "Output" } }; for (auto& c : cards) { card(g, { (float) c.x, 510, (float) c.w, 182 }, L); g.setColour(L.ttl.withMultipliedAlpha(has || c.x > 900 ? 1.f : .35f)); g.setFont(kit::fBold(16, 0)); g.drawText(c.t, c.x + 11, 518, 90, 22, Just::centredLeft, false); } g.setColour(L.val.withMultipliedAlpha(has ? 1.f : .35f)); g.setFont(kit::fMono(11)); g.drawText(which, 120, 518, 133, 22, Just::centredRight, false);
}
void EqBody::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes(), dt = last > 0 ? juce::jlimit(0., .3, (now - last) / 1000) : .03; last = now; feed.tick(dt); disp->repaint(); meters->repaint(); dynV->repaint(); satV->repaint(); auto tog = [](juce::Button* b, bool v) { if (b->getToggleState() != v) b->setToggleState(v, juce::dontSendNotification); };
    if (listenLeft > 0) { for (auto& l : listening) if (used(l.slot) && feed.level[(size_t) l.slot] > -80) l.v.push_back(feed.level[(size_t) l.slot]); if (--listenLeft == 0) { for (auto& l : listening) if (l.v.size() > 5 && used(l.slot)) { std::sort(l.v.begin(), l.v.end()); put(par::id(l.slot, "thr"), juce::jlimit(-70.f, 0.f, l.v[l.v.size() / 2] - 4)); } listening.clear(); amend(); } }      // the threshold is set from what each range really does
    if (! used(sel) && ! disp->dragging()) { int to = -1; for (int i = eq::kBands; --i >= 0;) if (used(i)) to = i; if (to != sel) select(to); } if (p.solo >= 0 && ! used(p.solo)) p.solo = -1;
    tog(tIn, disp->showIn); tog(tOut, disp->showOut); tog(tFrz, feed.frozen); const int r[] { 3, 6, 12, 30 }; for (int i = 0; i < 4; ++i) tog(scales[i], disp->range == r[i]); tog(autoB, get("auto") > .5f); tog(bypB, get("bypass") > .5f); tog(soloB, sel >= 0 && p.solo == sel);
    const auto P = p.params(); String t; for (auto& b : P.b) t << (b.used ? b.on ? "1" : "2" : "0") << b.type << b.dyn << b.sat << (b.drive > .5 ? "d" : ""); t << sel; if (sel >= 0) t << "s" << P.b[(size_t) sel].slope;
    if (t != sig)
    {
        sig = t; int n = 0; for (int i = 0; i < eq::kBands; ++i) { const auto& b = P.b[(size_t) i]; auto* c = chips[i]; c->setVisible(b.used); if (! b.used) continue; c->setBounds(85 + 30 * n++, 466, 32, 32); c->chosen = i == sel; c->live = b.on; c->repaint(); } const bool has = sel >= 0; const auto b = has ? P.b[(size_t) sel] : eq::Band(); const bool d = eq::hasDyn(b.type); for (auto* c : bandParts) dim(c, has); dim(slopes, has && eq::hasSlope(b.type)); dim(kn["g"], has && eq::hasGain(b.type)); dim(kn["q"], has && eq::hasQ(b.type) && ! (eq::hasSlope(b.type) && b.slope == 6)); dim(dyn, has && d); for (auto* k : { "thr", "range", "ratio", "atk", "rel" }) dim(kn[k], has && d && b.dyn); dim(sat, has && d); dim(kn["drive"], has && d); dim(kn["mix"], has && d && b.drive > .5);
        dim(soloB, has); dim(dynV, has); dim(satV, has); dim(delB, has); dim(addB, n < eq::kBands); onB->text = b.on ? "On" : "Off"; onB->repaint(); const String w = has ? "band " + String(sel + 1) + String::fromUTF8(" \xc2\xb7 ") + String(n) + " in use" : String("no band yet"); if (w != which) { which = w; repaint(38, 510, 226, 32); } repaint(38, 510, 940, 32);
    }
    if (++tick % 6 == 0) { for (int i = 0; i < eq::kBands; ++i) if (P.b[(size_t) i].used) { const auto& b = P.b[(size_t) i]; chips[i]->setTooltip("Band " + String(i + 1) + ": " + par::shapes()[b.type] + " at " + par::hz((float) b.f) + (b.dyn ? ", dynamic" : "") + (b.drive > 0 ? ", " + par::sats()[b.sat] : String()) + ". Click to edit it here."); } if (! disp->dragging()) watch(); } refreshName();
}
