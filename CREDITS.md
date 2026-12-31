# Credits

No source code, network weights or training data from another chess engine is used.
The ideas below belong to the people who found them.

- **Claude Shannon** and **Alan Turing**: the first designs for a chess-playing program.
- **The Chess Programming Wiki and its community**: alpha-beta, principal variation search,
  transposition tables, magic bitboards, static exchange evaluation, null move pruning,
  late move reductions and much more.
- **Yu Nasu** and the computer shogi community: efficiently updatable neural networks (NNUE).
- **The Stockfish developers**: many search ideas were published and proven there
  (singular extensions, history heuristics, correction history). Stockfish was also
  the measuring stick in strength tests. None of its code or networks is included.
- **Tools used to build and test**: LLVM/Clang, Zig (cross compiling), fastchess (match testing),
  python-chess (match testing), QEMU (ARM testing).
- **Claude-V1** (MIT, "UiDown and Claude-V1 contributors"), an engine by another Claude: the
  4-way clustered transposition table of version 1.1 follows its design.
- **UiDown**: for asking, playing and pushing for a stronger engine.
