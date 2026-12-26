// PurrrEQ sound engine, no JUCE in here. The same maths as src_mock/engine.js (tests/parity.js compares the two).
// Filters: analog curves with their level matched at 0 Hz, at the band and at the top, so bells near 20 kHz are not squashed.
// Every band can react to the level (dynamics) and add harmonics of its own range (saturation, 4x oversampled, anti-aliased).
// No delay, no memory taken while sound runs.
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>
namespace eq
{
constexpr int kBands = 24, kBlock = 32; constexpr double kPi = 3.14159265358979323846;
enum Type { bell, lowShelf, highShelf, lowCut, highCut, notch, bandPass, tilt };
struct Band { bool used = false, on = true; int type = 0, slope = 12, ch = 0, dyn = 0, sat = 0; double f = 1000, g = 0, q = 1, thr = -30, range = -6, ratio = 3, atk = 10, rel = 120, drive = 0, mix = 100; };
struct Params { std::array<Band, kBands> b; double out = 0, scale = 100; bool autoGain = false, bypass = false; int solo = -1; };
inline bool hasGain(int t) { return t <= 2 || t == 7; } inline bool hasDyn(int t) { return t <= 2; } inline bool hasSlope(int t) { return t >= 1 && t <= 4; } inline bool hasQ(int t) { return t != 7; }
struct Sec { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };
struct Secs { std::array<Sec, 9> s; int n = 0; void add(const Sec& k) { if (n < 9) s[(size_t) n++] = k; } };

/** One second order section: analog (n2 s2 + n1 s + n0) / (s2 + d1 s + d0), s in units of the band frequency. */
inline Sec sec(double w0, double n2, double n1, double n0, double d1, double d0)
{
    const double r = std::sqrt(d0), w = std::min(w0, 3.05), q = d1 / (2 * r), wp = w * r, e = std::exp(-q * wp), a1 = q <= 1 ? -2 * e * std::cos(std::sqrt(1 - q * q) * wp) : -2 * e * std::cosh(std::sqrt(q * q - 1) * wp), a2 = e * e;
    auto mag = [&](double x) { const double re = n0 - n2 * x * x, im = n1 * x, dr = d0 - x * x, di = d1 * x; return (re * re + im * im) / (dr * dr + di * di); };
    const double A0 = (1 + a1 + a2) * (1 + a1 + a2), A1 = (1 - a1 + a2) * (1 - a1 + a2), A2 = -4 * a2, sn = std::sin(w / 2), p1 = sn * sn, p0 = 1 - p1, p2 = 4 * p0 * p1, B0 = A0 * mag(0), B1 = A1 * mag(kPi / w), R = (A0 * p0 + A1 * p1 + A2 * p2) * mag(1), B2 = (R - B0 * p0 - B1 * p1) / p2;
    const double s0 = std::sqrt(std::max(0., B0)), s1 = std::sqrt(std::max(0., B1)), W = .5 * (s0 + s1), b0 = .5 * (W + std::sqrt(std::max(0., W * W + B2))), b1 = .5 * (s0 - s1), b2 = b0 > 1e-12 ? -B2 / (4 * b0) : 0; return { b0, b1, b2, a1, a2 };
}
inline Sec one(double w0, double n1, double n0) { const double w = std::min(w0, 3.05), a1 = -std::exp(-w), x = kPi / w, h0 = std::abs(n0), h1 = std::sqrt((n0 * n0 + n1 * n1 * x * x) / (1 + x * x)), s0 = (1 + a1) * h0, s1 = (1 - a1) * h1; return { .5 * (s0 + s1), .5 * (s0 - s1), 0, a1, 0 }; }
/** All sections of a band for a gain of g dB. */
inline Secs sections(int type, double f, double q, int slope, double g, double sr)
{
    const double w0 = 2 * kPi * f / sr, A = std::pow(10., g / 20); const int N = std::max(1, (int) std::lround(slope / 6.)), h = N >> 1; Secs o;
    if (type == bell) { const double r = std::sqrt(A > 1 ? A : 1 / A); const auto k = sec(w0, 1, r / q, 1, 1 / (r * q), 1); o.add(A >= 1 ? k : Sec { 1 / k.b0, k.a1 / k.b0, k.a2 / k.b0, k.b1 / k.b0, k.b2 / k.b0 }); }      // a cut is the exact mirror of a boost
    else if (type == lowShelf || type == highShelf)
    {
        const bool lo = type == lowShelf; if (N == 1) o.add(lo ? one(w0, 1, A) : one(w0, A, 1));
        else { const double z = std::pow(A, 1. / (2 * N)), p = 1 / z; for (int i = 0; i < h; ++i) { const double s = 2 * std::sin(kPi * (2 * i + 1) / (4 * h)) / (i == 0 ? std::max(.2, q) : 1); o.add(lo ? sec(w0, 1, s * z, z * z, s * p, p * p) : sec(w0, z * z * z * z, s * z * z * z, z * z, s * z, z * z)); } }      // Butterworth poles and zeros, moved apart by the gain
    }
    else if (type == lowCut || type == highCut)
    {
        const bool hp = type == lowCut, odd = N & 1; for (int i = 0; i < h; ++i) { double s = odd ? 2 * std::cos(kPi * (i + 1) / N) : 2 * std::sin(kPi * (2 * i + 1) / (2 * N)); if (i == (odd ? h - 1 : 0)) s /= q; o.add(hp ? sec(w0, 1, 0, 0, s, 1) : sec(w0, 0, 0, 1, s, 1)); } if (odd) o.add(hp ? one(w0, 1, 0) : one(w0, 0, 1));
    }
    else if (type == notch) { const double c = -2 * std::cos(w0), al = std::sin(w0) / (2 * q), k = 1 / (1 + al); o.add({ k, c * k, k, c * k, (1 - al) * k }); }
    else if (type == bandPass) o.add(sec(w0, 0, 1 / q, 0, 1 / q, 1));
    else { const double k = std::sqrt(A); o.add(one(w0, k, 1 / k)); }
    return o;
}
inline double magDb(const Secs& S, double f, double sr)
{
    const double w = 2 * kPi * f / sr, c = std::cos(w), s = std::sin(w), c2 = std::cos(2 * w), s2 = std::sin(2 * w); double m = 1;
    for (int i = 0; i < S.n; ++i) { const auto& k = S.s[(size_t) i]; const double nr = k.b0 + k.b1 * c + k.b2 * c2, ni = k.b1 * s + k.b2 * s2, dr = 1 + k.a1 * c + k.a2 * c2, di = k.a1 * s + k.a2 * s2; m *= (nr * nr + ni * ni) / (dr * dr + di * di); } return 10 * std::log10(m + 1e-15);
}
constexpr double kBias = .4218990052500079;
inline double shape(int k, double x) { return k == 0 ? std::tanh(x) : k == 1 ? std::tanh(x + .45) - kBias : k == 2 ? std::clamp(x, -1., 1.) : std::sin(x); }
inline double anti(int k, double x) { auto lc = [](double v) { const double a = std::abs(v); return a + std::log1p(std::exp(-2 * a)) - 0.69314718055994530942; }; return k == 0 ? lc(x) : k == 1 ? lc(x + .45) - kBias * x : k == 2 ? (std::abs(x) <= 1 ? x * x / 2 : std::abs(x) - .5) : -std::cos(x); }

/** What the window shows: written by the audio thread, read by the window. */
struct Live
{
    std::array<std::atomic<float>, kBands> dg {}, lv {}; std::atomic<float> makeup { 0 }; static constexpr int n = 16384; std::vector<std::atomic<float>> in { std::vector<std::atomic<float>>((size_t) n * 2) }, out { std::vector<std::atomic<float>>((size_t) n * 2) }; std::atomic<unsigned> at { 0 };
    void put(std::vector<std::atomic<float>>& to, unsigned a, float l, float r) { a &= (unsigned) n - 1; to[a * 2].store(l, std::memory_order_relaxed); to[a * 2 + 1].store(r, std::memory_order_relaxed); }
};

class Engine
{
public:
    Live own; Live* live = &own;
    void prepare(double rate) { sr = rate; for (auto& s : st) s = State(); mk = go = 1; ei = eo = byp = so = 0; lz = {}; fresh = true; phases(); }
    void set(const Params& q) { p = q; }
    void process(float* L, float* R, int n) { for (int at = 0; at < n; at += kBlock) block(L + at, R + at, std::min(kBlock, n - at)); }
    double dynNow(int i) const { return st[(size_t) i].dg; }
private:
    using Buf = std::array<std::array<double, kBlock>, 2>;
    struct Kind { int type = 0, slope = 12, ch = 0, sat = 0; bool operator==(const Kind& o) const { return type == o.type && slope == o.slope && ch == o.ch && sat == o.sat; } };
    struct Over { std::array<double, 48> u {}; std::array<double, 192> d {}; int pu = 0, pd = 0; };
    struct State { Kind a; bool started = false, keyed = false, running = false; double f = 1000, g = 0, q = 1, wet = 0, dr = 0, mx = 100, env = 0, lvl = -120, dg = 0, kf = 0, kq = 0, kg = 0, df = 0, dq = 0, si = 1e-9, so = 1e-9, mkS = 1, mk0 = 1, G0 = 1, mx0 = 1; int dt = -1; bool heard = false, upOk = false; Secs k; Sec dc; std::array<std::array<double, 18>, 2> z {}; std::array<double, 4> zs {}; double sx[2] {}, sa[2] {}; Over up[2]; };
    double sr = 48000, mk = 1, go = 1, ei = 0, eo = 0, byp = 0, so = 0, lf = 1000, lq = 1; std::array<double, 4> lz {}; Band sl; bool fresh = true; Params p; std::array<State, kBands> st; Buf x, dry, D, S;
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
        for (int i = 0; i < m; ++i) { const auto k = (size_t) i; dry[0][k] = x[0][k] = std::isfinite(L[i]) ? L[i] : 0; dry[1][k] = x[1][k] = std::isfinite(R[i]) ? R[i] : 0; }
        for (int i = 0; i < kBands; ++i) band(st[(size_t) i], p.b[(size_t) i], m, i);
        listen(m); double a = 0, b = 0; for (int c = 0; c < 2; ++c) for (int i = 0; i < m; ++i) { const auto k = (size_t) i; a += dry[(size_t) c][k] * dry[(size_t) c][k]; b += x[(size_t) c][k] * x[(size_t) c][k]; }
        const double t = glide(m, .4); if (a / m > 1e-7) { ei += (a / m - ei) * t; eo += (b / m - eo) * t; } const double want = p.autoGain && p.solo < 0 && eo > 1e-12 ? std::clamp(std::sqrt(ei / eo), .25, 4.) : 1; mk += (want - mk) * glide(m, .15); if (std::abs(mk - want) < 1e-6) mk = want; const double gT = std::pow(10., p.out / 20) * mk; if (fresh) { go = gT; byp = p.bypass; fresh = false; }
        const unsigned at = live->at.load(std::memory_order_relaxed); const double k48 = 48000 / sr, g1 = std::min(1., .004 * k48), b1 = std::min(1., .006 * k48);
        for (int i = 0; i < m; ++i) { const auto k = (size_t) i; go += (gT - go) * g1; if (std::abs(go - gT) < 1e-8) go = gT; byp += ((p.bypass ? 1 : 0) - byp) * b1; if (p.bypass && byp > .99999) byp = 1; float o[2]; for (size_t c = 0; c < 2; ++c) { double v = x[c][k] * go; v += (dry[c][k] - v) * byp; if (! std::isfinite(v)) { v = 0; for (auto& s : st) { s.z = {}; s.zs = {}; } } o[c] = (float) v; } L[i] = o[0]; R[i] = o[1]; live->put(live->in, at + (unsigned) i, (float) dry[0][k], (float) dry[1][k]); live->put(live->out, at + (unsigned) i, o[0], o[1]); }
        live->at.store(at + (unsigned) m, std::memory_order_release); live->makeup.store((float) (20 * std::log10(mk)), std::memory_order_relaxed);
    }
    void listen(int m)      // solo: only the range of one band, faded in and out
    {
        const bool on = p.solo >= 0 && p.solo < kBands && p.b[(size_t) p.solo].used; if (on) sl = p.b[(size_t) p.solo]; const double w0 = so; so += ((on ? 1 : 0) - so) * glide(m, .005); if (! on && so < 1e-4) { so = 0; if (w0 == 0) return; } const double gl = glide(m, .012); if (w0 < 1e-3) { lf = sl.f; lq = sl.q; lz = {}; } else { lf *= std::pow(sl.f / lf, gl); lq *= std::pow(sl.q / lq, gl); }
        const auto d = detK(sl.type, lf, lq, sr); for (size_t c = 0; c < 2; ++c) for (int i = 0; i < m; ++i) { const auto k = (size_t) i; const double y = run(d, dry[c][k], lz[c * 2], lz[c * 2 + 1]); x[c][k] += (y - x[c][k]) * (w0 + (so - w0) * (i + 1) / m); }
    }
    void band(State& s, const Band& b, int m, int index)
    {
        const auto I = (size_t) index; const bool want = b.used && b.on; if (! want && s.wet < 1e-5) { if (s.running) { s = State(); live->dg[I].store(0, std::memory_order_relaxed); live->lv[I].store(-90, std::memory_order_relaxed); } return; } s.running = true;      // a band that rests costs nothing
        Kind now { b.type, b.slope, b.ch, b.sat }; if (! s.started) { s.a = now; s.started = true; } if (! (b.drive > 0)) s.a.sat = b.sat; bool same = s.a == now;      // a new shape, slope or side: fade out, switch, fade in, so nothing clicks
        if (! same && s.wet < .001) { s.a = now; s.z = {}; s.zs = {}; s.upOk = false; s.sx[0] = s.sx[1] = 0; s.wet = 0; s.keyed = false; same = true; } const auto a = s.a; const bool ms = a.ch >= 3; if (ms) for (int i = 0; i < m; ++i) { const auto k = (size_t) i; const double l = x[0][k], r = x[1][k]; x[0][k] = (l + r) / 2; x[1][k] = (l - r) / 2; } const int from = a.ch == 2 || a.ch == 4 ? 1 : 0, to = a.ch == 1 || a.ch == 3 ? 1 : 2;
        const double gl = glide(m, .012), w0 = s.wet, sc = p.scale / 100; const bool first = s.wet < .001; s.f = first ? b.f : s.f * std::pow(b.f / s.f, gl); s.q = first ? b.q : s.q * std::pow(b.q / s.q, gl); if (std::abs(s.f / b.f - 1) < 1e-7) s.f = b.f; if (std::abs(s.q / b.q - 1) < 1e-7) s.q = b.q; s.wet += ((want && same ? 1 : 0) - s.wet) * (same ? gl : glide(m, .008)); s.dr = first ? b.drive : s.dr + (b.drive - s.dr) * gl; s.mx = first ? b.mix : s.mx + (b.mix - s.mx) * gl; const bool dynOk = hasDyn(a.type), sat = (b.drive > 0 || s.dr > .05) && dynOk; s.g += (b.g * sc - s.g) * (first ? 1 : gl); if (std::abs(s.g - b.g * sc) < 1e-6) s.g = b.g * sc;
        const bool need = (b.dyn && dynOk) || sat;      // the level of this range
        if (need) { if (s.df != s.f || s.dq != s.q || s.dt != a.type) { s.df = s.f; s.dq = s.q; s.dt = a.type; s.dc = detK(a.type, s.f, s.q, sr); } double e = 0; for (int c = from; c < to; ++c) for (int i = 0; i < m; ++i) { const double y = run(s.dc, x[(size_t) c][(size_t) i], s.zs[(size_t) c * 2], s.zs[(size_t) c * 2 + 1]); D[(size_t) c][(size_t) i] = y; e += y * y; } e /= m * (to - from); const double t = (e > s.env ? b.atk : b.rel) / 1000; s.env += (e - s.env) * glide(m, std::max(.0005, t)); s.lvl = 10 * std::log10(2 * s.env + 1e-12); s.heard = true; }
        double dg = 0; if (b.dyn && dynOk && s.heard) { const double o = b.dyn == 1 ? s.lvl - b.thr : b.thr - s.lvl, k = 6, over = o <= -k / 2 ? 0 : o < k / 2 ? (o + k / 2) * (o + k / 2) / (2 * k) : o; dg = (b.range > 0 ? 1 : b.range < 0 ? -1 : 0) * std::min(std::abs(b.range), over * (1 - 1 / b.ratio)); if (b.dyn == 2 && s.lvl < -80) dg = 0; dg *= std::min(1., sc); } s.dg = dg;
        const double g = s.g + dg; if (! s.keyed || s.kf != s.f || s.kq != s.q || s.kg != g) { s.keyed = true; s.kf = s.f; s.kq = s.q; s.kg = g; s.k = sections(a.type, s.f, s.q, a.slope, g, sr); }
        const double w = s.wet; const bool doSat = sat && need && w > .001; if (doSat) satur(s, from, to, m); if (w > 1e-4 || w0 > 1e-4) for (int c = from; c < to; ++c) for (int i = 0; i < m; ++i) { const auto k = (size_t) i; const double d = x[(size_t) c][k]; double v = d; auto& z = s.z[(size_t) c]; for (int j = 0; j < s.k.n; ++j) v = run(s.k.s[(size_t) j], v, z[(size_t) j * 2], z[(size_t) j * 2 + 1]); if (doSat) v += S[(size_t) c][k]; x[(size_t) c][k] = d + (v - d) * (w0 + (w - w0) * (i + 1) / m); }
        if (ms) for (int i = 0; i < m; ++i) { const auto k = (size_t) i; const double M = x[0][k], q = x[1][k]; x[0][k] = M + q; x[1][k] = M - q; }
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
