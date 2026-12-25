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

#include <string>

#include "agent.h"
#include "game_config.h"
#include "game_state.h"

class AgentRules {
public:
    AgentRules(const GameConfig& config)
        : m_config(config)
    {
    }

    AgentRules(const std::string& cfg)
        : AgentRules(LoadGameConfig(cfg))
    {
    }

    virtual ~AgentRules() = default;

    virtual void Tick(const std::size_t id, const Action& action, WorldState& worldState) = 0;

protected:
    const GameConfig& Config() const { return m_config; }

    // Pac-man and this ghost are in the same place: one of them eats the other.
    void Meet(Agent& ghost, WorldState& worldState) const;

private:
    GameConfig m_config;
};

class PacmanRules : public AgentRules {
public:
    using AgentRules::AgentRules;

    void Tick(const std::size_t id, const Action& action, WorldState& worldState) override;

private:
    bool MaybeEatFood(WorldState& worldState);
    void MaybeEatCapsule(WorldState& worldState);
};

class GhostRules : public AgentRules {
public:
    using AgentRules::AgentRules;

    void Tick(const std::size_t id, const Action& action, WorldState& worldState) override;
};
