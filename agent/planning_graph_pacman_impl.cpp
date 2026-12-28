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
#include "planning_graph_pacman_impl.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <utility>
#include <vector>

#include "agent_utils.h"

namespace {

// How often a scared ghost runs away
constexpr double RunsAway = 0.9;

// Pac-man can go in four directions or stop.
constexpr std::size_t MaxSteps = 5;

std::size_t IndexOf(const Layout& layout, const Point& point)
{
    return static_cast<std::size_t>(point.y) * layout.Width() + static_cast<std::size_t>(point.x);
}

// Where the ghosts could be after each move, and how likely it is that they do not catch Pac-man
class Forecast {
public:
    Forecast(const WorldState& world, const GhostMemory& memory, const std::size_t horizon,
             Maze& maze)
        : m_world(&world)
        , m_maze(&maze)
        , m_points(&maze.From(world.pacman.point).Reached())
        , m_chances(horizon, Chances(world.layout.Width() * world.layout.Height()))
    {
        for (const auto& agent : world.layout.Agents()) {
            const auto ghost = memory.Ghosts().find(agent.id);
            if (ghost != memory.Ghosts().end())
                Add(ghost->second, agent.point);
        }
    }

    // How likely Pac-man survives if it goes there with this move, the first one is 0. Ghosts are
    // less dangerous if it had a capsule before, or eats one with this move.
    double Survives(const std::size_t move, const Point& point, const bool hadCapsule,
                    const bool eatsCapsule) const
    {
        const auto& chances = m_chances[move];
        const auto& chance = hadCapsule ? chances.afterCapsule
            : eatsCapsule               ? chances.withCapsule
                                        : chances.withoutCapsule;

        return chance[IndexOf(m_world->layout, point)];
    }

private:
    using Places = std::vector<double>;   // How likely a ghost is at each point

    // How likely Pac-man survives a move at each point
    struct Chances {
        explicit Chances(const std::size_t points)
            : withoutCapsule(points, 1.0)
            , withCapsule(points, 1.0)
            , afterCapsule(points, 1.0)
        {
        }

        std::vector<double> withoutCapsule;
        std::vector<double> withCapsule;
        std::vector<double> afterCapsule;
    };

    void Add(const RememberedGhost& ghost, const Point& start)
    {
        const Places first(ghost.places.begin(), ghost.places.end());
        const bool wasScared = ghost.status == AgentStatus::SCARED;
        const auto follows = wasScared ? Places(first.size(), 0.0) : Follow(first, ghost.Hunts());
        const auto revenge = Revenge(start);

        auto before = first;
        for (std::size_t move = 0; move < m_chances.size(); move++) {
            // The timer counts down before each move.
            const bool scared = wasScared && m_world->scaredTimer > move + 1;
            const auto after = Spread(before, scared ? 1.0 - RunsAway : ghost.Hunts());

            auto& chances = m_chances[move];
            for (const auto& point : *m_points) {
                const auto i = IndexOf(m_world->layout, point);

                // Pac-man moves first and could run into the ghost.
                const double eaten = 1.0 - before[i] * revenge[i];
                const double meets = scared ? eaten : 1.0 - before[i];
                chances.withoutCapsule[i] *= meets;
                chances.withCapsule[i] *= meets;
                chances.afterCapsule[i] *= eaten;

                // Then the ghost moves and could run into Pac-man.
                if (!scared && after[i] > 0.0)
                    chances.withoutCapsule[i]
                        *= 1.0 - std::min(std::max(after[i], follows[i]), 1.0);
            }
            before = after;
        }
    }

    // How likely the ghost gets to each point if Pac-man goes there and the ghost follows it
    Places Follow(const Places& first, const double hunts) const
    {
        Places follows(first.size(), 0.0);
        for (const auto& from : *m_points) {
            const double probability = first[IndexOf(m_world->layout, from)];
            if (probability <= 0.0)
                continue;

            const auto& distances = m_maze->From(from);
            for (const auto& point : *m_points) {
                auto& follow = follows[IndexOf(m_world->layout, point)];
                follow = std::max(follow, probability * std::pow(hunts, distances.To(point)));
            }
        }

        return follows;
    }

    // How likely an eaten ghost catches Pac-man at each point. It comes back at its start, is
    // dangerous again and still moves.
    Places Revenge(const Point& start) const
    {
        Places revenge(m_world->layout.Width() * m_world->layout.Height(), 0.0);
        const auto& exits = m_maze->Exits(start);
        for (const auto& exit : exits)
            revenge[IndexOf(m_world->layout, exit.point)] = 1.0 / static_cast<double>(exits.size());

        return revenge;
    }

    // Where the ghost could be after one more move. It approaches the point where Pac-man is now.
    Places Spread(const Places& now, const double approaches) const
    {
        const auto& toPacman = m_maze->From(m_world->pacman.point);
        Places next(now.size(), 0.0);
        for (const auto& point : *m_points) {
            const double probability = now[IndexOf(m_world->layout, point)];
            if (probability <= 0.0)
                continue;

            const auto isCloser = [&](const Exit& exit) {
                return toPacman.To(exit.point) < toPacman.To(point);
            };
            const auto& exits = m_maze->Exits(point);
            const auto closer = std::count_if(exits.begin(), exits.end(), isCloser);
            const auto others = static_cast<std::ptrdiff_t>(exits.size()) - closer;
            for (const auto& exit : exits) {
                double share = 1.0 / static_cast<double>(exits.size());
                if (closer > 0 && others > 0)
                    share = isCloser(exit) ? approaches / static_cast<double>(closer)
                                           : (1.0 - approaches) / static_cast<double>(others);
                next[IndexOf(m_world->layout, exit.point)] += probability * share;
            }
        }

        return next;
    }

    const WorldState* m_world;
    Maze* m_maze;
    const std::vector<Point>* m_points;   // Ghosts anywhere else cannot get to Pac-man.
    std::vector<Chances> m_chances;
};

class PlanningGraph {
public:
    PlanningGraph(const WorldState& world, const Forecast& forecast,
                  const PlanningGraphPacmanSettings& settings, Maze& maze)
        : m_world(&world)
        , m_forecast(&forecast)
        , m_settings(&settings)
        , m_maze(&maze)
        , m_layers { { { world.pacman.point, false, 1.0, Stop {} } } }
    {
        while (m_layers.size() <= settings.horizon && Expand()) { }
        FindSurvivors();
    }

    // The first move of the best plan to eat and to survive
    Action FirstMove(const double patience) const
    {
        const auto foods = Foods();
        const Distances toFood(foods, m_world->layout);

        Action firstMove = Stop {};
        double best = 0.0;
        for (std::size_t moves = 1; moves < m_layers.size(); moves++) {
            const bool isLast = moves + 1 == m_layers.size();
            for (const auto& node : m_layers[moves]) {
                const int distance = toFood.To(node.point);
                if (distance > 0 && !isLast)
                    continue;

                const bool wins = distance == 0 && foods.size() == 1;
                const int more = distance == Distances::Unreachable ? 0 : distance;
                const double worth = node.arrives * (wins ? 1.0 : node.survives)
                    * std::pow(patience, static_cast<double>(moves) + more);
                if (worth > best) {
                    best = worth;
                    firstMove = node.firstMove;
                }
            }
        }

        return firstMove;
    }

private:
    struct Step {
        std::size_t to;   // Index in the next layer
        double survives;
    };

    // Something that could be true after some moves
    struct Node {
        Point point;
        bool capsule;            // Pac-man has eaten one on the way.
        double arrives;          // How likely it is that the safest way here works
        Action firstMove;        // of the safest way here
        double survives = 1.0;   // How likely Pac-man survives from here to the last layer
        std::vector<Step> steps {};
    };

    using Layer = std::vector<Node>;

    // Adds the next layer. Returns false if Pac-man cannot survive one more move.
    bool Expand()
    {
        constexpr auto None = std::numeric_limits<std::size_t>::max();
        const std::size_t move = m_layers.size() - 1;
        const double discount = std::pow(m_settings->riskDiscount, move);

        Layer next;
        std::vector<std::size_t> indexes(2 * m_world->layout.Width() * m_world->layout.Height(),
                                         None);
        const auto go = [&](Node& from, const Point& point, const Action& action) {
            const auto& capsules = m_world->capsules;
            const bool eatsCapsule = !from.capsule
                && std::find(capsules.begin(), capsules.end(), point) != capsules.end();
            const double survives = 1.0
                - discount
                    * (1.0
                       - m_forecast->Survives(move, point, from.capsule && GhostsAreScared(move),
                                             eatsCapsule));
            if (survives <= 0.0)
                return;

            const bool capsule = from.capsule || eatsCapsule;
            auto& index = indexes[2 * IndexOf(m_world->layout, point) + (capsule ? 1 : 0)];
            if (index == None) {
                index = next.size();
                next.push_back({ point, capsule, 0.0, Stop {} });
            }

            auto& node = next[index];
            if (from.arrives * survives > node.arrives) {
                node.arrives = from.arrives * survives;
                node.firstMove = move == 0 ? action : from.firstMove;
            }
            from.steps.push_back({ index, survives });
        };

        for (auto& node : m_layers.back()) {
            node.steps.reserve(MaxSteps);
            for (const auto& exit : m_maze->Exits(node.point))
                go(node, exit.point, exit.direction);
            go(node, node.point, Stop {});
        }
        if (next.empty())
            return false;

        if (!m_capsuleMove
            && std::any_of(next.begin(), next.end(), [](const Node& node) { return node.capsule; }))
            m_capsuleMove = move;
        m_layers.push_back(std::move(next));

        return true;
    }

    // Goes back from the last layer.
    void FindSurvivors()
    {
        for (std::size_t i = m_layers.size() - 1; i > 0; i--) {
            for (auto& node : m_layers[i - 1]) {
                node.survives = 0.0;
                for (const auto& step : node.steps)
                    node.survives
                        = std::max(node.survives, step.survives * m_layers[i][step.to].survives);
            }
        }
    }

    // Whether a capsule still works at this move if it was the first one that Pac-man could eat
    bool GhostsAreScared(const std::size_t move) const
    {
        return m_capsuleMove && move - *m_capsuleMove < m_world->config.scaredTick;
    }

    std::vector<Point> Foods() const
    {
        std::vector<Point> foods;
        for (const auto& point : m_maze->From(m_world->pacman.point).Reached()) {
            if (m_world->food.Get(point.x, point.y))
                foods.push_back(point);
        }

        return foods;
    }

    const WorldState* m_world;
    const Forecast* m_forecast;
    const PlanningGraphPacmanSettings* m_settings;
    Maze* m_maze;
    std::vector<Layer> m_layers;
    std::optional<std::size_t> m_capsuleMove;   // The first move that could eat one
};

}

PlanningGraphPacmanImpl::PlanningGraphPacmanImpl(const bool controlled,
                                                 const PlanningGraphPacmanSettings& settings)
    : AgentImpl(controlled)
    , m_settings(settings)
{
}

void PlanningGraphPacmanImpl::StartGame(const WorldState& start, const std::size_t /*id*/,
                                        const TimeLimit& /*timeLimit*/)
{
    m_memory.Start(start);
    m_food = start.food.CountOtherValues();
    m_movesWithoutFood = 0;
}

std::variant<Direction, Stop> PlanningGraphPacmanImpl::GetAction(const WorldState& worldState,
                                                                 const std::size_t /*id*/)
{
    m_maze.Use(worldState.layout);
    m_memory.Update(worldState);

    const auto food = worldState.food.CountOtherValues();
    m_movesWithoutFood = food == m_food ? m_movesWithoutFood + 1 : 0;
    m_food = food;

    const Forecast forecast(worldState, m_memory, m_settings.horizon, m_maze);
    const PlanningGraph graph(worldState, forecast, m_settings, m_maze);

    return graph.FirstMove(
        m_settings.patience
        / (1.0 + m_settings.hunger * static_cast<double>(m_movesWithoutFood)));
}
