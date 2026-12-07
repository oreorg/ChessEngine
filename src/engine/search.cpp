#include <algorithm>
#include <chess/core/move_generator.h>
#include <chess/core/position.h>
#include <chess/engine/evaluation.h>
#include <chess/engine/search.h>
#include <chess/engine/transposition_table.h>
#include <chess/engine/uci/uci_calls.h>
#include <format>
#include <iostream>
#include <limits>
#include <random>
#include <thread>
#include <vector>
namespace engine {

  void find_next_move(Position &position, MoveList &move_list, size_t current_idx) {
    int best_score = -INF_SCORE;
    size_t best_idx = -1;
    bool found = false;

    TTEntry ttentry = TranspositionTable.load(position.hash_key);
    Move tt_move = ttentry.is_valid(position) ? ttentry.best_move() : Move{0, 0};

    for (size_t i = current_idx; i < move_list.size(); i++) {
      if (tt_move != Move{0, 0}) {
        if (tt_move == move_list[i]) {
          best_idx = i;
          found = true;
          break;
        }
      }
      int score = move_order_score(position, move_list[i]);
      if (!found || score > best_score) {
        best_score = score;
        best_idx = i;
        found = true;
      }
    }

    if (found && best_idx != current_idx) {
      std::swap(move_list[current_idx], move_list[best_idx]);
    }
  }

  int quiescence(Position &position, int alpha, int beta) {
    int best_score = position.side_to_move == WHITE ? eval(position) : -eval(position);

    int BIG_DELTA = 900;

    if (best_score >= beta) return best_score;
    if (best_score < alpha - BIG_DELTA) return alpha;
    alpha = std::max(best_score, alpha);

    MoveList move_list = moves::pseudo(position);

    for (size_t i = 0; i < move_list.size(); i++) {
      find_next_move(position, move_list, i);
      Move move = move_list[i];
      if (!move.is_capture() && !move.is_promotion()) continue;
      if (!position.make_move(move)) continue;
      const int delta = BIG_DELTA + (move.is_promotion() ? 600 : 0);

      if (best_score + delta < alpha) {
        position.undo_move();
        continue;
      }

      const int score = -quiescence(position, -beta, -alpha);
      position.undo_move();

      best_score = std::max(score, best_score);
      if (score >= beta) return best_score;
      alpha = std::max(best_score, alpha);
    }
    return best_score;
  }

  int move_order_score(Position &position, Move move) {
    const int base_score = 100'000;
    int score = 0;

    if (!move.is_capture() && !move.is_promotion()) {
      if (bitboard::get_rank(move.target_square()) == 3 || bitboard::get_rank(move.target_square()) == 4) {
        score += 50;
      }
    }
    if (move.is_promotion()) {
      score += base_score * 2 + engine::evaluate::piece_value(static_cast<PieceType>(move.promotion_piece()));
    }
    if (move.is_capture()) {
      int piece = position.board[move.square()];
      int target =
          (static_cast<uint8_t>(move.flag()) & 0x1) ? position.board[position.en_passant_square] : position.board[move.target_square()];

      score += base_score + 10 * engine::evaluate::piece_value(static_cast<PieceType>(target % 6)) -
               engine::evaluate::piece_value(static_cast<PieceType>(piece % 6));
    }

    return score;
  }

  int negamax(Position &position, int depth, int alpha, int beta, U64 &nodes_searched) {

    if (engine::stop_search.load(std::memory_order_relaxed)) return 0;

    if ((nodes_searched & 2047ULL) == 0) {
      if (std::chrono::steady_clock::now() >= engine::deadline) {
        engine::stop_search.store(true, std::memory_order_relaxed);
        return 0;
      }
    }

    if (depth == 0) {
      return engine::quiescence(position, alpha, beta);
    }

    const int alpha_original = alpha;
    const int beta_original = beta;

    const TTEntry &entry_original = TranspositionTable.load(position.hash_key);
    const TTBound tt_bound = entry_original.bound();
    const int tt_score = entry_original.score();
    const bool tt_hash_matches = entry_original.is_valid(position);

    Move best_move{};
    if (entry_original.depth() >= depth && tt_hash_matches) {
      if (tt_bound == TTBound::EXACT) return tt_score;
      if (tt_bound == TTBound::LOWER && tt_score >= beta) return tt_score;
      if (tt_bound == TTBound::UPPER && tt_score <= alpha) return tt_score;
    }

    ++nodes_searched;

    int score;
    bool has_legal_moves = false;
    MoveList legal_moves = moves::pseudo(position);

    bool is_first_move = true;

    for (size_t i = 0; i < legal_moves.size(); i++) {
      find_next_move(position, legal_moves, i);
      const Move move = legal_moves[i];
      if (!position.make_move(move)) continue;

      has_legal_moves = true;
      if (is_first_move) {
        // searches first move with full search window
        score = position.is_draw() ? 0 : -negamax(position, depth - 1, -beta, -alpha, nodes_searched);
        is_first_move = false;
      } else {
        // searches other moves with null search window
        score = position.is_draw() ? 0 : -negamax(position, depth - 1, -alpha - 1, -alpha, nodes_searched);

        // If the null window fails high, a better move was found; re-search with full window
        if (score > alpha && score < beta) {
          score = position.is_draw() ? 0 : -negamax(position, depth - 1, -beta, -alpha, nodes_searched);
        }
      }
      position.undo_move();

      if (engine::stop_search.load(std::memory_order_relaxed)) return 0;

      if (score > alpha) {
        alpha = score;
        best_move = move;
      }

      if (alpha >= beta) {
        TTEntry entry = {position.hash_key, best_move, alpha, depth, TTBound::LOWER};
        TranspositionTable.store(position.hash_key, entry.packed());
        break;
      }
    };

    // Handles Checkmates and stalemates

    if (!has_legal_moves) {
      U64 king = position.piece_boards[KING + position.side_to_move * 6];
      PieceColor opponent = position.side_to_move == WHITE ? BLACK : WHITE;

      int terminal_score = position.is_square_attacked(bitboard::pop_lsb(king), opponent) ? -MATE_SCORE + (MAX_DEPTH - depth) : 0;
      TTEntry entry = {position.hash_key, best_move, terminal_score, depth, TTBound::EXACT};
      TranspositionTable.store(position.hash_key, entry.packed());
      return terminal_score;
    }

    // clang-format off
  const TTBound bound = alpha <= alpha_original ? TTBound::UPPER :
                        alpha >= beta_original  ? TTBound::LOWER :
                                                  TTBound::EXACT ;
    // clang-format on
    TTEntry entry = {position.hash_key, best_move, alpha, depth, bound};
    TranspositionTable.store(position.hash_key, entry.packed());

    return alpha;
  }

  SearchResult search() {
    auto start = std::chrono::steady_clock::now();
    engine::deadline = start + MAX_SEARCH_TIME - SEARCH_TIME_MARGIN;

    engine::stop_search.store(false, std::memory_order_relaxed);
    MoveList legal_moves = moves::pseudo(engine::position);
    U64 nodes_searched = 0;

    SearchResult completed_search;
    for (int depth = 1;; depth++) {
      if (depth > MAX_DEPTH) break;

      int alpha = (depth == 1) ? -MATE_SCORE : completed_search.best_score - SEARCH_MARGIN;
      int beta = (depth == 1) ? MATE_SCORE : completed_search.best_score + SEARCH_MARGIN;
      bool cancelled = false;

      if (engine::stop_search.load(std::memory_order_relaxed) || std::chrono::steady_clock::now() >= deadline) {
        cancelled = true;
        break;
      }

      while (true) {
        if (engine::stop_search.load(std::memory_order_relaxed)) {
          cancelled = true;
          break;
        }

        int iter_best_score = -INF_SCORE;
        Move iter_best_move{0, 0};
        int iter_alpha = alpha;

        bool is_iter_first_move = true;

        for (size_t i = 0; i < legal_moves.size(); i++) {
          find_next_move(engine::position, legal_moves, i);
          Move move = legal_moves[i];

          if (!engine::position.make_move(move)) continue;

          int score;

          if (is_iter_first_move) {
            // searches first move with full search window
            score = position.is_draw() ? 0 : -negamax(position, depth - 1, -beta, -iter_alpha, nodes_searched);
            is_iter_first_move = false;
          } else {
            // searches other moves with null search window
            score = position.is_draw() ? 0 : -negamax(position, depth - 1, -iter_alpha - 1, -iter_alpha, nodes_searched);

            // If the null window fails high, a better move was found; re-search with full window
            if (score > iter_alpha && score < beta) {
              score = position.is_draw() ? 0 : -negamax(position, depth - 1, -beta, -iter_alpha, nodes_searched);
            }
          }

          engine::position.undo_move();

          if (engine::stop_search.load(std::memory_order_relaxed)) {
            cancelled = true;
            break;
          }

          if (score > iter_best_score) {
            iter_best_score = score;
            iter_best_move = move;
          }

          iter_alpha = std::max(score, iter_alpha);

          if (cancelled) break;
        }

        if (cancelled) break;

        if (depth != 1 && iter_best_score <= alpha) {
          alpha = iter_best_score - SEARCH_MARGIN * 2;
          continue;
        }

        if (depth != 1 && iter_best_score >= beta) {
          beta = iter_best_score + SEARCH_MARGIN * 2;
          continue;
        }

        completed_search = SearchResult{iter_best_move, iter_best_score, depth, nodes_searched};

        TTEntry root_entry = {engine::position.hash_key, iter_best_move, iter_best_score, depth, TTBound::EXACT};
        TranspositionTable.store(engine::position.hash_key, root_entry.packed());

        uci::output_info(completed_search);
        break;
      }

      if (cancelled) break;
    }

    return completed_search;
  }
} // namespace engine
