#include <chess/core/fen.h>
#include <chess/core/move_generator.h>
#include <chess/debug/perft.h>
#include <chess/engine/options.h>
#include <chess/engine/search.h>
#include <chess/engine/uci.h>
#include <format>
#include <iostream>
#include <math.h>
#include <sstream>
#include <string>

namespace uci {
  Move parse_move(Position& pos, std::string uci_str) {
    MoveList moves = moves::pseudo(pos); // use your legal move generator
    for (const Move& m : moves) {
      if (m.to_string() == uci_str) {
        return m;
      }
    }
    return Move(0, 0); // invalid/illegal move sentinel
  }

  void output_options() {
    for (Option option : engine::options) {
      OptionHandler::output(option);
    }
  }

  void handle_uci_commands(std::istringstream& iss, bool& uci_mode) {
    std::string command;
    if (!(iss >> command)) return;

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
    } else if (command == "go") {
      uci::search(iss);
    } else if (command == "stop") {
      uci::stop_search();
    } else if (command == "perft") {
      uci::perft(iss);
    } else if (command == "cli") {
      std::cout << "[CLI] uci mode disabled" << std::endl;
      uci_mode = false;
    }
  }

  void handle_options(std::istringstream& iss) {
    std::string token;
    if (iss >> token && token == "name") {
      std::string name;
      bool found_value = false;
      while (iss >> token) {
        if (token == "value") {
          found_value = true;
          break;
        }
        if (!name.empty()) {
          name += ' ';
        }
        name += token;
      }

      if (!found_value) return;

      Option* option = OptionHandler::get_option(name, engine::options);
      std::string value;
      if (option != nullptr && (iss >> value)) {
        switch (option->type) {
        case OptionType::SPIN: {
          const auto parsed  = static_cast<size_t>(std::stoull(value));
          const auto bounded = std::clamp(parsed, option->min, option->max);
          option->set_value(std::to_string(bounded));
          break;
        }
        case OptionType::CHECK:
          if (value == "true" || value == "false") {
            option->set_value(value);
          }
        case OptionType::BUTTON: break;
        default: break;
        }
      }
    }
  }

  void call() {
    std::cout << "id name ChessEngine\n" << std::flush;
    std::cout << "id author OreoRG\n" << std::flush;
    uci::output_options();
    std::cout << "uciok\n" << std::flush;
  }

  void start_new_game() {
    if (TranspositionTable.begin() == nullptr) {
      TranspositionTable.resize_mb(64);
    } else {
      TranspositionTable.clear();
    }
  }

  void ready_check() {
    std::cout << "readyok\n" << std::flush;
  }

  void update_position(std::istringstream& iss) {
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
      Move move = parse_move(engine::position, move_str);
      engine::position.make_move(move);
    }
  }

  void search(std::istringstream& iss) {
    SearchResult search = engine::search(engine::position);
    Move move           = search.best_move;
    if (move == Move(0, 0)) return;
    const int time_ms = search.time_taken > 0 ? search.time_taken : 1;
    const int nps     = search.nodes_searched * 1000 / time_ms;

    std::string info = std::format(
      "info nodes {} nps {} time {}", search.nodes_searched, nps, search.time_taken);
    std::cout << info << std::endl;
    std::cout << "bestmove " << move.to_string() << std::endl;
  }

  void stop_search() {
    engine::stop_search.store(true, std::memory_order_relaxed);
  }

  // DEBUG

  void perft(std::istringstream& iss) {
    std::string depth_str;
    if (iss >> depth_str) {
      int depth = std::stoi(depth_str);
      if (depth >= 0) {
        Debugging::perft(engine::position, depth);
      }
    }
  }

  void output_info(SearchResult search_result) {
    std::string info = std::format("info depth {} score cp {} nodes {} time {} pv {}",
      search_result.depth, search_result.best_score, search_result.nodes_searched,
      search_result.time_taken, search_result.best_move.to_string());
    std::cout << info << std::endl;
  }

} // namespace uci
