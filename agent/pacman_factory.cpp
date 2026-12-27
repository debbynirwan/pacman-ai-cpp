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
#include <map>
#include <stdexcept>

#include "names.h"
#include "nearest_food_pacman_impl.h"
#include "pacman_factory.h"
#include "random_pacman_impl.h"
#include "simulation_pacman_impl.h"
#include "tfd_pacman_impl.h"

namespace {

std::map<std::string, PacmanMaker>& Makers()
{
    static std::map<std::string, PacmanMaker> makers {
        {"nearest_food", [] { return std::make_unique<NearestFoodPacmanImpl>(true); }},
        {"random",       [] { return std::make_unique<RandomPacmanImpl>(true); }     },
        {"simulation",   [] { return std::make_unique<SimulationPacmanImpl>(true); } },
        {"tfd",          [] { return std::make_unique<TfdPacmanImpl>(true); }        },
    };

    return makers;
}

}

void RegisterPacman(const std::string& name, const PacmanMaker& maker)
{
    if (name.empty() || !Makers().insert({ ToLower(name), maker }).second)
        throw std::invalid_argument("Pac-man name is empty or already used: " + name);
}

std::vector<std::string> PacmanNames()
{
    std::vector<std::string> names;
    for (const auto& [name, maker] : Makers())
        names.push_back(name);

    return names;
}

std::unique_ptr<AgentImpl> MakePacman(const std::string& name)
{
    const auto maker = Makers().find(ToLower(name));

    return maker == Makers().end() ? nullptr : maker->second();
}
