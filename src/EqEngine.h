// PurrrEQ sound engine, no JUCE in here. The same maths as src_mock/engine.js (tests/parity.js compares the two).
// Filters: analog curves with their level matched at 0 Hz, at the band and at the top, so bells near 20 kHz are not squashed.
// Every band can react to the level (dynamics) and add harmonics of its own range (saturation, 4x oversampled, anti-aliased).
// No memory taken while sound runs. No delay, except when a band is of the linear phase kind (LinFir.h).
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>
#include "LinFir.h"
namespace eq
{
constexpr int kBands = 24, kBlock = 32; constexpr double kPi = 3.14159265358979323846;
enum Type { bell, lowShelf, highShelf, lowCut, highCut, notch, bandPass, tilt };
/** Spread: a short smear of the middle, only on the sides: fourteen echoes (place, strength), too close to hear one by one. The strengths add up to nothing, so deep lows stay in the middle. */
struct Spread
{
    static constexpr int kSize = 8192, kEchoes = 14; static constexpr double place[kEchoes] { 0.0701, 0.0727, 0.1931, 0.2278, 0.299, 0.3733, 0.4796, 0.5073, 0.6082, 0.6617, 0.7512, 0.8091, 0.8579, 1 }, strength[kEchoes] { -0.47999, 0.48021, -0.36623, 0.34139, -0.29006, 0.24787, 0.19619, -0.18343, 0.14786, -0.13062, 0.10793, -0.09444, 0.08536, -0.06205 };
    static double amount(double ms) { return .75 * (1 - std::exp(-ms / 5)); }
    static double read(const std::vector<double>& r, unsigned p, double d) { double y = 0; for (int k = 0; k < kEchoes; ++k) { const double e = d * place[k], n = std::floor(e), f = e - n; const unsigned a = p - (unsigned) n; const double u = r[a & (kSize - 1)], v = r[(a - 1) & (kSize - 1)]; y += strength[k] * (u + (v - u) * f); } return y; }
};
struct Band { bool used = false, on = true; int type = 0, slope = 12, ch = 0, dyn = 0, sat = 0, md = 0; double f = 1000, g = 0, q = 1, thr = -30, range = -6, ratio = 3, atk = 10, rel = 120, drive = 0, mix = 100, width = 100, turbo = 0; bool tm = false; };
struct Params { std::array<Band, kBands> b; double in = 0, out = 0, scale = 100; bool autoGain = false, bypass = false; int solo = -1; bool linear() const { for (auto& q : b) if (q.used && q.on && q.md == 1) return true; return false; } };
inline bool hasGain(int t) { return t <= 2 || t == 7; } inline bool hasDyn(int t) { return t <= 2; } inline bool hasSlope(int t) { return t >= 1 && t <= 4; } inline bool hasQ(int t) { return t != 7; }

/** One second order section: analog (n2 s2 + n1 s + n0) / (s2 + d1 s + d0), s in units of the band frequency. */
inline Sec sec(double w0, double n2, double n1, double n0, double d1, double d0)
{
    const double r = std::sqrt(d0), w = std::min(w0, 3.05), q = d1 / (2 * r), wp = w * r, e = std::exp(-q * wp), a1 = q <= 1 ? -2 * e * std::cos(std::sqrt(1 - q * q) * wp) : -2 * e * std::cosh(std::sqrt(q * q - 1) * wp), a2 = e * e;
    auto mag = [&](double x) { const double re = n0 - n2 * x * x, im = n1 * x, dr = d0 - x * x, di = d1 * x; return (re * re + im * im) / (dr * dr + di * di); };
    const double A0 = (1 + a1 + a2) * (1 + a1 + a2), A1 = (1 - a1 + a2) * (1 - a1 + a2), A2 = -4 * a2, sn = std::sin(w / 2), p1 = sn * sn, p0 = 1 - p1, p2 = 4 * p0 * p1, B0 = A0 * mag(0), B1 = A1 * mag(kPi / w), R = (A0 * p0 + A1 * p1 + A2 * p2) * mag(1), B2 = (R - B0 * p0 - B1 * p1) / p2;
    const double s0 = std::sqrt(std::max(0., B0)), s1 = std::sqrt(std::max(0., B1)), W = .5 * (s0 + s1), b0 = .5 * (W + std::sqrt(std::max(0., W * W + B2))), b1 = .5 * (s0 - s1), b2 = b0 > 1e-12 ? -B2 / (4 * b0) : 0; return { b0, b1, b2, a1, a2 };
}
inline Sec one(double w0, double n1, double n0) { const double w = std::min(w0, 3.05), a1 = -std::exp(-w), x = kPi / w, h0 = std::abs(n0), h1 = std::sqrt((n0 * n0 + n1 * n1 * x * x) / (1 + x * x)), s0 = (1 + a1) * h0, s1 = (1 - a1) * h1; return { .5 * (s0 + s1), .5 * (s0 - s1), 0, a1, 0 }; }
/** The same for the old digital kind: straight bilinear, pinched near the top. */
inline Sec secD(double w0, double n2, double n1, double n0, double d1, double d0) { const double K = std::tan(std::min(w0, 3.05) / 2), a = 1 / (1 + d1 * K + d0 * K * K); return { (n2 + n1 * K + n0 * K * K) * a, 2 * (n0 * K * K - n2) * a, (n2 - n1 * K + n0 * K * K) * a, 2 * (d0 * K * K - 1) * a, (1 - d1 * K + d0 * K * K) * a }; }
inline Sec oneD(double w0, double n1, double n0) { const double K = std::tan(std::min(w0, 3.05) / 2), a = 1 / (1 + K); return { (n1 + n0 * K) * a, (n0 * K - n1) * a, 0, (K - 1) * a, 0 }; }
/** All sections of a band for a gain of g dB. */
inline Secs sections(int type, double f, double q, int slope, double g, double sr, int md = 0)
{
    const double w0 = 2 * kPi * f / sr, A = std::pow(10., g / 20); const int N = std::max(1, (int) std::lround(slope / 6.)), h = N >> 1; Secs o; const auto SEC = md == 7 ? secD : sec; const auto ONE = md == 7 ? oneD : one; const double ag = std::abs(g); q *= type != bell ? 1 : md == 2 ? .65 + .35 * std::min(2., ag / 8) : md == 3 ? .8 : md == 5 ? .6 : md == 6 ? .7 : 1;
    if (type == bell) { const double r = std::sqrt(A > 1 ? A : 1 / A); const auto k = SEC(w0, 1, r / q, 1, 1 / (r * q), 1); o.add(A >= 1 ? k : Sec { 1 / k.b0, k.a1 / k.b0, k.a2 / k.b0, k.b1 / k.b0, k.b2 / k.b0 }); }      // a cut is the exact mirror of a boost
    else if (type == lowShelf || type == highShelf)
    {
        const bool lo = type == lowShelf; if (N == 1) o.add(lo ? ONE(w0, 1, A) : ONE(w0, A, 1));
        else { const double z = std::pow(A, 1. / (2 * N)), p = 1 / z; for (int i = 0; i < h; ++i) { const double s = 2 * std::sin(kPi * (2 * i + 1) / (4 * h)) / (i == 0 ? std::max(.2, q) : 1); o.add(lo ? SEC(w0, 1, s * z, z * z, s * p, p * p) : SEC(w0, z * z * z * z, s * z * z * z, z * z, s * z, z * z)); } }      // Butterworth poles and zeros, moved apart by the gain
    }
    else if (type == lowCut || type == highCut)
    {
        const bool hp = type == lowCut, odd = N & 1; for (int i = 0; i < h; ++i) { double s = odd ? 2 * std::cos(kPi * (i + 1) / N) : 2 * std::sin(kPi * (2 * i + 1) / (2 * N)); if (i == (odd ? h - 1 : 0)) s /= q; o.add(hp ? SEC(w0, 1, 0, 0, s, 1) : SEC(w0, 0, 0, 1, s, 1)); } if (odd) o.add(hp ? ONE(w0, 1, 0) : ONE(w0, 0, 1));
    }
    else if (type == notch) { const double c = -2 * std::cos(w0), al = std::sin(w0) / (2 * q), k = 1 / (1 + al); o.add({ k, c * k, k, c * k, (1 - al) * k }); }
    else if (type == bandPass) o.add(SEC(w0, 0, 1 / q, 0, 1 / q, 1));
    else { const double k = std::sqrt(A); o.add(ONE(w0, k, 1 / k)); }
    if (md == 6 && type < 3 && ag > .05)      // passive: the little dip beside a boost
    {
        const double c = std::pow(10., -g * (type ? .22 : .16) / 20), w = w0 * (type == lowShelf ? 3.1 : type == highShelf ? 1 / 3.1 : 2.6); if (w < 2.9) { const double r = std::sqrt(c > 1 ? c : 1 / c); const auto k = SEC(w, 1, r / .9, 1, 1 / (r * .9), 1); o.add(c >= 1 ? k : Sec { 1 / k.b0, k.a1 / k.b0, k.a2 / k.b0, k.b1 / k.b0, k.b2 / k.b0 }); }
    }
    return o;
}
/** The curve of a band while Dynamics moves it by dg dB. Shapes with gain: the gain moves. Cuts: the cut slides, so what it removes gets dg dB quieter or louder. Notch: it opens and closes. Band pass: its range gets quieter or louder. */
inline Secs moved(int type, double f, double q, int slope, bool dyn, double g, double dg, double sr, int md = 0)
{
    if (type == notch && dyn) return sections(bell, f, q, slope, -std::abs(dg), sr); if (dg == 0) return sections(type, f, q, slope, g, sr, md); if (type == lowCut || type == highCut) return sections(type, std::clamp(f * std::pow(2., (type == lowCut ? -dg : dg) / slope), 10., 22000.), q, slope, g, sr, md);
    if (type == bandPass) { auto o = sections(type, f, q, slope, g, sr, md); const double a = std::pow(10., dg / 20); o.s[0].b0 *= a; o.s[0].b1 *= a; o.s[0].b2 *= a; return o; } return sections(type, f, q, slope, g + dg, sr, md);
}

inline double magDb(const Secs& S, double f, double sr)
{
    const double w = 2 * kPi * f / sr, c = std::cos(w), s = std::sin(w), c2 = std::cos(2 * w), s2 = std::sin(2 * w); double m = 1;
    for (int i = 0; i < S.n; ++i) { const auto& k = S.s[(size_t) i]; const double nr = k.b0 + k.b1 * c + k.b2 * c2, ni = k.b1 * s + k.b2 * s2, dr = 1 + k.a1 * c + k.a2 * c2, di = k.a1 * s + k.a2 * s2; m *= (nr * nr + ni * ni) / (dr * dr + di * di); } return 10 * std::log10(m + 1e-15);
}
constexpr double kBias = .4218990052500079;
inline double shape(int k, double x) { return k == 0 ? std::tanh(x) : k == 1 ? std::tanh(x + .45) - kBias : k == 2 ? std::clamp(x, -1., 1.) : k == 4 ? std::tanh(x + .2) - .19737532022490401 : k == 5 ? x / std::sqrt(1 + x * x) : std::sin(x); }
inline double anti(int k, double x) { auto lc = [](double v) { const double a = std::abs(v); return a + std::log1p(std::exp(-2 * a)) - 0.69314718055994530942; }; return k == 0 ? lc(x) : k == 1 ? lc(x + .45) - kBias * x : k == 2 ? (std::abs(x) <= 1 ? x * x / 2 : std::abs(x) - .5) : k == 4 ? lc(x + .2) - .19737532022490401 * x : k == 5 ? std::sqrt(1 + x * x) : -std::cos(x); }

/** What the window shows: written by the audio thread, read by the window. */
struct Live
{
    std::array<std::atomic<float>, kBands> dg {}, lv {}; std::atomic<float> makeup { 0 }, mono { 1 }; static constexpr int n = 16384; using Ring = std::vector<std::atomic<float>>; Ring in = Ring((size_t) n * 2); Ring out = Ring((size_t) n * 2); std::atomic<unsigned> at { 0 };
    void put(Ring& to, unsigned a, float l, float r) { a &= (unsigned) n - 1; to[a * 2].store(l, std::memory_order_relaxed); to[a * 2 + 1].store(r, std::memory_order_relaxed); }
};

class Engine
{
public:
    Live own; Live* live = &own;
    /** Give the settings too, so a linear phase band is there from the first sample. */
    void prepare(double rate, const Params& q = {}) { sr = rate; p = q; for (auto& s : st) s.clear(); mk = go = gi = 1; ei = eo = byp = so = lx = 0; lz = {}; fresh = true; phases(); co[0] = co[1] = co[2] = 0; if (dl[0].empty()) for (auto& v : dl) v.resize((size_t) LinFir::kDelay); stopFir(); if (p.linear()) { firOn = true; lx = 1; age = LinFir::kDelay * 2; ask(); phaseFir.finish(); } }
    void set(const Params& q) { p = q; }
    void process(float* L, float* R, int n) { for (int at = 0; at < n; at += kBlock) block(L + at, R + at, std::min(kBlock, n - at)); }
    double dynNow(int i) const { return st[(size_t) i].dg; }
private:
    using Buf = std::array<std::array<double, kBlock>, 2>;
    struct Kind { int type = 0, slope = 12, ch = 0, sat = 0, md = 0; bool nd = false; bool operator==(const Kind& o) const { return type == o.type && slope == o.slope && ch == o.ch && sat == o.sat && md == o.md && nd == o.nd; } };
    struct Over { std::array<double, 48> u {}; std::array<double, 192> d {}; int pu = 0, pd = 0; };
    struct State { Kind a; bool started = false, keyed = false, running = false; double f = 1000, g = 0, q = 1, wet = 0, dr = 0, mx = 100, env = 0, lvl = -120, dg = 0, kf = 0, kq = 0, kg = 0, df = 0, dq = 0, si = 1e-9, so = 1e-9, mkS = 1, mk0 = 1, G0 = 1, mx0 = 1; int dt = -1; bool heard = false, upOk = false; Secs k; Sec dc; std::array<std::array<double, 18>, 2> z {}; std::array<double, 4> zs {}, zw {}, zt {}, zp {}; double sx[2] {}, sa[2] {}, da = 0, kd = 0, wd = 0, tb = 0, ts = 0, now = 0, e1 = -1, e2 = -1, cg = -1; int dm = 0; unsigned tp = 0; Over up[2]; std::vector<double> tr = std::vector<double>((size_t) Spread::kSize), sm = std::vector<double>((size_t) Spread::kSize);
                   void clear() { std::fill(tr.begin(), tr.end(), 0.); std::fill(sm.begin(), sm.end(), 0.); a = {}; started = keyed = running = heard = upOk = false; f = 1000; g = 0; q = 1; wet = dr = 0; mx = 100; env = 0; lvl = -120; dg = kf = kq = kg = df = dq = 0; si = so = 1e-9; mkS = mk0 = G0 = mx0 = 1; dt = -1; k = {}; dc = {}; z = {}; zs = zw = zt = zp = {}; sx[0] = sx[1] = sa[0] = sa[1] = da = kd = wd = tb = ts = now = 0; e1 = e2 = cg = -1; dm = 0; tp = 0; up[0] = up[1] = {}; } };
    double sr = 48000, mk = 1, go = 1, ei = 0, eo = 0, byp = 0, so = 0, lf = 1000, lq = 1; std::array<double, 4> lz {}; Band sl; bool fresh = true; Params p; std::array<State, kBands> st; Buf x, dry, mid, D, S;
    double gi = 1, lx = 0, co[3] {}; bool firOn = false; int age = 0, dp = 0; LinFir phaseFir; std::array<std::vector<double>, 4> dl; using Key = std::array<std::array<double, 9>, kBands>; Key key {}; bool keyed = false;
    static const std::array<double, 96>& fir()
    {
        static const std::array<double, 96> h = [] { std::array<double, 96> f {}; auto i0 = [](double v) { double a = 1, t = 1; for (int k = 1; k < 30; ++k) { t *= (v / 2 / k) * (v / 2 / k); a += t; } return a; }; double sm = 0; for (int i = 0; i < 96; ++i) { const double t = i - 47.5, u = 2 * t / 95, c = .118; f[(size_t) i] = std::sin(2 * kPi * c * t) / (kPi * t) * i0(8 * std::sqrt(std::max(0., 1 - u * u))) / i0(8); sm += f[(size_t) i]; } for (auto& v : f) v /= sm; return f; }(); return h;
    }
    /** Sum of products in four lanes: the compiler turns it into vector code. */
    static double dot(const double* a, const double* b, int n) { double s0 = 0, s1 = 0, s2 = 0, s3 = 0; for (int i = 0; i < n; i += 4) { s0 += a[i] * b[i]; s1 += a[i + 1] * b[i + 1]; s2 += a[i + 2] * b[i + 2]; s3 += a[i + 3] * b[i + 3]; } return s0 + s1 + s2 + s3; }
    static const std::array<double, 96>& phases() { static const auto o = [] { std::array<double, 96> v {}; for (size_t q = 0; q < 4; ++q) for (size_t t = 0; t < 24; ++t) v[q * 24 + t] = fir()[t * 4 + q]; return v; }(); return o; }
    double glide(int m, double t) const { return 1 - std::exp(-m / sr / t); }
    static Sec detK(int type, double f, double q, double sr) { const double w = 2 * kPi * f / sr; q = std::clamp(q, .35, 12.); return type == lowShelf ? sec(w, 0, 0, 1, 1.414, 1) : type == highShelf ? sec(w, 1, 0, 0, 1.414, 1) : sec(w, 0, 1 / q, 0, 1 / q, 1); }
    static double run(const Sec& k, double v, double& z0, double& z1) { const double y = k.b0 * v + z0; z0 = k.b1 * v - k.a1 * y + z1; z1 = k.b2 * v - k.a2 * y; return y; }
    void block(float* L, float* R, int m)
    {
        for (int i = 0; i < m; ++i) { const auto k = (size_t) i; dry[0][k] = std::isfinite(L[i]) ? L[i] : 0; dry[1][k] = std::isfinite(R[i]) ? R[i] : 0; }
        const double k48 = 48000 / sr, g1 = std::min(1., .004 * k48), b1 = std::min(1., .006 * k48), gI = std::pow(10., p.in / 20); if (fresh) gi = gI; for (int i = 0; i < m; ++i) { const auto k = (size_t) i; gi += (gI - gi) * g1; if (std::abs(gi - gI) < 1e-8) gi = gI; for (size_t c = 0; c < 2; ++c) mid[c][k] = x[c][k] = dry[c][k] * gi; } const Buf heardIn = mid;
        for (int i = 0; i < kBands; ++i) band(st[(size_t) i], p.b[(size_t) i], m, i);
        linear(m); listen(m); double a = 0, b = 0; for (int c = 0; c < 2; ++c) for (int i = 0; i < m; ++i) { const auto k = (size_t) i; a += dry[(size_t) c][k] * dry[(size_t) c][k]; b += x[(size_t) c][k] * x[(size_t) c][k]; }
        const double t = glide(m, .4); if (a / m > 1e-7) { ei += (a / m - ei) * t; eo += (b / m - eo) * t; } const double want = p.autoGain && p.solo < 0 && eo > 1e-12 ? std::clamp(std::sqrt(ei / eo), .25, 4.) : 1; mk += (want - mk) * glide(m, .15); if (std::abs(mk - want) < 1e-6) mk = want; const double gT = std::pow(10., p.out / 20) * mk; if (fresh) { go = gT; byp = p.bypass; fresh = false; }
        const unsigned at = live->at.load(std::memory_order_relaxed); const double cok = std::min(1., 6e-5 * k48);
        for (int i = 0; i < m; ++i) { const auto k = (size_t) i; go += (gT - go) * g1; if (std::abs(go - gT) < 1e-8) go = gT; byp += ((p.bypass ? 1 : 0) - byp) * b1; if (p.bypass && byp > .99999) byp = 1; float o[2]; for (size_t c = 0; c < 2; ++c) { double v = x[c][k] * go; v += (dry[c][k] - v) * byp; if (! std::isfinite(v)) { v = 0; for (auto& s : st) { s.z = {}; s.zs = s.zw = s.zt = s.zp = {}; } } o[c] = (float) v; } L[i] = o[0]; R[i] = o[1]; live->put(live->in, at + (unsigned) i, (float) heardIn[0][k], (float) heardIn[1][k]); co[0] += ((double) o[0] * o[0] - co[0]) * cok; co[1] += ((double) o[1] * o[1] - co[1]) * cok; co[2] += ((double) o[0] * o[1] - co[2]) * cok; live->put(live->out, at + (unsigned) i, o[0], o[1]); }
        live->at.store(at + (unsigned) m, std::memory_order_release); live->makeup.store((float) (20 * std::log10(mk)), std::memory_order_relaxed); live->mono.store(co[0] + co[1] > 1e-7 ? (float) (co[2] / std::sqrt(co[0] * co[1] + 1e-20)) : 1.f, std::memory_order_relaxed);
    }
    void stopFir() { firOn = false; phaseFir.reset(); for (auto& v : dl) std::fill(v.begin(), v.end(), 0.); dp = 0; age = 0; keyed = false; }
    /** Asks for a new long filter when a linear band has changed. */
    void ask()
    {
        Key k {}; const double sc = p.scale / 100; for (size_t i = 0; i < (size_t) kBands; ++i) { const auto& b = p.b[i]; if (! b.used || b.md != 1) continue; const bool cut = b.type == lowCut || b.type == highCut; k[i] = { b.on ? 1. : 2., (double) b.type, b.f, b.g * sc, b.q, (double) b.slope, (double) b.ch, b.type == notch && b.dyn ? 1. : 0., cut && b.dyn ? std::floor(st[i].dg * 4 + .5) : 0. }; } if ((keyed && k == key) || phaseFir.waiting()) return; key = k; keyed = true;
        LinFir::Job j; for (size_t i = 0; i < (size_t) kBands; ++i) { const auto& b = p.b[i]; if (! b.used || ! b.on || b.md != 1 || (b.type == notch && b.dyn)) continue; auto& o = j.b[(size_t) j.n++]; o.ch = b.ch; o.secs = moved(b.type, b.f, b.q, b.slope, b.dyn > 0, hasGain(b.type) ? b.g * sc : 0, k[i][8] / 4, sr); } phaseFir.set(j);
    }
    /** The linear phase bands: warm up in the background, then slide over to the delayed sound. */
    void linear(int m)
    {
        const bool on = p.linear(); if (! on && lx == 0) { if (firOn) stopFir(); return; } firOn = true; if (on) ask(); Buf o; phaseFir.process(x[0].data(), x[1].data(), m, o[0].data(), o[1].data()); if (phaseFir.ready()) age = std::min(age + m, 1 << 24); const double w0 = lx, to = on && age > LinFir::kDelay + 256 ? 1 : 0; lx += (to > lx ? 1 : to < lx ? -1 : 0) * std::min(std::abs(to - lx), m / sr / .03); double* s[4] { dry[0].data(), dry[1].data(), mid[0].data(), mid[1].data() };
        for (int i = 0; i < m; ++i) { const double t = w0 + (lx - w0) * (i + 1) / m, w = t * t * (3 - 2 * t); for (size_t c = 0; c < 4; ++c) { auto& z = dl[c][(size_t) dp]; const double d = z; z = s[c][i]; s[c][i] += (d - s[c][i]) * w; } dp = (dp + 1) % LinFir::kDelay; for (size_t c = 0; c < 2; ++c) { auto& v = x[c][(size_t) i]; v += (o[c][(size_t) i] - v) * w; } }
    }
    void listen(int m)      // solo: only the range of one band, faded in and out
    {
        const bool on = p.solo >= 0 && p.solo < kBands && p.b[(size_t) p.solo].used; if (on) sl = p.b[(size_t) p.solo]; const double w0 = so; so += ((on ? 1 : 0) - so) * glide(m, .005); if (! on && so < 1e-4) { so = 0; if (w0 == 0) return; } const double gl = glide(m, .012); if (w0 < 1e-3) { lf = sl.f; lq = sl.q; lz = {}; } else { lf *= std::pow(sl.f / lf, gl); lq *= std::pow(sl.q / lq, gl); }
        const auto d = detK(sl.type, lf, lq, sr); for (size_t c = 0; c < 2; ++c) for (int i = 0; i < m; ++i) { const auto k = (size_t) i; const double y = run(d, mid[c][k], lz[c * 2], lz[c * 2 + 1]); x[c][k] += (y - x[c][k]) * (w0 + (so - w0) * (i + 1) / m); }
    }
    void band(State& s, const Band& b, int m, int index)
    {
        const auto I = (size_t) index; const bool want = b.used && b.on; if (! want && s.wet < 1e-5) { if (s.running) { s.clear(); live->dg[I].store(0, std::memory_order_relaxed); live->lv[I].store(-90, std::memory_order_relaxed); } return; } s.running = true;      // a band that rests costs nothing
        const auto& M = kModels[std::clamp(b.md, 0, kModelCount - 1)]; const bool tone = M.colour >= 0; const int bsat = b.drive > 0 && hasDyn(b.type) ? b.sat : tone ? M.colour : b.sat; const Kind now { b.type, b.slope, b.ch, bsat, b.md, b.type == notch && b.dyn > 0 }; if (! s.started) { s.a = now; s.started = true; } if (! (b.drive > 0) && ! tone && ! (s.dr > .05)) s.a.sat = bsat; bool same = s.a == now;      // a new shape, kind, slope or side: fade out, switch, fade in, so nothing clicks
        if (! same && s.wet < .001) { s.a = now; s.z = {}; s.zs = s.zw = s.zt = s.zp = {}; s.e1 = s.e2 = -1; s.upOk = false; s.sx[0] = s.sx[1] = 0; s.wet = 0; s.keyed = false; same = true; } const auto a = s.a; const bool ms = a.ch >= 3; if (ms) for (int i = 0; i < m; ++i) { const auto k = (size_t) i; const double l = x[0][k], r = x[1][k]; x[0][k] = (l + r) / 2; x[1][k] = (l - r) / 2; } const int from = a.ch == 2 || a.ch == 4 ? 1 : 0, to = a.ch == 1 || a.ch == 3 ? 1 : 2;
        const double gl = glide(m, .012), w0 = s.wet, sc = p.scale / 100; const bool first = s.wet < .001; s.f = first ? b.f : s.f * std::pow(b.f / s.f, gl); s.q = first ? b.q : s.q * std::pow(b.q / s.q, gl); if (std::abs(s.f / b.f - 1) < 1e-7) s.f = b.f; if (std::abs(s.q / b.q - 1) < 1e-7) s.q = b.q; s.wet += ((want && same ? 1 : 0) - s.wet) * (same ? gl : glide(m, .008)); if (first) { s.da = b.dyn ? 1 : 0; s.dm = b.dyn; } else { const bool go_ = b.dyn && (b.dyn == s.dm || ! s.dm); s.da += ((go_ ? 1 : 0) - s.da) * gl; if (! go_ && s.da < .002) { s.da = 0; s.dm = b.dyn; } if (go_ && ! s.dm) s.dm = b.dyn; } const double dT = std::min(100., (tone ? M.amount : 0) + (hasDyn(b.type) ? b.drive : 0)); s.dr = first ? dT : s.dr + (dT - s.dr) * gl; s.mx = first ? b.mix : s.mx + (b.mix - s.mx) * gl; const bool shaped = hasDyn(a.type), sat = dT > 0 || s.dr > .05, butter = a.md == 5 && shaped, dynOk = s.dm > 0 && (b.dyn || s.da > 0); const double wT = shaped ? 20 * std::log10(std::max(.03, b.width / 100)) : 0, tT = shaped && ! b.tm ? std::min(8000., std::floor(b.turbo * sr / 1000 + .5)) : 0, sT = shaped && b.tm ? std::min(8e6 / sr, b.turbo) : 0; s.g += (b.g * sc - s.g) * (first ? 1 : gl); if (std::abs(s.g - b.g * sc) < 1e-6) s.g = b.g * sc;
        const bool need = dynOk || sat || butter;      // the level of this range
        if (need) { if (s.df != s.f || s.dq != s.q || s.dt != a.type) { s.df = s.f; s.dq = s.q; s.dt = a.type; static constexpr int by[] { 0, 1, 2, 1, 2, 5, 6, 2 }; s.dc = detK(by[a.type], s.f, s.q, sr); } double e = 0; for (int c = from; c < to; ++c) for (int i = 0; i < m; ++i) { const double y = run(s.dc, x[(size_t) c][(size_t) i], s.zs[(size_t) c * 2], s.zs[(size_t) c * 2 + 1]); D[(size_t) c][(size_t) i] = y; e += y * y; } e /= m * (to - from); s.now = e; const double t = (e > s.env ? b.atk : b.rel) / 1000; s.env += (e - s.env) * glide(m, std::max(.0005, t)); s.lvl = 10 * std::log10(2 * s.env + 1e-12); s.heard = true; }
        if (butter) { const double v = s.now; s.e1 = s.e1 < 0 ? v : s.e1 + (v - s.e1) * glide(m, v > s.e1 ? .002 : .05); s.e2 = s.e2 < 0 ? v : s.e2 + (v - s.e2) * glide(m, .5); }      // butter: compares this moment with the last half second
        double dg = 0; if (dynOk && s.heard) { const double o = s.dm == 1 ? s.lvl - b.thr : b.thr - s.lvl, k = 6, over = o <= -k / 2 ? 0 : o < k / 2 ? (o + k / 2) * (o + k / 2) / (2 * k) : o; dg = (b.range > 0 ? 1 : b.range < 0 ? -1 : 0) * std::min(std::abs(b.range), over * (1 - 1 / b.ratio)); if (s.dm == 2 && s.lvl < -80) dg = 0; dg *= std::min(1., sc) * s.da; } if (butter && s.e2 > 1e-9) { const double o = 10 * std::log10(s.e1 / s.e2 + 1e-9) - 2; if (o > 0) dg -= std::min(5., o * .6); } s.dg = dg;
        if (! s.keyed || s.kf != s.f || s.kq != s.q || s.kg != s.g || s.kd != dg)      // linear dots: the resting curve lives in the long filter, only the movement is made here. Cuts move inside the long filter
        {
            s.keyed = true; s.kf = s.f; s.kq = s.q; s.kg = s.g; s.kd = dg; if (a.md != 1) s.k = moved(a.type, s.f, s.q, a.slope, a.nd, s.g, dg, sr, a.md); else { s.k.n = 0; if (a.type == bandPass) { if (s.da > 0) s.k.add({ std::pow(10., dg / 20), 0, 0, 0, 0 }); } else if (hasGain(a.type)) { if (s.da > 0) s.k = sections(a.type, s.f, s.q, a.slope, dg, sr); } else if (a.nd) s.k = moved(a.type, s.f, s.q, a.slope, true, 0, dg, sr); }
        }
        const double w = s.wet; const bool doSat = sat && need && w > .001; if (doSat) { satur(s, from, to, m); const double c1 = std::pow(10., dg / 20), c0 = s.cg < 0 ? c1 : s.cg; s.cg = c1; if (c0 != 1 || c1 != 1) for (int c = from; c < to; ++c) for (int i = 0; i < m; ++i) S[(size_t) c][(size_t) i] *= c0 + (c1 - c0) * (i + 1) / m; } else s.cg = -1;      // the colour gets quieter together with its range
         if (w > 1e-4 || w0 > 1e-4) for (int c = from; c < to; ++c) for (int i = 0; i < m; ++i) { const auto k = (size_t) i; const double d = x[(size_t) c][k]; double v = d; auto& z = s.z[(size_t) c]; for (int j = 0; j < s.k.n; ++j) v = run(s.k.s[(size_t) j], v, z[(size_t) j * 2], z[(size_t) j * 2 + 1]); if (doSat) v += S[(size_t) c][k]; x[(size_t) c][k] = d + (v - d) * (w0 + (w - w0) * (i + 1) / m); }
        if (ms) for (int i = 0; i < m; ++i) { const auto k = (size_t) i; const double M = x[0][k], q = x[1][k]; x[0][k] = M + q; x[1][k] = M - q; }
        s.wd = first ? wT : s.wd + (wT - s.wd) * gl; if (std::abs(s.wd - wT) < 1e-4) s.wd = wT;      // width: the same shape again, only on the sides
        if (std::abs(s.wd) > 1e-3 && (w > 1e-4 || w0 > 1e-4)) { const auto k1 = sections(a.type, s.f, std::clamp(s.q, .3, 6.), 12, s.wd, sr).s[0]; for (int i = 0; i < m; ++i) { const auto k = (size_t) i; const double l = x[0][k], q = x[1][k], Sd = (l - q) / 2, y = run(k1, Sd, s.zw[0], s.zw[1]), d = (y - Sd) * (w0 + (w - w0) * (i + 1) / m); x[0][k] = l + d; x[1][k] = q - d; } }
        const double Z0 = s.ts; s.ts = first ? sT : s.ts + (sT - s.ts) * glide(m, .05); if (std::abs(s.ts - sT) < 1e-4) s.ts = sT; const bool spr = Z0 > 1e-5 || s.ts > 1e-5; Sec kp; if (spr) kp = detK(a.type, s.f, s.q, sr); const double A0 = Spread::amount(Z0), A1 = Spread::amount(s.ts);      // Turbo, Spread: a smeared copy of the middle of this range goes to the sides
        for (int i = 0; i < m; ++i) { const auto k = (size_t) i; const unsigned at = s.tp + (unsigned) i; s.sm[at & (Spread::kSize - 1)] = (x[0][k] + x[1][k]) / 2; if (! spr) continue; const double t = (double) (i + 1) / m, d = run(kp, (A0 + (A1 - A0) * t) * Spread::read(s.sm, at, (Z0 + (s.ts - Z0) * t) * sr / 1000), s.zp[0], s.zp[1]) * (w0 + (w - w0) * t); x[0][k] += d; x[1][k] -= d; }
        const double t0 = s.tb; s.tb = first ? tT : s.tb + (tT - s.tb) * glide(m, .05); if (std::abs(s.tb - tT) < .002) s.tb = tT; const bool late = t0 > 1e-6 || s.tb > 1e-6; Sec kt; if (late) kt = detK(a.type, s.f, s.q, sr);      // Turbo, Haas: the right side of this range comes a little later
        for (int i = 0; i < m; ++i) { const auto k = (size_t) i; const double R2 = x[1][k]; s.tr[s.tp & 8191] = R2; const double e = t0 + (s.tb - t0) * (i + 1) / m; if (late && e > 1e-6) { const double n = std::floor(e), fr = e - n; const unsigned q0 = s.tp - (unsigned) n; const double u = s.tr[q0 & 8191], v = s.tr[(q0 - 1) & 8191]; x[1][k] = R2 + run(kt, u + (v - u) * fr - R2, s.zt[0], s.zt[1]) * (w0 + (w - w0) * (i + 1) / m); } ++s.tp; }
        live->dg[I].store((float) dg, std::memory_order_relaxed); live->lv[I].store((float) (need ? s.lvl : -90), std::memory_order_relaxed);
    }
    /** Harmonics only: what the shaper adds to this range, level matched, so the EQ curve stays what you see. */
    void satur(State& s, int from, int to, int m)
    {
        const int k = s.a.sat; const auto &h = fir(), &ph = phases(); const double G = std::pow(10., s.dr / 100 * (k == 3 ? 16 : 36) / 20), mx = s.mx / 100; if (! s.upOk) { s.up[0] = s.up[1] = Over(); s.sa[0] = anti(k, s.sx[0]); s.sa[1] = anti(k, s.sx[1]); s.G0 = G; s.mx0 = mx; s.upOk = true; } const double G0 = s.G0, mx0 = s.mx0, mk0 = s.mk0, mk1 = s.mkS; double a = 0, b = 0;
        for (int c = from; c < to; ++c)
        {
            auto& q = s.up[c]; for (int i = 0; i < m; ++i)
            {
                const double r = (double) (i + 1) / m, g = G0 + (G - G0) * r, mkN = mk0 + (mk1 - mk0) * r; q.pu = (q.pu + 23) % 24; q.u[(size_t) q.pu] = q.u[(size_t) q.pu + 24] = D[(size_t) c][(size_t) i]; const double* u = q.u.data() + q.pu;
                for (int t4 = 0; t4 < 4; ++t4) { const double v = dot(ph.data() + t4 * 24, u, 24) * 4 * g, av = anti(k, v), l = s.sx[c], d = v - l, y = std::abs(d) < 1e-4 ? shape(k, (v + l) / 2) : (av - s.sa[c]) / d, lin = (v + l) / 2; s.sx[c] = v; s.sa[c] = av; a += lin * lin; b += y * y; q.pd = (q.pd + 95) % 96; q.d[(size_t) q.pd] = q.d[(size_t) q.pd + 96] = (y * mkN - lin) / g; }
                const double y = dot(h.data(), q.d.data() + q.pd, 96); S[(size_t) c][(size_t) i] = y * (mx0 + (mx - mx0) * r);
            }
        }
        s.G0 = G; s.mx0 = mx; s.mk0 = mk1; const double t = glide(m, .08); s.si += (a - s.si) * t; s.so += (b - s.so) * t; s.mkS += ((s.so > 1e-9 ? std::min(8., std::sqrt(s.si / s.so)) : 1) - s.mkS) * t;
    }
};
}
