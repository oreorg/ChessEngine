#include <chess/core/fen.h>
#include <chess/core/move_generator.h>
#include <chess/debug/perft.h>
#include <chess/engine/search.h>
#include <iostream>
#include <math.h>
#include <sstream>
#include <string>
#include <thread>

std::string line;

Move parse_uci_move(Position &pos, std::string uci_str) {
  MoveList moves = moves::pseudo(pos); // use your legal move generator
  for (const Move &m : moves) {
    if (m.to_string() == uci_str) {
      return m;
    }
  }
  return Move(0, 0); // invalid/illegal move sentinel
}

int string_to_int(std::string string) {
  int number = 0;
  for (size_t i = 0; i < string.length(); i++) {
    number += (string[i] - '0') * pow(10, string.length() - i - 1);
  }
  return number;
}

int main() {
  bitboard::attacks::init();
  bitboard::magic::init();
  engine::pst::init();

  while (std::getline(std::cin, line)) {
    std::istringstream iss(line);
    std::string command;

    if (iss >> command) {
      if (command == "uci") {
        std::cout << "id name ChessEngine\n" << std::flush;
        std::cout << "id author OreoRG\n" << std::flush;
        std::cout << "uciok\n" << std::flush;
      } else if (command == "ucinewgame") {
        for (size_t i = 0; i < engine::global_tt.size(); i++) {
          engine::global_tt[i].store(0, std::memory_order_relaxed);
        }
      } else if (command == "isready") {
        std::cout << "readyok\n" << std::flush;
      } else if (command == "position") {
        std::string type;
        if (iss >> type) {
          if (type == "startpos") {
            engine::position = fen::parse(fen::STARTPOS);

            std::string token;
            if (iss >> token && token == "moves") {
              std::string move_str;
              while (iss >> move_str) {
                Move move = parse_uci_move(engine::position, move_str);
                engine::position.make_move(move);
              }
            }
          }
        }
      } else if (command == "perft") {
        std::string type;
        if (iss >> type) {
          int depth = string_to_int(type);
          Debugging::perft(engine::position, depth);
        }

      } else if (command == "go") {
        Move best_move = engine::search();
        if (best_move == Move(0, 0)) continue;
        std::cout << "bestmove " << best_move.to_string() << std::endl;
      } else if (command == "stop") {
        engine::stop_search.store(true, std::memory_order_relaxed);
      } else if (command == "quit") {
        break;
      }
    }
  }
}