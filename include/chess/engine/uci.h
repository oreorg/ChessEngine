#pragma once
#include <chess/engine/search.h>
#include <sstream>
#include <string_view>

namespace uci {

  Move parse_move(Position& position, std::string);
  void handle_uci_commands(std::istringstream& iss, bool& uci_mode);
  void call();
  void start_new_game();
  void ready_check();
  void stop_search();

  void update_position(std::istringstream& iss);
  void update_position(std::string_view);

  void search(std::istringstream& iss);
  void handle_options(std::istringstream& iss);

  // Debug
  void output_info(SearchResult search_result);
  void perft(std::istringstream& iss);
} // namespace uci
