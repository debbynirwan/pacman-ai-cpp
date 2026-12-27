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
#include <vector>

#include "agent.h"
#include "distances.h"
#include "game_state.h"
#include "q_learning_pacman_impl.h"

// In the order in which the neural network rates them
constexpr std::size_t ActionCount = 5;
const std::array<Action, ActionCount>& AllActions();

// Which of them are not blocked by a wall. Pac-man can always stop.
std::array<bool, ActionCount> PossibleActions(const WorldState& worldState);

// What the neural network sees. First there are pictures of what is around Pac-man, who is always
// in the center, so that the network does not have to learn the same again for every place:
//
//   walls, food, capsules, dangerous ghosts, scared ghosts, how near each point is, and how much
//   earlier than the ghosts Pac-man gets there
//
// Then there are the features of each action, see DescribeMove, and some numbers about the game.
constexpr int ViewRadius = 6;
constexpr std::size_t ViewWidth = 2 * ViewRadius + 1;
constexpr std::size_t ViewPictures = 7;
constexpr std::size_t ViewGameNumbers = 4;
constexpr std::size_t ViewSize
    = ViewPictures * ViewWidth * ViewWidth + ActionCount * FeatureCount + ViewGameNumbers;

// Use the same maze for all states, because this is faster.
std::vector<float> DescribeView(const WorldState& worldState, Maze& maze);
