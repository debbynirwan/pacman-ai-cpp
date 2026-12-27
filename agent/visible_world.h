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

#include "agent_impl.h"
#include "distances.h"
#include "game_state.h"

// If the rules limit how far Pac-man can see (GameConfig::sight), it does not know where all ghosts
// are. It always knows the maze, the food and the capsules. Ghosts see everything.

// True if Pac-man sees a ghost at this point. The distances are those from Pac-man.
bool CanSee(const GameConfig& config, const Distances& fromPacman, const Point& point);

// What Pac-man knows about the world: ghosts that it does not see are missing.
WorldState VisibleWorld(const WorldState& worldState);

// Tell Pac-man that a game starts, and ask it for its next move. Every game has to use these, so
// that Pac-man never gets to know more than it can see.
void StartPacman(AgentImpl& pacman, const WorldState& start, const TimeLimit& timeLimit);
Action PacmanAction(AgentImpl& pacman, const WorldState& worldState);
