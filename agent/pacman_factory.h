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

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "agent_impl.h"
#include "agent_settings.h"

using PacmanMaker = std::function<std::unique_ptr<AgentImpl>()>;

// Makes a Pac-man that has settings. It has to read all of them.
using PacmanMakerWithSettings = std::function<std::unique_ptr<AgentImpl>(AgentSettings& settings)>;

// Adds your own Pac-man, so that it can be chosen by name on the command line. Names are not case
// sensitive. Throws std::invalid_argument if the name is empty, has a colon or is already used.
void RegisterPacman(const std::string& name, const PacmanMaker& maker);
void RegisterPacman(const std::string& name, const PacmanMakerWithSettings& maker);

// Adds the Pac-men that have learned something, and need files with what they have learned:
// q_learning with the setting "weights", and neural_network and memory with the setting "network".
// These are the files if they are not set.
void RegisterTrainedPacmen(const std::string& weightsFile, const std::string& networkFile,
                           const std::string& memoryNetworkFile);

// The names of all Pac-men that can be made, including the built-in ones.
std::vector<std::string> PacmanNames();

// Makes a Pac-man from its name and settings, see AgentSettings. Returns nullptr if there is no
// Pac-man with this name, and throws std::invalid_argument if the settings are wrong.
std::unique_ptr<AgentImpl> MakePacman(const std::string& description);
