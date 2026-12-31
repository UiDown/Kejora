// Membuat data latihan: mesin melawan dirinya sendiri.
#pragma once
#include <fstream>
struct Rekam { u64 isi; uint8_t bidak[16]; int16_t skor; uint8_t sisi, hasil; uint8_t sisa[4]; };
static_assert(sizeof(Rekam) == 32, "");

static Rekam kemas(const Papan &p, int skor) {
    Rekam r{};
    r.isi = p.isi();
    u64 x = r.isi; int i = 0;
    while (x) { int s = pop(x); r.bidak[i / 2] |= p.petak[s] << (4 * (i & 1)); i++; }
    r.skor = int16_t(std::max(-3000, std::min(3000, p.sisi ? -skor : skor))); // sudut pandang putih
    r.sisi = uint8_t(p.sisi);
    return r;
}

// data <berkas> <simpul> <benih> <menit> [berkas EPD posisi awal]
static int buat_data(int argc, char **argv) {
    if (argc < 6) return 1;
    FILE *f = fopen(argv[2], "ab");
    u64 simpul = strtoull(argv[3], nullptr, 10);
    Acak a{strtoull(argv[4], nullptr, 10) * 0x9E3779B97F4A7C15ULL + 12345};
    double akhir_waktu = sekarang() + atof(argv[5]) * 60000;
    tt.ukuran(16);
    atur_thread(1);
    Pekerja &w = *regu[0];
    std::vector<std::string> awalan; // posisi awal dari berkas, lalu 2-5 langkah acak
    if (argc > 6) {
        std::ifstream epd(argv[6]);
        for (std::string baris; std::getline(epd, baris);) if (!baris.empty()) awalan.push_back(baris);
        if (awalan.empty()) return 1;
    }
    u64 total = 0, permainan = 0;
    while (sekarang() < akhir_waktu) {
        Papan p; p.atur(awalan.empty() ? std::string(AWAL) : awalan[a() % awalan.size()]);
        std::vector<u64> riw;
        int acak = awalan.empty() ? 8 + int(a() % 2) : 2 + int(a() % 4);
        bool gagal = false;
        for (int i = 0; i < acak && !gagal; i++) {
            Daftar d, sah; p.bangkitkan(d, false);
            for (int j = 0; j < d.n; j++) { Papan q = p; if (q.jalan(d.m[j])) sah.tambah(d.m[j]); }
            if (!sah.n) { gagal = true; break; }
            riw.push_back(p.kunci);
            p.jalan(sah.m[a() % sah.n]);
        }
        if (gagal) continue;
        w.lupakan();
        std::vector<Rekam> rek;
        int hasil = -1, menang = 0, seri = 0;
        for (int ply = 0; ply < 400; ply++) {
            Daftar d; p.bangkitkan(d, false);
            int sah = 0;
            for (int j = 0; j < d.n && !sah; j++) { Papan q = p; if (q.jalan(d.m[j])) sah = 1; }
            if (!sah) { hasil = p.skak() ? (p.sisi ? 2 : 0) : 1; break; }
            int ulang = 0;
            for (u64 k : riw) ulang += k == p.kunci;
            if (p.setengah >= 100 || p.materi_kurang() || ulang >= 2) { hasil = 1; break; }
            w.riwayat = riw;
            w.batas = Batas();
            w.batas.simpul_lunak = simpul;
            w.batas.simpul = simpul * 8;
            w.multipv = 1;
            berhenti = false;
            w.pikirkan(p, [](Pekerja &, int, double) {});
            if (w.pv.empty()) break;
            Langkah m = w.pv[0];
            int skor = w.skor, sp = p.sisi ? -skor : skor;
            if (ply == 0 && std::abs(skor) > 350) { gagal = true; break; }
            if (!p.skak() && !Pekerja::taktis(p, m) && std::abs(skor) < BATAS_MAT) rek.push_back(kemas(p, skor));
            menang = std::abs(sp) >= 2000 ? (sp > 0 ? std::max(menang, 0) + 1 : std::min(menang, 0) - 1) : 0;
            if (std::abs(menang) >= 4) { hasil = menang > 0 ? 2 : 0; break; }
            seri = ply >= 80 && std::abs(skor) <= 10 ? seri + 1 : 0;
            if (seri >= 12) { hasil = 1; break; }
            riw.push_back(p.kunci);
            if (!p.jalan(m)) { gagal = true; break; }
        }
        if (gagal || hasil < 0) continue;
        for (auto &r : rek) r.hasil = uint8_t(hasil); // 0 hitam menang, 1 seri, 2 putih menang
        fwrite(rek.data(), sizeof(Rekam), rek.size(), f);
        fflush(f);
        total += rek.size(); permainan++;
        if (permainan % 500 == 0) fprintf(stderr, "%llu permainan, %llu posisi\n", (unsigned long long)permainan, (unsigned long long)total);
    }
    fclose(f);
    return 0;
}
