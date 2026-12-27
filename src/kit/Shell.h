// The plugin window every Studio 87 kit plugin shares: walnut sides, header with presets, dialogs, size, settings file.
#pragma once
#include "Kit.h"
#include "Studio87Link.h"
#include "catui/CatLookAndFeel.h"

namespace kit
{
struct Product
{
    String name, repo, version, about; juce::StringArray guide; int w = 980, h = 600; float base = 1.2f; int cheek = 24, headH = 44; bool soft = false; String sub; int barX = 292, nameW = 158; int pinkFrom = 0, pinkTo = 99; bool tight = false; juce::uint32 accent = 0, accent2 = 0;      // the name from this letter on is drawn in pink
    juce::uint32 caption = 0; const char* logoSvg = nullptr;
    struct Choice { String title, key; juce::StringArray names; int def = 0; }; bool wide = false, history = false;      // history: Undo, Redo, A/B and Copy in the header
    std::vector<juce::Colour> gradient; std::vector<Choice> choices;      // extra rows in Settings
};
class Shell : public juce::Component
{
public:
    int cheek = 24, headH = 44;
    Shell(Product pr, Presets& ps) : prod(std::move(pr)), presets(ps), laf(ui), prev(ui, "<", "Previous preset"), next(ui, ">", "Next preset"), name(ui, "", "Click to open the preset list."), save(ui, "Save", "Save your settings as a preset. You choose whether to overwrite or save as new."), more(ui, "More", "Rename, delete, export or import presets."), ren(ui, "Rename", "Rename your preset."), del(ui, "Delete", "Delete your own preset. Factory presets cannot be deleted."), exp(ui, "Export", "Show this preset as text you can copy and share."), imp(ui, "Import", "Load a preset from copied text."), guide(ui, "Guide", "Shows the controls and shortcuts."), settings(ui, "Settings", "Info bubbles, colour scheme and drawing speed."), about(ui, "About & Support", "Version, licence, updates and support."), zoom(ui, "100%", "Window size: 75, 100, 125, 150, 200 %. Drag the lower right corner for any size. Double click a wood side for 100 %."), bubbles(this, ui), undoB(ui, "Undo", "Undo. Shortcut Ctrl Z."), redoB(ui, "Redo", "Redo. Shortcut Ctrl Shift Z."), abB(ui, "A", "A/B: two settings to compare. Click to switch between them."), copyB(ui, "Copy", "Copy this setting to the other side of A/B.")
    {
        juce::PropertiesFile::Options o; o.applicationName = "settings"; o.filenameSuffix = "xml"; file = std::make_unique<juce::PropertiesFile>(Presets::root(prod.name).getChildFile("settings.xml"), o);
        cheek = prod.cheek; headH = prod.headH; ui.soft = prod.soft; ui.caption = prod.caption; ui.accent = prod.accent; ui.accent2 = prod.accent2; ui.look = juce::jlimit(0, 2, file->getIntValue("look", 1)); ui.tips = file->getBoolValue("bubbles", true); ui.power = file->getBoolValue("power", false); laf.refresh(); setLookAndFeel(&laf); bubbles.setLookAndFeel(&laf);
        if (auto x = juce::parseXML(String::fromUTF8(prod.logoSvg))) logo = juce::Drawable::createFromSVG(*x);
        for (auto* b : { &prev, &name, &next, &save, &guide, &settings, &about, &zoom }) addAndMakeVisible(b); if (prod.wide) for (auto* b : { &ren, &del, &exp, &imp }) addAndMakeVisible(b); else addAndMakeVisible(more); name.h = 14; name.screen = true; if (prod.soft) { prev.text = next.text = {}; prev.sign = -1; next.sign = 1; name.h = 15; zoom.h = 14; for (auto* b : { &prev, &next, &save, &more, &ren, &del, &exp, &imp, &guide, &settings, &about, &zoom }) b->flat = true; about.text = "About"; }
        prev.onClick = [this] { presets.step(-1); }; next.onClick = [this] { presets.step(1); }; name.onClick = [this] { openList(); }; save.onClick = [this] { saveDialog(); }; more.onClick = [this] { moreMenu(); }; ren.onClick = [this] { renameDialog(); }; del.onClick = [this] { deleteDialog(); }; exp.onClick = [this] { exportDialog(); }; imp.onClick = [this] { importDialog(); }; guide.onClick = [this] { guideDialog(); }; settings.onClick = [this] { settingsDialog(); }; about.onClick = [this] { aboutDialog(); };
        if (prod.history) { undoB.sign = 4; redoB.sign = 5; for (auto* b : { &undoB, &redoB, &abB, &copyB }) { b->flat = true; addAndMakeVisible(b); } abB.setTitle("A/B"); undoB.onClick = [this] { travel(-1); }; redoB.onClick = [this] { travel(1); }; abB.onClick = [this] { const auto n = shot(); const auto o = hasOther ? other : n; presets.apply(o.v, o.name, o.own); other = n; hasOther = true; side = ! side; abB.text = side ? "B" : "A"; abB.setToggleState(side, juce::dontSendNotification); abB.repaint(); mark(); }; copyB.onClick = [this] { other = shot(); hasOther = true; copyB.text = "Copied"; copyB.repaint(); juce::Timer::callAfterDelay(900, [s = juce::Component::SafePointer<Btn>(&copyB)] { if (s) { s->text = "Copy"; s->repaint(); } }); }; mark(); }
        zoom.onClick = [this] { for (float z : { .75f, 1.f, 1.25f, 1.5f, 2.f }) if (z > scale + .02f) { if (onZoom) onZoom(z); return; } if (onZoom) onZoom(.75f); };
        setSize(prod.w, prod.h); layoutHeader();
    }
    ~Shell() override { bubbles.setLookAndFeel(nullptr); setLookAndFeel(nullptr); }
    RI content() const { return { cheek + 8, headH + 6, getWidth() - 2 * cheek - 16, getHeight() - headH - 14 }; }
    int setting(const String& k, int def) const { return file->getIntValue(k, def); }
    void set(const String& k, const juce::var& v) { file->setValue(k, v); file->saveIfNeeded(); }
    void setScale(float s) { scale = s; const auto t = String(juce::roundToInt(s * 100)) + "%"; if (zoom.text != t) { zoom.text = t; zoom.repaint(); } }
    void refreshName() { const int i = presets.index(); const bool mod = i >= 0 && presets.modified(); const auto t = (i >= 0 ? presets.current() : String("Custom")) + (mod ? " *" : ""); if (t != name.text) { name.text = t; name.repaint(); } }
    // ---- undo and A/B: whole settings, remembered a moment after the last change
    struct Shot { std::map<String, float> v; String name; bool own = false; };
    Shot shot() const { return { presets.snapshot(), presets.current(), presets.currentIsOwn() }; }
    static bool same(const Shot& a, const Shot& b) { if (a.v.size() != b.v.size()) return false; for (auto i = a.v.begin(), j = b.v.begin(); i != a.v.end(); ++i, ++j) if (std::abs(i->second - j->second) > 1e-5f * juce::jmax(1.f, std::abs(i->second))) return false; return true; }
    void mark() { const auto n = shot(); if (at >= 0 && same(past[(size_t) at], n)) return; past.resize((size_t) (at + 1)); past.push_back(n); if (past.size() > 200) past.erase(past.begin()); at = (int) past.size() - 1; seen = n; showTravel(); }
    void amend() { if (at >= 0) { past[(size_t) at] = seen = shot(); } }      // the last step also holds what just changed
    void travel(int d) { if (d < 0) mark(); const int t = at + d; if (t < 0 || t >= (int) past.size()) return; at = t; const auto s = past[(size_t) t]; presets.apply(s.v, s.name, s.own); seen = s; showTravel(); if (onTravel) onTravel(); }
    /** Call a few times a second. */
    void watch() { if (! prod.history || juce::ModifierKeys::getCurrentModifiers().isAnyMouseButtonDown()) return; const auto n = shot(); if (! same(n, seen)) { seen = n; still = 0; } else if (++still == 2) mark(); }
    std::function<void()> onTravel;
    std::function<void(float)> onZoom; std::function<void()> onSettings;
    Ui ui; Product prod; Presets& presets;

    void paint(Graphics& g) override
    {
        const auto& L = ui.L(); g.fillAll(L.pg); g.setColour(L.pn); g.fillRect(cheek, 0, getWidth() - 2 * cheek, headH); g.setColour(L.ln); g.fillRect(cheek, headH - 1, getWidth() - 2 * cheek, 1); catui::drawWoodCheeks(g, getLocalBounds(), cheek);
        if (prod.soft)
        {
            g.setGradientFill({ juce::Colours::white.withAlpha(.05f), 0, 0, juce::Colours::transparentWhite, 0, (float) headH, false }); g.fillRect(cheek, 0, getWidth() - 2 * cheek, headH); g.setColour(juce::Colours::black.withAlpha(.45f)); g.fillRect(cheek, headH - 1, getWidth() - 2 * cheek, 1); const float up = (float) headH * .5f - 28;
            for (auto& r : { bar1, bar2, bar3 }) { if (r.isEmpty()) continue; g.setColour(juce::Colours::black.withAlpha(.28f)); g.fillRoundedRectangle(r.toFloat(), 10); g.setColour(L.ln); g.drawRoundedRectangle(r.toFloat().reduced(.5f), 10, 1); } g.fillRect(sep1); g.fillRect(sep2); if (! sep3.isEmpty()) g.fillRect(sep3);
            if (logo) logo->drawWithin(g, { cheek + 12.f, up + 9.5f, 40, 37 }, juce::RectanglePlacement::centred, 1); const auto nf = fBold(23, .013f); const auto a = prod.pinkFrom ? prod.name.substring(0, prod.pinkFrom) : prod.name, b = prod.pinkFrom ? prod.name.substring(prod.pinkFrom, prod.pinkTo) : String(), c = prod.pinkFrom ? prod.name.substring(prod.pinkTo) : String(); const int wc = juce::GlyphArrangement::getStringWidthInt(nf, c), wa = juce::GlyphArrangement::getStringWidthInt(nf, a), wb = juce::GlyphArrangement::getStringWidthInt(nf, b), ny = (int) up + 5;
            g.setColour(L.ttl); g.setFont(nf); g.drawText(a, cheek + 60, ny, 190, 28, juce::Justification::centredLeft, false); g.setColour(L.rem); g.drawText(b, cheek + 60 + wa, ny, 190, 28, juce::Justification::centredLeft, false); g.setColour(L.ttl); g.drawText(c, cheek + 60 + wa + wb, ny, 190, 28, juce::Justification::centredLeft, false); g.setColour(L.pre); g.setFont(fMono(10)); g.drawText("v" + prod.version, cheek + 60 + wa + wb + wc + 7, ny + 4, 60, 24, juce::Justification::centredLeft, false); g.setFont(fSemi(12.5f, .016f)); g.drawText(prod.sub, cheek + 60, ny + 28, 200, 16, juce::Justification::centredLeft, false); return;
        }
        if (logo) logo->drawWithin(g, { cheek + 8.f, 4, 36, 36 }, juce::RectanglePlacement::centred, 1); const int nw = juce::GlyphArrangement::getStringWidthInt(fBold(20, .06f), prod.name.toUpperCase()); if (prod.gradient.size() == 3) { juce::ColourGradient gr(prod.gradient[0], cheek + 51.f, 0, prod.gradient[2], cheek + 51.f + (float) nw, 0, false); gr.addColour(.55, prod.gradient[1]); g.setGradientFill(gr); } else g.setColour(L.ttl);
        g.setFont(fBold(20, .06f)); g.drawText(prod.name.toUpperCase(), cheek + 51, 4, 180, 23, juce::Justification::centredLeft, false);
        g.setColour(L.cap); g.setFont(fSemi(11, .14f)); g.drawText("STUDIO 87   v" + prod.version, cheek + 51, 25, 180, 14, juce::Justification::centredLeft, false);
    }
    void mouseDoubleClick(const juce::MouseEvent& e) override { if ((e.x < cheek || e.x > getWidth() - cheek) && onZoom) onZoom(1.f); }
    Dialog* dialog(const String& t) { return new Dialog(ui, t); }
    void message(const String& t, const String& l) { auto* d = dialog(t); d->line(l); d->action("Close", true); d->open(*this, 460); }

private:
    std::vector<Shot> past; Shot seen, other; int at = -1, still = 0; bool hasOther = false, side = false; void showTravel() { undoB.setEnabled(at > 0); redoB.setEnabled(at < (int) past.size() - 1); undoB.repaint(); redoB.repaint(); }
    RI bar1, bar2, bar3, sep1, sep2, sep3;
    void layoutHeader()
    {
        if (prod.soft)
        {
            int x = prod.barX + 4; const int y = headH / 2 - 14; auto put = [&](Btn& b, int w) { b.setBounds(x, y, w, 28); x += w + 2; }; const bool hs = prod.history; const int t = prod.tight ? 1 : 0; put(prev, hs ? 34 - 4 * t : 38); put(name, hs ? prod.nameW : prod.wide ? 200 : 176); put(next, hs ? 34 - 4 * t : 38); sep1 = { x + 3, y + 4, 1, 20 }; x += 9; put(save, hs ? 46 - 2 * t : 49); if (prod.wide) { put(ren, hs ? 63 - 2 * t : 67); put(del, hs ? 54 - 2 * t : 57); sep2 = { x + 3, y + 4, 1, 20 }; x += 9; put(exp, hs ? 55 - 2 * t : 59); put(imp, hs ? 56 - 2 * t : 59); } else put(more, 52); bar1 = { prod.barX, y - 4, x + 2 - prod.barX, 36 };
            if (hs) { const int from = x + 14 - 2 * t; x = from + 4; put(undoB, 67); put(redoB, 66); sep3 = { x + 3, y + 4, 1, 20 }; x += 9; put(abB, 27); put(copyB, 54 - 5 * t); bar3 = { from, y - 4, x + 2 - from, 36 }; }
            const int gw = 54, sw = 68, aw = 55, zw = 50; x = getWidth() - cheek - 10 - 4 - gw - sw - aw - zw - 6; bar2 = { x - 4, y - 4, gw + sw + aw + zw + 14, 36 }; put(guide, gw); put(settings, sw); put(about, aw); put(zoom, zw); return;
        }
        const int h = 24, y = 10; const int nameW = juce::GlyphArrangement::getStringWidthInt(fBold(20, .06f), prod.name.toUpperCase()); int x = cheek + 51 + juce::jmax(nameW, 112) + 14; prev.setBounds(x, y, 22, h); x += 25; name.setBounds(x, y, 178, h); x += 181; next.setBounds(x, y, 22, h); x += 25; save.setBounds(x, y, save.fit(), h); x += save.getWidth() + 3; if (prod.wide) for (auto* b : { &ren, &del, &exp, &imp }) { b->setBounds(x, y, b->fit(7), h); x += b->getWidth() + 3; } else more.setBounds(x, y, more.fit(), h);
        int r = getWidth() - cheek - 8; for (auto* b : { &zoom, &about, &settings, &guide }) { const int w = b == &zoom ? 48 : b->fit(); r -= w; b->setBounds(r, y, w, h); r -= 4; }
    }
    void openList()
    {
        auto* m = new Menu(ui); const auto& l = presets.all(); const int cur = presets.index(); m->head("Factory"); bool own = false; for (int i = 0; i < (int) l.size(); ++i) { if (l[(size_t) i].user && ! own) { own = true; m->head("Yours"); } m->item(l[(size_t) i].name, i == cur, [this, i] { presets.load(i); }); } m->open(*this, name.getBounds());
    }
    void moreMenu() { auto* m = new Menu(ui); m->item("Rename", false, [this] { renameDialog(); }); m->item("Delete", false, [this] { deleteDialog(); }); m->item("Export", false, [this] { exportDialog(); }); m->item("Import", false, [this] { importDialog(); }); m->item("Open my presets folder", false, [this] { presets.dir().createDirectory(); presets.dir().startAsProcess(); }); m->open(*this, more.getBounds()); }
    static juce::TextEditor* field(const String& t, bool multi = false) { auto* e = new juce::TextEditor(); e->setMultiLine(multi, true); e->setFont(multi ? fMono(11) : fMed(14)); if (! multi) e->setInputRestrictions(40); e->setText(t, false); e->setPopupMenuEnabled(false); e->setScrollbarsShown(false); e->selectAll(); return e; }
    void saveDialog()
    {
        const int i = presets.index(); const bool own = i >= 0 && presets.all()[(size_t) i].user; auto* d = dialog("Save preset"); d->line(own ? "Name for your preset." : "Name for your own preset. Factory presets stay as they are."); auto* e = d->add(field(own ? presets.current() : presets.current() + " copy"), 28);
        e->onReturnKey = [d] { d->keyPressed(juce::KeyPress(juce::KeyPress::returnKey)); }; e->onEscapeKey = [d] { d->close(); }; d->action("Cancel");
        d->action("Save", true, [this, e] { const auto n = Presets::clean(e->getText()); if (n.isEmpty()) return false; if (presets.exists(n)) overwriteDialog(n); else if (! presets.save(n)) message("Save preset", "The preset could not be written. Is the disk full?"); return true; }); d->open(*this, 460);
    }
    void overwriteDialog(const String& n) { auto* d = dialog("Overwrite?"); d->line("You already have a preset called " + n + "."); d->action("Cancel"); d->action("Save as new", false, [this, n] { String m = n; for (int k = 2; presets.exists(m); ++k) m = n + " " + String(k); presets.save(m); return true; }); d->action("Overwrite", true, [this, n] { presets.save(n); return true; }); d->open(*this, 460); }
    void renameDialog() { const int i = presets.index(); auto* d = dialog("Rename preset"); if (i < 0 || ! presets.all()[(size_t) i].user) d->line("Factory presets cannot be renamed; this saves your own copy with the new name."); auto* e = d->add(field(presets.current()), 28); e->onReturnKey = [d] { d->keyPressed(juce::KeyPress(juce::KeyPress::returnKey)); }; e->onEscapeKey = [d] { d->close(); }; d->action("Cancel"); d->action("Rename", true, [this, e] { return presets.rename(e->getText()); }); d->open(*this, 460); }
    void deleteDialog() { const int i = presets.index(); if (i < 0 || ! presets.all()[(size_t) i].user) { message("Delete preset", "Factory presets cannot be deleted. Only your own presets can."); return; } auto* d = dialog("Delete preset"); d->line("Delete " + presets.current() + "?"); d->action("Cancel"); d->action("Delete", true, [this] { presets.removeCurrent(); return true; }); d->open(*this, 420); }
    void exportDialog() { auto* d = dialog("Export preset"); d->line("Copy this text and keep it anywhere, or send it to a friend. Import loads it again."); const auto t = presets.text(presets.current()); auto* e = d->add(field(t, true), 190); e->setReadOnly(true); d->action("Copy", false, [t] { juce::SystemClipboard::copyTextToClipboard(t); return false; }); d->action("Close", true); d->open(*this); }
    void importDialog() { auto* d = dialog("Import preset"); d->line("Paste exported preset text. Unknown fields are ignored and values are checked."); auto* e = d->add(field({}, true), 190); d->action("Cancel"); d->action("Import", true, [this, e] { if (presets.importText(e->getText())) return true; e->setTextToShowWhenEmpty("That text is not a valid preset.", ui.L().clip); e->clear(); return false; }); d->open(*this); }
    void guideDialog() { auto* d = dialog("Guide"); for (auto& s : prod.guide) d->bullet(s); d->action("Close", true); d->open(*this, 620); }
    void settingsDialog()
    {
        auto* d = dialog("Settings"); auto onOff = [](bool b) { return b ? "On" : "Off"; };
        auto* b = d->row("Info bubbles", onOff(ui.tips), ui.tips); b->onClick = [this, b, onOff] { ui.tips = ! ui.tips; b->setToggleState(ui.tips, juce::dontSendNotification); b->text = onOff(ui.tips); b->repaint(); set("bubbles", ui.tips); };
        auto* p = d->row("Power saving (slower drawing)", onOff(ui.power), ui.power); p->onClick = [this, p, onOff] { ui.power = ! ui.power; p->setToggleState(ui.power, juce::dontSendNotification); p->text = onOff(ui.power); p->repaint(); set("power", ui.power); if (onSettings) onSettings(); };
        auto* l = d->row("Colour scheme (click to change)", ui.L().name); l->onClick = [this, l, d] { ui.look = (ui.look + 1) % 3; laf.refresh(); l->text = ui.L().name; set("look", ui.look); d->relayout(); if (onSettings) onSettings(); getTopLevelComponent()->repaint(); };
        for (auto& c : prod.choices) { auto* q = d->row(c.title + " (click to change)", c.names[juce::jlimit(0, c.names.size() - 1, setting(c.key, c.def))]); q->onClick = [this, q, d, c] { const int n = (setting(c.key, c.def) + 1) % c.names.size(); set(c.key, n); q->text = c.names[n]; d->relayout(); if (onSettings) onSettings(); }; }
        d->line("These are saved for " + prod.name + " on this computer, not in presets or projects."); d->action("Close", true); d->open(*this, 520);
    }
    void aboutDialog()
    {
        auto* d = dialog("About & Support"); d->line(prod.name + " " + prod.version + " by Studio 87. " + prod.about); d->bullet("Free and open source, licence AGPL-3.0-or-later. It collects nothing and never goes online."); d->bullet("Your presets live in " + presets.dir().getFullPathName() + ". Uninstalling keeps them unless you choose to delete them."); d->bullet("If you like it, a tip on Ko-fi keeps new plugins coming: ko-fi.com/studio87");
        const auto id = prod.repo.toStdString(); d->action("Ko-fi", false, [] { juce::URL("https://ko-fi.com/studio87").launchInDefaultBrowser(); return false; }); d->action(studio87link::githubButtonText(), false, [id] { studio87link::openGitHub(id.c_str()); return false; });
        d->action(studio87link::buttonText(), false, [this, id] { if (! juce::URL(String(studio87link::updaterUrl(id))).launchInDefaultBrowser()) { studio87link::openGitHub(id.c_str()); message("Gear Updater", studio87link::fallbackNote()); } return false; }); d->action("Close", true); d->open(*this, 620);
    }
    KitLaf laf; std::unique_ptr<juce::Drawable> logo; std::unique_ptr<juce::PropertiesFile> file; float scale = 1;
protected:
    Btn prev, next, name, save, more, ren, del, exp, imp, guide, settings, about, zoom; Bubbles bubbles; Btn undoB, redoB, abB, copyB;
};

/** Scales a Shell as one picture, keeps the shape while resizing and remembers the size. */
class ShellEditor : public juce::AudioProcessorEditor
{
public:
    ShellEditor(juce::AudioProcessor& p, Shell& s) : juce::AudioProcessorEditor(p), shell(s)
    {
        addAndMakeVisible(shell); shell.setBounds(0, 0, shell.prod.w, shell.prod.h); const float kBase = shell.prod.base, w = shell.prod.w * kBase, h = shell.prod.h * kBase;      // 100 % on screen can be a little larger than the design
        shell.onZoom = [this, w, h](float z) { setSize(juce::roundToInt(w * z), juce::roundToInt(h * z)); }; setResizable(true, true); getConstrainer()->setFixedAspectRatio(w / h); setResizeLimits(juce::roundToInt(w * .5f), juce::roundToInt(h * .5f), juce::roundToInt(w * 2.5f), juce::roundToInt(h * 2.5f));
        const float z = juce::jlimit(.5f, 2.5f, (float) shell.setting("zoom", 100) / 100); setSize(juce::roundToInt(w * z), juce::roundToInt(h * z)); ready = true;
    }
    void resized() override { const float kBase = shell.prod.base, s = juce::jmin((float) getWidth() / (float) shell.prod.w, (float) getHeight() / (float) shell.prod.h); shell.setTransform(juce::AffineTransform::scale(s)); shell.setScale(s / kBase); if (ready) shell.set("zoom", juce::roundToInt(s / kBase * 100)); }
    void paint(Graphics& g) override { g.fillAll(shell.ui.L().pg); }
private:
    Shell& shell; bool ready = false;
};
}
