#include <chess/core/move_generator.h>
#include <chess/core/position.h>
#include <chrono>
#include <mutex>
#include <sstream>
#include <thread>

std::mutex cout_mutex;

namespace Debugging {
  U64 count_nodes(Position &pos, int depth) {
    if (depth == 0) return 1ULL;
    MoveList move_list;
    moves::pseudo(pos, move_list);
    U64 nodes = 0;
    for (const auto move : move_list) {
      if (!pos.make_move(move)) continue;
      nodes += count_nodes(pos, depth - 1);
      pos.undo_move();
    }
    return nodes;
  }

  void perft(Position &pos, int depth) {
    if (depth == 0) return;

    U64 total_nodes = 0;

    MoveList psuedo_legal;
    moves::pseudo(pos, psuedo_legal);
    std::vector<Move> moves(psuedo_legal.begin(), psuedo_legal.end());
    std::vector<U64> results(psuedo_legal.size(), 0);
    std::vector<std::thread> workers;
    auto start = std::chrono::high_resolution_clock::now();

    for (size_t i = 0; i < moves.size(); i++) {
      workers.emplace_back([&, i] {
        Position worker_position = pos;
        if (worker_position.make_move(moves[i])) {
          results[i] = count_nodes(worker_position, depth - 1);
          worker_position.undo_move();
        }
      });
    }

    for (auto &worker : workers) {
      worker.join();
    }

    for (size_t i = 0; i < moves.size(); i++) {
      if (results[i] > 0) {
        std::string move_string = moves[i].to_string();
        std::ostringstream oss;
        oss << move_string << ": " << results[i] << std::endl;
        {
          std::lock_guard<std::mutex> lock(cout_mutex);
          std::cout << oss.str();
        }
      }
      total_nodes += results[i];
    }

    auto end = std::chrono::high_resolution_clock::now();

    // FIXED: Changed total duration to milliseconds as well, then converted to seconds for NPS
    auto duration_ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
    double duration_sec = duration_ms / 1000.0;

    std::cout << "\nTotal Nodes: " << total_nodes << "\nDepth: " << depth;
    std::cout << "\nTime: " << duration_sec << " sec (" << duration_ms << " ms)\n";

    if (duration_sec > 0.0) {
      std::cout << "NPS: " << (unsigned long long)(total_nodes / duration_sec) << "\n";
    }
  }
} // namespace Debugging