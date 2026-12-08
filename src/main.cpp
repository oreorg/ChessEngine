#include <chess/core/fen.h>
#include <chess/core/move_generator.h>
#include <chess/debug/perft.h>
#include <chess/engine/bitboard.h>
#include <chess/engine/options.h>
#include <chess/engine/search.h>
#include <chess/engine/uci/uci_calls.h>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <thread>

std::string line;

int main() {
  bitboard::attacks::init();
  bitboard::magic::init();
  engine::pst::init();
  engine::init();
  TranspositionTable.resize_mb(engine::hash_size);

  while (std::getline(std::cin, line)) {
    std::istringstream iss(line);
    std::string command;
    if (iss >> command) {
      if (command == "uci") {
        uci::call();
      } else if (command == "setoption") {
        uci::handle_options(iss);
      } else if (command == "ucinewgame") {
        uci::start_new_game();
      } else if (command == "isready") {
        uci::ready_check();
      } else if (command == "position") {
        uci::update_position(iss);
      } else if (command == "perft") {
        uci::perft(iss);
      } else if (command == "go") {
        uci::search(iss);
      } else if (command == "stop") {
        uci::stop_search();
      } else if (command == "quit") {
        break;
      }
    }
  }
}