#include "Views.h"
using juce::jlimit;

// ---------------------------------------------------------------- shapes
Shapes::One::One(kit::Ui& u, int i) : juce::Button(par::shapes()[i]), ui(u)
{
    static const char* const p[] { "M2 14 C12 14 13 4 18 4 C23 4 24 14 34 14", "M2 5 C14 5 14 14 34 14", "M2 14 C22 14 22 5 34 5", "M4 19 C9 8 11 7 34 7", "M2 7 C25 7 27 8 32 19", "M2 6 C14 6 16 7 18 19 C20 7 22 6 34 6", "M4 19 C13 17 14 5 18 5 C22 5 23 17 32 19", "M2 16 C12 16 24 4 34 4" }; static const char* const w[] { "Bell", "Lo shelf", "Hi shelf", "Lo cut", "Hi cut", "Notch", "Pass", "Tilt" };
    static const char* const t[] { "Bell: lifts or cuts around one frequency.", "Low shelf: lifts or cuts everything below.", "High shelf: lifts or cuts everything above.", "Low cut: removes everything below.", "High cut: removes everything above.", "Notch: takes out one narrow tone completely.", "Band pass: keeps only this range.", "Tilt: turns the whole sound darker or brighter around this frequency." };
    icon = juce::Drawable::parseSVGPath(p[i]); word = w[i]; setTitle(par::shapes()[i]); setTooltip(t[i]); setMouseCursor(juce::MouseCursor::PointingHandCursor);
}
void Shapes::One::paintButton(Graphics& g, bool hi, bool)
{
    const auto& L = ui.L(); const auto r = getLocalBounds().toFloat().reduced(.5f); const bool on = getToggleState(); g.setColour(on ? L.selbg : L.pn2); g.fillRoundedRectangle(r, 8); g.setColour(on ? L.selbd : hi || hasKeyboardFocus(true) ? L.selbd.withAlpha(.5f) : L.ln); g.drawRoundedRectangle(r, 8, 1);
    g.setColour(on ? juce::Colours::white : L.tx); g.strokePath(icon, juce::PathStrokeType(2, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), juce::AffineTransform::scale(.909f).translated((float) getWidth() * .5f - 16.36f, 3)); g.setFont(kit::fSemi(12, 0)); g.drawText(word, 0, 23, getWidth(), 16, Just::centred, false);
}
Shapes::Shapes(kit::Ui& u, juce::RangedAudioParameter& p) : at(p, [this](float v) { for (int i = 0; i < b.size(); ++i) b[i]->setToggleState(i == juce::roundToInt(v), juce::dontSendNotification); }) { setTitle("Shape"); for (int i = 0; i < 8; ++i) { auto* k = b.add(new One(u, i)); addAndMakeVisible(k); k->onClick = [this, i] { at.setValueAsCompleteGesture((float) i); }; } at.sendInitialUpdate(); }

juce::Path kindIcon(int k)
{
    static const char* const p[] { "M3 11 L33 11", "M3 11 C9 11 11 11 13 7 C15 3 15 17 18 3 C21 17 21 3 23 7 C25 11 27 11 33 11", "M4 17 C10 17 12 6 18 6 C24 6 26 17 32 17 M18 2 L18 6", "M12 20 L12 9 C12 1 24 1 24 9 L24 20 Z M15 13 L21 13 M18 9 L18 13", "M12 3 C6 3 6 8 12 8 C6 8 6 13 12 13 C6 13 6 18 12 18 M24 3 C30 3 30 8 24 8 C30 8 30 13 24 13 C30 13 30 18 24 18 M18 3 L18 18", "M2 15 C10 15 12 5 20 5 C28 5 30 7 34 7", "M2 14 C8 14 8 4 14 4 C20 4 19 16 23 16 C27 16 27 12 34 12", "M3 17 L9 17 L9 12 L15 12 L15 5 L21 5 L21 12 L27 12 L27 17 L33 17" };
    auto q = juce::Drawable::parseSVGPath(p[jlimit(0, 7, k)]); q.applyTransform(juce::AffineTransform::scale(.61f).translated(0, 1.3f)); return q;
}

// ---------------------------------------------------------------- what is shown
void Feed::setSize(int order) { size = 1 << order; fft = std::make_unique<juce::dsp::FFT>(order); a.assign((size_t) size, {}); b.assign((size_t) size, {}); sI.assign((size_t) size / 2, 0); sO = sI; win.resize((size_t) size); for (int i = 0; i < size; ++i) { const double x = 2 * eq::kPi * i / size; win[(size_t) i] = (float) (.42 - .5 * std::cos(x) + .08 * std::cos(2 * x)); } }
void Feed::spectrum(std::vector<std::atomic<float>>& ring, unsigned end, std::vector<float>& smooth, Row& to, bool learn, double k)
{
    const unsigned mask = (unsigned) eq::Live::n - 1; for (int i = 0; i < size; ++i) { const unsigned q = (end - (unsigned) size + (unsigned) i) & mask; const float w = win[(size_t) i]; a[(size_t) i] = { ring[q * 2].load(std::memory_order_relaxed) * w, ring[q * 2 + 1].load(std::memory_order_relaxed) * w }; }
    fft->perform(a.data(), b.data(), false); const float keep = (float) std::pow(.72, k), sc = 1.f / (float) size; for (int j = 1; j < size / 2; ++j) { const float m = std::sqrt((std::norm(b[(size_t) j]) + std::norm(b[(size_t) (size - j)])) * .25f) * sc; auto& s = smooth[(size_t) j]; s = s * keep + m * (1 - keep); if (! std::isfinite(s)) s = 0; }      // one transform holds both sides: left in the real, right in the imaginary part
    const double df = p.rate.load() / size, up = 1 - std::pow(.4, k), down = 1.1 * k; auto v2 = [&](int j) { return j > 0 && j < size / 2 ? (double) smooth[(size_t) j] : 0.; };
    for (int i = 0; i < NP; ++i)
    {
        const double f = fr()[(size_t) i], lo = f / 1.0125 / df, hi = f * 1.0125 / df; double v; if (hi - lo < 1.5) { const double x = f / df; const int j = (int) x; const double t = x - j; v = 20 * (std::log10(v2(j) + 1e-8) * (1 - t) + std::log10(v2(j + 1) + 1e-8) * t); } else { double m = 0; int n = 0; for (int j = (int) std::ceil(lo); j <= hi && j < size / 2; ++j) { m += v2(j) * v2(j); ++n; } v = 10 * std::log10(m / juce::jmax(1, n) + 1e-16); }
        v = juce::jmax(-130., v + 4.5 * std::log2(f / 1000) + 6); auto& o = to[(size_t) i]; o = v > o ? o + (v - o) * up : juce::jmax(v, o - down); if (learn && v > -100) { auto& g = avg[(size_t) i]; g = avN < 2 ? v : g + (v - g) * .02 * k; }
    }
}
void Feed::tick(double dt)
{
    const double k = dt * 60; phase += dt; auto& l = p.live; const unsigned now = l.at.load(std::memory_order_acquire); quiet = now != seen ? 0 : quiet + dt; seen = now; live = quiet < .3; const int order = p.rate.load() > 50000 ? 14 : 13; if (size != 1 << order) setSize(order);
    float top = 0; for (int i = 0; i < 4; ++i) { const float q = p.peak[i].exchange(0), v = juce::Decibels::gainToDecibels(q, -90.f); if (i < 2) top = juce::jmax(top, q); lv[i] = juce::jmax(v, lv[i] - (float) dt * 40, -90.f); auto& m = pk[i / 2]; m = juce::jmax(m, v); if (v > 0) clip[i / 2] = true; } for (size_t i = 0; i < (size_t) eq::kBands; ++i) { dg[i] = live ? l.dg[i].load(std::memory_order_relaxed) : 0; level[i] = live ? l.lv[i].load(std::memory_order_relaxed) : -90; } makeup = l.makeup.load(std::memory_order_relaxed); mono = l.mono.load(std::memory_order_relaxed);
    if (frozen) return; if (live) { const bool learn = top > .001f; spectrum(l.in, now, sI, in, learn, k); spectrum(l.out, now, sO, out, false, k); if (learn) ++avN; if (peaks) findTops(); } else for (auto* r : { &in, &out }) for (auto& v : *r) v = juce::jmax(-120., v - 1.1 * k);
}

/** The loudest tones right now, at most five, each followed calmly. */
void Feed::findTops()
{
    const auto& s = peakOut ? sO : sI; const double df = p.rate.load() / size; auto db = [&](int j) { return 20 * std::log10(s[(size_t) j] + 1e-9); }; auto w = [&](int j) { return db(j) + 3.2 * std::log2(j * df / 1000); }; std::vector<std::pair<double, int>> c; for (int j = 3; j < size / 2 - 3 && j * df < 18000; ++j) { const float v = s[(size_t) j]; if (v > 5e-5f && v > s[(size_t) j - 1] && v >= s[(size_t) j + 1] && v > s[(size_t) j - 2] && v > s[(size_t) j + 2]) c.push_back({ w(j), j }); } std::sort(c.begin(), c.end(), [](auto& a, auto& b) { return a.first > b.first; });
    std::vector<int> got; for (auto& [lv_, j] : c) { if (got.size() >= 5 || lv_ < c[0].first - 26) break; bool near = false; for (int g : got) near = near || std::abs(std::log2(g / (double) j)) < .55; if (! near) got.push_back(j); }
    for (int j : got) { const double y0 = db(j - 1), y1 = db(j), y2 = db(j + 1), q = y0 - 2 * y1 + y2, d = q != 0 ? (y0 - y2) / (2 * q) : 0, f = (j + d) * df, v = y1 - (y0 - y2) * d / 4 + 13.56; Peak* t = nullptr; bool near = false; for (auto& o : tops) { const double e = std::abs(std::log2(o.f / f)); if (! o.hit && e < .12) { t = &o; break; } near = near || e < .5; } if (! t) { if (tops.size() >= 5 || near) continue; tops.push_back({ f, v, 0, phase, phase, true }); continue; } t->hit = true; t->seen = phase; t->f += (f - t->f) * (std::abs(std::log2(t->f / f)) > .03 ? .6 : .25); t->v += (v - t->v) * (v > t->v ? .6 : .15); }
    for (auto& o : tops) { o.a = jlimit(0.f, 1.f, o.a + (o.hit && phase - o.born > .06 ? .3f : phase - o.seen > .45 ? -.18f : 0.f)); o.hit = false; } tops.erase(std::remove_if(tops.begin(), tops.end(), [this](auto& o) { return o.a <= 0 && phase - o.seen > .3; }), tops.end());
}

// ---------------------------------------------------------------- display
float Display::dotY(const eq::Band& b, double scale) const { if (! eq::hasGain(b.type)) return Y0(); const double m = range * 1.05; return Yg(jlimit(-m, m, b.type == 7 ? 0. : b.g * scale / 100 * (eq::hasSlope(b.type) ? .5 : 1.))); }
void Display::curve(const eq::Band& b, double g, double dg, double rate, Feed::Row& to) { const auto s = eq::moved(b.type, b.f, b.q, b.slope, b.dyn > 0, g, dg, rate, b.md); for (size_t i = 0; i < to.size(); ++i) { const double f = Feed::fr()[i]; to[i] = f < rate * .499 ? eq::magDb(s, f, rate) : -120; } }
void Display::curves(const eq::Params& q)
{
    const double now = feed.p.rate.load(); const bool all = now != sr; sr = now; bool changed = all; for (size_t i = 0; i < (size_t) eq::kBands; ++i)
    {
        const auto& b = q.b[i]; auto& s = seen[i]; const bool on = b.used && b.on; const auto& o = s.b; if (! all && s.shown == on && (! on || (s.scale == q.scale && o.type == b.type && o.slope == b.slope && o.f == b.f && o.g == b.g && o.q == b.q && o.dyn == b.dyn && o.range == b.range && o.md == b.md))) continue;
        s.b = b; s.scale = q.scale; s.shown = on; changed = true; if (on) { const double g = eq::hasGain(b.type) ? b.g * q.scale / 100 : 0; curve(b, g, 0, sr, cs[i]); if (b.dyn) curve(b, g, b.range * juce::jmin(1., q.scale / 100), sr, ghost[i]); }
    }
    if (changed) { tot.fill(0); any = false; for (size_t i = 0; i < seen.size(); ++i) { any = any || q.b[i].used; if (seen[i].shown) for (size_t k = 0; k < tot.size(); ++k) tot[k] += cs[i][k]; } } else { any = false; for (auto& b : q.b) any = any || b.used; }
}
void Display::bubble(Graphics& g, float x, float y, const juce::StringArray& l, Colour c) const
{
    const auto f = kit::fMono(12); float w = 0; for (auto& t : l) w = juce::jmax(w, juce::GlyphArrangement::getStringWidth(f, t)); w += 18; const float h = (float) l.size() * 16 + 10, bx = jlimit(PL, W() - PR - w, x - w / 2); float by = y - h - 20; if (by < PT) by = y + 20;
    const RF r(bx, by, w, h); g.setColour(Colour(0xed0a081a)); g.fillRoundedRectangle(r, 8); g.setColour(c); g.drawRoundedRectangle(r, 8, 1.2f); for (int i = 0; i < l.size(); ++i) say(g, l[i], bx + 9, by + 17 + (float) i * 16, f, i ? juce::Colours::white : Colour(hue::yel));
}
void Display::paint(Graphics& g)
{
    const auto& L = ui.L(); const auto q = feed.p.params(); curves(q); const float w = W(), h = (float) getHeight(), pb = PB(), sp = span(); const Colour sky(hue::sky), good(hue::good), yel(hue::yel), lav(hue::lav), org(hue::org), white = juce::Colours::white;
    { juce::Path clip; clip.addRoundedRectangle(getLocalBounds().toFloat(), 12); g.saveState(); g.reduceClipRegion(clip); } { juce::ColourGradient bg(ui.look == 2 ? Colour(0xff101012) : ui.look == 1 ? Colour(0xff0d1016) : Colour(0xff0b0c22), 0, 0, Colour(0xff030409), 0, h, false); bg.addColour(.6, L.dsp); g.setGradientFill(bg); g.fillAll(); }
    const bool chosen = sel >= 0 && q.b[(size_t) sel].used; if (vis && chosen && q.b[(size_t) sel].on) { const auto c = bandCol(sel); const float x = X(q.b[(size_t) sel].f), y = dotY(q.b[(size_t) sel], q.scale); g.setGradientFill({ c.withAlpha(.16f), x, y, c.withAlpha(0.f), x + 240, y, true }); g.fillEllipse(x - 240, y - 240, 480, 480); }
    const auto f12 = kit::fSemi(12, 0); for (int f : { 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000 }) { const float x = X(f); g.setColour(sky.withAlpha(.1f)); g.fillRect(x - .5f, PT, 1.f, pb - PT); say(g, f >= 1000 ? String(f / 1000) + "k" : String(f), x, h - 6, f12, sky, 0); }
    for (int k = -2; k <= 2; ++k) { const double v = k * range / 2.; const float y = Yg(v); g.setColour(k ? white.withAlpha(.07f) : yel.withAlpha(.28f)); g.fillRect(PL, y - .5f, sp, 1.f); say(g, String(v > 0 ? "+" : "") + par::trim0(String(v, 1)), PL - 6, y + 4, f12, yel, 1); } for (int d : { -6, -24, -42, -60, -78 }) say(g, String(d), w - PR + 7, Ys(d) + 4, f12, good);
    for (int m = 12; m <= 136; ++m) { const double f = 440 * std::pow(2., (m - 69) / 12.); const float x0 = juce::jmax(PL, X(f * .9715319)), x1 = juce::jmin(w - PR, X(f * 1.0293022)); if (x1 <= PL || x0 >= w - PR) continue; const int n = m % 12; g.setColour(Colour(n == 1 || n == 3 || n == 6 || n == 8 || n == 10 ? 0xff0b0c14 : 0xff8f8ca6)); g.fillRect(x0, pb + 3, x1 - x0 - .6f, KH - 4); }
    if (chosen) { const float x = X(q.b[(size_t) sel].f); juce::Path t; t.addTriangle(x - 5, pb, x + 5, pb, x, pb + 7); g.setColour(bandCol(sel)); g.fillPath(t); }
    g.saveState(); g.reduceClipRegion(juce::Rectangle<float>(PL, PT - 6, sp, pb - PT + 6).toNearestInt()); auto ys = [this](double v) { return Ys(v); }; auto yg = [this](double v) { return Yg(v); }; auto close = [&](juce::Path s, float y) { s.lineTo(w - PR, y); s.lineTo(PL, y); s.closeSubPath(); return s; };
    if (showIn) { const auto s = line(feed.in, ys); g.setGradientFill({ good.withAlpha(.38f), 0, PT, good.withAlpha(.02f), 0, pb, false }); g.fillPath(close(s, pb)); g.setColour(good.withAlpha(.55f)); g.strokePath(s, juce::PathStrokeType(1.1f)); } if (showOut) glow(g, line(feed.out, ys), sky, sky, 1.7f, 8);
    for (int i = 0; i < eq::kBands; ++i)
    {
        const auto n = (size_t) i; const auto& b = q.b[n]; if (! seen[n].shown) continue; const auto c = bandCol(i); const bool on = i == sel || i == hover, cut = b.type >= 3 && b.type <= 6; const auto s = line(cs[n], yg); juce::ColourGradient gr(c.withAlpha(on ? .42f : .2f), 0, PT, c.withAlpha(cut ? on ? .16f : .08f : on ? .42f : .2f), 0, pb, false); gr.addColour(.5, c.withAlpha(.03f)); g.setGradientFill(gr); g.fillPath(close(s, Y0())); if (on) { g.setColour(c.withAlpha(.8f)); g.strokePath(s, juce::PathStrokeType(1.2f)); }
        if (b.dyn) { const float dash[] { 3, 4 }; juce::Path d; juce::PathStrokeType(1.2f).createDashedStroke(d, line(ghost[n], yg), dash, 2); g.setColour(c.withAlpha(on ? .8f : .35f)); g.fillPath(d); }
    }
    { Feed::Row t = tot, r {}; bool moves = false; for (int i = 0; i < eq::kBands; ++i) { const auto n = (size_t) i; const double d = feed.dg[n]; if (seen[n].shown && std::abs(d) > .05) { moves = true; curve(q.b[n], eq::hasGain(q.b[n].type) ? q.b[n].g * q.scale / 100 : 0, d, sr, r); for (size_t k = 0; k < t.size(); ++k) t[k] += r[k] - cs[n][k]; } } if (moves) { g.setColour(white.withAlpha(.9f)); g.strokePath(line(t, yg), juce::PathStrokeType(1.5f)); } }      // what it does right now
    { const float al = q.bypass ? .35f : 1.f; glow(g, line(tot, yg), yel.withAlpha(al), org.withAlpha(al), 2.8f, 12); } g.restoreState();
    if (feed.peaks)
    {
        const auto& on = showOut || ! showIn ? feed.out : feed.in; const auto f = kit::fSemi(12, 0); std::vector<RF> box; auto tops = feed.tops; std::sort(tops.begin(), tops.end(), [](auto& a, auto& b) { return a.v > b.v; });
        for (auto& t : tops)
        {
            if (t.a <= 0) continue; const float x = X(t.f), y = juce::jmax(PT + 4, Ys(on[(size_t) jlimit(0, Feed::NP - 1, juce::roundToInt(std::log(t.f / Feed::LO) / std::log(Feed::HI / Feed::LO) * (Feed::NP - 1)))])); const auto l1 = String(t.v, 1) + " dB", l2 = noteName(t.f) + "  " + par::hz((float) t.f); const float tw = juce::jmax(juce::GlyphArrangement::getStringWidth(f, l1), juce::GlyphArrangement::getStringWidth(f, l2)) + 14; RF b(jlimit(PL + 2, w - PR - tw - 2, x - tw / 2), jlimit(PT - 2, pb - 40, y - 44), tw, 32); for (int k = 0; k < 6; ++k) for (auto& o : box) if (b.expanded(1.5f, 1).intersects(o)) b.setY(o.getY() + 36); if (b.getY() > pb - 36) continue; box.push_back(b);
            g.setColour(white.withAlpha(.45f * t.a)); g.drawLine(x, b.getBottom(), x, y, 1); g.setColour(white.withAlpha(t.a)); g.fillEllipse(x - 3, y - 3, 6, 6); g.setColour(Colour(0xdb090814).withMultipliedAlpha(t.a)); g.fillRoundedRectangle(b, 6); g.setColour(sky.withAlpha(.55f * t.a)); g.drawRoundedRectangle(b, 6, 1); say(g, l1, b.getCentreX(), b.getY() + 13, f, yel.withAlpha(t.a), 0); say(g, l2, b.getCentreX(), b.getY() + 26, f, white.withAlpha(t.a), 0);
        }
    }
    if (q.linear()) say(g, "Linear phase in use: " + String(juce::roundToInt(eq::LinFir::kDelay / sr * 1000)) + " ms delay", PL + 8, pb - 9, f12, sky);
    for (int i = 0; i < eq::kBands; ++i)
    {
        const auto n = (size_t) i; const auto& b = q.b[n]; if (! b.used) continue; const float x = jlimit(PL, w - PR, X(b.f)), y = dotY(b, q.scale); const auto c = bandCol(i); const bool on = i == sel; const double m = range * 1.05, d = feed.dg[n];
        if (b.on && b.dyn && std::abs(d) > .02 && (b.type == 3 || b.type == 4)) { const float x2 = jlimit(PL, w - PR, X(jlimit(10., 22000., b.f * std::pow(2., (b.type == 3 ? -d : d) / b.slope)))); g.setColour(d < 0 ? Colour(hue::hot) : good); juce::Path s; s.startNewSubPath(x, y); s.lineTo(x2 + .01f, y); g.strokePath(s, juce::PathStrokeType(4, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); }
        else if (b.on && b.dyn && std::abs(d) > .02) { const float y2 = Yg(jlimit(-m, m, ((eq::hasGain(b.type) && b.type != 7 ? b.g * q.scale / 100 : 0) + (b.type == 5 ? -std::abs(d) : (double) d)) * (eq::hasSlope(b.type) ? .5 : 1.))); g.setColour(d < 0 ? Colour(hue::hot) : good); juce::Path s; s.startNewSubPath(x, y); s.lineTo(x, y2); g.strokePath(s, juce::PathStrokeType(4, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); }
        if (b.drive > .5 && b.on && eq::hasDyn(b.type)) for (int k = 0; k < 3; ++k) { const float r = 15 + (float) k * 4 + (feed.live && vis ? (float) std::sin(feed.phase * 11 + k) * 1.4f : 0); g.setColour(org.withAlpha((float) ((.5 - .13 * k) * b.drive / 100))); g.drawEllipse(x - r, y - r, 2 * r, 2 * r, 2); }
        if (on) { g.setColour(c.withAlpha(.25f + (vis ? .1f * (float) std::sin(feed.phase * 2) : 0))); g.fillEllipse(x - 18, y - 18, 36, 36); } const float r = on ? 11.5f : 9.5f; g.setColour(b.on ? on ? c : Colour(0xff141426) : Colour(0xff26262e)); g.fillEllipse(x - r, y - r, 2 * r, 2 * r); g.setColour(b.on ? c : Colour(0xff777777)); g.drawEllipse(x - r, y - r, 2 * r, 2 * r, 2.4f); say(g, String(i + 1), x, y + 4, kit::fMono(11.5f).boldened(), on && b.on ? Colour(0xff100a20) : b.on ? white : Colour(0xff999999), 0);
    }
    const int hi = drag >= 0 ? drag : hover; if (hi >= 0 && q.b[(size_t) hi].used)
    {
        const auto& b = q.b[(size_t) hi]; const auto wide = par::of("q").show((float) b.q); juce::StringArray l { noteName(b.f) + "  " + par::hz((float) b.f), eq::hasGain(b.type) ? par::db((float) b.g) + (eq::hasQ(b.type) ? "  Q " + wide : String()) : eq::hasSlope(b.type) ? String(b.slope) + " dB/oct" : "Q " + wide }; if (b.dyn) l.add("moves " + par::db(feed.dg[(size_t) hi])); bubble(g, X(b.f), dotY(b, q.scale), l, bandCol(hi));
    }
    else if (mouse.x > PL && mouse.x < w - PR && mouse.y > PT && mouse.y < pb) { g.setColour(white.withAlpha(.25f)); g.fillRect(mouse.x - .5f, PT, 1.f, pb - PT); const bool right = mouse.x > w - 150; const double f = Fx(mouse.x); say(g, noteName(f) + "  " + par::hz((float) f), mouse.x + (right ? -8.f : 8.f), pb - 8, kit::fSemi(13, 0), lav, right ? 1 : -1); }
    if (! any && ! feed.live) say(g, "Double click anywhere to add a band", w / 2, Y0() - 26, kit::fSemi(20, 0), lav, 0);
    if (juce::Time::getMillisecondCounterHiRes() < textEnd) { const auto f = kit::fSemi(15, 0); const float tw = juce::GlyphArrangement::getStringWidth(f, text) + 26; const RF r(w / 2 - tw / 2, pb - 38, tw, 26); g.setColour(Colour(0xeb0c0822)); g.fillRoundedRectangle(r, 13); g.setColour(lav); g.drawRoundedRectangle(r, 13, 1); say(g, text, w / 2, pb - 20, f, white, 0); }
    for (auto r : { RF(11, 9, 391.5f, 30), RF(w - 201.5f, 9, 190.5f, 30) }) { g.setColour(Colour(0x99080a18)); g.fillRoundedRectangle(r, 10); g.setColour(L.ln); g.drawRoundedRectangle(r.reduced(.5f), 10, 1); } g.setColour(sky); g.setFont(kit::fSemi(14, 0)); g.drawText("Scale", RF(w - 192, 9, 36, 30), Just::centredLeft, false);
    g.restoreState(); g.setColour(L.ln); g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(.5f), 12, 1);
}
int Display::hit(Pt m) const { const auto q = feed.p.params(); int b = -1; float d = 260; for (int i = 0; i < eq::kBands; ++i) if (q.b[(size_t) i].used) { const Pt c { X(q.b[(size_t) i].f), dotY(q.b[(size_t) i], q.scale) }; const float e = c.getDistanceSquaredFrom(m) - (i == sel ? 60.f : 0.f); if (e < d) { d = e; b = i; } } return b; }
void Display::put(int slot, const char* what, double v) { const auto id = par::id(slot, what); auto* a = feed.p.apvts.getParameter(id); if (! held.contains(id)) { held.add(id); a->beginChangeGesture(); } const float to = a->convertTo0to1((float) v); if (to != a->getValue()) a->setValueNotifyingHost(to); }
void Display::mouseDown(const juce::MouseEvent& e)
{
    if (! e.mods.isLeftButtonDown() || (e.mods.isPopupMenu() && ! e.mods.isCommandDown())) return; const int i = hit(e.position); if (i < 0) return; if (e.mods.isAltDown()) { if (onSwitch) onSwitch(i); return; } if (onSelect) onSelect(i); drag = i; last = at = e.position; const auto d = dotAt(i); off = at - d; setMouseCursor(juce::MouseCursor::DraggingHandCursor);
}
void Display::mouseDrag(const juce::MouseEvent& e)
{
    if (drag < 0 || e.position == last) return; const auto q = feed.p.params(); const auto& b = q.b[(size_t) drag]; if (! b.used) return; const auto step = (e.position - last) * (e.mods.isShiftDown() ? .2f : 1.f); last = e.position; mouse = e.position;
    if (e.mods.isCommandDown()) { put(drag, "range", jlimit(-30., 30., b.range - step.y / unit())); if (! b.dyn) put(drag, "dyn", 1); return; }
    at += step; put(drag, "f", jlimit(10., 22000., Fx(at.x - off.x))); if (b.type == 7) put(drag, "g", jlimit(-30., 30., b.g - step.y * range / 200.)); else if (eq::hasGain(b.type)) { double v = jlimit(-30., 30., Gy(at.y - off.y) / (juce::jmax(.05, q.scale / 100) * (eq::hasSlope(b.type) ? .5 : 1.))); if (std::abs(v) < range * .012) v = 0; put(drag, "g", v); }
}
void Display::mouseUp(const juce::MouseEvent& e) { for (auto& id : held) feed.p.apvts.getParameter(id)->endChangeGesture(); held.clear(); drag = -1; mouseMove(e); }
void Display::mouseMove(const juce::MouseEvent& e) { mouse = e.position; hover = hit(mouse); setMouseCursor(hover >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::CrosshairCursor); }
void Display::mouseDoubleClick(const juce::MouseEvent& e)
{
    const auto m = e.position; const int i = hit(m); if (i >= 0) { if (onRemove) onRemove(i); hover = -1; return; } if (m.y < PT || m.y > PB() || ! onAdd) return; const double f = jlimit(10., 22000., Fx(m.x)), g = jlimit(-30., 30., Gy(m.y)); f < 35 ? onAdd(f, 0, 3, 24) : f > 15000 ? onAdd(f, 0, 4, 12) : onAdd(f, g, f < 90 ? 1 : f > 8000 ? 2 : 0, 12);
}
void Display::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) { const int i = hit(e.position); if (i < 0 || drag >= 0 || w.deltaY == 0) return; if (i != sel && onSelect) onSelect(i); put(i, "q", jlimit(.1, 40., feed.p.params().b[(size_t) i].q * std::pow(e.mods.isShiftDown() ? 1.03 : 1.12, w.deltaY > 0 ? 1 : -1))); for (auto& id : held) feed.p.apvts.getParameter(id)->endChangeGesture(); held.clear(); }

// ---------------------------------------------------------------- meters
void Meters::paint(Graphics& g)
{
    const auto& L = ui.L(); card(g, getLocalBounds().toFloat(), L); const float w = (float) getWidth(), top = 41, bot = (float) getHeight() - 63; auto yd = [&](float v) { return top + (jlimit(-60.f, 6.f, v) - 6) / -66 * (bot - top); }; const Colour hot(hue::hot), lav(hue::lav), sky(hue::sky);
    const auto f = kit::fBold(13, 0); say(g, "IN", 19, top - 20, f, sky, 0); say(g, "OUT", w - 20, top - 20, f, sky, 0); const float xs[] { 9, 20, w - 30, w - 19 }; auto part = [&](float x, float y, float from, float to, Colour c) { const float a = juce::jmax(y, yd(from)), b = yd(to); if (b > a) { g.setColour(c); g.fillRect(x, a, 10.f, b - a); } };
    for (int i = 0; i < 4; ++i) { g.setColour(Colour(hue::dark)); g.fillRect(xs[i], top, 10.f, bot - top); const float y = yd(feed.lv[i]); part(xs[i], y, 6, 0, hot); part(xs[i], y, 0, -12, Colour(hue::pur)); part(xs[i], y, -12, -60, sky); } for (int i = 0; i < 2; ++i) { g.setColour(feed.clip[i] ? hot : Colour(0xff2a1030)); g.fillRect(i ? w - 30 : 9.f, top - 10, 21.f, 5.f); }
    const auto m = kit::fMono(10); for (int v : { 6, 0, -6, -12, -18, -24, -36, -48, -60 }) say(g, String(v), w / 2, yd((float) v) + 3, m, v >= 0 ? Colour(0xffFF7BB1) : v >= -12 ? lav : sky, 0); const auto b = kit::fMono(11).boldened(); auto num = [](float v) { return v < -89 ? String("-inf") : String(v, 1); }; auto col = [&](float v) { return v >= 0 ? hot : v >= -12 ? lav : sky; }; say(g, num(feed.pk[0]), 23, bot + 16, b, col(feed.pk[0]), 0); say(g, num(feed.pk[1]), w - 23, bot + 16, b, col(feed.pk[1]), 0);
    const bool a = feed.p.apvts.getRawParameterValue("auto")->load() > .5f; const float mk = std::abs(feed.makeup) < .05f ? 0.f : feed.makeup; say(g, a ? "auto " + String(mk < 0 ? "" : "+") + String(mk, 1) + " dB" : String("auto off"), w / 2, bot + 34, b, Colour(a ? hue::good : hue::grey), 0); say(g, String::fromUTF8("peak dB \xc2\xb7 click to reset"), w / 2, bot + 51, kit::fSemi(11, 0), lav, 0);
}
void DynView::paint(Graphics& g)
{
    const float w = (float) getWidth(), h = (float) getHeight(), m = w / 2; g.setColour(Colour(hue::dark)); g.fillRoundedRectangle(RF(w, h).reduced(.5f), 5); if (sel < 0) return; const auto b = feed.p.params().b[(size_t) sel]; if (! b.used || ! b.dyn) return;
    const double d = feed.dg[(size_t) sel]; const float l = (float) juce::jmin((double) m - 2, std::abs(d) / juce::jmax(1., std::abs(b.range)) * (m - 2)); g.setColour(Colour(d < 0 ? hue::hot : hue::good)); g.fillRect(d < 0 ? m - l : m, 3.f, l, h - 6); g.setColour(juce::Colours::white.withAlpha(.4f)); g.fillRect(m - .5f, 1.f, 1.f, h - 2); auto x = [&](double v) { return 2 + (float) (jlimit(-70., 0., v) + 70) / 70 * (w - 4); };
    g.setColour(juce::Colours::white); g.fillRect(x(b.thr) - 1, 0.f, 2.f, h); if (feed.live) { g.setColour(Colour(hue::yel)); g.fillRect(2.f, h - 3, x(feed.level[(size_t) sel]) - 2, 2.f); }
}
void SatView::paint(Graphics& g)
{
    const float w = (float) getWidth(), h = (float) getHeight(); g.setColour(Colour(hue::dark)); g.fillRoundedRectangle(RF(w, h).reduced(.5f), 5); if (sel < 0) return; auto b = feed.p.params().b[(size_t) sel]; if (! b.used || ! eq::hasDyn(b.type)) return; { const auto& M = eq::kModels[jlimit(0, eq::kModelCount - 1, b.md)]; if (M.colour >= 0) { if (b.drive <= .5) b.sat = M.colour; b.drive = juce::jmin(100., b.drive + M.amount); } } const bool on = b.drive > .5; const double G = 1 + b.drive / 100 * (b.sat == 3 ? 4 : 7), top = juce::jmax(.3, std::abs(eq::shape(b.sat, G)));
    auto y = [&](double v) { return h / 2 - (float) jlimit(-1.2, 1.2, on ? eq::shape(b.sat, v * G) / top : v) * (h / 2 - 3) / 1.2f; }; juce::Path s; for (int i = 0; i <= (int) w - 6; ++i) { const double v = i / ((double) w - 6) * 2 - 1; if (i) s.lineTo(3 + (float) i, y(v)); else s.startNewSubPath(3, y(v)); } g.setColour(Colour(on ? hue::org : hue::grey)); g.strokePath(s, juce::PathStrokeType(1.8f));
    if (feed.live && on && feed.level[(size_t) sel] > -60) { const float a = jlimit(0.f, 1.f, (feed.level[(size_t) sel] + 60) / 60); g.setColour(juce::Colours::white); g.fillEllipse(3 + (a + 1) / 2 * (w - 6) - 2.4f, y(a) - 2.4f, 4.8f, 4.8f); }
}
void MonoView::paint(Graphics& g)
{
    const float w = (float) getWidth(), h = (float) getHeight(); const bool live = feed.live; const float to = jlimit(-1.f, 1.f, feed.mono); v = ! live ? 0 : on ? v + (to - v) * .2f : to; on = live; juce::ColourGradient gr(Colour(hue::hot), 0, 0, Colour(hue::good), w, 0, false); gr.addColour(.5, Colour(hue::yel)); gr.multiplyOpacity(.35f); g.setGradientFill(gr); g.fillRoundedRectangle(0, 1, w, 8, 4);
    const Colour c(! on ? 0xff8f8ca6 : v > .35f ? hue::good : v > 0 ? hue::yel : 0xffFF7BB1); say(g, ! on ? "mono check" : v > .35f ? "mono: fine" : v > 0 ? "mono: a bit thin" : "mono: gets thin", w / 2, h - 3, kit::fSemi(12, 0), c, 0); if (on) { g.setColour(juce::Colours::white); g.fillRoundedRectangle((v + 1) / 2 * (w - 6), 0, 6, 11, 3); }
}
