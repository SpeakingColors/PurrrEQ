// Linear phase part of PurrrEQ: all bands of that kind share one long filter (8192 taps), so nothing smears. The same as src_mock/linear.js.
// Works in blocks of 128 and costs 4224 samples of delay. A new curve is worked out in small steps, one per block, then faded in.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
namespace eq
{
struct Sec { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };
struct Secs { std::array<Sec, 9> s; int n = 0; void add(const Sec& k) { if (n < 9) s[(size_t) n++] = k; } };
struct Kindred { const char* name; const char* tag; int colour; double amount; const char* tip; };
/** The kinds of EQ: colour is the shape that bends the sound (-1 none), amount how hard. */
inline constexpr Kindred kModels[] {
    { "Clean", "standard", -1, 0, "Standard: exact and invisible. No delay, no colour." },
    { "Linear", "no smear", -1, 0, "Linear phase: changes only the tone and never smears the timing. Great for low cuts and mastering. Adds 88 ms delay (at 48 kHz), so not for playing live. Dynamics work here too." },
    { "Analog", "desk", 4, 20, "Like a mixing desk: gets narrower the more you push it, with a hint of desk colour." },
    { "Tube", "warm", 1, 32, "Like a tube EQ: wide and warm. Adds soft tube harmonics to this range, even without Drive or Gain." },
    { "Transformer", "iron", 5, 25, "Iron in the signal: thick and slow, good for lows and low mids." },
    { "Butter", "smooth highs", 0, 14, "For smooth highs: extra wide, a touch of tape, and it softly catches moments that jump out." },
    { "Passive", "open", 5, 16, "Old passive studio EQ: a boost comes with a little dip beside it, big and open." },
    { "Digital", "clinical", -1, 0, "Early digital EQ: tight and a bit pinched near the very top. Clinical." } };
inline constexpr int kModelCount = 8;

class LinFir
{
public:
    static constexpr int N = 8192, P = 128, F = 256, K = N / P, kDelay = 4224, kMax = 24; struct Job { int n = 0; struct B { Secs secs; int ch = 0; }; std::array<B, kMax> b; };
    LinFir() : m(4, V((size_t) N / 2 + 1)), ir(4, V((size_t) N)), re((size_t) N), im((size_t) N) { for (auto* t : { &t1, &t2 }) { const int n = t == &t1 ? F : N; t->c.resize((size_t) n / 2); t->s.resize((size_t) n / 2); for (int i = 0; i < n / 2; ++i) { t->c[(size_t) i] = std::cos(2 * pi * i / n); t->s[(size_t) i] = -std::sin(2 * pi * i / n); } } for (auto& h : sets) for (auto* v : { &h.a, &h.b }) v->assign((size_t) (2 * K * F), 0); X.assign((size_t) (2 * K * F), 0); reset(); }
    void reset() { inL.fill(0); inR.fill(0); std::fill(X.begin(), X.end(), 0.); xp = q = 0; oL.fill(0); oR.fill(0); now = old = busy = -1; xf = 1; wanted = false; }
    bool ready() const { return now >= 0; } bool waiting() const { return wanted; } void set(const Job& j) { want = j; wanted = true; }
    /** All at once, for before sound runs. */
    void finish() { if (wanted) { begin(); while (! step()) {} take(); } }
    void process(const double* l, const double* r, int n, double* L, double* R)
    {
        for (int i = 0; i < n; ++i)
        {
            inL[(size_t) (P + q)] = l[i]; inR[(size_t) (P + q)] = r[i]; L[i] = oL[(size_t) q]; R[i] = oR[(size_t) q]; if (++q < P) continue; q = 0; xp = (xp + 1) % K; double *xr = X.data() + 2 * xp * F, *xi = xr + F; std::copy(inL.begin(), inL.end(), xr); std::copy(inR.begin(), inR.end(), xi); fft(xr, xi, F, false, t1); std::copy(inL.begin() + P, inL.end(), inL.begin()); std::copy(inR.begin() + P, inR.end(), inR.begin());
            if (wanted && busy < 0 && xf >= 1) begin(); if (busy >= 0 && step()) take(); if (now < 0) continue; std::array<double, F> a, b, c, d; conv(sets[now], a.data(), b.data()); const bool two = xf < 1; if (two) conv(sets[old], c.data(), d.data());
            for (int k = 0; k < P; ++k) { const auto z = (size_t) (P + k); double u = a[z] / F, v = b[z] / F; if (two) { const double t = (xf * 8 + (k + 1.) / P) / 8, w = t * t * (3 - 2 * t); u = c[z] / F * (1 - w) + u * w; v = d[z] / F * (1 - w) + v * w; } oL[(size_t) k] = u; oR[(size_t) k] = v; } if (two) xf += 1 / 8.;
        }
    }
private:
    using V = std::vector<double>; static constexpr double pi = 3.14159265358979323846; struct Tw { V c, s; } t1, t2; struct Set { V a, b; bool cross = false; }; Set sets[3]; std::vector<V> m, ir; V re, im, X; std::array<double, F> inL {}, inR {}; std::array<double, P> oL {}, oR {}; int xp = 0, q = 0, now = -1, old = -1, busy = -1, at = 0, part = 0, turned = 0; double xf = 1; bool wanted = false; Job want, job;
    static void fft(double* r, double* i, int n, bool inv, const Tw& t)
    {
        for (int a = 1, j = 0; a < n; ++a) { int b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (a < j) { std::swap(r[a], r[j]); std::swap(i[a], i[j]); } }
        for (int l = 2; l <= n; l <<= 1) { const int h = l >> 1, st = n / l; for (int a = 0; a < n; a += l) for (int k = 0; k < h; ++k) { const double c = t.c[(size_t) (k * st)], s = inv ? -t.s[(size_t) (k * st)] : t.s[(size_t) (k * st)]; const int u = a + k, v = u + h; const double x = r[v] * c - i[v] * s, y = r[v] * s + i[v] * c; r[v] = r[u] - x; i[v] = i[u] - y; r[u] += x; i[u] += y; } }
    }
    void conv(const Set& h, double* r, double* i) const
    {
        std::fill(r, r + F, 0.); std::fill(i, i + F, 0.); for (int j = 0; j < K; ++j)
        {
            const double *xr = X.data() + 2 * ((xp - j + K) % K) * F, *xi = xr + F, *hr = h.a.data() + 2 * j * F, *hi = hr + F; for (int k = 0; k < F; ++k) { r[k] += xr[k] * hr[k] - xi[k] * hi[k]; i[k] += xr[k] * hi[k] + xi[k] * hr[k]; }
            if (h.cross) { const double *br = h.b.data() + 2 * j * F, *bi = br + F; for (int k = 0; k < F; ++k) { const int n = (F - k) % F; const double cr = xr[n], ci = -xi[n]; r[k] += cr * br[k] - ci * bi[k]; i[k] += cr * bi[k] + ci * br[k]; } }
        }
        fft(r, i, F, true, t1);
    }
    void begin() { job = want; wanted = false; for (busy = 0; busy == now || busy == old; ++busy) {} at = part = turned = 0; sets[busy].cross = false; for (int b = 0; b < job.n; ++b) if (job.b[(size_t) b].ch > 0) sets[busy].cross = true; for (size_t k = 0; k < 4; ++k) std::fill(m[k].begin(), m[k].end(), k == 0 || k == 3 ? 1. : 0.); }
    void take() { old = now; now = busy; busy = -1; xf = old >= 0 ? 0 : 1; }
    void turn(size_t x, size_t y)      // two real, mirrored curves go through one transform together
    {
        constexpr int h = N / 2; for (int k = 0; k <= h; ++k) { const auto z = (size_t) k; re[z] = m[x][z]; im[z] = m[y][z]; if (k && k < h) { re[(size_t) (N - k)] = m[x][z]; im[(size_t) (N - k)] = m[y][z]; } } fft(re.data(), im.data(), N, true, t2);
        for (int i = 0; i < N; ++i) { const double t = std::abs(i - h) / (double) h, w = (t < .5 ? 1 : .5 + .5 * std::cos(pi * (t - .5) / .5)) / N; const auto z = (size_t) ((i + h) % N); ir[x][(size_t) i] = re[z] * w; ir[y][(size_t) i] = im[z] * w; }
    }
    bool step()      // one small piece of the new filter; true when it is complete
    {
        constexpr int h = N / 2; auto& H = sets[busy];
        if (at < job.n)
        {
            const auto& b = job.b[(size_t) at++]; for (int k = 0; k <= h; ++k)
            {
                const auto z = (size_t) k; const double c = k < h ? t2.c[z] : -1, s = k < h ? -t2.s[z] : 0, c2 = 2 * c * c - 1, s2 = 2 * s * c; double g = 1; for (int i = 0; i < b.secs.n; ++i) { const auto& e = b.secs.s[(size_t) i]; const double nr = e.b0 + e.b1 * c + e.b2 * c2, ni = e.b1 * s + e.b2 * s2, dr = 1 + e.a1 * c + e.a2 * c2, di = e.a1 * s + e.a2 * s2; g *= (nr * nr + ni * ni) / (dr * dr + di * di + 1e-30); } g = std::sqrt(g);
                double A = g, B = 0, C = 0, D = g; if (b.ch == 1) D = 1; else if (b.ch == 2) A = 1; else if (b.ch > 2) { A = D = (1 + g) / 2; B = C = b.ch == 3 ? (g - 1) / 2 : (1 - g) / 2; } const double a = m[0][z], e = m[1][z], f = m[2][z], d = m[3][z]; m[0][z] = A * a + B * f; m[1][z] = A * e + B * d; m[2][z] = C * a + D * f; m[3][z] = C * e + D * d;
            }
            return false;
        }
        if (turned == 0) { turn(0, 3); turned = 1; return false; } if (H.cross && turned == 1) { turn(1, 2); turned = 2; return false; }
        for (int n = 0; n < 8 && part < K; ++n, ++part)      // z = left + i right:  out = a*z + b*conj(z)
        {
            double *r = H.a.data() + 2 * part * F, *i = r + F; std::fill(r, r + 2 * F, 0.); for (int k = 0; k < P; ++k) { const auto t = (size_t) (part * P + k); r[k] = (ir[0][t] + ir[3][t]) / 2; i[k] = H.cross ? (ir[2][t] - ir[1][t]) / 2 : 0; } fft(r, i, F, false, t1);
            if (H.cross) { r = H.b.data() + 2 * part * F; i = r + F; std::fill(r, r + 2 * F, 0.); for (int k = 0; k < P; ++k) { const auto t = (size_t) (part * P + k); r[k] = (ir[0][t] - ir[3][t]) / 2; i[k] = (ir[2][t] + ir[1][t]) / 2; } fft(r, i, F, false, t1); }
        }
        return part >= K;
    }
};
}
