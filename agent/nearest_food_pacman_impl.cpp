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
#include "nearest_food_pacman_impl.h"

#include <algorithm>
#include <cstdlib>
#include <limits>
#include <queue>
#include <set>
#include <utility>

#include "agent_utils.h"

namespace {

int DistanceToNearestGhost(const Point& point, const WorldState& worldState)
{
    int nearest = std::numeric_limits<int>::max();
    for (const auto& [id, ghost] : worldState.ghosts) {
        if (ghost.status == AgentStatus::NORMAL) {
            const auto offset = ghost.point - point;
            nearest = std::min(nearest, std::abs(offset.x) + std::abs(offset.y));
        }
    }

    return nearest;
}

bool IsSafe(const Point& point, const WorldState& worldState)
{
    // A ghost next to this point could catch Pac-man there.
    return DistanceToNearestGhost(point, worldState) > 1;
}

}

NearestFoodPacmanImpl::NearestFoodPacmanImpl(const bool controlled)
    : AgentImpl(controlled)
{
}

std::variant<Direction, Stop> NearestFoodPacmanImpl::GetAction(const WorldState& worldState,
                                                               const std::size_t /*id*/)
{
    const auto& start = worldState.pacman.point;
    const auto& walls = worldState.layout.Walls();
    const auto first_steps = get_possible_actions(start, walls);

    if (first_steps.empty())
        return Stop {};

    // Breadth-first search that remembers the first step to each point
    std::queue<std::pair<Point, Direction>> frontier;
    std::set<Point> visited { start };

    const auto visit = [&](const Point& point, const Direction& first_step) {
        if (IsSafe(point, worldState) && visited.insert(point).second)
            frontier.push({ point, first_step });
    };

    for (const auto& direction : first_steps)
        visit(move(start, direction), direction);

    while (!frontier.empty()) {
        const auto [point, first_step] = frontier.front();
        frontier.pop();

        if (worldState.food.Get(point.x, point.y))
            return first_step;

        for (const auto& direction : get_possible_actions(point, walls))
            visit(move(point, direction), first_step);
    }

    // There is no safe way to any food, so get away from the ghosts.
    return *std::max_element(first_steps.begin(), first_steps.end(),
                             [&](const Direction& lhs, const Direction& rhs) {
                                 return DistanceToNearestGhost(move(start, lhs), worldState)
                                     < DistanceToNearestGhost(move(start, rhs), worldState);
                             });
}
