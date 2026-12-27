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
#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "deadline.h"
#include "game_state.h"

// The layout itself if it is a file, and all layouts in it (*.lay) in alphabetical order if it is a
// directory. Throws std::invalid_argument if there are none.
std::vector<std::string> FindLayouts(const std::string& path, const bool withSubdirectories);

struct Interval {
    double low;
    double high;
};

// Where the real win rate is with a confidence of 95% (Wilson score interval), from 0 to 1
Interval WinRateInterval(const std::size_t won, const std::size_t games);

struct Score {
    std::size_t games = 0;
    std::size_t won = 0;
    std::size_t lost = 0;   // The others took too long.
    double points = 0;
    std::size_t moves = 0;
    double seconds = 0;          // How long Pac-man has thought about all moves
    double longestMove = 0;      // In seconds
    std::size_t lateMoves = 0;   // How many moves took longer than the time limit

    Score& operator+=(const Score& other);
};

// One Pac-man on one map against one kind of ghosts
struct Match {
    WorldState start;
    std::string ghosts;   // Both can have settings, see AgentSettings.
    std::string pacman;
};

struct BenchmarkSettings {
    std::size_t games = 1000;     // For each match
    std::size_t seed = 1000000;   // Far away from the seeds that people usually train with
    std::size_t jobs = 1;         // How many games to play at the same time

    // For each move. The results are not exactly the same every time if there is one, because
    // Pac-man thinks as much as the computer can do in this time.
    TimeLimit timeLimit {};
};

// Plays all matches and returns their scores in the same order. The same seed gives the same
// ghosts, no matter how many games are played at the same time. Every game has a new Pac-man, so
// that it does not depend on the games before. Throws std::invalid_argument if a name is unknown or
// a setting is wrong.
std::vector<Score> Play(const std::vector<Match>& matches, const BenchmarkSettings& settings);
