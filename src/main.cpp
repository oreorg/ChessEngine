#include "chess/core/bitboard.h"
#include <cassert>
#include <chess/core/fen.h>
#include <chess/core/move_generator.h>
#include <chess/debug/perft.h>
#include <chess/engine/bitboard.h>
#include <chess/engine/cli.h>
#include <chess/engine/options.h>
#include <chess/engine/search.h>
#include <chess/engine/self_play.h>
#include <chess/engine/uci.h>
#include <iostream>
#include <sstream>
#include <string>


std::string line;

int main() {
  bitboard::attacks::init();
  bitboard::magic::init();
  engine::pst::init();
  engine::init();
  TranspositionTable.resize_mb(engine::hash_size);

  std::string line;
  bool uci_mode = false;

  while (std::getline(std::cin, line)) {
    if (line.empty()) continue;
    if (line == "quit" || line == "exit") break;

    std::istringstream iss(line);

    if (line == "test") {
      nnue::load_weights("nnue_weights.bin");
    }

    if (uci_mode) {
      uci::handle_uci_commands(iss, uci_mode);
    } else if (line == "uci") {
      uci_mode = true;
      uci::call();
    } else {
      cli::handle_cli_commands(iss);
    }
  }
}
