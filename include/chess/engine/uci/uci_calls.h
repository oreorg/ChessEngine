#pragma once

namespace uci {
  void call();
  void start_new_game();
  void ready_check();
  void update_position(std::istringstream &iss);
  void perft(std::istringstream &iss);
  void search();
  void stop_search();
} // namespace uci