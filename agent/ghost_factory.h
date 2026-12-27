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
#include <map>
#include <memory>
#include <random>
#include <string>
#include <vector>

#include "agent_impl.h"
#include "game_rules.h"

// Makes the ghost with this id. All its random choices should come from the generator, so that the
// same seed gives the same game. The generator lives longer than the ghost.
using GhostMaker
    = std::function<std::unique_ptr<AgentImpl>(const std::size_t id, std::mt19937& generator)>;

using Ghosts = std::map<std::size_t, std::unique_ptr<AgentImpl>>;

// Adds your own ghosts, so that they can be chosen by name on the command line. Names are not case
// sensitive. Throws std::invalid_argument if the name is empty or already used.
void RegisterGhosts(const std::string& name, const GhostMaker& maker);

// The names of all ghosts that can be made, including the built-in ones.
std::vector<std::string> GhostNames();

// Makes all ghosts of this world. The generator must live longer than they do. Throws
// std::invalid_argument if there are no ghosts with this name.
Ghosts MakeGhosts(const std::string& name, const WorldState& worldState, std::mt19937& generator);

// What all ghosts want to do next
AgentActions GhostActions(const Ghosts& ghosts, const WorldState& worldState);
