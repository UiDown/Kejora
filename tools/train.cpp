// Trains the Kejora evaluation network from its own games (no external library).
// latih <keluaran.net> <epoch> <lambda> <data...>
#include "nilai.h"
#include <vector>
#include <thread>
#include <cmath>
#include <algorithm>
#include <chrono>

struct Rekam { u64 isi; uint8_t bidak[16]; int16_t skor; uint8_t sisi, hasil; uint8_t sisa[4]; };
struct Model { float w[768][HL], b[HL], ow[EMBER][2 * HL], ob[EMBER]; };
const int N = sizeof(Model) / sizeof(float);
const float BATAS = 127.0f / 64;

static inline float sig(float x) { return 1.0f / (1.0f + std::exp(-x)); }

static double olah(const Model &m, Model *g, const Rekam &r, float lambda) {
    int f[2][32], n = 0, pos[32], pj[32], pw[32];
    u64 x = r.isi;
    while (x) { int s = pop(x); int p = (r.bidak[n / 2] >> (4 * (n & 1))) & 15; pos[n] = s; pj[n] = p % 6; pw[n] = p / 6; n++; }
    bool c[2] = {false, false};
    for (int i = 0; i < n; i++) if (pj[i] == RAJA) c[pw[i]] = (pos[i] & 7) >= 4;
    for (int s = 0; s < 2; s++) for (int i = 0; i < n; i++) f[s][i] = fitur(s, c[s], pw[i], pj[i], pos[i]);
    alignas(64) float acc[2][HL];
    for (int k = 0; k < 2; k++) {
        const int s = r.sisi ^ k;
        memcpy(acc[k], m.b, sizeof m.b);
        for (int i = 0; i < n; i++) { const float *w = m.w[f[s][i]]; for (int h = 0; h < HL; h++) acc[k][h] += w[h]; }
    }
    int e = (n - 2) / 4;
    float out = m.ob[e];
    alignas(64) float a[2][HL];
    for (int k = 0; k < 2; k++) for (int h = 0; h < HL; h++) {
        float v = acc[k][h]; v = v < 0 ? 0 : v > 1 ? 1 : v; a[k][h] = v;
        out += v * v * m.ow[e][k * HL + h];
    }
    float skor = r.sisi ? -r.skor : r.skor, hasil = r.sisi ? 1 - r.hasil * 0.5f : r.hasil * 0.5f;
    float target = lambda * sig(skor / SKALA) + (1 - lambda) * hasil, p = sig(out), d = p - target;
    if (g) {
        float dout = 2 * d * p * (1 - p);
        g->ob[e] += dout;
        for (int k = 0; k < 2; k++) {
            alignas(64) float da[HL];
            for (int h = 0; h < HL; h++) {
                float v = a[k][h];
                g->ow[e][k * HL + h] += dout * v * v;
                da[h] = (v > 0 && v < 1) ? dout * m.ow[e][k * HL + h] * 2 * v : 0;
            }
            const int s = r.sisi ^ k;
            for (int h = 0; h < HL; h++) g->b[h] += da[h];
            for (int i = 0; i < n; i++) { float *w = g->w[f[s][i]]; for (int h = 0; h < HL; h++) w[h] += da[h]; }
        }
    }
    return double(d) * d;
}

int main(int argc, char **argv) {
    if (argc < 5) return 1;
    int epoch = atoi(argv[2]); float lambda = atof(argv[3]);
    std::vector<Rekam> data;
    for (int i = 4; i < argc; i++) {
        FILE *f = fopen(argv[i], "rb"); if (!f) continue;
        Rekam r; while (fread(&r, sizeof r, 1, f) == 1) data.push_back(r);
        fclose(f);
    }
    Acak acak{42};
    for (size_t i = data.size(); i > 1; i--) std::swap(data[i - 1], data[acak() % i]);
    size_t uji = std::min<size_t>(data.size() / 20, 100000), latih = data.size() - uji;
    printf("%zu posisi (%zu uji)\n", data.size(), uji); fflush(stdout);
    auto baru = [] { return new Model(); };
    Model *m = baru(), *am = baru(), *av = baru(), *g[2] = {baru(), baru()};
    float *pm = (float *)m;
    auto r01 = [&] { return float((acak() >> 40) / double(1 << 24)); };
    for (int i = 0; i < 768; i++) for (int h = 0; h < HL; h++) m->w[i][h] = (r01() - 0.5f) * 0.2f;
    for (int h = 0; h < HL; h++) m->b[h] = 0.3f;
    for (int e = 0; e < EMBER; e++) for (int h = 0; h < 2 * HL; h++) m->ow[e][h] = (r01() - 0.5f) * 0.1f;
    const size_t BS = 16384; long langkah = 0;
    float laju = 0.002f;
    for (int ep = 0; ep < epoch; ep++) {
        for (size_t i = latih; i > 1; i--) std::swap(data[i - 1], data[acak() % i]);
        double rugi = 0;
        for (size_t awal = 0; awal + BS <= latih; awal += BS) {
            double l[2] = {0, 0};
            auto kerja = [&](int t) {
                memset(g[t], 0, sizeof(Model));
                for (size_t i = awal + t; i < awal + BS; i += 2) l[t] += olah(*m, g[t], data[i], lambda);
            };
            std::thread th(kerja, 1); kerja(0); th.join();
            rugi += l[0] + l[1];
            langkah++;
            float k1 = 1 - std::pow(0.9f, float(langkah)), k2 = 1 - std::pow(0.999f, float(langkah));
            float *p0 = (float *)g[0], *p1 = (float *)g[1], *v1 = (float *)am, *v2 = (float *)av;
            for (int i = 0; i < N; i++) {
                float gr = (p0[i] + p1[i]) / BS;
                v1[i] = 0.9f * v1[i] + 0.1f * gr;
                v2[i] = 0.999f * v2[i] + 0.001f * gr * gr;
                pm[i] -= laju * (v1[i] / k1) / (std::sqrt(v2[i] / k2) + 1e-8f);
            }
            for (auto &baris : m->w) for (float &x : baris) x = std::max(-BATAS, std::min(BATAS, x));
            for (auto &baris : m->ow) for (float &x : baris) x = std::max(-BATAS, std::min(BATAS, x));
        }
        double lu = 0; for (size_t i = latih; i < data.size(); i++) lu += olah(*m, nullptr, data[i], lambda);
        printf("epoch %d rugi %.6f uji %.6f laju %.5f\n", ep + 1, rugi / (latih / BS * BS), lu / std::max<size_t>(1, uji), laju); fflush(stdout);
        if (ep >= epoch * 6 / 10) laju *= 0.75f;
        Jaringan *j = new Jaringan();
        for (int i = 0; i < 768; i++) for (int h = 0; h < HL; h++) j->w[i][h] = int16_t(std::lround(m->w[i][h] * QA));
        for (int h = 0; h < HL; h++) j->b[h] = int16_t(std::lround(m->b[h] * QA));
        for (int e = 0; e < EMBER; e++) {
            for (int h = 0; h < 2 * HL; h++) j->ow[e][h] = int16_t(std::lround(m->ow[e][h] * QB));
            j->ob[e] = int32_t(std::lround(m->ob[e] * QA * QB));
        }
        FILE *f = fopen(argv[1], "wb"); fwrite(j, sizeof *j, 1, f); fclose(f); delete j;
    }
}
