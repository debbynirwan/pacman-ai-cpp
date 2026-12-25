/*
 * Copyright 2023 Debby Nirwan
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
#include <chrono>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <memory>
#include <random>
#include <stdexcept>
#include <string>
#include <unistd.h>

#include "arguments.h"
#include "game_config.h"
#include "pacman_factory.h"
#include "training.h"

namespace {

constexpr const char* Usage
    = "Usage: compare [options] <layout> <pacman name>...\n"
      "Plays the same number of games with each Pac-man, and shows how many it wins.\n"
      "  -n <games>    how many games to play with each\n"
      "  -s <seed>     start of the random numbers. The same seed gives the same ghosts.\n"
      "  -c <config>   rules of the game\n"
      "  -w <weights>  what the q_learning Pac-man has learned\n";

constexpr double Percent = 100.0;
constexpr double MillisecondsPerSecond = 1000.0;

constexpr std::size_t DefaultGames = 1000;
// Far away from the seeds that people usually train with
constexpr std::size_t DefaultSeed = 1000000;

struct Total {
    std::size_t games = 0;
    std::size_t won = 0;
    std::size_t lost = 0;
    double score = 0;
    double ticks = 0;
    double seconds = 0;
};

Total Play(const WorldState& start, const std::string& name, const std::size_t games,
           const std::size_t seed)
{
    const auto pacman = MakePacman(name);
    if (pacman == nullptr)
        throw std::invalid_argument("unknown pacman name \"" + name + "\"");

    Total total;
    total.games = games;
    const auto begin = std::chrono::steady_clock::now();
    for (std::size_t game = 0; game < games; game++) {
        // Every game has its own generator, so that it does not depend on the games before.
        std::mt19937 generator(static_cast<std::mt19937::result_type>(seed + game));
        const auto result = PlayGame(start, *pacman, generator);

        total.won += result.won ? 1 : 0;
        total.lost += result.lost ? 1 : 0;
        total.score += result.score;
        total.ticks += static_cast<double>(result.ticks);
    }
    total.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();

    return total;
}

void Show(const std::string& name, const Total& total)
{
    const auto games = static_cast<double>(total.games);
    std::cout << name << ": won " << total.won << " of " << total.games << " ("
              << Percent * static_cast<double>(total.won) / games << "%), lost " << total.lost
              << ", average score " << total.score / games << ", average ticks "
              << total.ticks / games << ", " << MillisecondsPerSecond * total.seconds / total.ticks
              << " ms per tick" << std::endl;
}

}

int main(int argc, char** argv)
try {
    std::size_t games = DefaultGames;
    std::size_t seed = DefaultSeed;
    GameConfig config;
    std::string weightsFile = "configs/q_learning_weights.txt";

    int option = 0;
    while ((option = getopt(argc, argv, "n:s:c:w:")) != -1) {
        if (option == 'n')
            games = ToNumber(optarg);
        else if (option == 's')
            seed = ToNumber(optarg);
        else if (option == 'c')
            config = LoadGameConfig(optarg);
        else if (option == 'w')
            weightsFile = optarg;
        else
            throw std::invalid_argument(Usage);
    }
    const auto arguments = ArgumentsFrom(optind, argc, argv);
    if (arguments.size() < 2 || games == 0)
        throw std::invalid_argument(Usage);

    // Call RegisterPacman() here to add your own Pac-man.
    RegisterPacman("q_learning", [&weightsFile] {
        return std::make_unique<QLearningPacmanImpl>(true, LoadWeights(weightsFile));
    });

    const WorldState start(arguments.front(), config);
    for (std::size_t i = 1; i < arguments.size(); i++)
        Show(arguments.at(i), Play(start, arguments.at(i), games, seed));

    return EXIT_SUCCESS;
} catch (const std::exception& e) {
    std::cerr << "Error: " << e.what() << std::endl;
    return EXIT_FAILURE;
}
