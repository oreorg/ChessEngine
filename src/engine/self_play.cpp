#include "chess/core/fen.h"
#include "chess/core/move.h"
#include "chess/core/types.h"
#include <atomic>
#include <chess/core/position.h>
#include <chess/engine/search.h>
#include <chess/engine/self_play.h>
#include <chess/engine/uci.h>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <pthread.h>
#include <random>
#include <sstream>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>

std::vector<std::string> openings;
bool has_loaded = false;

constexpr uint64_t splitmix64(uint64_t seed) {
  seed += 0x9E3779B97F4A7C15ULL;
  seed = (seed ^ (seed >> 30)) * 0xBF58476D1CE4E5B9ULL;
  seed = (seed ^ (seed >> 27)) * 0x94D049BB133111EBULL;
  return seed ^ (seed >> 31);
}

uint64_t resolve_base_seed() {
  std::random_device rd;
  uint64_t hi = (static_cast<uint64_t>(rd()) << 32) ^ rd();
  uint64_t lo = (static_cast<uint64_t>(rd()) << 32) ^ rd();
  return splitmix64(hi ^ (lo + 0x9E3779B97F4A7C15ULL));
}

std::filesystem::path create_next_run_dir(
  const std::filesystem::path& base_dir = "selfplay_data") {
  std::filesystem::create_directories(base_dir);

  uint64_t run_num = 1;
  std::filesystem::path run_dir;

  while (true) {
    run_dir = base_dir / ("run" + std::to_string(run_num));
    // create_directory returns true ONLY if it newly created the folder
    if (std::filesystem::create_directory(run_dir)) {
      return run_dir;
    }
    ++run_num;
  }
}

namespace selfplay {

  void flush_buffer(const std::filesystem::path& path, std::vector<Record>& buf) {
    if (buf.empty()) return;
    std::ofstream outFile(path, std::ios::binary | std::ios::app);
    outFile.write(
      reinterpret_cast<const char*>(buf.data()), buf.size() * sizeof(selfplay::Record));
    outFile.flush();
    std::cout << "[DEBUG] flushed " << buf.size() << " positions" << std::endl;
    buf.clear();
  }

  void load_openings() {
    if (has_loaded) return;
    std::ifstream file("opening_uci.txt");
    if (!file.is_open()) {
      std::cerr << "[ERROR] Failed to open opening_uci.txt" << std::endl;
      return;
    }
    std::string line;
    while (std::getline(file, line)) {
      if (!line.empty() && line.back() == '\r') {
        line.pop_back();
      }
      if (line.empty()) continue;
      openings.push_back(line);
    }
    has_loaded = true;
  }

  MoveList select_random_opening(std::mt19937_64& rng) {
    if (openings.empty()) return {};
    std::uniform_int_distribution<std::size_t> dist(0, openings.size() - 1);
    std::uniform_int_distribution<std::size_t> max_ply_dist(0, 16);

    size_t max_ply         = max_ply_dist(rng);
    size_t chosen_position = dist(rng);
    std::string open       = openings[chosen_position];
    std::istringstream open_iss(open);
    std::string move_string;

    MoveList moves_list{};
    Position position = fen::parse(fen::STARTPOS); // needed for uci move parse

    while (moves_list.size() < max_ply && open_iss >> move_string) {
      Move move = uci::parse_move(position, move_string);
      position.make_move(move);
      moves_list.push_back(move);
    }
    return moves_list;
  }

  void start_gen() {
    load_openings();
    engine::max_nodes = 5000;

    GenConfig cfg;
    cfg.out_dir = create_next_run_dir("selfplay_data");

    if (std::thread::hardware_concurrency() != 0) {
      cfg.threads = std::thread::hardware_concurrency();
    }

    std::vector<std::jthread> workers;
    workers.reserve(cfg.threads);

    std::atomic<uint64_t> total_positions = 0;
    std::atomic<uint64_t> total_games     = 0;

    for (int i = 0; i < cfg.threads; i++) {
      workers.emplace_back(
        worker_loop, i, std::cref(cfg), std::ref(total_positions), std::ref(total_games));
    }
    std::cout << "Generating data... Press Enter to stop and flush.\n";
    std::cin.get();
  }

  void worker_loop(std::stop_token stoken, int tid, const GenConfig& cfg,
    std::atomic<uint64_t>& total_positions, std::atomic<uint64_t>& total_games) {
    std::vector<Record> shard_buf{};
    std::vector<Record> game_buf{};
    shard_buf.reserve(32768);
    game_buf.reserve(256);

    const auto shard_path = cfg.out_dir / ("shard_" + std::to_string(tid) + ".bin");
    std::ofstream(shard_path, std::ios::binary | std::ios::trunc).close();

    std::mt19937_64 rng(resolve_base_seed() ^ splitmix64(static_cast<uint64_t>(tid)));

    // flushes based on time taken
    const auto FLUSH_INTERVAL = std::chrono::minutes(10);
    auto last_flush           = std::chrono::steady_clock::now();

    while (!stoken.stop_requested()) {
      total_games.fetch_add(1, std::memory_order_relaxed);

      MoveList opening_list = select_random_opening(rng);
      Position position     = fen::parse(fen::STARTPOS);
      size_t moves_chosen   = 0;
      int game_result       = 1;

      while (true) {
        if (moves_chosen < opening_list.size()) {
          Move move = opening_list[moves_chosen];
          position.make_move(move);
          moves_chosen += 1;
          continue;
        }
        SearchResult search_result = engine::search(position);
        Move move                  = search_result.best_move;
        int score_from_white = position.side_to_move == WHITE ? search_result.best_score
                                                              : -search_result.best_score;

        selfplay::Record record{};
        record.occupancies = position.occupancies[BOTH];
        record.score       = static_cast<int16_t>(score_from_white);
        record.pads[0]     = position.side_to_move;

        int n_pieces = 0;
        // TODO: Replace full 64-square scan with incremental updates on make/unmake move.

        for (int square = SQ_A1; square <= SQ_H8; square++) {
          int index = position.board[square];
          if (index == NO_PIECE_TYPE) continue;
          record.pieces[n_pieces / 2] |= (n_pieces & 1) == 0
                                         ? static_cast<uint8_t>(index) << 4
                                         : static_cast<uint8_t>(index);
          n_pieces++;
        }
        const uint64_t (&piece_boards)[12] = position.piece_boards;
        const PieceColor& side_to_move     = position.side_to_move;

        U64 king            = piece_boards[KING + side_to_move * 6];
        PieceColor opponent = side_to_move == WHITE ? BLACK : WHITE;
        bool in_check = position.is_square_attacked(bitboard::pop_lsb(king), opponent);

        // Saving only if its a quiet moves to make neural network stable
        if (move != Move(0, 0)) {
          if (!move.is_capture() && !move.is_promotion() && !in_check &&
              std::abs(score_from_white) < 10000) {
            game_buf.push_back(record);
            total_positions.fetch_add(1, std::memory_order_relaxed);
          }
        }

        // 2 = White win, 0 = Black win, 1 = stalemate
        if (!position.make_move(move)) {
          if (in_check) game_result = side_to_move == WHITE ? 0 : 2; // The losing side
          break;
        } else if (position.is_draw()) {
          break;
        }
      }

      for (selfplay::Record& r : game_buf) {
        r.result = game_result;
      }

      shard_buf.insert(shard_buf.end(), game_buf.begin(), game_buf.end());
      game_buf.clear();

      auto now = std::chrono::steady_clock::now();
      if (!shard_buf.empty() &&
          (now - last_flush >= FLUSH_INTERVAL || shard_buf.size() >= 32768)) {
        last_flush = now;
        flush_buffer(shard_path, shard_buf);
      }
    }

    flush_buffer(shard_path, shard_buf);
  }
} // namespace selfplay
