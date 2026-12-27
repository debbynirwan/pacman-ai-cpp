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
#include "agent_settings.h"
#include "game_rules.h"

// Makes the ghost with this id. All its random choices should come from the generator, so that the
// same seed gives the same game. The generator lives longer than the ghost.
//
// The simulation Pac-man also asks ghosts what they would do in games that it only imagines, and
// games in Python share their ghosts with their copies. If your ghosts remember something, these
// games get mixed up.
using GhostMaker
    = std::function<std::unique_ptr<AgentImpl>(const std::size_t id, std::mt19937& generator)>;

// Makes a ghost that has settings. It has to read all of them, no matter which id the ghost has.
using GhostMakerWithSettings = std::function<std::unique_ptr<AgentImpl>(
    const std::size_t id, std::mt19937& generator, AgentSettings& settings)>;

using Ghosts = std::map<std::size_t, std::unique_ptr<AgentImpl>>;

// Adds your own ghosts, so that they can be chosen by name on the command line. Names are not case
// sensitive. Throws std::invalid_argument if the name is empty, has a colon or is already used.
//
// Pac-man can know how predictable ghosts move, and simulate them. Choose Predictable::NO if it
// should not, or if they need too much time to think.
enum class Predictable { YES, NO };
void RegisterGhosts(const std::string& name, const GhostMaker& maker,
                    const Predictable predictable = Predictable::YES);
void RegisterGhosts(const std::string& name, const GhostMakerWithSettings& maker,
                    const Predictable predictable = Predictable::YES);

// Adds the ghosts that have learned something as "learned". This is the file with their weights if
// they do not have the setting "weights". They are not predictable.
void RegisterLearnedGhosts(const std::string& weightsFile);

// The names of all ghosts that can be made, including the built-in ones.
std::vector<std::string> GhostNames();

// The names of those that Pac-man can know
std::vector<std::string> PredictableGhostNames();

// Makes all ghosts of this world from their name and settings, see AgentSettings. The generator
// must live longer than they do. Throws std::invalid_argument if there are no ghosts with this
// name or the settings are wrong.
Ghosts MakeGhosts(const std::string& description, const WorldState& worldState,
                  std::mt19937& generator);

// Tells all ghosts that a new game starts.
void StartGame(const Ghosts& ghosts, const WorldState& start, const TimeLimit& timeLimit);

// What all ghosts want to do next
AgentActions GhostActions(const Ghosts& ghosts, const WorldState& worldState);
