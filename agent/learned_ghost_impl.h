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

#include <array>
#include <cstddef>
#include <iosfwd>
#include <random>
#include <string>
#include <vector>

#include "agent_impl.h"
#include "distances.h"

// What a ghost knows about a move. Every feature describes the world right after this ghost has
// moved, and before Pac-man and the other ghosts do. All of them are from 0 to 1.
enum class GhostFeature : std::size_t {
    CATCHES,          // The ghost is where Pac-man is.
    PACMAN_NEAR,      // 1 next to Pac-man, and less further away
    PACMAN_FAR,       // How many steps away Pac-man is, which also counts if it is not near
    ESCAPE_SPACE,     // How many points Pac-man can still reach before all ghosts
    ESCAPE_FOOD,      // How much food is there
    GUARDS_FOOD,      // 1 next to the food that is nearest to Pac-man, and less further away
    OTHERS_NEAR,      // 1 next to another ghost, and less further away
    RISKS_CAPSULE,    // The ghost and Pac-man are near, and so is a capsule.
    COUNT
};

constexpr std::size_t GhostFeatureCount = static_cast<std::size_t>(GhostFeature::COUNT);

using GhostFeatures = std::array<double, GhostFeatureCount>;
using GhostWeights = std::array<double, GhostFeatureCount>;

// This is faster if you use the same maze again for other moves and states.
GhostFeatures DescribeGhostMove(const WorldState& worldState, const std::size_t id,
                                const Direction& direction, Maze& maze);

// See named_weights.h
void WriteGhostWeights(std::ostream& os, const GhostWeights& weights);
GhostWeights ReadGhostWeights(std::istream& is);
GhostWeights LoadGhostWeights(const std::string& fileName);

// Makes the move for which the sum of all features multiplied by their weights is the highest. All
// ghosts have learned the same weights together, see ghost_training.h. It runs away while it is
// scared.
class LearnedGhostImpl : public AgentImpl {
public:
    // It makes the best move this often, and a random one otherwise. The generator must live longer
    // than the ghost.
    LearnedGhostImpl(const bool controlled, const GhostWeights& weights, const double skill,
                     std::mt19937& generator);
    std::variant<Direction, Stop> GetAction(const WorldState& worldState,
                                            const std::size_t id) override;

private:
    GhostWeights m_weights;
    double m_skill;
    std::mt19937* m_generator;
    Maze m_maze;
    std::vector<Exit> m_exits;   // Of the current position, in random order
};
