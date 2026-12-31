// Pencarian Kejora: alpha-beta (PVS) dengan pendalaman bertahap.
#pragma once
#include "nilai.h"
#include <atomic>
#include <chrono>
#include <cmath>
#include <memory>
#include <thread>
#include <vector>

const int MAKS_PLY = 128, TAK_HINGGA = 32001, MAT = 32000, BATAS_MAT = 31000;
inline double sekarang() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

// ---------- tabel transposisi (tanpa kunci, aman antar thread lewat XOR) ----------
enum { BATAS_ATAS = 1, BATAS_BAWAH = 2, PASTI = 3 };
struct Isian { Langkah langkah; int16_t skor, statis; uint8_t dalam, ket; };
struct Slot { std::atomic<u64> k{0}, d{0}; };
struct alignas(64) Gugus { Slot s[4]; }; // 4 isian per baris cache
struct TT {
    std::unique_ptr<Gugus[]> t; size_t n = 0; uint8_t umur = 0;
    void ukuran(size_t mb) { n = std::max<size_t>(1, mb) * 1024 * 1024 / sizeof(Gugus); t.reset(); t.reset(new Gugus[n]); }
    size_t mb() const { return n * sizeof(Gugus) / 1024 / 1024; }
    static u64 kali_atas(u64 a, u64 b) { // 64 bit teratas dari a*b
#ifdef __SIZEOF_INT128__
        return u64((unsigned __int128)a * b >> 64);
#else // ARM 32-bit tidak punya __int128
        u64 a0 = uint32_t(a), a1 = a >> 32, b0 = uint32_t(b), b1 = b >> 32;
        u64 tengah = a1 * b0 + (a0 * b0 >> 32), tengah2 = a0 * b1 + uint32_t(tengah);
        return a1 * b1 + (tengah >> 32) + (tengah2 >> 32);
#endif
    }
    Gugus &gugus(u64 kunci) { return t[size_t(kali_atas(kunci, n))]; }
    static Isian urai(u64 d) { return {Langkah(d), int16_t(d >> 16), int16_t(d >> 32), uint8_t(d >> 48), uint8_t(d >> 56)}; }
    bool baca(u64 kunci, Isian &h) {
        for (Slot &s : gugus(kunci).s) {
            u64 d = s.d.load(std::memory_order_relaxed);
            if (d && (s.k.load(std::memory_order_relaxed) ^ d) == kunci) { h = urai(d); return true; }
        }
        return false;
    }
    void tulis(u64 kunci, Langkah m, int skor, int statis, int dalam, int jenis) {
        Slot *pilih = nullptr; int terburuk = 1 << 30; bool sama = false;
        for (Slot &s : gugus(kunci).s) { // posisi sama, kalau tidak ada: yang paling dangkal dan lama
            u64 d = s.d.load(std::memory_order_relaxed);
            if (d && (s.k.load(std::memory_order_relaxed) ^ d) == kunci) { pilih = &s; sama = true; break; }
            Isian x = urai(d);
            int harga = d ? x.dalam - 8 * ((umur - (x.ket >> 2)) & 63) : -1000;
            if (harga < terburuk) { terburuk = harga; pilih = &s; }
        }
        if (sama) {
            Isian lama = urai(pilih->d.load(std::memory_order_relaxed));
            if (!m) m = lama.langkah;
            if (jenis != PASTI && dalam + 4 < lama.dalam && (lama.ket >> 2) == (umur & 63)) return;
        }
        u64 d = u64(m) | (u64(uint16_t(skor)) << 16) | (u64(uint16_t(statis)) << 32) | (u64(uint8_t(dalam)) << 48) | (u64(uint8_t(jenis | (umur << 2))) << 56);
        pilih->d.store(d, std::memory_order_relaxed);
        pilih->k.store(kunci ^ d, std::memory_order_relaxed);
    }
};
inline TT tt;

struct Batas { double lunak = 1e18, keras = 1e18; u64 simpul = 0, simpul_lunak = 0; int dalam = MAKS_PLY - 8; };
inline std::atomic<bool> berhenti{false}, menebak{false};

inline const int HARGA[7] = {100, 320, 330, 530, 1000, 0, 0};

inline int lmr[64][64];
inline void siapkan_lmr() {
    for (int d = 1; d < 64; d++) for (int m = 1; m < 64; m++) lmr[d][m] = int((0.95 + std::log(d) * std::log(m) / 1.90) * 1024);
}

// untung pertukaran beruntun di petak tujuan >= ambang?
inline bool see(const Papan &p, Langkah m, int ambang) {
    if (tanda(m) == ROKADE || tanda(m) == EP || tanda(m) >= PROMO) return 0 >= ambang;
    int a = dari(m), b = ke(m);
    int sisa = HARGA[p.petak[b] == NIHIL ? KOSONG : p.petak[b] % 6] - ambang;
    if (sisa < 0) return false;
    sisa = HARGA[p.petak[a] % 6] - sisa;
    if (sisa <= 0) return true;
    u64 occ = p.isi() ^ bit(a) ^ bit(b);
    u64 semua = p.penyerang(b, occ);
    int sisi = p.sisi, hasil = 1;
    while (true) {
        sisi ^= 1;
        semua &= occ;
        u64 milik = semua & p.warna[sisi];
        if (!milik) break;
        int j = 0;
        while (j < RAJA && !(milik & p.bb[j])) j++;
        hasil ^= 1;
        if (j == RAJA) return (semua & p.warna[sisi ^ 1]) ? hasil ^ 1 : hasil;
        sisa = HARGA[j] - sisa;
        if (sisa < hasil) break;
        occ ^= bit(lsb(milik & p.bb[j]));
        if (j == PION || j == GAJAH || j == MENTERI) semua |= serang_gajah(b, occ) & (p.bb[GAJAH] | p.bb[MENTERI]);
        if (j == BENTENG || j == MENTERI) semua |= serang_benteng(b, occ) & (p.bb[BENTENG] | p.bb[MENTERI]);
    }
    return hasil;
}

typedef int16_t Lanjutan[12][64];
struct Tumpuk {
    Langkah langkah = 0, pembunuh = 0, dilarang = 0;
    int statis = 0, bidak = NIHIL;
    Lanjutan *lanjutan = nullptr;
    int pv_n = 0; Langkah pv[MAKS_PLY];
};

struct Pekerja {
    int id = 0;
    std::atomic<u64> simpul{0};
    Batas batas;
    std::vector<u64> riwayat; // kunci posisi sebelum akar
    u64 jalur[MAKS_PLY + 8];
    Akum akum[MAKS_PLY + 8];
    const Papan *pos[MAKS_PLY + 8]; // posisi tiap ply, untuk akumulator malas
    bool bersih[MAKS_PLY + 8];
    Langkah kecuali[256]; int n_kecuali = 0; // MultiPV: langkah akar yang sudah dipakai
    std::vector<Langkah> izin;               // "searchmoves"
    int multipv = 1;
    int kabur = 0; u64 benih = 0;            // pelemahan (UCI_LimitStrength): gangguan acak pada penilaian
    void segar_akum(int ply) {
        int k = ply;
        while (!bersih[k]) k--;
        for (k++; k <= ply; k++) { perbarui(*pos[k - 1], *pos[k], akum[k - 1], akum[k]); bersih[k] = true; }
    }
    void anak(const Papan &q, int ply) { pos[ply] = &q; bersih[ply] = false; }
    Tumpuk tumpuk[MAKS_PLY + 16];
    int16_t sejarah[2][4096] = {}, tangkapan[12][64][6] = {};
    int16_t lanjutan[13][64][12][64] = {};
    Langkah balasan[12][64] = {};
    int16_t koreksi[2][16384] = {}, koreksi_np[2][2][16384] = {}; // galat penilaian: struktur bidak, perwira tiap warna
    int sel = 0, akar_dalam = 0;
    bool stop = false;

    void lupakan() {
        memset(sejarah, 0, sizeof sejarah); memset(tangkapan, 0, sizeof tangkapan);
        memset(lanjutan, 0, sizeof lanjutan); memset(balasan, 0, sizeof balasan); memset(koreksi, 0, sizeof koreksi); memset(koreksi_np, 0, sizeof koreksi_np);
    }
    static void ubah(int16_t &h, int bonus) { h += bonus - h * std::abs(bonus) / 16384; }

    bool cek_waktu() {
        u64 n = simpul.load(std::memory_order_relaxed);
        if (berhenti.load(std::memory_order_relaxed)) return stop = true;
        if (id == 0 && akar_dalam > 1) {
            if (batas.simpul && n >= batas.simpul) return stop = true;
            if ((n & 1023) == 0 && !menebak.load(std::memory_order_relaxed) && sekarang() >= batas.keras) return stop = true;
        }
        return false;
    }
    bool ulangan(const Papan &p, int ply) const {
        int n = int(riwayat.size()), jumlah = 0;
        for (int i = 4; i <= p.setengah; i += 2) {
            int k = ply - i;
            if (k >= 0) { if (jalur[k] == p.kunci) return true; }
            else if (n + k >= 0) { if (riwayat[n + k] == p.kunci && ++jumlah >= 2) return true; }
            else break;
        }
        return false;
    }
    static int ke_np(const Papan &p, int w) {
        u64 h = 0;
        for (int j = KUDA; j <= RAJA; j++) h = (h ^ (p.bb[j] & p.warna[w])) * 0x9E3779B97F4A7C15ULL;
        return int(h >> 50);
    }
    int koreksi_ke(const Papan &p) const {
        return koreksi[p.sisi][p.kunci_pion & 16383] + (koreksi_np[p.sisi][0][ke_np(p, 0)] + koreksi_np[p.sisi][1][ke_np(p, 1)]) / 2;
    }
    int nilai_mentah(const Papan &p, int ply) {
        if (net) segar_akum(ply);
        int v = net ? nilai_jaringan(p, akum[ply]) : nilai_dasar(p);
        if (net) {
            int m = 3 * hitung(p.bb[KUDA] | p.bb[GAJAH]) + 5 * hitung(p.bb[BENTENG]) + 10 * hitung(p.bb[MENTERI]);
            v = v * (169 + m) / 222;
        }
        if (kabur) {
            u64 h = (p.kunci ^ benih) * 0x9E3779B97F4A7C15ULL;
            v += int((h >> 33) % u64(2 * kabur + 1)) - kabur;
        }
        return v;
    }
    int sesuaikan(const Papan &p, int v) const {
        v = v * (200 - std::min(p.setengah, 100)) / 200 + koreksi_ke(p) / 64;
        return std::max(-BATAS_MAT + 1, std::min(BATAS_MAT - 1, v));
    }
    bool lakukan(const Papan &p, Papan &q, Langkah m, int ply) {
        q = p;
        if (!q.jalan(m)) return false;
        Tumpuk &t = tumpuk[ply + 4];
        t.langkah = m; t.bidak = p.petak[dari(m)]; t.lanjutan = &lanjutan[t.bidak][ke(m)];
        anak(q, ply + 1);
        simpul.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    static bool taktis(const Papan &p, Langkah m) { return p.petak[ke(m)] != NIHIL || tanda(m) == EP || tanda(m) >= PROMO; }

    void skor_langkah(const Papan &p, const Daftar &d, int *s, Langkah tl, int ply) {
        Tumpuk *t = &tumpuk[ply + 4];
        Langkah bls = t[-1].langkah ? balasan[t[-1].bidak][ke(t[-1].langkah)] : 0;
        for (int i = 0; i < d.n; i++) {
            Langkah m = d.m[i];
            int bd = p.petak[dari(m)], b = ke(m);
            if (m == tl) s[i] = 1 << 30;
            else if (taktis(p, m)) {
                int korban = tanda(m) == EP ? PION : p.petak[b] == NIHIL ? KOSONG : p.petak[b] % 6;
                int h = HARGA[korban] * 16 + (korban < 6 ? tangkapan[bd][b][korban] / 16 : 0);
                if (promo(m) == MENTERI) h += 12000;
                else if (promo(m)) h -= 40000;
                s[i] = see(p, m, -h / 64) ? (1 << 28) + h : -(1 << 28) + h;
            } else if (m == t->pembunuh) s[i] = 1 << 27;
            else if (m == bls) s[i] = 1 << 26;
            else {
                s[i] = sejarah[p.sisi][m & 4095];
                for (int k : {1, 2, 4}) if (t[-k].lanjutan) s[i] += (*t[-k].lanjutan)[bd][b];
            }
        }
    }
    static Langkah ambil(Daftar &d, int *s, int i) {
        int t = i;
        for (int j = i + 1; j < d.n; j++) if (s[j] > s[t]) t = j;
        std::swap(s[i], s[t]); std::swap(d.m[i], d.m[t]);
        return d.m[i];
    }

    int tenang(const Papan &p, int alfa, int beta, int ply) {
        if (cek_waktu()) return 0;
        sel = std::max(sel, ply);
        if (p.materi_kurang() || p.setengah >= 100) return 0;
        bool skak = p.skak();
        if (ply >= MAKS_PLY - 2) return skak ? 0 : sesuaikan(p, nilai_mentah(p, ply));
        Isian e; bool ada = tt.baca(p.kunci, e);
        bool pv = beta - alfa > 1;
        if (ada && !pv) {
            int s = dari_tt(e.skor, ply), j = e.ket & 3;
            if (j == PASTI || (j == BATAS_BAWAH && s >= beta) || (j == BATAS_ATAS && s <= alfa)) return s;
        }
        int statis = -TAK_HINGGA, terbaik = -TAK_HINGGA, mentah = 0;
        if (!skak) {
            mentah = ada ? e.statis : nilai_mentah(p, ply);
            terbaik = statis = sesuaikan(p, mentah);
            if (terbaik >= beta) return terbaik;
            alfa = std::max(alfa, terbaik);
        }
        Daftar d; int s[256];
        p.bangkitkan(d, !skak);
        skor_langkah(p, d, s, ada ? e.langkah : 0, ply);
        Langkah pilih = 0; int sah = 0;
        for (int i = 0; i < d.n; i++) {
            Langkah m = ambil(d, s, i);
            if (terbaik > -BATAS_MAT) {
                if (!skak && !see(p, m, 0)) continue;
                if (!skak && statis + 164 <= alfa && !see(p, m, 1)) { terbaik = std::max(terbaik, statis + 164); continue; }
                if (skak && sah >= 3 && !taktis(p, m)) continue;
            }
            Papan q;
            if (!lakukan(p, q, m, ply)) continue;
            sah++;
            jalur[ply + 1] = q.kunci;
            int v = -tenang(q, -beta, -alfa, ply + 1);
            if (stop) return 0;
            if (v > terbaik) {
                terbaik = v;
                if (v > alfa) { pilih = m; alfa = v; if (v >= beta) break; }
            }
        }
        if (skak && !sah) return -MAT + ply;
        tt.tulis(p.kunci, pilih, ke_tt(terbaik, ply), mentah, 0, terbaik >= beta ? BATAS_BAWAH : BATAS_ATAS);
        return terbaik;
    }
    static int ke_tt(int s, int ply) { return s > BATAS_MAT ? s + ply : s < -BATAS_MAT ? s - ply : s; }
    static int dari_tt(int s, int ply) { return s > BATAS_MAT ? s - ply : s < -BATAS_MAT ? s + ply : s; }

    int cari(const Papan &p, int dalam, int alfa, int beta, int ply, bool potong) {
        Tumpuk *t = &tumpuk[ply + 4];
        t->pv_n = 0;
        bool akar = ply == 0, pv = beta - alfa > 1;
        if (dalam <= 0) return tenang(p, alfa, beta, ply);
        if (cek_waktu()) return 0;
        sel = std::max(sel, ply);
        bool skak = p.skak();
        if (!akar) {
            if (p.materi_kurang() || ulangan(p, ply)) return 0;
            if (p.setengah >= 100 && !skak) return 0;
            if (ply >= MAKS_PLY - 2) return skak ? 0 : sesuaikan(p, nilai_mentah(p, ply));
            alfa = std::max(alfa, -MAT + ply);
            beta = std::min(beta, MAT - ply - 1);
            if (alfa >= beta) return alfa;
        }
        Langkah larang = t->dilarang;
        Isian e{}; bool ada = !larang && tt.baca(p.kunci, e);
        int tskor = ada ? dari_tt(e.skor, ply) : 0, tjenis = e.ket & 3;
        Langkah tl = ada ? e.langkah : 0;
        if (!pv && ada && e.dalam >= dalam && p.setengah < 90 &&
            (tjenis == PASTI || (tjenis == BATAS_BAWAH && tskor >= beta) || (tjenis == BATAS_ATAS && tskor <= alfa)))
            return tskor;

        int mentah = 0, statis = -TAK_HINGGA, taksir = -TAK_HINGGA;
        if (!skak) {
            if (larang) statis = taksir = t->statis;
            else {
                mentah = ada ? e.statis : nilai_mentah(p, ply);
                statis = taksir = sesuaikan(p, mentah);
                if (ada && (tjenis == PASTI || (tjenis == BATAS_BAWAH && tskor > statis) || (tjenis == BATAS_ATAS && tskor < statis))) taksir = tskor;
            }
        }
        t->statis = statis;
        bool naik = !skak && statis > (t[-2].statis > -TAK_HINGGA ? t[-2].statis : t[-4].statis);
        (t + 1)->pembunuh = 0;

        if (!pv && !skak && !larang && std::abs(beta) < BATAS_MAT) {
            if (dalam <= 8 && taksir - 82 * (dalam - naik) >= beta) return (taksir + beta) / 2;
            if (dalam <= 3 && taksir + 248 * dalam < alfa) {
                int v = tenang(p, alfa, alfa + 1, ply);
                if (v <= alfa) return v;
            }
            u64 perwira = p.warna[p.sisi] & ~p.bb[PION] & ~p.bb[RAJA];
            if (dalam >= 3 && taksir >= beta && statis >= beta - 26 * dalam + 114 && t[-1].langkah && perwira) {
                int r = 4 + dalam / 3 + std::min((taksir - beta) / 186, 3);
                Papan q = p; q.jalan_kosong();
                t->langkah = 0; t->bidak = NIHIL; t->lanjutan = &lanjutan[NIHIL][0];
                anak(q, ply + 1);
                jalur[ply + 1] = q.kunci;
                int v = -cari(q, dalam - r, -beta, -beta + 1, ply + 1, !potong);
                if (stop) return 0;
                if (v >= beta) return v > BATAS_MAT ? beta : v;
            }
            // probcut: tangkapan bagus yang sudah jauh di atas beta
            int pb = beta + 195;
            if (dalam >= 5 && !(ada && e.dalam >= dalam - 3 && tskor < pb)) {
                Daftar d; int s[256];
                p.bangkitkan(d, true);
                skor_langkah(p, d, s, tl, ply);
                for (int i = 0; i < d.n; i++) {
                    Langkah m = ambil(d, s, i);
                    if (!see(p, m, pb - statis)) continue;
                    Papan q;
                    if (!lakukan(p, q, m, ply)) continue;
                    jalur[ply + 1] = q.kunci;
                    int v = -tenang(q, -pb, -pb + 1, ply + 1);
                    if (v >= pb) v = -cari(q, dalam - 4, -pb, -pb + 1, ply + 1, !potong);
                    if (stop) return 0;
                    if (v >= pb) { tt.tulis(p.kunci, m, ke_tt(v, ply), mentah, dalam - 3, BATAS_BAWAH); return v; }
                }
            }
        }
        if ((pv || potong) && dalam >= 4 && !tl && !larang) dalam--;

        Daftar d; int s[256];
        p.bangkitkan(d, false);
        skor_langkah(p, d, s, tl, ply);
        Langkah pilih = 0, sunyi[64], tangkap[32];
        int terbaik = -TAK_HINGGA, sah = 0, ns = 0, nt = 0;
        bool lewati = false, tl_taktis = tl && taktis(p, tl);
        for (int i = 0; i < d.n; i++) {
            Langkah m = ambil(d, s, i);
            if (m == larang) continue;
            if (akar) {
                if (std::find(kecuali, kecuali + n_kecuali, m) != kecuali + n_kecuali) continue;
                if (!izin.empty() && std::find(izin.begin(), izin.end(), m) == izin.end()) continue;
            }
            bool kt = taktis(p, m);
            int bd = p.petak[dari(m)], b = ke(m);
            int sj = kt ? 0 : s[i] >= (1 << 26) ? sejarah[p.sisi][m & 4095] : s[i];
            if (!akar && terbaik > -BATAS_MAT) {
                if (lewati && !kt) continue;
                if (!kt && !skak) {
                    if (sah >= (3 + dalam * dalam) / (naik ? 1 : 2)) { lewati = true; continue; }
                    int dl = std::max(1, dalam - lmr[std::min(dalam, 63)][std::min(sah, 63)] / 1024);
                    if (dl <= 8 && statis + 110 + 86 * dl <= alfa) { lewati = true; continue; }
                    if (dl <= 5 && sj < -3402 * dl) continue;
                    if (dl <= 9 && !see(p, m, -17 * dl * dl)) continue;
                } else if (dalam <= 8 && !see(p, m, -96 * dalam)) continue;
            }
            // perpanjangan tunggal: langkah tabel jauh lebih baik dari yang lain
            int tambahan = 0;
            if (!akar && m == tl && !larang && dalam >= 7 && e.dalam >= dalam - 3 && (tjenis & BATAS_BAWAH) &&
                std::abs(tskor) < BATAS_MAT && ply < 2 * akar_dalam) {
                int sb = tskor - 2 * dalam;
                t->dilarang = m;
                int v = cari(p, (dalam - 1) / 2, sb - 1, sb, ply, potong);
                t->dilarang = 0;
                t->pv_n = 0;
                if (stop) return 0;
                if (v < sb) tambahan = 1 + (!pv && v < sb - 25);
                else if (sb >= beta) return sb;
                else if (tskor >= beta) tambahan = -2;
                else if (potong) tambahan = -1;
            }
            Papan q;
            u64 sebelum = simpul.load(std::memory_order_relaxed);
            (void)sebelum;
            if (!lakukan(p, q, m, ply)) continue;
            sah++;
            jalur[ply + 1] = q.kunci;
            bool beri_skak = q.skak();
            if (beri_skak && !tambahan && ply < 2 * akar_dalam) tambahan = 1;
            int nd = dalam - 1 + tambahan, v = 0;
            if (dalam >= 2 && sah > 1 + akar) {
                int r = lmr[std::min(dalam, 63)][std::min(sah, 63)];
                if (kt) r /= 2;
                r += (!pv) * 1149 + potong * 885 - 861;
                r += (!naik) * 890 + (tl_taktis && !kt) * 1029;
                r -= beri_skak * 1171 + (m == t->pembunuh) * 1012;
                if (!kt) r -= sj * 1024 / 9338;
                int rd = std::max(1, std::min(nd - r / 1024, nd));
                v = -cari(q, rd, -alfa - 1, -alfa, ply + 1, true);
                if (v > alfa && rd < nd) v = -cari(q, nd, -alfa - 1, -alfa, ply + 1, !potong);
            } else if (!pv || sah > 1)
                v = -cari(q, nd, -alfa - 1, -alfa, ply + 1, !potong);
            if (pv && (sah == 1 || v > alfa))
                v = -cari(q, nd, -beta, -alfa, ply + 1, false);
            if (stop) return 0;
            if (v > terbaik) {
                terbaik = v;
                if (v > alfa) {
                    pilih = m;
                    if (pv) {
                        t->pv[0] = m;
                        int n = std::min((t + 1)->pv_n, MAKS_PLY - 2);
                        memcpy(t->pv + 1, (t + 1)->pv, n * sizeof(Langkah));
                        t->pv_n = n + 1;
                    }
                    if (v >= beta) {
                        int bonus = std::min(182 * dalam - 87, 1591);
                        if (!kt) {
                            t->pembunuh = m;
                            if (t[-1].langkah) balasan[t[-1].bidak][ke(t[-1].langkah)] = m;
                            auto beri = [&](Langkah x, int nb) {
                                ubah(sejarah[p.sisi][x & 4095], nb);
                                int xb = p.petak[dari(x)];
                                for (int k : {1, 2, 4}) if (t[-k].lanjutan && t[-k].bidak != NIHIL) ubah((*t[-k].lanjutan)[xb][ke(x)], nb);
                            };
                            beri(m, bonus);
                            for (int k = 0; k < ns; k++) beri(sunyi[k], -bonus);
                        } else if (p.petak[b] != NIHIL)
                            ubah(tangkapan[bd][b][p.petak[b] % 6], bonus);
                        for (int k = 0; k < nt; k++) {
                            int x = tangkap[k], y = ke(x);
                            if (p.petak[y] != NIHIL) ubah(tangkapan[p.petak[dari(x)]][y][p.petak[y] % 6], -bonus);
                        }
                        break;
                    }
                    alfa = v;
                }
            }
            if (m != pilih) { if (!kt && ns < 64) sunyi[ns++] = m; else if (kt && nt < 32) tangkap[nt++] = m; }
        }
        if (!sah) return larang ? alfa : skak ? -MAT + ply : 0;
        int jenis = terbaik >= beta ? BATAS_BAWAH : (pv && pilih) ? PASTI : BATAS_ATAS;
        if (!larang && !(akar && n_kecuali)) {
            if (!skak && !(pilih && taktis(p, pilih)) && !(jenis == BATAS_BAWAH && terbaik <= statis) && !(jenis == BATAS_ATAS && terbaik >= statis)) {
                int w = std::min(dalam + 1, 16);
                int target = std::max(-8192, std::min(8192, (terbaik - statis) * 64));
                for (int16_t *k : {&koreksi[p.sisi][p.kunci_pion & 16383], &koreksi_np[p.sisi][0][ke_np(p, 0)], &koreksi_np[p.sisi][1][ke_np(p, 1)]})
                    *k = std::max(-8192, std::min(8192, (*k * (256 - w) + target * w) / 256));
            }
            tt.tulis(p.kunci, pilih, ke_tt(terbaik, ply), mentah, dalam, jenis);
        }
        return terbaik;
    }

    // pendalaman bertahap; hasil: skor, pv, kedalaman
    int skor = 0, dalam_selesai = 0, garis_ke = 1;
    std::vector<Langkah> pv;
    struct Garis { int skor = 0; std::vector<Langkah> pv; };
    template <class Lapor> void pikirkan(const Papan &akar, Lapor lapor) {
        stop = false; simpul = 0; skor = 0; dalam_selesai = 0; pv.clear(); sel = 0; n_kecuali = 0;
        for (auto &x : tumpuk) { x = Tumpuk(); x.statis = -TAK_HINGGA; x.lanjutan = &lanjutan[NIHIL][0]; }
        jalur[0] = akar.kunci;
        pos[0] = &akar; bersih[0] = true;
        if (net) { segarkan(akar, akum[0], 0); segarkan(akar, akum[0], 1); }
        int sah = 0;
        { Daftar d; akar.bangkitkan(d, false);
          for (int i = 0; i < d.n; i++) { Papan q = akar; if (q.jalan(d.m[i]) && (izin.empty() || std::find(izin.begin(), izin.end(), d.m[i]) != izin.end())) sah++; } }
        int banyak = id ? 1 : std::max(1, std::min(multipv, sah));
        std::vector<Garis> g(banyak);
        double mulai = sekarang();
        Langkah sebelumnya = 0; int stabil = 0;
        for (int d = 1; d <= batas.dalam; d++) {
            akar_dalam = d;
            int lalu = g[0].skor;
            n_kecuali = 0;
            for (int k = 0; k < banyak && !stop; k++) {
                int lebar = 18, a = -TAK_HINGGA, b = TAK_HINGGA, v, turun = 0;
                if (d >= 5) { a = std::max(g[k].skor - lebar, -TAK_HINGGA); b = std::min(g[k].skor + lebar, TAK_HINGGA); }
                while (true) {
                    v = cari(akar, std::max(1, d - turun), a, b, 0, false);
                    if (stop) break;
                    if (v <= a) { b = (a + b) / 2; a = std::max(v - lebar, -TAK_HINGGA); turun = 0; }
                    else if (v >= b) { b = std::min(v + lebar, TAK_HINGGA); if (turun < 3) turun++; }
                    else break;
                    lebar += lebar / 2;
                }
                if (stop) break;
                g[k].skor = v;
                g[k].pv.assign(tumpuk[4].pv, tumpuk[4].pv + tumpuk[4].pv_n);
                if (!g[k].pv.empty()) kecuali[n_kecuali++] = g[k].pv[0];
            }
            n_kecuali = 0;
            if (stop) break;
            std::stable_sort(g.begin(), g.end(), [](const Garis &x, const Garis &y) { return x.skor > y.skor; });
            dalam_selesai = d;
            if (id) { skor = g[0].skor; pv = g[0].pv; continue; }
            for (int k = banyak - 1; k >= 0; k--) { // garis terbaik dilaporkan terakhir
                garis_ke = k + 1; skor = g[k].skor; pv = g[k].pv;
                lapor(*this, d, sekarang() - mulai);
            }
            stabil = !pv.empty() && pv[0] == sebelumnya ? stabil + 1 : 0;
            sebelumnya = pv.empty() ? 0 : pv[0];
            if (batas.simpul_lunak && simpul >= batas.simpul_lunak) break;
            if (!menebak && batas.lunak < 1e18) {
                double faktor = 1.35 - 0.1 * std::min(stabil, 7);
                faktor *= 1.0 + std::max(0, std::min(60, lalu - g[0].skor)) / 80.0;
                if (sekarang() >= mulai + (batas.lunak - mulai) * faktor) break;
            }
        }
        // dihentikan sebelum kedalaman 1 selesai
        if (pv.empty() && tumpuk[4].pv_n) pv.assign(tumpuk[4].pv, tumpuk[4].pv + 1);
    }
};
