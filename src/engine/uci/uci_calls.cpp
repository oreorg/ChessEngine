#include <chess/core/fen.h>
#include <chess/core/move_generator.h>
#include <chess/debug/perft.h>
#include <chess/engine/search.h>
#include <chess/engine/uci/uci_calls.h>
#include <format>
#include <iostream>
#include <math.h>
#include <sstream>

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

namespace uci {
  void call() {
    std::cout << "id name ChessEngine\n" << std::flush;
    std::cout << "id author OreoRG\n" << std::flush;
    std::cout << "uciok\n" << std::flush;
  }

  void start_new_game() {
    if (TranspositionTable.begin() == nullptr) {
      TranspositionTable.resize_mb(64);
    } else {
      TranspositionTable.clear();
    }
  }

  void ready_check() { std::cout << "readyok\n" << std::flush; }

  void update_position(std::istringstream &iss) {
    std::string type;
    if (!(iss >> type)) return;
    std::string fen;
    std::string part;
    if (type == "startpos") {
      fen = fen::STARTPOS;
    } else if (type == "fen") {
      for (int i = 0; i < 4; i++) {
        if (!(iss >> part)) return;
        if (!(fen.empty())) fen += ' ';
        fen += part;
      }

      for (int i = 0; i < 2; i++) {
        std::streampos before = iss.tellg();
        if ((iss >> part)) {
          if (part == "moves") {
            iss.clear();
            iss.seekg(before);
            break;
          }
          fen += ' ' + part;
        }
      }
      std::cout << fen << std::endl;
    } else {
      return;
    }

    engine::position = fen::parse(fen);

    std::string token;
    if (!(iss >> token && token == "moves")) return;
    std::string move_str;
    while (iss >> move_str) {
      Move move = parse_uci_move(engine::position, move_str);
      engine::position.make_move(move);
    }
  }

  void perft(std::istringstream &iss) {
    std::string type;
    if (iss >> type) {
      int depth = string_to_int(type);
      Debugging::perft(engine::position, depth);
    }
  }

  void search() {
    auto start = std::chrono::steady_clock::now();
    SearchResult search = engine::search();
    Move move = search.best_move;
    if (move == Move(0, 0)) return;
    auto end = std::chrono::steady_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();

    uci::output_info(search, false);
    std::cout << "info found move in " << duration << " ms" << std::endl;

    std::cout << "bestmove " << move.to_string() << std::endl;
  }

  void stop_search() { engine::stop_search.store(true, std::memory_order_relaxed); }

  void output_info(SearchResult search_result, bool endl) {
    std::string info = std::format("info depth {} score cp {} nodes {} pv {}", search_result.depth, search_result.best_score,
                                   search_result.nodes_searched, search_result.best_move.to_string());
    if (endl) std::cout << info << std::endl;
  }
} // namespace uci