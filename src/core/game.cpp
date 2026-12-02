#include <chess/core/game.h>
#include <random>

void Game::start() {
  std::mt19937 rng{std::random_device{}()};
  std::bernoulli_distribution choose_white(0.5);
  position = fen::parse(fen::STARTPOS);
  // player_color = choose_white(rng) ? WHITE : BLACK;
}