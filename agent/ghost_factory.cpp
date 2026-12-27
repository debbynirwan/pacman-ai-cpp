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
#include "learned_ghost_impl.h"
#include "names.h"
#include "random_ghost_impl.h"

namespace {

double ReadSkill(AgentSettings& settings)
{
    double skill = HuntingGhostSettings().skill;
    settings.Read("skill", skill);
    if (skill < 0.0 || skill > 1.0)
        throw std::invalid_argument("the skill of ghosts must be from 0 to 1");

    return skill;
}

HuntingGhostSettings ReadHuntingSettings(AgentSettings& settings)
{
    HuntingGhostSettings values;
    values.skill = ReadSkill(settings);
    settings.Read("ambush_distance", values.ambushDistance);

    return values;
}

template <Hunt hunt>
std::unique_ptr<AgentImpl> MakeHunter(const std::size_t /*id*/, std::mt19937& generator,
                                      AgentSettings& settings)
{
    return std::make_unique<HuntingGhostImpl>(false, hunt, generator,
                                              ReadHuntingSettings(settings));
}

std::unique_ptr<AgentImpl> MakeRandom(const std::size_t /*id*/, std::mt19937& generator,
                                      AgentSettings& /*settings*/)
{
    return std::make_unique<RandomGhostImpl>(false, generator);
}

// Each ghost behaves differently from the one before.
std::unique_ptr<AgentImpl> MakeMixed(const std::size_t id, std::mt19937& generator,
                                     AgentSettings& settings)
{
    constexpr std::size_t kinds = 3;

    if (id % kinds == 1)
        return MakeHunter<Hunt::CHASE>(id, generator, settings);
    if (id % kinds == 2)
        return MakeHunter<Hunt::AMBUSH>(id, generator, settings);

    ReadHuntingSettings(settings);   // These are known, even if this ghost does not need them.

    return MakeRandom(id, generator, settings);
}

struct Kind {
    GhostMakerWithSettings maker;
    Predictable predictable = Predictable::YES;
};

std::map<std::string, Kind>& Kinds()
{
    static std::map<std::string, Kind> kinds {
        {"ambush", { MakeHunter<Hunt::AMBUSH> }},
        {"chase",  { MakeHunter<Hunt::CHASE> } },
        {"mixed",  { MakeMixed }               },
        {"random", { MakeRandom }              },
    };

    return kinds;
}

}

void RegisterGhosts(const std::string& name, const GhostMaker& maker,
                    const Predictable predictable)
{
    const GhostMakerWithSettings withSettings
        = [maker](const std::size_t id, std::mt19937& generator, AgentSettings& /*settings*/) {
              return maker(id, generator);
          };
    RegisterGhosts(name, withSettings, predictable);
}

void RegisterGhosts(const std::string& name, const GhostMakerWithSettings& maker,
                    const Predictable predictable)
{
    if (!IsValidName(name) || !Kinds().insert({ ToLower(name), { maker, predictable } }).second)
        throw std::invalid_argument("ghosts name is not valid or already used: " + name);
}

std::vector<std::string> GhostNames()
{
    std::vector<std::string> names;
    for (const auto& [name, kind] : Kinds())
        names.push_back(name);

    return names;
}

std::vector<std::string> PredictableGhostNames()
{
    std::vector<std::string> names;
    for (const auto& [name, kind] : Kinds()) {
        if (kind.predictable == Predictable::YES)
            names.push_back(name);
    }

    return names;
}

void RegisterLearnedGhosts(const std::string& weightsFile)
{
    const auto make = [weightsFile](const std::size_t /*id*/, std::mt19937& generator,
                                    AgentSettings& settings) {
        auto fileName = weightsFile;
        settings.Read("weights", fileName);
        const auto skill = ReadSkill(settings);

        return std::make_unique<LearnedGhostImpl>(false, LoadGhostWeights(fileName), skill,
                                                  generator);
    };
    RegisterGhosts("learned", GhostMakerWithSettings(make), Predictable::NO);
}

Ghosts MakeGhosts(const std::string& description, const WorldState& worldState,
                  std::mt19937& generator)
{
    AgentSettings settings(description);
    const auto kind = Kinds().find(settings.AgentName());
    if (kind == Kinds().end()) {
        std::string names;
        for (const auto& known : GhostNames())
            names += " " + known;
        throw std::invalid_argument("unknown ghosts name \"" + settings.AgentName()
                                    + "\", choose one of:" + names);
    }

    Ghosts ghosts;
    for (const auto& [id, ghost] : worldState.ghosts)
        ghosts.insert({ id, kind->second.maker(id, generator, settings) });
    if (!ghosts.empty())
        settings.CheckAllKnown();

    return ghosts;
}

void StartGame(const Ghosts& ghosts, const WorldState& start, const TimeLimit& timeLimit)
{
    for (const auto& [id, ghost] : ghosts)
        ghost->StartGame(start, id, timeLimit);
}

AgentActions GhostActions(const Ghosts& ghosts, const WorldState& worldState)
{
    AgentActions actions;
    for (const auto& [id, ghost] : ghosts)
        actions.insert({ id, ghost->GetAction(worldState, id) });

    return actions;
}
