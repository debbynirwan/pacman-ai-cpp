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
#include <functional>
#include <string>
#include <vector>

#include "game_state.h"
#include "learned_ghost_impl.h"

struct GhostTrainingSettings {
    // Who the ghosts learn to catch. All of them count the same.
    std::vector<std::string> pacmen { "nearest_food", "tfd", "q_learning", "neural_network" };

    std::size_t generations = 16;
    std::size_t teams = 30;   // How many different weights to try in each generation
    std::size_t best = 6;     // How many of them the next generation learns from
    std::size_t games = 120;  // How many games each team plays, against all Pac-men on all maps

    double skill = 0.8;       // How often the ghosts make their best move
    std::size_t seed = 1;
    std::size_t jobs = 1;     // How many games to play at the same time
};

struct GhostGeneration {
    std::size_t number;
    GhostWeights weights;   // What the ghosts have learned until now
    double pacmanWins;      // How many games Pac-man has won against the best teams, from 0 to 1
};

// Learns the weights by evolution, which is called the cross-entropy method: many teams with
// slightly different weights play the same games, and the best teams become the center of the next
// generation. A team is good if Pac-man wins few games and eats little food. Ghosts neither get
// to know the rules nor how Pac-man thinks. Throws std::invalid_argument if there is nothing to
// play or a name is unknown.
GhostWeights TrainGhosts(const std::vector<WorldState>& starts,
                         const GhostTrainingSettings& settings,
                         const std::function<void(const GhostGeneration&)>& onGeneration = {});
