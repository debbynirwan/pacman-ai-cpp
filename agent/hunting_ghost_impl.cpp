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
#include "hunting_ghost_impl.h"

#include <algorithm>
#include <random>
#include <vector>

#include "agent_utils.h"
#include "distances.h"

namespace {

// Every ghost in turn takes the nearest of Pac-man's ways out that is still free.
Point AmbushPoint(const WorldState& worldState, const std::size_t id, const Distances& toPacman,
                  const int ambushDistance)
{
    std::vector<Point> waysOut;
    for (const auto& point : toPacman.Reached()) {
        if (toPacman.To(point) == ambushDistance)
            waysOut.push_back(point);
    }

    auto target = worldState.pacman.point;
    auto free = waysOut;
    for (const auto& [ghostId, ghost] : worldState.ghosts) {
        if (free.empty())
            free = waysOut;
        if (free.empty())
            break;

        const Distances toGhost({ ghost.point }, worldState.layout);
        const auto nearest
            = std::min_element(free.begin(), free.end(), [&](const Point& lhs, const Point& rhs) {
                  return toGhost.To(lhs) < toGhost.To(rhs);
              });
        target = *nearest;
        free.erase(nearest);

        if (ghostId == id)
            break;
    }

    return target;
}

}

HuntingGhostImpl::HuntingGhostImpl(const bool controlled, const Hunt hunt, std::mt19937& generator,
                                   const HuntingGhostSettings& settings)
    : AgentImpl(controlled)
    , m_hunt(hunt)
    , m_generator(&generator)
    , m_settings(settings)
{
}

std::variant<Direction, Stop> HuntingGhostImpl::GetAction(const WorldState& worldState,
                                                          const std::size_t id)
{
    const auto& ghost = worldState.ghosts.at(id);
    const auto& layout = worldState.layout;
    auto directions = get_possible_actions(ghost.point, layout.Walls());
    if (directions.empty())
        return Stop {};

    // Ways that are equally good are chosen randomly.
    std::shuffle(directions.begin(), directions.end(), *m_generator);
    if (std::uniform_real_distribution<double>(0.0, 1.0)(*m_generator) >= m_settings.skill)
        return directions.front();

    const Distances toPacman({ worldState.pacman.point }, layout);
    const auto nearest = [&](const Distances& distances) {
        return *std::min_element(
            directions.begin(), directions.end(), [&](const Direction& lhs, const Direction& rhs) {
                return distances.To(move(ghost.point, lhs)) < distances.To(move(ghost.point, rhs));
            });
    };

    if (ghost.status == AgentStatus::SCARED)
        return *std::max_element(
            directions.begin(), directions.end(), [&](const Direction& lhs, const Direction& rhs) {
                return toPacman.To(move(ghost.point, lhs)) < toPacman.To(move(ghost.point, rhs));
            });

    if (m_hunt == Hunt::CHASE || toPacman.To(ghost.point) <= m_settings.ambushDistance)
        return nearest(toPacman);

    return nearest(
        Distances({ AmbushPoint(worldState, id, toPacman, m_settings.ambushDistance) }, layout));
}
