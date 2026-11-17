#include <algorithm>
#include <chess/core/move_generator.h>
#include <chess/core/position.h>
#include <chess/engine/engine.h>
#include <chess/engine/evaluation.h>
#include <chess/engine/transposition_table.h>
#include <iostream>
#include <limits>
#include <random>
#include <thread>
#include <vector>

int move_order_score(Position &position, Move move) {
  const int base_score = 100'000;
  int score = 0;
  if (move.type() == PROMOTION) {
    score += base_score * 2 + get_piece_value(static_cast<PieceType>(move.extra() + 1));
  }
  if (move.type() == EN_PASSANT) {
    score += base_score;
  } else {
    int piece = position.board[move.square()];
    int target = position.board[move.target_square()];
    if (target != NO_PIECE_TYPE) {
      score += base_score + 10 * get_piece_value(static_cast<PieceType>(target % 6)) - get_piece_value(static_cast<PieceType>(piece % 6));
    }
  }

  return score;
}

int Engine::negamax(Position &position, int depth, int alpha, int beta, U64 &nodes_searched, std::vector<TTEntry> &worker_table) {
  ++nodes_searched;
  if (depth == 0) {
    const int score = evaluate(position);
    return position.side_to_move == WHITE ? score : -score;
  }

  const int alpha_original = alpha;
  const int beta_original = beta;
  const U64 key = position.hash_key;
  const std::size_t index = key % worker_table.size();
  const TTEntry &entry = worker_table[index];
  int best_score = -MATE_SCORE;
  Move best_move{};

  if (entry.valid && entry.hash_key == key && entry.depth >= depth) {
    if (entry.bound == TTBound::EXACT) return entry.score;
    if (entry.bound == TTBound::LOWER && entry.score >= beta) return entry.score;
    if (entry.bound == TTBound::UPPER && entry.score <= alpha) return entry.score;
  }

  int score;
  bool has_legal_moves = false;
  MoveList legal_moves;
  generate_pseudo_legal_moves(position, legal_moves);

  std::sort(legal_moves.begin(), legal_moves.end(),
            [&](Move a, Move b) { return move_order_score(position, a) > move_order_score(position, b); });

  for (const auto move : legal_moves) {
    if (!position.make_move(move)) continue;
    has_legal_moves = true;
    score = -negamax(position, depth - 1, -beta, -alpha, nodes_searched, worker_table);
    position.undo_move();

    if (score > best_score) {
      best_score = score;
      best_move = move;
    }

    alpha = std::max(score, alpha);

    if (alpha >= beta) {
      worker_table[index] = {true, key, best_move, depth, best_score, TTBound::LOWER};
      return best_score;
    }
  };

  if (!has_legal_moves) {
    U64 king = position.piece_boards[KING + position.side_to_move * 6];
    PieceColor opponent = position.side_to_move == WHITE ? BLACK : WHITE;

    const int terminal_score = is_square_attacked(position, pop_lsb(king), opponent) ? -MATE_SCORE + (MAX_DEPTH - depth) : 0;
    worker_table[index] = {true, key, Move{}, depth, terminal_score, TTBound::EXACT};
    return terminal_score;
  }

  // clang-format off
    const TTBound bound = best_score <= alpha_original ? TTBound::UPPER :
                          best_score >= beta_original  ? TTBound::LOWER :
                                                         TTBound::EXACT;
  // clang-format on

  worker_table[index] = {true, key, best_move, depth, best_score, bound};

  return best_score;
}

std::optional<Move> Engine::find_best_move(Position &position) {
  MoveList legal_moves;
  generate_pseudo_legal_moves(position, legal_moves);

  int alpha = -MATE_SCORE;
  int beta = MATE_SCORE;
  Move best_move = Move(0, 0);

  std::vector<std::thread> workers = {};
  std::vector<Move> moves(legal_moves.begin(), legal_moves.end());
  std::vector<int> scores(moves.size(), std::numeric_limits<int>::lowest());

  const size_t workers_count = std::min(device_threads, moves.size());
  std::vector<U64> worker_nodes(workers_count, 0);
  std::vector<std::vector<TTEntry>> worker_tables(workers_count, std::vector<TTEntry>(tt_size / sizeof(TTEntry)));

  int best_score = std::numeric_limits<int>::lowest();

  auto start = std::chrono::high_resolution_clock::now();
  std::atomic<size_t> next_move{0};
  for (size_t worker = 0; worker < workers_count; worker++) {
    workers.emplace_back([&, worker]() {
      auto &tt = worker_tables[worker];
      while (true) {
        const auto i = next_move.fetch_add(1);
        if (i >= moves.size()) break;

        Position worker_position = position;
        if (!worker_position.make_move(moves[i])) continue;

        scores[i] = -negamax(worker_position, MAX_DEPTH - 1, -beta, -alpha, worker_nodes[worker], tt);
      }
    });
  }

  for (auto &worker : workers) {
    worker.join();
  }
  U64 nodes_searched = 0;
  for (const U64 nodes : worker_nodes) {
    nodes_searched += nodes;
  }

  for (size_t i = 0; i < scores.size(); i++) {
    if (scores[i] > best_score) {
      best_score = scores[i];
      best_move = moves[i];
    }
  }

  if (best_score == std::numeric_limits<int>::lowest()) return std::nullopt;
  auto end = std::chrono::high_resolution_clock::now();
  auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
  std::cout << "best score: " << best_score << ", best move: " << best_move.to_string() << ", positions searched: " << nodes_searched
            << ", time taken: " << duration << " ms" << std::endl;

  return best_move;
}