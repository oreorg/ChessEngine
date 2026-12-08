#pragma once

namespace uci {
  void call();
  void start_new_game();
  void ready_check();
  void stop_search();

  void update_position(std::istringstream &iss);
  void search(std::istringstream &iss);
  void handle_options(std::istringstream &iss);

  // Debug
  void perft(std::istringstream &iss);
  void output_info(SearchResult search_result);
} // namespace uci