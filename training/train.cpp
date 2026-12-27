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
#include <algorithm>
#include <cstdlib>
#include <exception>
#include <fstream>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <unistd.h>
#include <vector>

#include "arguments.h"
#include "benchmark.h"
#include "game_config.h"
#include "ghost_factory.h"
#include "training.h"

namespace {

constexpr const char* Usage
    = "Usage: train [options] <layout>... <weights>\n"
      "Plays many games, and writes what the q_learning Pac-man learns to a file. If a layout\n"
      "is a directory, it uses all layouts in it, but not those in its subdirectories.\n"
      "  -n <games>   how many games to play\n"
      "  -s <seed>    start of the random numbers. The same seed gives the same weights.\n"
      "  -c <config>  rules of the game\n"
      "  -g <ghosts>  who to play against\n";

constexpr std::size_t Percent = 100;

}

int main(int argc, char** argv)
try {
    TrainingSettings settings;
    std::mt19937::result_type seed = 1;
    GameConfig config;

    int option = 0;
    while ((option = getopt(argc, argv, "n:s:c:g:")) != -1) {
        if (option == 'n')
            settings.games = ToNumber(optarg);
        else if (option == 's')
            seed = ToNumber(optarg);
        else if (option == 'c')
            config = LoadGameConfig(optarg);
        else if (option == 'g')
            settings.ghosts = optarg;
        else
            throw std::invalid_argument(Usage);
    }
    const auto arguments = ArgumentsFrom(optind, argc, argv);
    if (arguments.size() < 2)
        throw std::invalid_argument(Usage);

    RegisterLearnedGhosts("configs/ghost_weights.txt");

    const std::string weightsFile = arguments.back();
    std::vector<WorldState> starts;
    for (std::size_t i = 0; i + 1 < arguments.size(); i++) {
        for (const auto& layout : FindLayouts(arguments.at(i), false))
            starts.emplace_back(layout, config);
    }

    // Shows how it gets better, about ten times.
    const auto block = std::max<std::size_t>(settings.games / 10, 1);
    std::size_t won = 0;
    const auto show = [&](const std::size_t game, const GameResult& result) {
        won += result.won ? 1 : 0;
        if ((game + 1) % block == 0) {
            std::cout << "Game " << game + 1 << ": won " << Percent * won / block
                      << "% of the last " << block << " games" << std::endl;
            won = 0;
        }
    };

    std::mt19937 generator(seed);
    const auto weights = Train(starts, settings, generator, show);

    std::ofstream file(weightsFile);
    WriteWeights(file, weights);
    file.close();
    if (!file)
        throw std::runtime_error("cannot write to " + weightsFile);

    std::cout << "\nWrote to " << weightsFile << ":\n";
    WriteWeights(std::cout, weights);

    return EXIT_SUCCESS;
} catch (const std::exception& e) {
    std::cerr << "Error: " << e.what() << std::endl;
    return EXIT_FAILURE;
}
