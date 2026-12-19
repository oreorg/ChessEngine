
#include <chess/engine/cli.h>
#include <chess/engine/search.h>
#include <chess/engine/self_play.h>
#include <sstream>
#include <string>

namespace cli {
  void handle_cli_commands(std::istringstream& iss) {
    std::string command;
    if (iss >> command) {
      if (command == "self") {
        selfplay::start_gen();
      }
    }
  }
} // namespace cli
