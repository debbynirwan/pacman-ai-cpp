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
#include "pacman_view.h"

#include <algorithm>
#include <iterator>

namespace {

// Pac-man is far enough ahead of the ghosts if it gets somewhere this many moves earlier.
constexpr float SafeLead = 6.0F;

// Numbers about the game are not larger than about 1, like all others.
constexpr float ManyGhosts = 5.0F;
constexpr float ManyCapsules = 5.0F;

enum Picture : std::size_t { WALLS, FOOD, CAPSULES, DANGEROUS, SCARED, NEAR, LEAD };

// How much earlier than all ghosts Pac-man gets somewhere, from -1 to 1
float Lead(const int pacman, const std::vector<const Distances*>& ghosts, const Point& point)
{
    int nearest = Distances::Unreachable;
    for (const auto* ghost : ghosts)
        nearest = std::min(nearest, ghost->To(point));
    if (nearest == Distances::Unreachable)
        return 1.0F;

    return std::clamp(static_cast<float>(nearest - pacman) / SafeLead, -1.0F, 1.0F);
}

}

const std::array<Action, ActionCount>& AllActions()
{
    static const std::array<Action, ActionCount> actions { Stop {}, Direction::NORTH,
                                                           Direction::SOUTH, Direction::EAST,
                                                           Direction::WEST };

    return actions;
}

std::array<bool, ActionCount> PossibleActions(const WorldState& worldState)
{
    const auto directions
        = get_possible_actions(worldState.pacman.point, worldState.layout.Walls());

    std::array<bool, ActionCount> possible {};
    std::transform(AllActions().begin(), AllActions().end(), possible.begin(),
                   [&directions](const Action& action) {
                       const auto* direction = std::get_if<Direction>(&action);
                       return direction == nullptr
                           || std::find(directions.begin(), directions.end(), *direction)
                           != directions.end();
                   });

    return possible;
}

std::vector<float> DescribeView(const WorldState& worldState, Maze& maze)
{
    std::vector<float> view(ViewSize, 0.0F);
    const auto& layout = worldState.layout;
    maze.Use(layout);
    const auto& pacman = worldState.pacman.point;
    const auto width = static_cast<int>(layout.Width());
    const auto height = static_cast<int>(layout.Height());

    // Does nothing if the point is too far away.
    const auto draw = [&](const Picture picture, const Point& point, const float value) {
        const int x = point.x - pacman.x + ViewRadius;
        const int y = point.y - pacman.y + ViewRadius;
        constexpr auto size = static_cast<int>(ViewWidth);
        if (x >= 0 && x < size && y >= 0 && y < size)
            view.at((picture * ViewWidth + static_cast<std::size_t>(y)) * ViewWidth
                    + static_cast<std::size_t>(x))
                = value;
    };

    const float scaredTime = static_cast<float>(worldState.scaredTimer)
        / static_cast<float>(std::max<std::size_t>(worldState.config.scaredTick, 1));
    std::vector<const Distances*> dangerous;
    for (const auto& [id, ghost] : worldState.ghosts) {
        if (ghost.status == AgentStatus::SCARED) {
            draw(SCARED, ghost.point, scaredTime);
        } else {
            draw(DANGEROUS, ghost.point, 1.0F);
            dangerous.push_back(&maze.From(ghost.point));
        }
    }
    for (const auto& capsule : worldState.capsules)
        draw(CAPSULES, capsule, 1.0F);

    const auto& fromPacman = maze.From(pacman);
    for (int y = pacman.y - ViewRadius; y <= pacman.y + ViewRadius; y++) {
        for (int x = pacman.x - ViewRadius; x <= pacman.x + ViewRadius; x++) {
            const Point point(x, y);
            if (x < 0 || y < 0 || x >= width || y >= height || layout.Walls().Get(x, y)) {
                draw(WALLS, point, 1.0F);
                continue;
            }
            draw(FOOD, point, worldState.food.Get(x, y) ? 1.0F : 0.0F);

            const int distance = fromPacman.To(point);
            if (distance == Distances::Unreachable)
                continue;
            draw(NEAR, point,
                 std::max(0.0F, 1.0F - static_cast<float>(distance) / (2 * ViewRadius)));
            draw(LEAD, point, Lead(distance, dangerous, point));
        }
    }

    auto next = view.begin() + ViewPictures * ViewWidth * ViewWidth;
    const auto possible = PossibleActions(worldState);
    for (std::size_t i = 0; i < ActionCount; i++) {
        if (possible.at(i)) {
            const auto features = DescribeMove(worldState, AllActions().at(i), maze);
            std::transform(features.begin(), features.end(), next,
                           [](const double value) { return static_cast<float>(value); });
        }
        next += FeatureCount;
    }

    *next++ = scaredTime;
    *next++ = 1.0F / static_cast<float>(1 + worldState.food.CountOtherValues());
    *next++ = static_cast<float>(worldState.capsules.size()) / ManyCapsules;
    *next++ = static_cast<float>(dangerous.size()) / ManyGhosts;

    return view;
}
