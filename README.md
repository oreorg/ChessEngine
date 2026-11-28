# Chess Engine

A C++20 chess project featuring a standalone UCI engine (`ChessEngine`) and a decoupled SFML 3 graphical board (`ChessGUI`). It uses bitboards for chess position representation and move generation, perft verification for move-generation checks, and standard UCI communication over `stdin`/`stdout`.

> This project is a work in progress. The engine is being structured as a standalone UCI binary and is still being refined in search depth and evaluation strength.

## Features

- Bitboard-based chess position representation
- Legal move generation, including castling, en passant, and promotions
- FEN position parsing
- Perft node counting for move-generation verification
- Standalone UCI engine interface (`stdin`/`stdout`) compatible with UCI GUIs and external engines such as Stockfish
- Decoupled SFML 3 graphical chessboard (`ChessGUI`) with draggable pieces
- Move undo support with the `R` key
- Board and piece image assets included in `assets/`

## Architecture

- **Engine (`ChessEngine`):** Runs as an independent UCI process communicating over standard input and output.
- **GUI (`ChessGUI`):** A separate SFML 3 application that handles rendering and board interaction and communicates with UCI-compatible engines over pipes/standard I/O.
- **Core Logic:** Shared chess rules and helpers (bitboards, FEN parsing, attack/move generation, and position state) are maintained cleanly and synced manually when major core updates are made, avoiding unnecessary multi-repository overhead.

## Requirements

- C++20 compiler
- CMake 3.16 or newer
- SFML 3.0 with `Graphics`, `Window`, and `System` components (for `ChessGUI`)

## Build

Configure and build with CMake:

```powershell
cmake -S . -B build
cmake --build build --config Release