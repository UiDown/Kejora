// Kejora - UCI chess engine by UiDown, code written with Claude AI. MIT License.
#include "cari.h"
#include <cstdio>
#include <iostream>
#include <algorithm>

static const char *AWAL = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
static std::vector<std::unique_ptr<Pekerja>> regu;
static std::thread utama;
static int multipv = 1;
static std::vector<Langkah> izin;

static void atur_thread(int n) {
    n = std::max(1, std::min(n, 64));
    regu.clear();
    for (int i = 0; i < n; i++) { regu.emplace_back(new Pekerja()); regu.back()->id = i; regu.back()->benih = u64(std::chrono::steady_clock::now().time_since_epoch().count()) * 0xD1B54A32D192ED03ULL; }
}
static std::string teks_skor(int s) {
    if (std::abs(s) > BATAS_MAT) return "mate " + std::to_string(s > 0 ? (MAT - s + 1) / 2 : -(MAT + s) / 2);
    return "cp " + std::to_string(s);
}
// Tingkat kekuatan (UCI_LimitStrength): batas simpul + gangguan penilaian.
// Dikalibrasi dengan uji tanding (lihat README.md); ketelitian kira-kira +-100 Elo. Tanpa UCI_LimitStrength mesin selalu penuh.
struct Tingkat { int elo, simpul, kabur; };
static const Tingkat TINGKAT[] = { // {elo, simpul per langkah, gangguan (cp)}
    {1320, 250, 145}, {1640, 600, 90}, {2090, 2000, 45}, {2510, 8000, 15}, {2800, 70000, 0},
};
static bool batasi = false;
static int elo_batas = 1320;
static int uji_kabur = -1; // hanya untuk kalibrasi (-DUJI)

static Tingkat tingkat(int elo) {
    const int n = int(sizeof TINGKAT / sizeof *TINGKAT);
    if (elo <= TINGKAT[0].elo) return TINGKAT[0];
    for (int i = 1; i < n; i++) if (elo <= TINGKAT[i].elo) {
        const Tingkat &a = TINGKAT[i - 1], &b = TINGKAT[i];
        double f = double(elo - a.elo) / (b.elo - a.elo);
        return {elo, int(a.simpul * std::pow(double(b.simpul) / a.simpul, f)), int(a.kabur + (b.kabur - a.kabur) * f)};
    }
    return TINGKAT[n - 1];
}

static void berhentikan() {
    menebak = false; berhenti = true;
    if (utama.joinable()) utama.join();
}
static void mulai_cari(Papan p, std::vector<u64> riw, Batas b) {
    berhenti = false; tt.umur++;
    utama = std::thread([p, riw, b]() {
        for (auto &w : regu) { w->riwayat = riw; w->batas = w->id ? Batas() : b; w->multipv = multipv; w->izin = izin; }
        std::vector<std::thread> bantu;
        for (size_t i = 1; i < regu.size(); i++)
            bantu.emplace_back([&, i]() { regu[i]->pikirkan(p, [](Pekerja &, int, double) {}); });
        regu[0]->pikirkan(p, [](Pekerja &w, int d, double ms) {
            u64 n = 0; for (auto &x : regu) n += x->simpul;
            printf("info depth %d seldepth %d multipv %d score %s nodes %llu nps %llu time %d pv", d, w.sel, w.garis_ke, teks_skor(w.skor).c_str(),
                   (unsigned long long)n, (unsigned long long)(n * 1000 / std::max(1.0, ms)), int(ms));
            for (Langkah m : w.pv) printf(" %s", teks(m).c_str());
            printf("\n"); fflush(stdout);
        });
        // saat menebak atau infinite, jangan menjawab sebelum diminta
        while ((menebak || (b.dalam >= MAKS_PLY - 8 && b.keras >= 1e17 && !b.simpul)) && !berhenti) std::this_thread::sleep_for(std::chrono::milliseconds(2));
        berhenti = true;
        for (auto &t : bantu) t.join();
        Pekerja &w = *regu[0];
        Langkah m = w.pv.empty() ? 0 : w.pv[0];
        Papan q = p;
        if (!m || !q.jalan(m)) { // cadangan bila dihentikan sebelum sempat mencari
            Daftar d; p.bangkitkan(d, false);
            for (int i = 0; i < d.n; i++) { Papan r = p; if (r.jalan(d.m[i])) { m = d.m[i]; q = r; break; } }
        }
        Langkah tebak = w.pv.size() > 1 ? w.pv[1] : 0;
        Isian e;
        if (m && !tebak && tt.baca(q.kunci, e)) tebak = e.langkah;
        if (m && tebak && !dari_teks(q, teks(tebak))) tebak = 0;
        printf("bestmove %s", m ? teks(m).c_str() : "(none)");
        if (tebak) printf(" ponder %s", teks(tebak).c_str());
        printf("\n"); fflush(stdout);
    });
}

#include "data.h"
#include "alat.h"

int main(int argc, char **argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    Tabel::siapkan();
    siapkan_lmr();
#ifdef JARINGAN
    net = (Jaringan *)kejora_net;
#endif
    if (const char *f = getenv("KEJORA_NET")) muat_jaringan(f);
    if (argc > 1 && std::string(argv[1]) == "data") return buat_data(argc, argv);
    if (!net) { fprintf(stderr, "Kejora: no network loaded\n"); }
    atur_thread(1);
    tt.ukuran(64);
    Papan pos; pos.atur(AWAL);
    std::vector<u64> riw;
    int jeda = 30;
    std::string baris;
    auto uci = [&](const std::string &b) {
        std::istringstream in(b);
        std::string k; in >> k;
        if (k == "uci") {
            printf("id name Kejora 1.5\nid author UiDown (code written by Claude, an AI by Anthropic)\n"
                   "option name Hash type spin default 64 min 1 max 2048\noption name Threads type spin default 1 min 1 max 64\n"
                   "option name Ponder type check default false\noption name MultiPV type spin default 1 min 1 max 256\noption name Clear Hash type button\noption name Move Overhead type spin default 30 min 0 max 5000\noption name UCI_LimitStrength type check default false\noption name UCI_Elo type spin default 1320 min 1320 max 2800\n"
#ifdef UJI
                   "option name Kabur type spin default -1 min -1 max 2000\n"
#endif
                   "uciok\n");
        } else if (k == "isready") printf("readyok\n");
        else if (k == "setoption") {
            std::string x, nama, nilai; in >> x;
            while (in >> x && x != "value") nama += (nama.empty() ? "" : " ") + x;
            in >> nilai;
            if (nama == "Hash") { berhentikan(); tt.ukuran(atoi(nilai.c_str())); }
            else if (nama == "Threads") { berhentikan(); atur_thread(atoi(nilai.c_str())); }
            else if (nama == "Move Overhead") jeda = atoi(nilai.c_str());
            else if (nama == "MultiPV") { berhentikan(); multipv = std::max(1, std::min(256, atoi(nilai.c_str()))); }
            else if (nama == "UCI_LimitStrength") batasi = nilai == "true";
            else if (nama == "UCI_Elo") elo_batas = atoi(nilai.c_str());
#ifdef UJI
            else if (nama == "Kabur") uji_kabur = atoi(nilai.c_str());
#endif
            else if (nama == "Clear Hash") { berhentikan(); tt.ukuran(tt.mb()); }
        } else if (k == "ucinewgame") { berhentikan(); tt.ukuran(tt.mb()); for (auto &w : regu) { w->lupakan(); w->benih = u64(std::chrono::steady_clock::now().time_since_epoch().count()) * 0xD1B54A32D192ED03ULL; } }
        else if (k == "position") {
            berhentikan();
            std::string x, fen; in >> x;
            if (x == "startpos") { fen = AWAL; in >> x; }
            else { while (in >> x && x != "moves") fen += x + " "; }
            pos.atur(fen); riw.clear();
            while (in >> x) {
                Langkah m = dari_teks(pos, x);
                if (!m) continue;
                riw.push_back(pos.kunci);
                pos.jalan(m);
            }
        } else if (k == "go") {
            berhentikan();
            double mulai = sekarang(), waktu[2] = {-1, -1}, tambah[2] = {0, 0}, tetap = -1;
            int sisa = 0; Batas bt; bool duga = false, daftar = false; std::string x;
            izin.clear();
            while (in >> x) {
                if (x == "wtime") in >> waktu[0]; else if (x == "btime") in >> waktu[1];
                else if (x == "winc") in >> tambah[0]; else if (x == "binc") in >> tambah[1];
                else if (x == "movestogo") in >> sisa; else if (x == "movetime") in >> tetap;
                else if (x == "depth") in >> bt.dalam; else if (x == "nodes") in >> bt.simpul;
                else if (x == "ponder") duga = true;
                else if (x == "searchmoves") daftar = true;
                else if (daftar) { Langkah m = dari_teks(pos, x); if (m) izin.push_back(m); }
            }
            if (tetap >= 0) bt.keras = mulai + std::max(1.0, tetap - jeda);
            else if (waktu[pos.sisi] >= 0) {
                double t = std::max(1.0, waktu[pos.sisi] - jeda), inc = tambah[pos.sisi];
                int bagi = sisa > 0 ? std::min(sisa + 2, 30) : 25;
                double dasar = t / bagi + inc * 0.75;
                bt.lunak = mulai + std::min(dasar * (duga ? 0.95 : 0.75), t * 0.6);
                bt.keras = mulai + std::min(dasar * 3.0, t * 0.7);
            }
            menebak = duga;
            int kabur = uji_kabur > 0 ? uji_kabur : 0;
            if (batasi) {
                Tingkat t = tingkat(elo_batas);
                bt.simpul_lunak = t.simpul; bt.simpul = u64(t.simpul) * 4;
                kabur = t.kabur;
            }
            for (auto &w : regu) w->kabur = kabur;
            mulai_cari(pos, riw, bt);
        } else if (k == "bench") { berhentikan(); int d = 0; in >> d; bench(d > 0 ? d : 13); }
        else if (k == "perft") { int d = 1; in >> d; double t0 = sekarang(); u64 n = perft_bagi(pos, d); printf("Nodes searched: %llu (%d ms)\n", (unsigned long long)n, int(sekarang() - t0)); }
        else if (k == "eval") { Akum a{}; if (net) { segarkan(pos, a, 0); segarkan(pos, a, 1); printf("eval %d cp (side to move)\n", nilai_jaringan(pos, a)); } }
        else if (k == "ponderhit") menebak = false;
        else if (k == "stop") berhentikan();
        else if (k == "quit") return false;
        fflush(stdout);
        return true;
    };
    if (argc > 1) { // perintah dari baris perintah (untuk uji)
        for (int i = 1; i < argc; i++) uci(argv[i]);
        if (utama.joinable()) utama.join();
        return 0;
    }
    while (std::getline(std::cin, baris)) if (!uci(baris)) break;
    berhentikan();
    return 0;
}
