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
#include "visible_world.h"

bool CanSee(const GameConfig& config, const Distances& fromPacman, const Point& point)
{
    if (!config.sight)
        return true;

    const int distance = fromPacman.To(point);

    return distance != Distances::Unreachable
        && static_cast<std::size_t>(distance) <= *config.sight;
}

WorldState VisibleWorld(const WorldState& worldState)
{
    auto visible = worldState;
    if (!worldState.config.sight)
        return visible;

    const Distances distances({ worldState.pacman.point }, worldState.layout);
    for (const auto& [id, ghost] : worldState.ghosts) {
        if (!CanSee(worldState.config, distances, ghost.point))
            visible.ghosts.erase(id);
    }

    return visible;
}

void StartPacman(AgentImpl& pacman, const WorldState& start, const TimeLimit& timeLimit)
{
    pacman.StartGame(VisibleWorld(start), 0, timeLimit);
}

Action PacmanAction(AgentImpl& pacman, const WorldState& worldState)
{
    // Do not copy the world if Pac-man sees everything.
    if (!worldState.config.sight)
        return pacman.GetAction(worldState, 0);

    return pacman.GetAction(VisibleWorld(worldState), 0);
}
