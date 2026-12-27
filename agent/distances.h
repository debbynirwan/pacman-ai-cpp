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

#include <algorithm>
#include <cstddef>
#include <limits>
#include <optional>
#include <vector>

#include "agent.h"
#include "agent_utils.h"
#include "layout.h"

// The number of moves from the nearest of some points to all others. It only goes to points for
// which mayEnter(point, distance) is true.
class Distances {
public:
    static constexpr int Unreachable = std::numeric_limits<int>::max();

    template <typename MayEnter>
    Distances(const std::vector<Point>& from, const Layout& layout, const MayEnter& mayEnter)
        : m_width(static_cast<int>(layout.Width()))
        , m_distances(layout.Walls().Size(), Unreachable)
    {
        const auto& walls = layout.Walls();
        m_reached.reserve(walls.Size());

        const auto visit = [&](const Point& point, const int distance) {
            auto& current = m_distances.at(Index(point));
            if (current == Unreachable && !walls.Get(point.x, point.y)
                && mayEnter(point, distance)) {
                current = distance;
                m_reached.push_back(point);
            }
        };

        for (const auto& point : from)
            visit(point, 0);

        // The list grows while it is read, nearest points first.
        for (std::size_t next = 0; next < m_reached.size(); next++) {
            const auto point = m_reached.at(next);
            const int distance = To(point) + 1;
            for (const auto direction :
                 { Direction::NORTH, Direction::SOUTH, Direction::EAST, Direction::WEST })
                visit(move(point, direction), distance);
        }
    }

    Distances(const std::vector<Point>& from, const Layout& layout)
        : Distances(from, layout, [](const Point&, const int) { return true; })
    {
    }

    int To(const Point& point) const { return m_distances.at(Index(point)); }

    // Nearest points first
    const std::vector<Point>& Reached() const { return m_reached; }

private:
    std::size_t Index(const Point& point) const
    {
        return static_cast<std::size_t>(point.y * m_width + point.x);
    }

    int m_width;
    std::vector<int> m_distances;
    std::vector<Point> m_reached;
};

// Calls visit(point) for all points that Pac-man reaches before any ghost, except for the one where
// it is. If a ghost could stop it on the way, the ghost would also be faster at the end of it, so
// it is enough to compare the distances.
template <typename Visit>
void ForEachEscape(const Distances& pacman, const std::vector<const Distances*>& ghosts,
                   const int maxDistance, const Visit& visit)
{
    for (const auto& point : pacman.Reached()) {
        const int distance = pacman.To(point);
        if (distance > maxDistance)
            break;
        if (distance > 0
            && std::all_of(ghosts.begin(), ghosts.end(), [&](const Distances* ghost) {
                   return distance < ghost->To(point);
               }))
            visit(point);
    }
}

struct Exit {
    Direction direction;
    Point point;   // Where it leads to
};

// Remembers the distances and exits of a layout, because agents that simulate many moves need the
// same ones again and again.
class Maze {
public:
    // Call this first. It does nothing if it is still the same layout.
    void Use(const Layout& layout)
    {
        if (m_layout && *m_layout == layout)
            return;

        m_layout = layout;
        m_distances.assign(layout.Walls().Size(), std::nullopt);
        m_exits.assign(layout.Walls().Size(), std::nullopt);
    }

    // The distances are the same in both directions.
    const Distances& From(const Point& point)
    {
        auto& distances = m_distances.at(Index(point));
        if (!distances)
            distances.emplace(std::vector<Point> { point }, *m_layout);

        return *distances;
    }

    // The ways that are not blocked by a wall
    const std::vector<Exit>& Exits(const Point& point)
    {
        auto& exits = m_exits.at(Index(point));
        if (!exits) {
            exits.emplace();
            for (const auto& direction : get_possible_actions(point, m_layout->Walls()))
                exits->push_back({ direction, move(point, direction) });
        }

        return *exits;
    }

private:
    std::size_t Index(const Point& point) const
    {
        return static_cast<std::size_t>(point.y) * m_layout->Width()
            + static_cast<std::size_t>(point.x);
    }

    std::optional<Layout> m_layout;
    std::vector<std::optional<Distances>> m_distances;
    std::vector<std::optional<std::vector<Exit>>> m_exits;
};
