# Kejora

A UCI chess engine written from scratch in C++. Published by **[UiDown](https://github.com/UiDown)**,
code written with the help of Claude, an AI by Anthropic.

Kejora (Indonesian for the morning star) thinks with its own move generator, its own search and a
small neural network that learned only from the engine's own games. No code, network or training
data from another engine is inside. It is the built-in engine of the game **Catur Bintang**.

## Features

- Bitboards with magic sliding attacks, fully legal chess rules
- Iterative deepening, principal variation search, aspiration windows
- Shared 4-way clustered transposition table, multi-threading (Lazy SMP)
- Null move, late move reductions and pruning, futility, SEE pruning, ProbCut, singular extensions
- History, continuation history, capture history, killer and counter moves, correction history
- Neural evaluation: (768 -> 128) x 2 -> 1, 8 output buckets, incremental and lazy updates
- UCI: `Hash`, `Threads`, `Ponder`, `MultiPV`, `Clear Hash`, `Move Overhead`,
  `searchmoves`, `UCI_LimitStrength`, `UCI_Elo` (1320 to 2800)
- Runs on 64-bit and 32-bit processors
- Extra commands: `bench`, `perft N`, `eval`
- Self-improvement script
- Own data generator and trainer

## Use

Kejora has no board of its own. Load the binary in any UCI chess program
(En Croissant, Cute Chess, BanksiaGUI, DroidFish on Android, ...).

## Teaching itself

    sh tools/improve.sh 60            # minutes of self-play; needs fastchess

It plays itself, trains a new network, matches it against the current one and keeps it only if the
match proves it is stronger. A useful round needs hours of self-play; one short run will most
likely be rejected.

## Build

    make                 # engine for this computer (clang)
    make test            # rule check (perft)
    make release         # Linux, Windows, Android, macOS (pip install ziglang)

Pushing a tag such as `v1.0` to GitHub builds all binaries and attaches them to a release.

## Strength

Measured on 30 December 2026 with version 1.3, fastchess, 4 s + 0.04 s per move, 1 thread, 8 MB hash,
120 games per opponent. Stockfish 19 was used only as a ruler; none of it is part of Kejora.

| Opponent                    | Wins | Draws | Losses | Score  |
|-----------------------------|------|-------|--------|--------|
| Stockfish, UCI_Elo 2850     | 74   | 16    | 30     | 68.3 % |
| Stockfish, UCI_Elo 3190     | 13   | 25    | 82     | 21.3 % |

That is roughly **2950** on Stockfish's UCI_Elo scale at this fast time control. It is a rough
figure: not a FIDE rating or a rating-list result, and UCI_Elo was calibrated at much slower games.

Version 1.5 adds a retrained network: +18 +/- 14 Elo against 1.4 in 1400 self-play games. The figure
against Stockfish below was measured on 1.4.

Version 1.4 has a retrained network: +33 +/- 17 Elo against 1.3 in 960 self-play games. Against
Stockfish at UCI_Elo 3190 it scored 29 wins, 38 draws and 133 losses (24.0 %, 200 games), about
**2990** on the same scale. The difference from 1.3 there (21.3 % in 120 games) is within the noise.

Version 1.3 tuned 28 search constants with SPSA (8,000 self-play games at a fixed node count).
Against 1.2 it scored +8 +/- 17 Elo in 600 games: probably a little stronger, but not proven.

### Limited strength

With `UCI_LimitStrength`, Kejora searches fewer positions and adds random noise to its
evaluation. Full strength is never affected. The levels were fitted against Stockfish's limited
levels, so treat them as approximate (about +/- 100 Elo). Spot checks with 60 games: the 1600 level
played like about 1500, the 2300 level like about 2360. Use one thread for limited levels.

## How the network was made

The engine played itself (about 12.9 million quiet positions, seven generations), each
generation using the network of the one before. `src/data.h` makes the data, `tools/train.cpp`
trains the network.

    ./kejora data games.bin 6000 1 60      # file, nodes per move, seed, minutes
    ./kejora data games.bin 6000 1 60 tools/pembukaan.epd   # start from your own positions
    make train && ./train net/kejora.net 40 0.9 games.bin

The code uses Indonesian names (`papan` = board, `cari` = search, `nilai` = evaluate).

## Bahasa Indonesia

Kejora adalah mesin catur UCI yang ditulis dari nol, diterbitkan oleh UiDown dan dikembangkan
dengan bantuan Claude AI. Pasang berkasnya di aplikasi catur yang mendukung UCI (di Android
misalnya DroidFish). Kekuatannya kira-kira 2950-3000 menurut skala UCI_Elo Stockfish pada uji cepat
(diukur pada versi 1.4); itu bukan ELO FIDE. Gratis, lisensi MIT.

## License and credits

[MIT](LICENSE). See [AUTHORS](AUTHORS) and [CREDITS.md](CREDITS.md).
Support UiDown: https://ko-fi.com/uidown
