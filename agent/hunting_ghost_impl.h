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

#include <random>
#include <vector>

#include "agent_impl.h"
#include "distances.h"

enum class Hunt {
    CHASE,   // Takes the shortest way to Pac-man
    AMBUSH   // Goes to one of Pac-man's ways out, so that several ghosts surround it
};

struct HuntingGhostSettings {
    // How often it makes the best move. It makes a random move otherwise, because nobody could win
    // against several ghosts that never make a mistake.
    double skill = 0.8;

    // How far away from Pac-man it waits in an ambush. It chases Pac-man if it is closer.
    int ambushDistance = 4;
};

// Hunts Pac-man, and runs away while it is scared.
class HuntingGhostImpl : public AgentImpl {
public:
    // The generator must live longer than the ghost.
    HuntingGhostImpl(const bool controlled, const Hunt hunt, std::mt19937& generator,
                     const HuntingGhostSettings& settings = HuntingGhostSettings());
    std::variant<Direction, Stop> GetAction(const WorldState& worldState,
                                            const std::size_t id) override;

private:
    Hunt m_hunt;
    std::mt19937* m_generator;
    HuntingGhostSettings m_settings;
    Maze m_maze;
    std::vector<Exit> m_exits;   // Of the current position, in random order
};
