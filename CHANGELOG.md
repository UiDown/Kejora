# Changelog

## 1.5 (31 December 2026)
- Network retrained with a seventh round of self-play (12.9 million positions in total). The new games
  start from 63,000 positions taken from games of Spassky, Petrosian, Fischer, Carlsen, Tal and
  Kasparov (supplied by UiDown). Only the positions are used: every label comes from Kejora's own
  search and results. Against 1.4: +18 +/- 14 Elo in 1400 games at 25,000 nodes per move (SPRT [0, 10]
  not concluded, LLR 2.10 of 2.94). Not measured against other engines.

## 1.4 (30 December 2026)
- Network retrained with a sixth round of self-play (11.1 million positions in total). The new games
  start from 391 opening positions (`tools/pembukaan.epd`, from a list supplied by UiDown) followed by
  2 to 5 random moves. Against 1.3: +33 +/- 17 Elo in 960 games at 25,000 nodes per move (SPRT [0, 10] passed).
- `data` accepts an optional EPD file of start positions. No opening book is used during play.
- Tried and left out: a TT "was on the main line" reduction (-42 +/- 39 in 150 games), a deeper re-search
  after reductions (+6 +/- 22), a bonus for the previous quiet move (-2 +/- 23), softer quiescence
  cut-off scores (+2 +/- 48 in 150 games).

## 1.3 (30 December 2026)
- `UCI_LimitStrength` and `UCI_Elo` (1320 to 2800).
- 28 search constants tuned with SPSA (+8 +/- 17 Elo against 1.2 in 600 games, not proven).
- Builds for 32-bit ARM (no `__int128` needed); Android armv7 and x86-64 added to `make release`.

## 1.2 (29 December 2026)
- The engine is now called Kejora.
- Removed `ZoneStyle`, `zona`, `OwnBook` and the opening book: both made the engine weaker.
- Correction history also keyed by each side's non-pawn pieces.
- Network retrained with a fifth round of self-play (10.4 million positions in total).
- One-pass accumulator update for ordinary moves and captures (same results, about the same speed).
- `Move Overhead` default 30 ms instead of 100 ms.
- Tried and left out: quiet history split by threatened squares (+1 +/- 21 in 400 games).

## 1.1 (29 December 2026)
- 4-way clustered transposition table with age-aware replacement.
- Three-zone report (`zona`) and optional `ZoneStyle` playing style (weaker, off by default).
- Opening book grown by the engine itself, `OwnBook` (off by default), `buatbuku` command.
- `tools/improve.sh`: self-play, training and match in one script.

## 1.0 (28 December 2026)
First release.
