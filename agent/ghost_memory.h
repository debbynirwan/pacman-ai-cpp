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
#include <map>
#include <optional>
#include <vector>

#include "distances.h"
#include "game_state.h"
#include "pacman_view.h"

// What Pac-man remembers about a ghost
struct RememberedGhost {
    bool seen = false;   // right now
    AgentStatus status = AgentStatus::NORMAL;

    // How likely it is at each point of the map, row by row. This is 1 for one of them if Pac-man
    // sees the ghost.
    std::vector<float> places;

    // How often it went towards Pac-man when it had the choice. The first ones are not real, so
    // that Pac-man does not judge too early.
    float approached = 1.0F;
    float choices = 2.0F;

    float Hunts() const { return approached / choices; }
};

// Remembers the ghosts that Pac-man no longer sees. After each move, they could have gone a step
// further, but they cannot be where Pac-man would see them.
class GhostMemory {
public:
    // Forgets everything. The map shows where all ghosts start.
    void Start(const WorldState& start);

    // Call this once for each state of the game, with only those ghosts that Pac-man sees.
    void Update(const WorldState& visible);

    const std::map<std::size_t, RememberedGhost>& Ghosts() const { return m_ghosts; }

private:
    std::size_t CountEaten(const WorldState& visible) const;
    void See(RememberedGhost& ghost, const Agent& now);
    void Guess(RememberedGhost& ghost, const WorldState& visible);
    void Spread(RememberedGhost& ghost);
    std::vector<float> NextToStart(const std::size_t id);
    std::vector<bool> GoesCloser(const Point& ghost);

    std::map<std::size_t, RememberedGhost> m_ghosts;
    std::map<std::size_t, Point> m_starts;
    std::optional<WorldState> m_previous;
    Maze m_maze;
};

// What a neural network with a memory sees: first the same as without one, see DescribeView. Then
// there are four more pictures:
//
//   how likely a dangerous ghost is there that Pac-man does not see, how likely Pac-man gets there
//   before all of them, where hunting ghosts are, and where scared ghosts are that it does not see
//
// The last numbers are how many dangerous and scared ghosts it does not see, and how far it sees.
constexpr std::size_t MemoryPictures = 4;
constexpr std::size_t MemoryNumbers = 3;
constexpr std::size_t MemoryViewSize
    = ViewSize + MemoryPictures * ViewWidth * ViewWidth + MemoryNumbers;

std::vector<float> DescribeMemory(const WorldState& visible, const GhostMemory& memory, Maze& maze);
