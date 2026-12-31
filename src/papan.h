// Kejora: papan, aturan, dan pembangkit langkah. Ditulis dari nol.
#pragma once
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <string>
#include <sstream>
#include <algorithm>
#include <cctype>

typedef uint64_t u64;
enum { PUTIH, HITAM };
enum { PION, KUDA, GAJAH, BENTENG, MENTERI, RAJA, KOSONG = 6 };
// bidak di papan: warna*6+jenis, 12 = kosong
enum { NIHIL = 12 };
typedef uint16_t Langkah; // dari | ke<<6 | jenis<<12
enum { BIASA = 0, EP = 1, ROKADE = 2, PROMO = 4 }; // PROMO+0..3 = K,G,B,M

inline int dari(Langkah m) { return m & 63; }
inline int ke(Langkah m) { return (m >> 6) & 63; }
inline int tanda(Langkah m) { return m >> 12; }
inline int promo(Langkah m) { return (m >> 12) >= PROMO ? (m >> 12) - PROMO + KUDA : 0; }
inline Langkah buat_langkah(int a, int b, int t = BIASA) { return Langkah(a | (b << 6) | (t << 12)); }
inline u64 bit(int s) { return 1ULL << s; }
inline int lsb(u64 b) { return __builtin_ctzll(b); }
inline int pop(u64 &b) { int s = lsb(b); b &= b - 1; return s; }
inline int hitung(u64 b) { return __builtin_popcountll(b); }

struct Acak {
    u64 s;
    u64 operator()() { s ^= s >> 12; s ^= s << 25; s ^= s >> 27; return s * 2685821657736338717ULL; }
};

namespace Tabel {
inline u64 pion[2][64], kuda[64], raja[64];
struct Magic { u64 masker, angka, *data; int geser; };
inline Magic mg[2][64];
inline u64 gudang[2][64 * 4096];
inline u64 zob[13][64], zob_sisi, zob_rok[16], zob_ep[8];
inline u64 antara[64][64], garis[64][64];

inline u64 geser_lambat(int s, u64 isi, bool miring) {
    static const int ar[2][4][2] = {{{1,0},{-1,0},{0,1},{0,-1}}, {{1,1},{1,-1},{-1,1},{-1,-1}}};
    u64 h = 0;
    for (auto &d : ar[miring]) {
        int f = (s & 7) + d[0], r = (s >> 3) + d[1];
        while (f >= 0 && f < 8 && r >= 0 && r < 8) {
            h |= bit(r * 8 + f);
            if (isi & bit(r * 8 + f)) break;
            f += d[0]; r += d[1];
        }
    }
    return h;
}
inline void siapkan() {
    Acak a{0x9E3779B97F4A7C15ULL};
    for (int s = 0; s < 64; s++) {
        int f = s & 7, r = s >> 3;
        auto pasang = [&](u64 &t, int df, int dr) {
            int x = f + df, y = r + dr;
            if (x >= 0 && x < 8 && y >= 0 && y < 8) t |= bit(y * 8 + x);
        };
        pasang(pion[0][s], -1, 1); pasang(pion[0][s], 1, 1);
        pasang(pion[1][s], -1, -1); pasang(pion[1][s], 1, -1);
        for (int x = -2; x <= 2; x++)
            for (int y = -2; y <= 2; y++) {
                if (std::abs(x * y) == 2) pasang(kuda[s], x, y);
                if (std::max(std::abs(x), std::abs(y)) == 1) pasang(raja[s], x, y);
            }
    }
    for (int m = 0; m < 2; m++) {
        u64 *p = gudang[m];
        for (int s = 0; s < 64; s++) {
            u64 tepi = ((0xFFULL | 0xFF00000000000000ULL) & ~(0xFFULL << (8 * (s >> 3)))) |
                       ((0x0101010101010101ULL | 0x8080808080808080ULL) & ~(0x0101010101010101ULL << (s & 7)));
            Magic &g = mg[m][s];
            g.masker = geser_lambat(s, 0, m) & ~tepi;
            g.geser = 64 - hitung(g.masker);
            g.data = p;
            static u64 isi[4096], sah[4096]; static int coba[4096];
            int n = 0; u64 b = 0;
            do { isi[n] = b; sah[n] = geser_lambat(s, b, m); n++; b = (b - g.masker) & g.masker; } while (b);
            p += n;
            memset(coba, 0, sizeof coba);
            for (int putaran = 1;; putaran++) {
                g.angka = a() & a() & a();
                int i = 0;
                for (; i < n; i++) {
                    u64 k = (isi[i] * g.angka) >> g.geser;
                    if (coba[k] != putaran) { coba[k] = putaran; g.data[k] = sah[i]; }
                    else if (g.data[k] != sah[i]) break;
                }
                if (i == n) break;
            }
        }
    }
    for (int p = 0; p < 12; p++) for (int s = 0; s < 64; s++) zob[p][s] = a();
    zob_sisi = a();
    for (int i = 1; i < 16; i++) zob_rok[i] = a();
    for (int i = 0; i < 8; i++) zob_ep[i] = a();
    for (int x = 0; x < 64; x++)
        for (int m = 0; m < 2; m++)
            for (int y = 0; y < 64; y++)
                if (x != y && (geser_lambat(x, 0, m) & bit(y))) {
                    antara[x][y] = geser_lambat(x, bit(y), m) & geser_lambat(y, bit(x), m);
                    garis[x][y] = (geser_lambat(x, 0, m) & geser_lambat(y, 0, m)) | bit(x) | bit(y);
                }
}
}

inline u64 serang_gajah(int s, u64 isi) { auto &g = Tabel::mg[1][s]; return g.data[((isi & g.masker) * g.angka) >> g.geser]; }
inline u64 serang_benteng(int s, u64 isi) { auto &g = Tabel::mg[0][s]; return g.data[((isi & g.masker) * g.angka) >> g.geser]; }
inline u64 serang(int jenis, int warna, int s, u64 isi) {
    switch (jenis) {
        case PION: return Tabel::pion[warna][s];
        case KUDA: return Tabel::kuda[s];
        case GAJAH: return serang_gajah(s, isi);
        case BENTENG: return serang_benteng(s, isi);
        case MENTERI: return serang_gajah(s, isi) | serang_benteng(s, isi);
        default: return Tabel::raja[s];
    }
}

struct Daftar { Langkah m[256]; int n = 0; void tambah(Langkah x) { m[n++] = x; } };

struct Papan {
    u64 bb[6], warna[2], kunci, kunci_pion;
    uint8_t petak[64];
    int sisi, rokade, ep, setengah, nomor;

    u64 isi() const { return warna[0] | warna[1]; }
    u64 bidak(int w, int j) const { return bb[j] & warna[w]; }
    int raja(int w) const { return lsb(bidak(w, RAJA)); }

    void taruh(int p, int s) {
        petak[s] = p; bb[p % 6] |= bit(s); warna[p / 6] |= bit(s);
        kunci ^= Tabel::zob[p][s];
        if (p % 6 == PION || p % 6 == RAJA) kunci_pion ^= Tabel::zob[p][s];
    }
    void angkat(int s) {
        int p = petak[s]; petak[s] = NIHIL; bb[p % 6] ^= bit(s); warna[p / 6] ^= bit(s);
        kunci ^= Tabel::zob[p][s];
        if (p % 6 == PION || p % 6 == RAJA) kunci_pion ^= Tabel::zob[p][s];
    }
    u64 penyerang(int s, u64 occ) const { // semua bidak (kedua warna) yang menyerang s
        return (Tabel::pion[HITAM][s] & bidak(PUTIH, PION)) | (Tabel::pion[PUTIH][s] & bidak(HITAM, PION)) |
               (Tabel::kuda[s] & bb[KUDA]) | (Tabel::raja[s] & bb[RAJA]) |
               (serang_gajah(s, occ) & (bb[GAJAH] | bb[MENTERI])) | (serang_benteng(s, occ) & (bb[BENTENG] | bb[MENTERI]));
    }
    bool diserang(int s, int oleh) const { return penyerang(s, isi()) & warna[oleh]; }
    bool skak() const { return diserang(raja(sisi), !sisi); }

    void atur(const std::string &fen) {
        memset(this, 0, sizeof *this);
        memset(petak, NIHIL, sizeof petak);
        std::istringstream in(fen);
        std::string a, b = "w", c = "-", d = "-";
        in >> a >> b >> c >> d;
        if (!(in >> setengah)) setengah = 0;
        if (!(in >> nomor)) nomor = 1;
        int s = 56;
        for (char ch : a) {
            if (ch == '/') s -= 16;
            else if (isdigit(ch)) s += ch - '0';
            else {
                const char *k = "PNBRQKpnbrqk", *p = strchr(k, ch);
                if (p && s >= 0 && s < 64) taruh(int(p - k), s++);
            }
        }
        sisi = b == "b";
        for (char ch : c) rokade |= ch == 'K' ? 1 : ch == 'Q' ? 2 : ch == 'k' ? 4 : ch == 'q' ? 8 : 0;
        ep = -1;
        if (d.size() == 2 && d[0] >= 'a' && d[0] <= 'h') ep = (d[1] - '1') * 8 + d[0] - 'a';
        if (ep >= 0 && !(Tabel::pion[!sisi][ep] & bidak(sisi, PION))) ep = -1;
        if (sisi) kunci ^= Tabel::zob_sisi;
        kunci ^= Tabel::zob_rok[rokade];
        if (ep >= 0) kunci ^= Tabel::zob_ep[ep & 7];
    }

    // pseudo-sah; hanya_taktis = tangkapan dan promosi menteri
    void bangkitkan(Daftar &d, bool hanya_taktis) const {
        int us = sisi, them = !us;
        u64 occ = isi(), sasaran = hanya_taktis ? warna[them] : ~warna[us];
        int maju = us ? -8 : 8;
        u64 pion = bidak(us, PION);
        while (pion) {
            int a = pop(pion), b = a + maju;
            bool akhir = (b >> 3) == (us ? 0 : 7);
            auto tambah = [&](int t) {
                if (akhir) {
                    d.tambah(buat_langkah(a, t, PROMO + 3));
                    if (!hanya_taktis) for (int p = 0; p < 3; p++) d.tambah(buat_langkah(a, t, PROMO + p));
                } else d.tambah(buat_langkah(a, t));
            };
            u64 x = Tabel::pion[us][a] & warna[them];
            while (x) tambah(pop(x));
            if (ep >= 0 && (Tabel::pion[us][a] & bit(ep))) d.tambah(buat_langkah(a, ep, EP));
            if (!(occ & bit(b)) && (!hanya_taktis || akhir)) {
                tambah(b);
                if ((a >> 3) == (us ? 6 : 1) && !(occ & bit(b + maju))) d.tambah(buat_langkah(a, b + maju));
            }
        }
        for (int j = KUDA; j <= RAJA; j++) {
            u64 x = bidak(us, j);
            while (x) {
                int a = pop(x);
                u64 t = serang(j, us, a, occ) & sasaran;
                while (t) d.tambah(buat_langkah(a, pop(t)));
            }
        }
        if (!hanya_taktis) {
            int r = us ? 56 : 0, hak = us ? rokade >> 2 : rokade;
            if ((hak & 3) && !diserang(r + 4, them)) {
                if ((hak & 1) && !(occ & (bit(r + 5) | bit(r + 6))) && !diserang(r + 5, them)) d.tambah(buat_langkah(r + 4, r + 6, ROKADE));
                if ((hak & 2) && !(occ & (bit(r + 1) | bit(r + 2) | bit(r + 3))) && !diserang(r + 3, them)) d.tambah(buat_langkah(r + 4, r + 2, ROKADE));
            }
        }
    }

    // false = langkah tidak sah (raja sendiri diskak); papan dianggap rusak, pakai salinan
    bool jalan(Langkah m) {
        static const int hilang[8][2] = {{0, 2}, {7, 1}, {4, 3}, {56, 8}, {63, 4}, {60, 12}, {0, 0}, {0, 0}};
        int a = dari(m), b = ke(m), t = tanda(m), p = petak[a], us = sisi;
        kunci ^= Tabel::zob_rok[rokade];
        if (ep >= 0) kunci ^= Tabel::zob_ep[ep & 7];
        ep = -1;
        setengah++;
        if (petak[b] != NIHIL) { angkat(b); setengah = 0; }
        angkat(a);
        taruh(t >= PROMO ? us * 6 + promo(m) : p, b);
        if (p % 6 == PION) {
            setengah = 0;
            if (t == EP) angkat(b + (us ? 8 : -8));
            else if ((a ^ b) == 16) {
                int e = (a + b) / 2;
                if (Tabel::pion[us][e] & bidak(!us, PION)) { ep = e; kunci ^= Tabel::zob_ep[e & 7]; }
            }
        }
        if (t == ROKADE) {
            int ra = b > a ? b + 1 : b - 2, rb = b > a ? b - 1 : b + 1;
            int rk = petak[ra]; angkat(ra); taruh(rk, rb);
        }
        for (int i = 0; i < 6; i++) if (a == hilang[i][0] || b == hilang[i][0]) rokade &= ~hilang[i][1];
        kunci ^= Tabel::zob_rok[rokade];
        sisi = !us;
        kunci ^= Tabel::zob_sisi;
        nomor += us;
        return !diserang(raja(us), sisi);
    }
    void jalan_kosong() {
        if (ep >= 0) kunci ^= Tabel::zob_ep[ep & 7];
        ep = -1; sisi = !sisi; kunci ^= Tabel::zob_sisi; setengah++;
    }
    bool materi_kurang() const {
        if (bb[PION] | bb[BENTENG] | bb[MENTERI]) return false;
        return hitung(bb[KUDA] | bb[GAJAH]) <= 1;
    }
};

inline std::string teks(Langkah m) {
    if (!m) return "0000";
    std::string s;
    s += char('a' + (dari(m) & 7)); s += char('1' + (dari(m) >> 3));
    s += char('a' + (ke(m) & 7)); s += char('1' + (ke(m) >> 3));
    if (promo(m)) s += "nbrq"[promo(m) - KUDA];
    return s;
}
inline Langkah dari_teks(const Papan &p, const std::string &t) {
    Daftar d; p.bangkitkan(d, false);
    for (int i = 0; i < d.n; i++)
        if (teks(d.m[i]) == t) { Papan q = p; if (q.jalan(d.m[i])) return d.m[i]; }
    return 0;
}
