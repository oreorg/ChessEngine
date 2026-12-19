#include "chess/core/bitboard.h"
#include "chess/core/types.h"
#include <algorithm>
#include <atomic>
#include <chess/core/move_generator.h>
#include <chess/core/position.h>
#include <chess/engine/evaluation.h>
#include <chess/engine/move_order.h>
#include <chess/engine/search.h>
#include <chess/engine/transposition_table.h>
#include <chess/engine/uci.h>
#include <chrono>

namespace engine {

  void find_next_move(
    Position& position, MoveList& move_list, size_t current_idx, int ply_from_root) {
    int best_score  = -INF_SCORE;
    size_t best_idx = current_idx;
    bool found      = false;

    TTEntry ttentry = TranspositionTable.load(position.hash_key);
    Move tt_move    = ttentry.is_valid(position) ? ttentry.best_move() : Move{0, 0};

    for (size_t i = current_idx; i < move_list.size(); i++) {
      if (tt_move != Move{0, 0}) {
        if (tt_move == move_list[i]) {
          best_idx = i;
          found    = true;
          break;
        }
      }
      int score = move_order_score(position, move_list[i], ply_from_root);
      if (!found || score > best_score) {
        best_score = score;
        best_idx   = i;
        found      = true;
      }
    }

    if (found && best_idx != current_idx) {
      std::swap(move_list[current_idx], move_list[best_idx]);
    }
  }

  bool should_stop(size_t nodes_searched) {
    if ((nodes_searched & 4095ULL) == 0) {
      if (engine::stop_search.load(std::memory_order_relaxed)) return true;
      if (engine::max_nodes != 0 && nodes_searched >= engine::max_nodes) {
        engine::stop_search.store(true, std::memory_order_relaxed);
        return true;
      }
      if (std::chrono::steady_clock::now() >= engine::deadline) {
        engine::stop_search.store(true, std::memory_order_relaxed);
        return true;
      }
    }
    return false;
  }

  // Quiescence has a bug and needs optimising TODO: add a helper function to get
  // only captures and checks and promotions
  int quiescence(
    Position& position, int alpha, int beta, U64& nodes_searched, int ply_from_root) {
    nodes_searched++;

    if (should_stop(nodes_searched)) return 0;

    PieceColor opponent = position.side_to_move == WHITE ? BLACK : WHITE;
    U64 king            = position.piece_boards[KING + position.side_to_move * 6];
    bool in_check       = position.is_square_attacked(bitboard::pop_lsb(king), opponent);

    int stand_pat =
      position.side_to_move == WHITE ? engine::eval(position) : -engine::eval(position);
    if (!in_check)
      if (stand_pat >= beta) return beta;

    alpha = std::max(stand_pat, alpha);

    MoveList move_list  = in_check ? moves::pseudo(position) : moves::tactical(position);
    bool has_legal_move = false;

    for (size_t i = 0; i < move_list.size(); i++) {
      find_next_move(position, move_list, i);
      Move move = move_list[i];
      if (!position.make_move(move)) continue;
      has_legal_move = true;
      int score = -quiescence(position, -beta, -alpha, nodes_searched, ply_from_root + 1);
      position.undo_move();

      if (should_stop(nodes_searched)) break;

      if (score >= beta) {
        return beta;
      }

      alpha = std::max(score, alpha);
    }

    if (in_check && !has_legal_move) return -MATE_SCORE + ply_from_root;

    return alpha;
  }

  int move_order_score(Position& position, Move move, int ply_from_root) {
    const int base_score = 100'000;
    int score            = 0;

    if (!move.is_capture() && !move.is_promotion()) {
      if (bitboard::get_rank(move.target_square()) == 3 ||
          bitboard::get_rank(move.target_square()) == 4) {
        score += 50;
      }

      if (ply_from_root != 0 && ply_from_root < 128) {
        if (KillerTable[ply_from_root][0] == move)
          score += 600;
        else if (KillerTable[ply_from_root][1] == move)
          score += 500;
      }
    }
    if (move.is_promotion()) {
      score += base_score * 2 + engine::evaluate::piece_value(
                                  static_cast<PieceType>(move.promotion_piece()));
    }
    if (move.is_capture()) {
      int piece  = position.board[move.square()];
      int target = (static_cast<uint8_t>(move.flag()) & 0x1)
                   ? position.board[position.en_passant_square]
                   : position.board[move.target_square()];

      score += base_score +
               10 * engine::evaluate::piece_value(static_cast<PieceType>(target % 6)) -
               engine::evaluate::piece_value(static_cast<PieceType>(piece % 6));
    }

    return score;
  }

  int negamax(Position& position, int depth, int alpha, int beta, U64& nodes_searched,
    int ply_from_root) {

    ++nodes_searched;

    if (should_stop(nodes_searched)) return 0;

    if (depth == 0) {
      return engine::quiescence(position, alpha, beta, nodes_searched, ply_from_root + 1);
    }

    const int alpha_original = alpha;
    const int beta_original  = beta;

    const TTEntry& entry_original = TranspositionTable.load(position.hash_key);
    const TTBound tt_bound        = entry_original.bound();
    const int tt_score            = entry_original.score();
    const bool tt_hash_matches    = entry_original.is_valid(position);

    Move best_move{};
    if (entry_original.depth() >= depth && tt_hash_matches) {
      if (tt_bound == TTBound::EXACT) return tt_score;
      if (tt_bound == TTBound::LOWER && tt_score >= beta) return tt_score;
      if (tt_bound == TTBound::UPPER && tt_score <= alpha) return tt_score;
    }

    int score;
    bool has_legal_moves = false;
    MoveList legal_moves = moves::pseudo(position);

    bool is_first_move = true;

    for (size_t i = 0; i < legal_moves.size(); i++) {
      find_next_move(position, legal_moves, i, ply_from_root);
      const Move move = legal_moves[i];
      if (!position.make_move(move)) continue;

      has_legal_moves  = true;
      auto search_move = [&](int window_alpha, int window_beta) {
        return -negamax(position, depth - 1, -window_beta, -window_alpha, nodes_searched,
          ply_from_root + 1);
      };

      if (is_first_move) {
        // searches first move with full search window
        score         = search_move(alpha, beta);
        is_first_move = false;
      } else {
        // searches other moves with null search window
        score = search_move(alpha, alpha + 1);

        // If the null window fails high, a better move was found
        // re-search with full window
        if (score > alpha && score < beta) {
          score = search_move(alpha, beta);
        }
      }
      position.undo_move();

      if (engine::should_stop(nodes_searched)) return 0;

      if (score > alpha) {
        alpha     = score;
        best_move = move;
      }

      if (alpha >= beta) {
        if (!move.is_capture() && !move.is_promotion()) {
          KillerTable.push_back(ply_from_root, move);
        }

        TTEntry entry = {position.hash_key, best_move, alpha, depth, TTBound::LOWER};
        TranspositionTable.store(position.hash_key, entry.packed());
        break;
      }
    };

    // Handles Checkmates and stalemates

    if (!has_legal_moves) {
      U64 king            = position.piece_boards[KING + position.side_to_move * 6];
      PieceColor opponent = position.side_to_move == WHITE ? BLACK : WHITE;

      int terminal_score = position.is_square_attacked(bitboard::pop_lsb(king), opponent)
                           ? -MATE_SCORE + ply_from_root
                           : 0;

      TTEntry entry = {
        position.hash_key, best_move, terminal_score, depth, TTBound::EXACT};
      TranspositionTable.store(position.hash_key, entry.packed());
      return terminal_score;
    }

    const TTBound bound = alpha <= alpha_original ? TTBound::UPPER
                        : alpha >= beta_original  ? TTBound::LOWER
                                                  : TTBound::EXACT;

    TTEntry entry = {position.hash_key, best_move, alpha, depth, bound};
    TranspositionTable.store(position.hash_key, entry.packed());

    return alpha;
  }

  SearchResult search(Position& position) {
    auto start       = std::chrono::steady_clock::now();
    engine::deadline = start + MAX_SEARCH_TIME - SEARCH_TIME_MARGIN;

    engine::stop_search.store(false, std::memory_order_relaxed);

    MoveList legal_moves = moves::pseudo(position);

    U64 nodes_searched = 0;
    SearchResult completed_search;
    for (int depth = 1;; depth++) {
      if (depth_limit)
        if (depth > max_depth) break;

      KillerTable.clear();

      int alpha =
        (depth == 1) ? -MATE_SCORE : completed_search.best_score - SEARCH_MARGIN;
      int beta = (depth == 1) ? MATE_SCORE : completed_search.best_score + SEARCH_MARGIN;

      if (should_stop(nodes_searched)) break;

      while (true) {
        if (should_stop(nodes_searched)) break;

        int iter_best_score = -INF_SCORE;
        Move iter_best_move{0, 0};
        int iter_alpha = alpha;

        bool is_iter_first_move = true;

        for (size_t i = 0; i < legal_moves.size(); i++) {
          find_next_move(position, legal_moves, i);
          Move move = legal_moves[i];

          if (!position.make_move(move)) continue;
          int score;

          auto search_move = [&](int window_alpha, int window_beta) {
            return -negamax(
              position, depth - 1, -window_beta, -window_alpha, nodes_searched, 1);
          };
          if (is_iter_first_move) {
            // searches first move with full search window
            score              = search_move(iter_alpha, beta);
            is_iter_first_move = false;
          } else {
            // searches other moves with null search window
            score = search_move(iter_alpha, iter_alpha + 1);

            // If the null window fails high, a better move was found; re-search
            // with full window
            if (score > iter_alpha && score < beta) {
              score = search_move(iter_alpha, beta);
            }
          }

          position.undo_move();

          if (should_stop(nodes_searched)) break;

          if (score > iter_best_score) {
            iter_best_score = score;
            iter_best_move  = move;
          }

          iter_alpha = std::max(score, iter_alpha);

          if (should_stop(nodes_searched)) break;
        }

        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(
          std::chrono::steady_clock::now() - start)
                          .count();

        if (should_stop(nodes_searched)) {
          completed_search.nodes_searched = nodes_searched;
          completed_search.time_taken     = duration;
          break;
        }

        if (depth != 1 && iter_best_score <= alpha) {
          alpha = iter_best_score - SEARCH_MARGIN * 2;
          continue;
        }

        if (depth != 1 && iter_best_score >= beta) {
          beta = iter_best_score + SEARCH_MARGIN * 2;
          continue;
        }

        completed_search =
          SearchResult{iter_best_move, iter_best_score, depth, nodes_searched, duration};

        TTEntry root_entry = {
          position.hash_key, iter_best_move, iter_best_score, depth, TTBound::EXACT};
        TranspositionTable.store(position.hash_key, root_entry.packed());

        break;
      }
      if (should_stop(nodes_searched)) break;

      // uci::output_info(completed_search);
    }

    return completed_search;
  }
} // namespace engine
