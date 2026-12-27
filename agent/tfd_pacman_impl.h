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
#include <vector>

#include "agent_impl.h"

struct TfdPacmanSettings {
    // How many moves to plan ahead
    std::size_t horizon = 8;

    // How likely it may be to get caught during the plan. The next one is only tried if there is
    // no plan with the one before.
    std::vector<double> acceptableRisks { 0.05, 0.1, 0.2, 0.4 };

    // How much a risk counts one move later in the plan, because Pac-man can still change the plan
    double riskDiscount = 0.35;

    // How many moves to try for each acceptable risk. This limits the time needed for a decision.
    std::size_t maxTriedMoves = 200;

    // Try to get a capsule if a ghost is at most this far away
    int dangerDistance = 6;
};

// Decides what to do with the hierarchical planner tfd_cpp:
//
//   play    -> get a capsule, eat or escape, and then play again
//   go to   -> move closer to the target, and then go to the target again
//   move    -> the only action. It fails if it is too risky, so that the planner tries another way
//
// The planner only looks some moves ahead, and a new plan is made for every move, because nobody
// knows what the ghosts will do. The risk is estimated by assuming that ghosts move randomly. If
// there is no time left to plan, it makes the safest move.
class TfdPacmanImpl : public AgentImpl {
public:
    TfdPacmanImpl(const bool controlled, const TfdPacmanSettings& settings = TfdPacmanSettings());
    void StartGame(const WorldState& start, const std::size_t id,
                   const TimeLimit& timeLimit) override;
    std::variant<Direction, Stop> GetAction(const WorldState& worldState,
                                            const std::size_t id) override;

private:
    TfdPacmanSettings m_settings;
    TimeLimit m_timeLimit;
};
