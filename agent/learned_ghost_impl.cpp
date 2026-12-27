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
#include "learned_ghost_impl.h"

#include <algorithm>
#include <numeric>

#include "named_weights.h"

namespace {

// In the order of GhostFeature
constexpr WeightNames<GhostFeatureCount> GhostFeatureNames {
    "catches",     "pacman_near", "pacman_far",  "escape_space",
    "escape_food", "guards_food", "others_near", "risks_capsule"
};

constexpr double FarAway = 20.0;

// How far Pac-man looks for ways out, and how many points and how much food there are enough
constexpr int EscapeDistance = 10;
constexpr double EnoughSpace = 40.0;
constexpr double EnoughFood = 10.0;

double Nearness(const int distance)
{
    return distance == Distances::Unreachable ? 0.0 : 1.0 / (1.0 + distance);
}

struct Escape {
    std::size_t space = 0;
    std::size_t food = 0;
};

// What Pac-man can reach from here before all ghosts
Escape EscapeFrom(const Distances& pacman, const std::vector<const Distances*>& ghosts,
                  const WorldState& worldState)
{
    Escape escape;
    ForEachEscape(pacman, ghosts, EscapeDistance, [&](const Point& point) {
        escape.space++;
        escape.food += worldState.food.Get(point.x, point.y) ? 1 : 0;
    });

    return escape;
}

}

GhostFeatures DescribeGhostMove(const WorldState& worldState, const std::size_t id,
                                const Direction& direction, Maze& maze)
{
    GhostFeatures features {};
    const auto set = [&features](const GhostFeature feature, const double value) {
        features.at(static_cast<std::size_t>(feature)) = value;
    };

    maze.Use(worldState.layout);
    const auto& pacman = worldState.pacman.point;
    const auto ghost = move(worldState.ghosts.at(id).point, direction);
    const auto& toGhost = maze.From(ghost);
    const auto& toPacman = maze.From(pacman);
    const int distance = toGhost.To(pacman);

    set(GhostFeature::CATCHES, distance == 0 ? 1.0 : 0.0);
    set(GhostFeature::PACMAN_NEAR, Nearness(distance));
    set(GhostFeature::PACMAN_FAR, std::min(distance / FarAway, 1.0));

    int nearestOther = Distances::Unreachable;
    std::vector<const Distances*> dangerous { &toGhost };
    for (const auto& [otherId, other] : worldState.ghosts) {
        if (otherId == id || other.status == AgentStatus::SCARED)
            continue;

        nearestOther = std::min(nearestOther, toGhost.To(other.point));
        dangerous.push_back(&maze.From(other.point));
    }
    set(GhostFeature::OTHERS_NEAR, Nearness(nearestOther));

    // Pac-man moves next, and takes the way that is best for it.
    Escape best = EscapeFrom(toPacman, dangerous, worldState);
    for (const auto& exit : maze.Exits(pacman)) {
        const auto escape = EscapeFrom(maze.From(exit.point), dangerous, worldState);
        if (escape.space > best.space)
            best = escape;
    }
    set(GhostFeature::ESCAPE_SPACE, std::min(static_cast<double>(best.space) / EnoughSpace, 1.0));
    set(GhostFeature::ESCAPE_FOOD, std::min(static_cast<double>(best.food) / EnoughFood, 1.0));

    const auto& reached = toPacman.Reached();
    const auto food = std::find_if(reached.begin(), reached.end(), [&](const Point& point) {
        return worldState.food.Get(point.x, point.y);
    });
    if (food != reached.end())
        set(GhostFeature::GUARDS_FOOD, Nearness(toGhost.To(*food)));

    const int capsule = std::accumulate(
        worldState.capsules.begin(), worldState.capsules.end(), Distances::Unreachable,
        [&](const int nearest, const Point& point) {
            return std::min(nearest, toPacman.To(point));
        });
    set(GhostFeature::RISKS_CAPSULE, Nearness(capsule) * Nearness(distance));

    return features;
}

void WriteGhostWeights(std::ostream& os, const GhostWeights& weights)
{
    WriteNamedWeights(os, GhostFeatureNames, weights);
}

GhostWeights ReadGhostWeights(std::istream& is) { return ReadNamedWeights(is, GhostFeatureNames); }

GhostWeights LoadGhostWeights(const std::string& fileName)
{
    return LoadNamedWeights(fileName, GhostFeatureNames);
}

LearnedGhostImpl::LearnedGhostImpl(const bool controlled, const GhostWeights& weights,
                                   const double skill, std::mt19937& generator)
    : AgentImpl(controlled)
    , m_weights(weights)
    , m_skill(skill)
    , m_generator(&generator)
{
}

std::variant<Direction, Stop> LearnedGhostImpl::GetAction(const WorldState& worldState,
                                                          const std::size_t id)
{
    const auto& ghost = worldState.ghosts.at(id);
    m_maze.Use(worldState.layout);
    m_exits = m_maze.Exits(ghost.point);
    if (m_exits.empty())
        return Stop {};

    // Ways that are equally good are chosen randomly.
    std::shuffle(m_exits.begin(), m_exits.end(), *m_generator);
    if (std::uniform_real_distribution<double>(0.0, 1.0)(*m_generator) >= m_skill)
        return m_exits.front().direction;

    std::vector<double> values;
    if (ghost.status == AgentStatus::SCARED) {
        const auto& toPacman = m_maze.From(worldState.pacman.point);
        for (const auto& exit : m_exits)
            values.push_back(toPacman.To(exit.point));
    } else {
        for (const auto& exit : m_exits) {
            const auto features = DescribeGhostMove(worldState, id, exit.direction, m_maze);
            values.push_back(
                std::inner_product(features.begin(), features.end(), m_weights.begin(), 0.0));
        }
    }

    const auto best = std::max_element(values.begin(), values.end());

    return m_exits.at(std::distance(values.begin(), best)).direction;
}
