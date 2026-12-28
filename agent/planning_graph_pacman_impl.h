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

#include "agent_impl.h"
#include "distances.h"
#include "ghost_memory.h"

struct PlanningGraphPacmanSettings {
    // How many moves to plan ahead
    std::size_t horizon = 16;

    // How much a risk counts one move later in the plan, because Pac-man can still change the plan
    double riskDiscount = 0.9;

    // How much a plan is worth if it takes one move longer. Smaller values make Pac-man hurry.
    double patience = 0.97;

    // How fast Pac-man loses its patience while it does not eat, so that it takes more risk
    // instead of waiting forever.
    double hunger = 0.001;
};

// Decides what to do with a planning graph, like the planner Graphplan. The graph has a layer for
// each move, with everything that could be true after it:
//
//   where Pac-man could be, and whether it has eaten a capsule on the way
//   where the ghosts could be, and how likely that is
//
// Pac-man cannot be where a ghost must be, so these places are left out. Graphplan starts at the
// goal, and goes back through the layers to find the actions that lead there. Here, the goal is to
// eat, and then to survive until the last layer. If there is no safe plan, it takes the one that is
// most likely to work.
//
// Pac-man only does the first move, and then makes a new plan. It remembers how the ghosts moved
// and those that it no longer sees, see ghost_memory.h.
class PlanningGraphPacmanImpl : public AgentImpl {
public:
    PlanningGraphPacmanImpl(
        const bool controlled,
        const PlanningGraphPacmanSettings& settings = PlanningGraphPacmanSettings());

    // Forgets the game before.
    void StartGame(const WorldState& start, const std::size_t id,
                   const TimeLimit& timeLimit) override;
    std::variant<Direction, Stop> GetAction(const WorldState& worldState,
                                            const std::size_t id) override;

private:
    PlanningGraphPacmanSettings m_settings;
    GhostMemory m_memory;
    Maze m_maze;
    std::size_t m_food { 0 };   // How much there was before this move
    std::size_t m_movesWithoutFood { 0 };
};
