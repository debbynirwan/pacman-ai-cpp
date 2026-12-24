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
#include "agent_rules.h"
#include "agent_utils.h"
#include <algorithm>

void AgentRules::Meet(Agent& ghost, WorldState& worldState) const
{
    if (ghost.status == AgentStatus::NORMAL) {
        worldState.gameState.lost = true;
        return;
    }

    worldState.gameState.score += m_config.ghostEatingScore;
    ghost.status = AgentStatus::NORMAL;

    const auto& agents = worldState.layout.Agents();
    const auto start = std::find_if(agents.begin(), agents.end(),
                                    [&ghost](const Agent& agent) { return agent.id == ghost.id; });
    if (start != agents.end())
        ghost.point = start->point;
}

void PacmanRules::Tick(const std::size_t /*id*/, const Action& action, WorldState& worldState)
{
    worldState.gameState.score -= Config().movementCost;

    if (!std::holds_alternative<Stop>(action)) {
        auto new_pos = move(worldState.pacman.point, std::get<Direction>(action));

        if (worldState.layout.Walls().Get(new_pos.x, new_pos.y))
            return;

        worldState.pacman.point = new_pos;

        for (auto& [ghost_id, ghost] : worldState.ghosts) {
            if (ghost.point == new_pos)
                Meet(ghost, worldState);
        }

        if (!worldState.gameState.Lost()) {
            if (!MaybeEatFood(worldState))
                MaybeEatCapsule(worldState);
        }
    }
}

bool PacmanRules::MaybeEatFood(WorldState& worldState)
{
    if (worldState.food.Get(worldState.pacman.point.x, worldState.pacman.point.y)) {
        worldState.gameState.score += Config().foodEatingScore;
        worldState.food.Set(worldState.pacman.point.x, worldState.pacman.point.y, false);
        return true;
    }

    return false;
}

void PacmanRules::MaybeEatCapsule(WorldState& worldState)
{
    for (auto capItr = worldState.capsules.begin(); capItr != worldState.capsules.end();) {
        if (*capItr == worldState.pacman.point) {
            worldState.scaredTimer = Config().scaredTick;

            for (auto& [id, ghost] : worldState.ghosts)
                ghost.status = AgentStatus::SCARED;

            capItr = worldState.capsules.erase(capItr);
            break;
        } else {
            ++capItr;
        }
    }
}

void GhostRules::Tick(const std::size_t id, const Action& action, WorldState& worldState)
{
    if (!std::holds_alternative<Stop>(action)) {
        auto& ghost = worldState.ghosts.at(id);
        auto new_pos = move(ghost.point, std::get<Direction>(action));

        if (worldState.layout.Walls().Get(new_pos.x, new_pos.y))
            return;

        ghost.point = new_pos;

        if (ghost.point == worldState.pacman.point)
            Meet(ghost, worldState);
    }
}
