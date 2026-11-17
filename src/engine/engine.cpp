#include <algorithm>
#include <chess/core/move_generator.h>
#include <chess/core/position.h>
#include <chess/engine/engine.h>
#include <chess/engine/evaluation.h>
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
    score += base_score + 10 * get_piece_value(PAWN) - get_piece_value(PAWN);
  } else {
    int piece = position.board[move.square()];
    int target = position.board[move.target_square()];
    if (target != NO_PIECE_TYPE) {
      score += base_score + 10 * get_piece_value(static_cast<PieceType>(target % 6)) - get_piece_value(static_cast<PieceType>(piece % 6));
    }
  }

  return score;
}

int negamax(Position &position, int depth, int alpha, int beta, U64 &nodes_searched) {
  ++nodes_searched;
  if (depth == 0) {
    const int score = evaluate(position);
    return position.side_to_move == WHITE ? score : -score;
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
    score = -negamax(position, depth - 1, -beta, -alpha, nodes_searched);
    position.undo_move();

    if (score >= beta) {
      return beta;
    }
    alpha = std::max(score, alpha);
  };

  if (!has_legal_moves) {
    U64 king = position.piece_boards[KING + position.side_to_move * 6];
    PieceColor opponent = position.side_to_move == WHITE ? BLACK : WHITE;
    if (is_square_attacked(position, pop_lsb(king), opponent)) {
      return -MATE_SCORE + (MAX_DEPTH - depth);
    }
    return 0;
  }

  return alpha;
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
  std::vector<U64> worker_nodes(moves.size(), 0);

  auto start = std::chrono::high_resolution_clock::now();

  for (size_t i = 0; i < moves.size(); i++) {
    workers.emplace_back([&, i]() {
      Position worker_position = position;
      if (worker_position.make_move(moves[i])) {
        int score = -negamax(worker_position, MAX_DEPTH - 1, -beta, -alpha, worker_nodes[i]);
        worker_position.undo_move();
        scores[i] = score;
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
  int best_score = std::numeric_limits<int>::lowest();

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