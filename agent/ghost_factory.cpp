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
#include "ghost_factory.h"

#include <stdexcept>
#include <utility>

#include "hunting_ghost_impl.h"
#include "names.h"
#include "random_ghost_impl.h"

namespace {

template <Hunt hunt>
std::unique_ptr<AgentImpl> MakeHunter(const std::size_t /*id*/, std::mt19937& generator)
{
    return std::make_unique<HuntingGhostImpl>(false, hunt, generator);
}

std::unique_ptr<AgentImpl> MakeRandom(const std::size_t /*id*/, std::mt19937& generator)
{
    return std::make_unique<RandomGhostImpl>(false, generator);
}

// Each ghost behaves differently from the one before.
std::unique_ptr<AgentImpl> MakeMixed(const std::size_t id, std::mt19937& generator)
{
    constexpr std::size_t kinds = 3;

    if (id % kinds == 1)
        return MakeHunter<Hunt::CHASE>(id, generator);
    if (id % kinds == 2)
        return MakeHunter<Hunt::AMBUSH>(id, generator);

    return MakeRandom(id, generator);
}

std::map<std::string, GhostMaker>& Makers()
{
    static std::map<std::string, GhostMaker> makers {
        {"ambush", MakeHunter<Hunt::AMBUSH>},
        {"chase",  MakeHunter<Hunt::CHASE> },
        {"mixed",  MakeMixed               },
        {"random", MakeRandom              },
    };

    return makers;
}

}

void RegisterGhosts(const std::string& name, const GhostMaker& maker)
{
    if (name.empty() || !Makers().insert({ ToLower(name), maker }).second)
        throw std::invalid_argument("ghosts name is empty or already used: " + name);
}

std::vector<std::string> GhostNames()
{
    std::vector<std::string> names;
    for (const auto& [name, maker] : Makers())
        names.push_back(name);

    return names;
}

Ghosts MakeGhosts(const std::string& name, const WorldState& worldState, std::mt19937& generator)
{
    const auto maker = Makers().find(ToLower(name));
    if (maker == Makers().end()) {
        std::string names;
        for (const auto& known : GhostNames())
            names += " " + known;
        throw std::invalid_argument("unknown ghosts name \"" + name + "\", choose one of:" + names);
    }

    Ghosts ghosts;
    for (const auto& [id, ghost] : worldState.ghosts)
        ghosts.insert({ id, maker->second(id, generator) });

    return ghosts;
}

AgentActions GhostActions(const Ghosts& ghosts, const WorldState& worldState)
{
    AgentActions actions;
    for (const auto& [id, ghost] : ghosts)
        actions.insert({ id, ghost->GetAction(worldState, id) });

    return actions;
}
