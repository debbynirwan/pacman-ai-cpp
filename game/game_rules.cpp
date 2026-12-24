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
#include "game_rules.h"
#include "agent_rules.h"

namespace {

void UpdateScaredTimerAndStatus(WorldState& worldState)
{
    if (worldState.scaredTimer == 0)
        return;

    worldState.scaredTimer--;

    if (worldState.scaredTimer == 0) {
        for (auto& [id, ghost] : worldState.ghosts)
            ghost.status = AgentStatus::NORMAL;
    }
}

void Advance(WorldState& worldState, const AgentActions& agentActions)
{
    if (worldState.gameState.Over())
        return;

    UpdateScaredTimerAndStatus(worldState);

    PacmanRules pacmanRules(worldState.config);
    GhostRules ghostRules(worldState.config);

    for (const auto& [id, action] : agentActions) {
        if (id == 0)
            pacmanRules.Tick(id, action, worldState);
        else
            ghostRules.Tick(id, action, worldState);

        if (worldState.gameState.Lost())
            break;
    }

    worldState.gameState.won = !worldState.gameState.Lost() && worldState.food.AllInitialValues();
}

}

WorldState NextState(const WorldState& worldState, const AgentActions& agentActions)
{
    WorldState nextState(worldState);
    Advance(nextState, agentActions);

    return nextState;
}

GameRules::GameRules(const std::string& layoutFile, const std::string& cfg)
    : m_worldState(layoutFile, LoadGameConfig(cfg))
{
}

const WorldState& GameRules::Tick(const AgentActions& agentActions)
{
    Advance(m_worldState, agentActions);

    return m_worldState;
}
