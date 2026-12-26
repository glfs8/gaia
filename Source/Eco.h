#pragma once
// Motor do eco de fita. Porte direto do prototipo; nao depende do JUCE.
// Tres cabecas de gravacao a 76, 228 e 380 ms (22 cm/s) e duas de leitura, como no Echocord S65.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace gaia
{
constexpr double kPi = 3.14159265358979323846;
constexpr double kHead = 22.0 * 0.076;  // cm entre duas cabecas
constexpr double kBinsPerCm = 40.0;     // resolucao do desenho da fita
constexpr int kEnv = 1024;

struct Params
{
    float input = .35f, mix = .35f, repeats = .4f, tone = .8f, wear = .3f;
    bool head[3] = { false, true, false }, reverb = false, on = true;
    int stereo = 0;                     // 0 mono, 1 wide, 2 ping, 3 spread
    double speed = 22.0;                // cm/s
};

class Eco
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        N = 1; while (N < fs * 8.2) N <<= 1;
        M = N - 1;
        for (auto& x : tape) x.assign ((size_t) N, 0.0f);
        pos.resize ((size_t) N);
        n = N; v = 22.0; p = 0; wowA = wowB = loop = drift = 0; level = 0; bin = -1; ctl = 0; seed = 1;
        for (int64_t i = 0; i < N; ++i) pos[(size_t) i] = (double) (i - N) * 22.0 / fs;
        for (int k = 0; k < 2; ++k)
            for (int h = 0; h < 3; ++h)
            {
                auto& r = rd[k * 3 + h];
                r.d = kHead * (2 * h + 1) + k * kHead;
                r.ip[0] = r.ip[1] = N - (int64_t) std::ceil (r.d / 22.0 * fs) - 3;
                r.g = 0;
            }
        for (auto& c : ch) c = {};
        for (auto& c : pre) c = {};
        for (auto& c : rec2) c = {};
        for (int c = 0; c < 2; ++c) { dc[c] = {}; dc[c].k = hpK (20); hpRec[c] = {}; hpRec[c].k = hpK (50); }
        for (auto& e : env) e.store (0, std::memory_order_relaxed);
        sm = 1 - std::exp (-1 / (.02 * fs)); motor = 1 - std::exp (-1 / (.18 * fs));
        s = {};
        viewPos = 0; viewLevel = 0;
    }

    // OL/OR podem ser os mesmos ponteiros de L/R. WL/WR recebem so o eco.
    void process (const float* L, const float* R, float* OL, float* OR, float* WL, float* WR, int len, const Params& P)
    {
        const double b0 = std::tanh (kBias), speed = std::max (1.5, P.speed);
        const double wearA = P.wear * P.wear;
        static constexpr double pan[6] = { -.9, 0, .9, .6, -.6, -.2 };
        for (int i = 0; i < len; ++i)
        {
            if ((ctl++ & 63) == 0) control (P);
            const auto go = [this] (double& z, double t) { z += sm * (t - z); };
            go (s.in, P.input);
            go (s.rep, P.on ? P.repeats : std::min (P.repeats, .62f)); // desligado, a cauda sempre morre
            go (s.on, P.on ? 1 : 0);
            go (s.dry, std::min (1.0, 2 - 2.0 * P.mix));
            go (s.wet, 1.2 * std::min (1.0, 2.0 * P.mix));
            go (s.wd, P.stereo == 1 ? 1 : 0); go (s.pg, P.stereo == 2 ? 1 : 0); go (s.sp, P.stereo == 3 ? 1 : 0);

            const double g = .5 * std::pow (16.0, s.in), mk = 1 / std::pow (g * (1 - b0 * b0), .8);
            const double dl = dc[0] (pre[0] (g * L[i] + kBias) - b0) * mk;
            const double dr = dc[1] (pre[1] (g * R[i] + kBias) - b0) * mk, m = (dl + dr) * .5;

            // motor e fita
            v += motor * (speed - v);
            wowA = frac (wowA + v / 22 * 1.3 / fs); wowB = frac (wowB + v / 22 * 8.7 / fs); loop = frac (loop + v / 51 / fs);
            drift += (rnd() - drift) * 3 / fs;
            const double q30 = (loop - .5) * 30;
            const double w = wearA * (.006 * std::sin (6.2832 * wowA) + .0022 * std::sin (6.2832 * wowB)
                                      + (q30 * q30 < 40 ? .004 * std::exp (-q30 * q30) : 0) + .5 * drift);
            p += v * (1 + w) / fs;

            // ping: entra so na trilha esquerda e cada repeticao troca de lado
            const size_t k = (size_t) (n & M);
            const double fa = ch[0].fb, fz = ch[1].fb;
            const double r0 = hpRec[0] ((m + s.wd * (dl - m)) * s.on + fa + s.pg * (fz - fa));
            const double r1 = hpRec[1] ((m + s.wd * (dr - m)) * (1 - s.pg) * s.on + fz + s.pg * (fa - fz));
            tape[0][k] = (float) (rec2[0] (1.4 * r0) / 1.4);
            tape[1][k] = (float) (rec2[1] (1.4 * r1) / 1.4);
            pos[k] = p;

            const float e = (float) std::max (std::abs (r0), std::abs (r1));
            const int64_t bn = (int64_t) std::floor (p * kBinsPerCm);
            auto& slot = env[bn & (kEnv - 1)];
            if (bn != bin) { bin = bn; slot.store (e, std::memory_order_relaxed); }
            else if (e > slot.load (std::memory_order_relaxed)) slot.store (e, std::memory_order_relaxed);

            // leitura: acha na fita o ponto que passa pela cabeca agora. wide: a direita e lida 11 ms depois
            const double off = s.wd * (.24 + .03 * std::sin (3.1416 * loop * 2));
            double on = 0, sum[2] = {};
            for (int j = 0; j < 6; ++j)
            {
                auto& r = rd[j];
                r.g += sm * ((P.reverb ? 1.0 : (j < 3 && P.head[j] ? 1.0 : 0.0)) - r.g);
                on += r.g * r.g;
                for (int c = 0; c < 2; ++c)
                {
                    const double t = p - r.d - c * off;
                    int64_t a = r.ip[c];
                    if (a < n - N + 4) a = n - N + 4;
                    while (a < n - 3 && at (a + 1) <= t) ++a;
                    while (at (a) > t && a > n - N + 4) --a;
                    r.ip[c] = a;
                    if (r.g < 1e-5) continue;
                    const auto& x = tape[c];
                    const double pa = at (a), dd = at (a + 1) - pa, f = std::clamp ((t - pa) / (dd != 0 ? dd : 1), 0.0, 1.0);
                    const double ym = x[(size_t) ((a - 1) & M)], y0 = x[(size_t) (a & M)], y1 = x[(size_t) ((a + 1) & M)], y2 = x[(size_t) ((a + 2) & M)];
                    const double c1 = .5 * (y1 - ym), c2 = ym - 2.5 * y0 + 2 * y1 - .5 * y2, c3 = .5 * (y2 - ym) + 1.5 * (y0 - y1);
                    sum[c] += r.g * (((c3 * f + c2) * f + c1) * f + y0) * (1 - s.sp * std::max (0.0, c ? -pan[j] : pan[j]));
                }
            }
            ++n;
            const double nm = 1 / std::sqrt (std::max (1.0, on));
            const double h0 = rnd() * .0022 * P.wear, h1 = h0 + std::max (s.wd, s.pg) * (rnd() * .0022 * P.wear - h0);
            double wet[2];
            for (int c = 0; c < 2; ++c)
            {
                auto& q = ch[c];
                const double raw = sum[c] * nm + (c ? h1 : h0), y = 1.5 * raw - .5 * q.raw; // equalizacao de leitura
                q.raw = raw;
                const double o = b0q * y + q.z1;
                q.z1 = b1q * y - a1q * o + q.z2; q.z2 = b0q * y - a2q * o;
                q.fb = o * 1.18 * s.rep * nm;
                q.ty = tb0 * o + tb1 * q.tx - ta1 * q.ty; q.tx = o;
                wet[c] = q.ty;
            }
            // spread: a realimentacao volta pro centro, senao os lados se afastam a cada volta
            const double fm = (ch[0].fb + ch[1].fb) * .5 * 1.25;
            for (auto& c : ch) c.fb += s.sp * (fm - c.fb);

            OL[i] = (float) (dl * s.dry + wet[0] * s.wet);
            OR[i] = (float) (dr * s.dry + wet[1] * s.wet);
            WL[i] = (float) (wet[0] * 1.2); WR[i] = (float) (wet[1] * 1.2);
            level = std::max ((double) e, level * (1 - 6 / fs));
        }
        viewPos.store (p, std::memory_order_relaxed);
        viewLevel.store ((float) level, std::memory_order_relaxed);
    }

    // Para o desenho
    std::atomic<float> env[kEnv] {};
    std::atomic<double> viewPos { 0 };
    std::atomic<float> viewLevel { 0 };

private:
    static constexpr double kBias = .18;
    static double frac (double x) { return x - std::floor (x); }
    static double lncosh (double a) { a = std::abs (a); return a + std::log1p (std::exp (-2 * a)) - 0.69314718055994531; }
    struct Sat // tanh com antiderivada, sem aliasing forte
    {
        double a = 0, A = 0;
        double operator() (double y)
        {
            const double Y = lncosh (y), d = y - a, o = std::abs (d) < 1e-4 ? std::tanh ((y + a) / 2) : (Y - A) / d;
            a = y; A = Y; return o;
        }
    };
    struct Hp { double k = 0, z = 0; double operator() (double x) { z += k * (x - z); return x - z; } };
    struct Channel { double z1 = 0, z2 = 0, raw = 0, tx = 0, ty = 0, fb = 0; };
    struct Reader { double d = 0, g = 0; int64_t ip[2] {}; };
    struct Smooth { double in = .35, dry = 1, wet = 0, rep = .4, on = 1, wd = 0, pg = 0, sp = 0; };

    double hpK (double f) const { return 1 - std::exp (-2 * kPi * f / fs); }
    double at (int64_t i) const { return pos[(size_t) (i & M)]; }
    double rnd() { seed = seed * 16807 % 2147483647; return (double) seed / 1073741823.5 - 1; }

    void control (const Params& P)
    {
        const double f = std::min (19500.0, 19500 * std::pow (std::max (v, .5) / 44, .6)) * (1 - .35 * P.wear);
        const double w = 2 * kPi * std::min (f, fs * .45) / fs, c = std::cos (w), a = std::sin (w) / std::sqrt (2.0), a0 = 1 + a;
        b0q = (1 - c) / 2 / a0; b1q = (1 - c) / a0; a1q = -2 * c / a0; a2q = (1 - a) / a0;
        // C19 (4,7 nF) em serie com Pot 9 (500k log) pra terra; fonte = R33 || Pot 10
        const double C = 4.7e-9, Rs = 83e3, R = 500e3 * (std::pow (50.0, P.tone) - 1) / 49, k = 2 * fs, q = 1 + k * C * (R + Rs);
        tb0 = (1 + k * C * R) / q; tb1 = (1 - k * C * R) / q; ta1 = (1 - k * C * (R + Rs)) / q;
    }

    double fs = 48000, v = 22, p = 0, wowA = 0, wowB = 0, loop = 0, drift = 0, level = 0, sm = 0, motor = 0;
    double b0q = 1, b1q = 0, a1q = 0, a2q = 0, tb0 = 1, tb1 = 0, ta1 = 0;
    int64_t N = 0, M = 0, n = 0, bin = -1, seed = 1;
    unsigned ctl = 0;
    std::vector<float> tape[2];
    std::vector<double> pos;
    Reader rd[6]; Channel ch[2]; Sat pre[2], rec2[2]; Hp dc[2], hpRec[2]; Smooth s;
};
}
