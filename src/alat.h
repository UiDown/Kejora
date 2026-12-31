// "bench" dan "perft" untuk pengujian.
#pragma once

static u64 perft(const Papan &p, int d) {
    Daftar l; p.bangkitkan(l, false); u64 n = 0;
    for (int i = 0; i < l.n; i++) { Papan q = p; if (q.jalan(l.m[i])) n += d <= 1 ? 1 : perft(q, d - 1); }
    return n;
}
static u64 perft_bagi(const Papan &p, int d) {
    Daftar l; p.bangkitkan(l, false); u64 total = 0;
    for (int i = 0; i < l.n; i++) {
        Papan q = p;
        if (!q.jalan(l.m[i])) continue;
        u64 n = d <= 1 ? 1 : perft(q, d - 1);
        printf("%s: %llu\n", teks(l.m[i]).c_str(), (unsigned long long)n);
        total += n;
    }
    return total;
}
static void bench(int dalam) {
    const char *f[] = {
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
        "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
        "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10",
        "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8",
        "r1bqkbnr/pppp1ppp/2n5/1B2p3/4P3/5N2/PPPP1PPP/RNBQK2R b KQkq - 3 3",
        "2r3k1/5pp1/p6p/1p1pP3/3P4/P4Q2/1q3PPP/3R2K1 w - - 0 28",
        "8/8/4k3/3p4/3P4/4K3/8/8 w - - 0 1"};
    Pekerja &w = *regu[0];
    u64 total = 0; double mulai = sekarang();
    for (const char *x : f) {
        Papan p; p.atur(x);
        tt.ukuran(16); w.lupakan(); w.riwayat.clear(); w.izin.clear(); w.multipv = 1;
        w.batas = Batas(); w.batas.dalam = dalam;
        berhenti = false;
        w.pikirkan(p, [](Pekerja &, int, double) {});
        total += w.simpul;
    }
    double ms = std::max(1.0, sekarang() - mulai);
    printf("Nodes searched: %llu\nNodes/second: %llu\n", (unsigned long long)total, (unsigned long long)(total * 1000 / ms));
}
