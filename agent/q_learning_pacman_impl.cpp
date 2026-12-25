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
#include "q_learning_pacman_impl.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <istream>
#include <limits>
#include <ostream>
#include <set>
#include <stdexcept>
#include <string_view>
#include <vector>

#include "agent_utils.h"
#include "game_rules.h"

namespace {

// In the order of Feature
constexpr std::array<std::string_view, FeatureCount> FeatureNames {
    "caught",       "eats_food",    "eats_capsule", "eats_ghost",   "food_near",
    "capsule_near", "ghost_1_away", "ghost_2_away", "ghost_3_away", "ghost_4_away",
    "ghost_5_away", "blocked",      "trapped",      "stops"
};

constexpr int Unreachable = std::numeric_limits<int>::max();

// There is a feature for each distance up to this one.
constexpr int CountedDistance
    = static_cast<int>(Feature::GHOST_5_AWAY) - static_cast<int>(Feature::GHOST_1_AWAY) + 1;

// Ghosts further away than this do not matter for getting a capsule.
constexpr int DangerDistance = 6;

// A way out is blocked if a ghost is at most this far away on it.
constexpr int BlockedDistance = 4;

// How far to look for ways out, and how many reachable points are enough
constexpr int EscapeDistance = 8;
constexpr double EnoughSpace = 12.0;

// The number of moves from the nearest of some points to all others. It only goes to points for
// which mayEnter(point, distance) is true.
class Distances {
public:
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

double Nearness(const int distance)
{
    return distance == Unreachable ? 0.0 : 1.0 / std::max(distance, 1);
}

int DistanceToFood(const WorldState& worldState, const Distances& distances)
{
    const auto& reached = distances.Reached();
    const auto nearest
        = std::find_if(reached.begin(), reached.end(), [&worldState](const Point& point) {
              return worldState.food.Get(point.x, point.y);
          });

    return nearest == reached.end() ? Unreachable : distances.To(*nearest);
}

double Blocked(const Point& pacman, const std::vector<Point>& ghosts, const Layout& layout)
{
    const auto exits = get_possible_actions(pacman, layout.Walls());
    if (exits.empty() || ghosts.empty())
        return 0.0;

    const auto blocked = std::count_if(exits.begin(), exits.end(), [&](const Direction& exit) {
        const auto first = move(pacman, exit);
        const Distances distances({ pacman }, layout, [&](const Point& point, const int distance) {
            return distance <= BlockedDistance && (distance != 1 || point == first);
        });

        return std::any_of(ghosts.begin(), ghosts.end(), [&distances](const Point& ghost) {
            return distances.To(ghost) != Unreachable;
        });
    });

    return static_cast<double>(blocked) / static_cast<double>(exits.size());
}

// The share of space that Pac-man does not have to escape. Pac-man only gets to points that it
// reaches before any ghost.
double Trapped(const Point& pacman, const std::vector<Point>& ghosts, const Layout& layout)
{
    if (ghosts.empty())
        return 0.0;

    const Distances fromGhosts(ghosts, layout);
    const Distances escapes({ pacman }, layout, [&](const Point& point, const int distance) {
        return distance == 0 || (distance <= EscapeDistance && distance < fromGhosts.To(point));
    });

    return std::max(0.0, 1.0 - static_cast<double>(escapes.Reached().size() - 1) / EnoughSpace);
}

}

Features DescribeMove(const WorldState& worldState, const Action& action)
{
    Features features {};
    const auto set = [&features](const Feature feature, const double value) {
        features.at(static_cast<std::size_t>(feature)) = value;
    };

    const auto next = NextState(worldState,
                                {
                                    { 0, action }
    });
    const auto& pacman = next.pacman.point;
    const auto& layout = next.layout;

    if (next.gameState.Lost()) {
        set(Feature::CAUGHT, 1.0);
        return features;
    }

    set(Feature::EATS_FOOD, worldState.food.Get(pacman.x, pacman.y) ? 1.0 : 0.0);
    set(Feature::EATS_CAPSULE, next.capsules.size() < worldState.capsules.size() ? 1.0 : 0.0);
    set(Feature::STOPS, std::holds_alternative<Stop>(action) ? 1.0 : 0.0);

    const Distances distances({ pacman }, layout);
    set(Feature::FOOD_NEAR, Nearness(DistanceToFood(next, distances)));

    std::vector<Point> dangerous;
    int nearestDanger = Unreachable;
    for (const auto& [id, ghost] : next.ghosts) {
        const int distance = distances.To(ghost.point);

        // A scared ghost is dangerous if it is no longer scared when Pac-man meets it.
        const bool scared
            = ghost.status == AgentStatus::SCARED && static_cast<int>(next.scaredTimer) > distance;
        if (scared)
            continue;

        dangerous.push_back(ghost.point);
        nearestDanger = std::min(nearestDanger, distance);
        if (distance >= 1 && distance <= CountedDistance)
            features.at(static_cast<std::size_t>(Feature::GHOST_1_AWAY) + distance - 1) += 1.0;
    }

    const auto eaten = std::count_if(
        next.ghosts.begin(), next.ghosts.end(), [&worldState, &pacman](const auto& ghost) {
            const auto& before = worldState.ghosts.at(ghost.first);
            return before.point == pacman && before.status == AgentStatus::SCARED;
        });
    set(Feature::EATS_GHOST, static_cast<double>(eaten));
    set(Feature::BLOCKED, Blocked(pacman, dangerous, layout));
    set(Feature::TRAPPED, Trapped(pacman, dangerous, layout));

    if (nearestDanger <= DangerDistance) {
        int nearestCapsule = Unreachable;
        for (const auto& capsule : next.capsules)
            nearestCapsule = std::min(nearestCapsule, distances.To(capsule));
        set(Feature::CAPSULE_NEAR, Nearness(nearestCapsule));
    }

    return features;
}

double Value(const Features& features, const Weights& weights)
{
    double value = 0.0;
    for (std::size_t i = 0; i < FeatureCount; i++)
        value += features.at(i) * weights.at(i);

    return value;
}

void WriteWeights(std::ostream& os, const Weights& weights)
{
    for (std::size_t i = 0; i < FeatureCount; i++)
        os << FeatureNames.at(i) << ": " << weights.at(i) << "\n";
}

Weights ReadWeights(std::istream& is)
{
    Weights weights {};
    std::set<std::string> found;

    std::string name;
    while (is >> name) {
        if (name.back() == ':')
            name.pop_back();

        const auto feature = std::find(FeatureNames.begin(), FeatureNames.end(), name);
        if (feature == FeatureNames.end() || !found.insert(name).second)
            throw std::invalid_argument("unknown or repeated weight: " + name);

        auto& weight = weights.at(std::distance(FeatureNames.begin(), feature));
        if (!(is >> weight) || !std::isfinite(weight))
            throw std::invalid_argument("weight is not a number: " + name);
    }

    if (found.size() != FeatureCount)
        throw std::invalid_argument("weights are missing");

    return weights;
}

Weights LoadWeights(const std::string& fileName)
{
    std::ifstream file(fileName);
    if (!file)
        throw std::invalid_argument("cannot read weights from " + fileName);

    try {
        return ReadWeights(file);
    } catch (const std::invalid_argument& e) {
        throw std::invalid_argument(fileName + ": " + e.what());
    }
}

QLearningPacmanImpl::QLearningPacmanImpl(const bool controlled, const Weights& weights)
    : AgentImpl(controlled)
    , m_weights(weights)
{
}

std::variant<Direction, Stop> QLearningPacmanImpl::GetAction(const WorldState& worldState,
                                                             const std::size_t /*id*/)
{
    Action best = Stop {};
    double bestValue = Value(DescribeMove(worldState, best), m_weights);

    for (const auto& direction :
         get_possible_actions(worldState.pacman.point, worldState.layout.Walls())) {
        const double value = Value(DescribeMove(worldState, direction), m_weights);
        if (value > bestValue) {
            best = direction;
            bestValue = value;
        }
    }

    return best;
}
