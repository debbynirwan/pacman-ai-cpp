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
#include <cmath>
#include <cstdlib>
#include <exception>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>
#include <unistd.h>
#include <vector>

#include "arguments.h"
#include "benchmark.h"
#include "game_config.h"
#include "ghost_training.h"
#include "pacman_factory.h"

namespace {

constexpr const char* Usage
    = "Usage: train_ghosts [options] <layout>... <weights>\n"
      "Lets many teams of ghosts play, and writes what the best ones have learned to a file. If a\n"
      "layout is a directory, it uses all layouts in it, but not those in its subdirectories.\n"
      "  -n <games>        how many games each team plays in each generation\n"
      "  -i <generations>  how many generations of teams there are\n"
      "  -p <pacman>       who to learn from. Repeat it to choose several.\n"
      "  -s <seed>         start of the random numbers. The same seed gives the same weights.\n"
      "  -j <jobs>         how many games to play at the same time\n"
      "  -c <config>       rules of the game\n";

constexpr double Percent = 100.0;

}

int main(int argc, char** argv)
try {
    GhostTrainingSettings settings;
    settings.jobs = std::max(std::thread::hardware_concurrency(), 1U);
    GameConfig config;
    std::vector<std::string> pacmen;

    int option = 0;
    while ((option = getopt(argc, argv, "n:i:p:s:j:c:")) != -1) {
        if (option == 'n')
            settings.games = ToNumber(optarg);
        else if (option == 'i')
            settings.generations = ToNumber(optarg);
        else if (option == 'p')
            pacmen.emplace_back(optarg);
        else if (option == 's')
            settings.seed = ToNumber(optarg);
        else if (option == 'j')
            settings.jobs = ToNumber(optarg);
        else if (option == 'c')
            config = LoadGameConfig(optarg);
        else
            throw std::invalid_argument(Usage);
    }
    const auto arguments = ArgumentsFrom(optind, argc, argv);
    if (arguments.size() < 2)
        throw std::invalid_argument(Usage);
    if (!pacmen.empty())
        settings.pacmen = pacmen;

    RegisterTrainedPacmen("configs/q_learning_weights.txt", "configs/neural_network.bin",
                          "configs/memory_network.bin");

    const std::string weightsFile = arguments.back();
    std::vector<WorldState> starts;
    for (std::size_t i = 0; i + 1 < arguments.size(); i++) {
        for (const auto& layout : FindLayouts(arguments.at(i), false))
            starts.emplace_back(layout, config);
    }

    const auto weights = TrainGhosts(starts, settings, [](const GhostGeneration& generation) {
        std::cout << "Generation " << generation.number << ": Pac-man wins "
                  << std::lround(Percent * generation.pacmanWins)
                  << "% of the games against the best teams" << std::endl;
    });

    std::ofstream file(weightsFile);
    WriteGhostWeights(file, weights);
    file.close();
    if (!file)
        throw std::runtime_error("cannot write to " + weightsFile);

    std::cout << "\nWrote to " << weightsFile << ":\n";
    WriteGhostWeights(std::cout, weights);

    return EXIT_SUCCESS;
} catch (const std::exception& e) {
    std::cerr << "Error: " << e.what() << std::endl;
    return EXIT_FAILURE;
}
