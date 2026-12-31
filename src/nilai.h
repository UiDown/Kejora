// Penilaian: jaringan saraf kecil (768 -> 128) x2 -> 1, dilatih dari permainan mesin ini sendiri.
#pragma once
#include "papan.h"
#include <cstdio>

#ifndef HL_
#define HL_ 128
#endif
const int HL = HL_, EMBER = 8, QA = 255, QB = 64, SKALA = 400;
struct Jaringan {
    int16_t w[768][HL], b[HL], ow[EMBER][2 * HL];
    int32_t ob[EMBER];
};
inline Jaringan *net = nullptr;

// jaringan ditanam ke dalam berkas mesin (ELF, Windows, atau macOS)
#ifdef JARINGAN
#if defined(__APPLE__)
__asm__(".section __TEXT,__const\n.balign 64\n.globl _kejora_net\n_kejora_net:\n.incbin \"" JARINGAN "\"\n.text\n");
#elif defined(_WIN32)
__asm__(".section .rdata,\"dr\"\n.balign 64\n.globl kejora_net\nkejora_net:\n.incbin \"" JARINGAN "\"\n.text\n");
#else
__asm__(".section .rodata\n.balign 64\n.globl kejora_net\nkejora_net:\n.incbin \"" JARINGAN "\"\n.text\n");
#endif
extern "C" const unsigned char kejora_net[];
#endif

inline bool muat_jaringan(const char *berkas) {
    FILE *f = fopen(berkas, "rb");
    if (!f) return false;
    Jaringan *j = new Jaringan;
    bool ok = fread(j, sizeof(Jaringan), 1, f) == 1;
    fclose(f);
    if (ok) net = j; else delete j;
    return ok;
}

// p = warna (0/1) dan jenis bidak, s = petak, sisi = sudut pandang, cermin = raja di lajur e-h
inline int fitur(int sisi, bool cermin, int warna, int jenis, int s) {
    return (warna != sisi) * 384 + jenis * 64 + ((s ^ (sisi ? 56 : 0)) ^ (cermin ? 7 : 0));
}
struct alignas(64) Akum { int16_t v[2][HL]; };

inline void tambah(int16_t *a, const int16_t *w) { for (int i = 0; i < HL; i++) a[i] += w[i]; }
inline void kurang(int16_t *a, const int16_t *w) { for (int i = 0; i < HL; i++) a[i] -= w[i]; }

inline void segarkan(const Papan &p, Akum &a, int s) {
    bool c = (p.raja(s) & 7) >= 4;
    memcpy(a.v[s], net->b, sizeof net->b);
    for (int w = 0; w < 2; w++) for (int j = 0; j < 6; j++) {
        u64 x = p.bidak(w, j);
        while (x) tambah(a.v[s], net->w[fitur(s, c, w, j, pop(x))]);
    }
}
inline void perbarui(const Papan &lama, const Papan &baru, const Akum &a, Akum &h) {
    for (int s = 0; s < 2; s++) {
        bool c = (baru.raja(s) & 7) >= 4;
        if (c != ((lama.raja(s) & 7) >= 4)) { segarkan(baru, h, s); continue; }
        const int16_t *k[4], *t[4]; int nk = 0, nt = 0;
        for (int w = 0; w < 2; w++) for (int j = 0; j < 6; j++) {
            u64 x = lama.bidak(w, j), y = baru.bidak(w, j), hilang = x & ~y, datang = y & ~x;
            while (hilang) k[nk++] = net->w[fitur(s, c, w, j, pop(hilang))];
            while (datang) t[nt++] = net->w[fitur(s, c, w, j, pop(datang))];
        }
        const int16_t *x = a.v[s]; int16_t *y = h.v[s];
        if (nk == 1 && nt == 1) for (int i = 0; i < HL; i++) y[i] = x[i] + t[0][i] - k[0][i]; // langkah biasa, satu lintasan
        else if (nk == 2 && nt == 1) for (int i = 0; i < HL; i++) y[i] = x[i] + t[0][i] - k[0][i] - k[1][i]; // makan
        else {
            memcpy(y, x, sizeof h.v[s]);
            for (int n = 0; n < nk; n++) kurang(y, k[n]);
            for (int n = 0; n < nt; n++) tambah(y, t[n]);
        }
    }
}
inline int ember(const Papan &p) { return (hitung(p.isi()) - 2) / 4; }

inline int nilai_jaringan(const Papan &p, const Akum &a) {
    int e = ember(p);
    int32_t jumlah = 0;
    for (int k = 0; k < 2; k++) {
        const int16_t *x = a.v[p.sisi ^ k], *w = net->ow[e] + k * HL;
        for (int i = 0; i < HL; i++) {
            int16_t v = x[i] < 0 ? 0 : x[i] > QA ? QA : x[i];
            int16_t t = int16_t(v * w[i]); // muat: |w| <= 127
            jumlah += int32_t(t) * v;
        }
    }
    return int((int64_t(jumlah / QA) + net->ob[e]) * SKALA / (QA * QB));
}

// Penilaian buatan tangan, hanya untuk data latihan generasi pertama.
inline int nilai_dasar(const Papan &p) {
    static const int harga[6] = {100, 310, 330, 510, 960, 0};
    int n[2] = {0, 0}, akhir = 24 - std::min(24, hitung(p.bb[KUDA] | p.bb[GAJAH]) + 2 * hitung(p.bb[BENTENG]) + 4 * hitung(p.bb[MENTERI]));
    u64 occ = p.isi();
    for (int w = 0; w < 2; w++) {
        for (int j = 0; j < 6; j++) {
            u64 x = p.bidak(w, j);
            while (x) {
                int s = pop(x), f = s & 7, r = w ? 7 - (s >> 3) : s >> 3;
                int tengah = 6 - std::abs(2 * f - 7) / 2 - std::abs(2 * (s >> 3) - 7) / 2;
                n[w] += harga[j];
                if (j == PION) n[w] += (r - 1) * (3 + akhir / 3) + (r >= 3 && f >= 2 && f <= 5 ? 10 : 0);
                else if (j == RAJA) {
                    n[w] += (akhir * tengah * 8 - (24 - akhir) * (r * 14 + tengah * 4)) / 24;
                    n[w] += (24 - akhir) * hitung(Tabel::raja[s] & p.bidak(w, PION)) * 10 / 24;
                } else {
                    n[w] += tengah * (j == KUDA ? 7 : j == GAJAH ? 3 : 1);
                    u64 g = serang(j, w, s, occ) & ~p.warna[w];
                    n[w] += hitung(g) * (j == MENTERI ? 1 : j == BENTENG ? 2 : 4);
                }
            }
        }
        if (hitung(p.bidak(w, GAJAH)) > 1) n[w] += 35;
    }
    return n[p.sisi] - n[!p.sisi] + 10;
}
