#include <algorithm>
#include <chess/core/move_generator.h>
#include <chess/core/position.h>
#include <chess/engine/evaluation.h>
#include <chess/engine/search.h>
#include <chess/engine/transposition_table.h>
#include <format>
#include <iostream>
#include <limits>
#include <random>
#include <thread>
#include <vector>
namespace engine {
  int quiescence(Position &position, int alpha, int beta) {
    MoveList move_list = moves::pseudo(position);
    int best_score = position.side_to_move == WHITE ? eval(position) : -eval(position);

    if (best_score >= beta) return beta;
    alpha = std::max(best_score, alpha);

    std::sort(move_list.begin(), move_list.end(),
              [&position](Move a, Move b) { return engine::move_order_score(position, a) > engine::move_order_score(position, b); });

    for (const Move move : move_list) {
      if (!move.is_capture() && !move.is_promotion()) continue;
      if (!position.make_move(move)) continue;
      const int score = -quiescence(position, -beta, -alpha);
      position.undo_move();

      if (score >= beta) return beta;
      best_score = std::max(score, best_score);
      alpha = std::max(score, alpha);
    }
    return best_score;
  }

  int move_order_score(Position &position, Move move, Move tt_move) {
    const int base_score = 100'000;
    int score = 0;

    if (!move.is_capture() && !move.is_promotion()) {
      if (bitboard::get_rank(move.target_square()) == 3 || bitboard::get_rank(move.target_square()) == 4) {
        score += 50;
      }
    }

    if (tt_move == move) {
      score += base_score * 10;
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
    const U64 key = position.hash_key;
    const std::size_t index = key % engine::global_tt.size();

    const TTEntry &entry_original = TTEntry{engine::global_tt[index].load(std::memory_order_relaxed)};
    const TTBound tt_bound = entry_original.bound();
    const int tt_score = entry_original.score();
    const bool tt_hash_matches = entry_original.hash() == TTEntry::hash_signature(key);
    const Move tt_move = tt_hash_matches ? entry_original.best_move() : Move{0, 0};

    int best_score = -MATE_SCORE;
    Move best_move{};
    if (tt_score != 0) {
      if (entry_original.depth() >= depth && tt_hash_matches) {
        if (tt_bound == TTBound::EXACT) return tt_score;
        if (tt_bound == TTBound::LOWER && tt_score >= beta) return tt_score;
        if (tt_bound == TTBound::UPPER && tt_score <= alpha) return tt_score;
      }
    }

    int score;
    bool has_legal_moves = false;
    MoveList legal_moves = moves::pseudo(position);

    ++nodes_searched;
    std::sort(legal_moves.begin(), legal_moves.end(),
              [&](Move a, Move b) { return move_order_score(position, a, tt_move) > move_order_score(position, b, tt_move); });

    for (size_t i = 0; i < legal_moves.size(); i++) {
      const Move move = legal_moves[i];
      if (!position.make_move(move)) continue;

      has_legal_moves = true;
      score = position.is_draw() ? 0 : -negamax(position, depth - 1, -beta, -alpha, nodes_searched);
      position.undo_move();
      if (engine::stop_search.load(std::memory_order_relaxed)) return 0;

      if (score > best_score) {
        best_score = score;
        best_move = move;
      }

      alpha = std::max(score, alpha);

      if (score >= beta) {
        TTEntry entry = {key, best_move, best_score, depth, TTBound::LOWER};
        engine::global_tt[index].store(entry.get_data(), std::memory_order_relaxed);
        return beta;
      }
    };

    if (!has_legal_moves) {
      U64 king = position.piece_boards[KING + position.side_to_move * 6];
      PieceColor opponent = position.side_to_move == WHITE ? BLACK : WHITE;

      int terminal_score = position.is_square_attacked(bitboard::pop_lsb(king), opponent) ? -MATE_SCORE + (MAX_DEPTH - depth) : 0;
      TTEntry entry = {key, best_move, terminal_score, depth, TTBound::EXACT};
      engine::global_tt[index].store(entry.get_data(), std::memory_order_relaxed);
      return terminal_score;
    }

    // clang-format off
  const TTBound bound = best_score <= alpha_original ? TTBound::UPPER :
                        best_score >= beta_original  ? TTBound::LOWER :
                                                       TTBound::EXACT ;
    // clang-format on
    TTEntry entry = {key, best_move, best_score, depth, bound};
    engine::global_tt[index].store(entry.get_data(), std::memory_order_relaxed);

    return best_score;
  }

  Move search() {
    engine::stop_search.store(false, std::memory_order_relaxed);
    MoveList legal_moves = moves::pseudo(engine::position);

    int alpha = -MATE_SCORE;
    int beta = MATE_SCORE;
    std::vector<std::thread> workers = {};

    const size_t workers_count = std::min(engine::device_threads, legal_moves.size());
    std::vector<U64> worker_nodes(workers_count, 0);
    std::vector<SearchResult> search_results(workers_count);

    SearchResult best_search;

    auto start = std::chrono::steady_clock::now();

    engine::deadline = start + MAX_SEARCH_TIME;

    std::sort(legal_moves.begin(), legal_moves.end(),
              [](Move a, Move b) { return move_order_score(engine::position, a) > move_order_score(engine::position, b); });

    for (size_t worker = 0; worker < workers_count; worker++) {
      workers.emplace_back([&, worker]() {
        Position worker_position = engine::position;
        std::chrono::steady_clock::duration previous_iteration_time{};
        for (int depth = 1;; depth++) {

          auto local_start = std::chrono::steady_clock::now();
          int local_best_score = std::numeric_limits<int>::lowest();
          Move local_best_move{0, 0};

          bool completed_depth = true;

          for (size_t i = 0; i < legal_moves.size(); i += 1) {
            Move move = legal_moves[i];

            if (engine::stop_search.load(std::memory_order_relaxed)) {
              completed_depth = false;
              break;
            }
            if (!worker_position.make_move(move)) continue;
            const int score = -negamax(worker_position, depth - 1, -beta, -alpha, worker_nodes[worker]);
            worker_position.undo_move();

            if (engine::stop_search.load(std::memory_order_relaxed)) {
              completed_depth = false;
              break;
            }

            if (score > local_best_score) {
              local_best_score = score;
              local_best_move = move;
            }
          }
          const auto now = std::chrono::steady_clock::now();
          const auto iteration_time = now - local_start;
          search_results[worker].last_iteration_time = std::chrono::duration_cast<std::chrono::milliseconds>(iteration_time).count();

          if (completed_depth) {
            search_results[worker].best_score = local_best_score;
            search_results[worker].best_move = local_best_move;
            search_results[worker].depth = depth;
          }

          if (!completed_depth) break;

          if (previous_iteration_time > std::chrono::steady_clock::duration::zero()) {
            const double growth =
                std::max(1.0, static_cast<double>(iteration_time.count()) / static_cast<double>(previous_iteration_time.count()));
            const auto expected_time = iteration_time * growth * 1.2;
            if (expected_time >= engine::deadline - now) break;
          }

          previous_iteration_time = iteration_time;
          if (now >= engine::deadline) {
            break;
          }
        }
      });
    }
    for (auto &worker : workers) {
      worker.join();
    }

    std::sort(search_results.begin(), search_results.end(), [](SearchResult a, SearchResult b) {
      if (a.depth != b.depth) return a.depth > b.depth;
      return a.best_score > b.best_score;
    });

    best_search = search_results[0];

    int best_score = best_search.best_score;
    int depth = best_search.depth;

    U64 nodes_searched = 0;
    for (const U64 nodes : worker_nodes) {
      nodes_searched += nodes;
    }

    auto end = std::chrono::steady_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
    std::string info = std::format("info depth {} score cp {} nodes {} time {}", depth, best_score, nodes_searched, duration);
    std::cout << info << std::endl;
    return search_results[0].best_move;
  }
} // namespace engine
