#pragma once
#include "Views.h"
class EqBody : public kit::Shell, private juce::Timer
{
public:
    explicit EqBody(EqProcessor&); ~EqBody() override { stopTimer(); p.solo = -1; } void paint(Graphics&) override; bool keyPressed(const juce::KeyPress&) override; void refresh() { timerCallback(); }
    void select(int slot); int selected() const { return sel; } int count() const; bool used(int slot) const { return slot >= 0 && get(par::id(slot, "used")) > .5f; } int addBand(double f, double g, int type = 0, int slope = 12); void removeBand(int slot); void clearAll(); void sniff(); Display* display() { return disp; } Feed feed;
private:
    void timerCallback() override; void put(const String& id, float v); float get(const String& id) const { return p.apvts.getRawParameterValue(id)->load(); } juce::RangedAudioParameter& q(const String& id) { return *p.apvts.getParameter(id); } void flip(const String& id) { put(id, get(id) > .5f ? 0.f : 1.f); refresh(); } template <class T> T* own(T* c) { parts.add(c); addAndMakeVisible(c); return c; }
    kit::Btn* btn(const String& t, const String& title, const String& tip, std::function<void()>, juce::uint32 col = 0); kit::Btn* tab(const String& t, const String& tip, std::function<void()>, int x, int w); void dim(juce::Component* c, bool on) { c->setAlpha(on ? 1.f : .35f); c->setEnabled(on); }
    EqProcessor& p; juce::OwnedArray<juce::Component> parts, bandParts; std::map<String, EqKnob*> kn; Display* disp; Meters* meters; DynView* dynV; SatView* satV; MonoView* mono; Strength* force; kit::Pick* kind = nullptr; kit::Btn* tPk = nullptr; std::map<int, float> sniffed; int setKind(int k); void setForce(float from, float to); kit::Btn *tIn, *tOut, *tFrz, *scales[4], *addB, *delB, *soloB, *autoB, *bypB; BandChip* chips[eq::kBands]; Shapes* shapes = nullptr; Choice *slopes = nullptr, *side = nullptr, *dyn = nullptr, *sat = nullptr, *tmode = nullptr; kit::Toggle* onB = nullptr;
    int sel = -2, tick = 0; String sig, which; double last = 0; struct Listen { int slot; std::vector<float> v; }; std::vector<Listen> listening; int listenLeft = 0;
};
struct EqBodyHolder { explicit EqBodyHolder(EqProcessor& p) : body(p) {} EqBody body; };
class EqEditor : private EqBodyHolder, public kit::ShellEditor { public: explicit EqEditor(EqProcessor& p) : EqBodyHolder(p), kit::ShellEditor(p, body) {} EqBody& window() { return body; } };
