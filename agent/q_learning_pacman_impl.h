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
#include <string>

#include "agent_impl.h"
#include "distances.h"

// What Pac-man knows about a move. Every feature describes the world right after Pac-man has moved
// and before the ghosts do. Where scared ghosts are is not one of them, because Pac-man lost more
// games when it learned to chase them.
enum class Feature : std::size_t {
    CAUGHT,   // Pac-man ran into a ghost
    EATS_FOOD,
    EATS_CAPSULE,
    EATS_GHOST,
    FOOD_NEAR,      // 1 next to the nearest food, and less further away
    CAPSULE_NEAR,   // the same for the nearest capsule, but only if a dangerous ghost is near
    GHOST_1_AWAY,   // how many dangerous ghosts are this many moves away
    GHOST_2_AWAY,
    GHOST_3_AWAY,
    GHOST_4_AWAY,
    GHOST_5_AWAY,
    BLOCKED,   // the share of ways out that soon lead to a dangerous ghost
    TRAPPED,   // 1 if ghosts can cut off all ways out, and less if there is more space
    STOPS,
    COUNT
};

constexpr std::size_t FeatureCount = static_cast<std::size_t>(Feature::COUNT);

using Features = std::array<double, FeatureCount>;
using Weights = std::array<double, FeatureCount>;

// This is faster if you use the same maze again for other moves and states.
Features DescribeMove(const WorldState& worldState, const Action& action);
Features DescribeMove(const WorldState& worldState, const Action& action, Maze& maze);

// How good Pac-man thinks a move is: the sum of all features multiplied by their weights
double Value(const Features& features, const Weights& weights);

// One line for each weight: its name, a colon and the value. Reading throws std::invalid_argument
// if a weight is missing, unknown or not a number.
void WriteWeights(std::ostream& os, const Weights& weights);
Weights ReadWeights(std::istream& is);

// Throws std::invalid_argument if the file cannot be read.
Weights LoadWeights(const std::string& fileName);

// Makes the move with the highest value. The weights are learned by playing many games, see
// training.h.
class QLearningPacmanImpl : public AgentImpl {
public:
    QLearningPacmanImpl(const bool controlled, const Weights& weights);
    std::variant<Direction, Stop> GetAction(const WorldState& worldState,
                                            const std::size_t id) override;

private:
    Weights m_weights;
    Maze m_maze;
};
