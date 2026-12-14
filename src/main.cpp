#include "chess/core/bitboard.h"
#include "chess/core/types.h"
#include "chess/core/zobrist_hash.h"
#include <cassert>
#include <chess/core/fen.h>
#include <chess/core/move_generator.h>
#include <chess/debug/perft.h>
#include <chess/engine/bitboard.h>
#include <chess/engine/export_games.h>
#include <chess/engine/options.h>
#include <chess/engine/search.h>
#include <chess/engine/uci/uci_calls.h>
#include <cstdint>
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
      } else if (command == "self") {
        engine::position = fen::parse(fen::STARTPOS);
        while (true) {
          Records::TrainingRecord record;
          SearchResult search_result = engine::search();
          Move move                  = search_result.best_move;

          record.occupancies = engine::position.occupancies[BOTH];
          record.score       = search_result.best_score;
          record.pads[0]     = engine::position.side_to_move;

          int n_pieces = 0;
          for (int square = SQ_A1; square <= SQ_H8; square++) {
            int index = engine::position.board[square];
            if (index == NO_PIECE_TYPE) continue;
            record.pieces[n_pieces / 2] |= (n_pieces & 1) == 0
                                           ? static_cast<int8_t>(index) << 4
                                           : static_cast<uint8_t>(index);

            n_pieces++;
          }

          if ((move != Move(0, 0))) {
            U64 king =
              engine::position.piece_boards[KING + engine::position.side_to_move * 6];
            PieceColor opponent = engine::position.side_to_move == WHITE ? BLACK : WHITE;
            if (!move.is_capture() && !move.is_promotion() &&
                !engine::position.is_square_attacked(bitboard::pop_lsb(king), opponent)) {
              Records::buffer.push_back(record);
            }
            std::cout << search_result.best_move.to_string() << " hash: " << std::hex
                      << engine::position.hash_key << std::endl;
            assert(engine::position.hash_key ==
                   ZOBRIST_KEYS.generate_from_scratch(engine::position));
          }

          if (!engine::position.make_move(search_result.best_move)) {
            int perspective = static_cast<PieceColor>(record.pads[0]) == WHITE ? 1 : -1;
            for (size_t i = 0; i < Records::buffer.size(); i++) {
              Records::buffer[i].result = (i & 1) == 0 ? perspective : perspective * -1;
            }

            Records::flush();

            std::string lost_color =
              engine::position.side_to_move == WHITE ? "WHITE" : "BLACK";
            
            std::cout << "\nEnded in checkmate for " << lost_color << std::endl;
            engine::position = fen::parse(fen::STARTPOS);
          };

          if (engine::position.is_draw()) {
            for (Records::TrainingRecord& record : Records::buffer) {
              record.result = 0;
            }

            Records::flush();

            std::cout << "\nEnded in a draw" << std::endl;
            engine::position = fen::parse(fen::STARTPOS);
          }
        }
      } else if (command == "quit") {
        break;
      }
    }
  }
}
