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
#include <chrono>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <unistd.h>
#include <vector>

#include "arguments.h"
#include "benchmark.h"
#include "game_config.h"
#include "ghost_factory.h"
#include "pacman_factory.h"

namespace {

constexpr const char* Usage
    = "Usage: compare [options] <layout> <pacman name>...\n"
      "Plays the same number of games with each Pac-man, and shows how many it wins. If the\n"
      "layout is a directory, it plays on all layouts in it and its subdirectories. Pac-men and\n"
      "ghosts can have settings, for example simulation:horizon=20,futures=50\n"
      "  -n <games>    how many games to play with each on every layout against all ghosts\n"
      "  -s <seed>     start of the random numbers. The same seed gives the same ghosts.\n"
      "  -g <ghosts>   who to play against. Repeat it to choose several. The default is all.\n"
      "  -j <jobs>     how many games to play at the same time. Use 1 to measure the time.\n"
      "  -t <limit>    how many ms Pac-man may think about a move. The default is no limit.\n"
      "  -c <config>   rules of the game\n"
      "  -v <steps>    how far Pac-man can see ghosts. The default is what the rules say.\n"
      "  -w <weights>  what the q_learning Pac-man has learned\n";

constexpr double Percent = 100.0;
constexpr double MillisecondsPerSecond = 1000.0;

constexpr int NameWidth = 24;
constexpr int GhostsWidth = 9;
constexpr int ResultWidth = 21;
constexpr int NumberWidth = 14;

// For example 84.7 (83.6 - 85.8)
std::string WinRate(const Score& score)
{
    const auto interval = WinRateInterval(score.won, score.games);
    std::ostringstream text;
    text << std::fixed << std::setprecision(1)
         << Percent * static_cast<double>(score.won) / static_cast<double>(score.games) << " ("
         << Percent * interval.low << " - " << Percent * interval.high << ")";

    return text.str();
}

std::string MapName(const std::string& layout, const std::string& directory)
{
    const std::filesystem::path path(layout);
    const bool isInDirectory = std::filesystem::is_directory(directory);

    return (isInDirectory ? path.lexically_relative(directory) : path.filename())
        .replace_extension()
        .string();
}

// How wide a column must be for the longest name in it
int Width(const std::vector<std::string>& names, const int smallest)
{
    std::size_t longest = 0;
    for (const auto& name : names)
        longest = std::max(longest, name.size());

    return std::max(static_cast<int>(longest) + 2, smallest);
}

void ShowTimes(const std::vector<std::string>& pacmen, const std::vector<Score>& totals)
{
    const auto nameWidth = Width(pacmen, NameWidth);
    std::cout << "\n"
              << std::left << std::setw(nameWidth) << "Pac-man" << std::right
              << std::setw(NumberWidth) << "ms per move" << std::setw(NumberWidth) << "longest move"
              << std::setw(NumberWidth) << "average score" << std::setw(NumberWidth) << "moves"
              << std::setw(NumberWidth) << "out of time" << std::setw(NumberWidth) << "late moves"
              << "\n";

    for (std::size_t i = 0; i < pacmen.size(); i++) {
        const auto& total = totals.at(i);
        const auto games = static_cast<double>(total.games);
        const auto moves = static_cast<double>(std::max<std::size_t>(total.moves, 1));
        std::cout << std::left << std::setw(nameWidth) << pacmen.at(i) << std::right << std::fixed
                  << std::setprecision(4) << std::setw(NumberWidth)
                  << MillisecondsPerSecond * total.seconds / moves << std::setprecision(1)
                  << std::setw(NumberWidth) << MillisecondsPerSecond * total.longestMove
                  << std::setprecision(0) << std::setw(NumberWidth) << total.points / games
                  << std::setw(NumberWidth) << moves / games << std::setw(NumberWidth)
                  << total.games - total.won - total.lost << std::setw(NumberWidth)
                  << total.lateMoves << "\n";
    }
}

}

int main(int argc, char** argv)
try {
    BenchmarkSettings settings;
    settings.jobs = std::max(std::thread::hardware_concurrency(), 1U);
    GameConfig config;
    std::vector<std::string> ghostNames;
    std::string weightsFile = "configs/q_learning_weights.txt";

    std::optional<std::size_t> sight;

    int option = 0;
    while ((option = getopt(argc, argv, "n:s:g:j:t:c:w:v:")) != -1) {
        if (option == 'n')
            settings.games = ToNumber(optarg);
        else if (option == 's')
            settings.seed = ToNumber(optarg);
        else if (option == 'g')
            ghostNames.emplace_back(optarg);
        else if (option == 'j')
            settings.jobs = ToNumber(optarg);
        else if (option == 't')
            settings.timeLimit = std::chrono::milliseconds(ToNumber(optarg));
        else if (option == 'c')
            config = LoadGameConfig(optarg);
        else if (option == 'v')
            sight = ToNumber(optarg);
        else if (option == 'w')
            weightsFile = optarg;
        else
            throw std::invalid_argument(Usage);
    }
    if (sight)
        config.sight = sight;
    auto pacmen = ArgumentsFrom(optind, argc, argv);
    if (pacmen.size() < 2 || settings.games == 0 || settings.jobs == 0)
        throw std::invalid_argument(Usage);
    const auto directory = pacmen.front();
    pacmen.erase(pacmen.begin());

    // Call RegisterPacman() and RegisterGhosts() here to add your own Pac-man and ghosts.
    RegisterTrainedPacmen(weightsFile, "configs/neural_network.bin",
                          "configs/memory_network.bin");
    RegisterLearnedGhosts("configs/ghost_weights.txt");

    if (ghostNames.empty())
        ghostNames = GhostNames();
    const auto ghostsWidth = Width(ghostNames, GhostsWidth);
    const auto resultWidth = Width(pacmen, ResultWidth);

    std::cout
        << "Games won in %, and in brackets where the real value is with a confidence of 95%\n\n"
        << std::left << std::setw(NameWidth) << "Map" << std::setw(ghostsWidth) << "Ghosts"
        << std::right;
    for (const auto& pacman : pacmen)
        std::cout << std::setw(resultWidth) << pacman;
    std::cout << std::endl;

    std::vector<Score> totals(pacmen.size());
    for (const auto& layout : FindLayouts(directory, true)) {
        const WorldState start(layout, config);
        for (const auto& ghosts : ghostNames) {
            std::vector<Match> matches;
            for (const auto& pacman : pacmen)
                matches.push_back({ start, ghosts, pacman });

            const auto scores = Play(matches, settings);
            std::cout << std::left << std::setw(NameWidth) << MapName(layout, directory)
                      << std::setw(ghostsWidth) << ghosts << std::right;
            for (std::size_t i = 0; i < scores.size(); i++) {
                std::cout << std::setw(resultWidth) << WinRate(scores.at(i));
                totals.at(i) += scores.at(i);
            }
            std::cout << std::endl;
        }
    }

    std::cout << std::left << std::setw(NameWidth + ghostsWidth) << "all" << std::right;
    for (const auto& total : totals)
        std::cout << std::setw(resultWidth) << WinRate(total);
    std::cout << "\n";
    ShowTimes(pacmen, totals);

    return EXIT_SUCCESS;
} catch (const std::exception& e) {
    std::cerr << "Error: " << e.what() << std::endl;
    return EXIT_FAILURE;
}
