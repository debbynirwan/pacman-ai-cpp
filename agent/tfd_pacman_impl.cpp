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
#include "tfd_pacman_impl.h"

#include <algorithm>
#include <any>
#include <cmath>
#include <functional>
#include <map>
#include <optional>
#include <queue>
#include <string>
#include <utility>

#include "agent_utils.h"
#include "game_rules.h"
#include "tfd.h"

namespace {

const std::string PLAY = "play";
const std::string GO_TO = "go to";
const std::string MOVE = "move";

constexpr int UNREACHABLE = -1;
constexpr std::size_t MAX_DIRECTIONS = 4;

// The state of the planner
struct Outlook {
    WorldState world;   // Without ghosts, because nobody knows where they will be
    std::map<std::size_t, AgentStatus> ghosts;
    std::size_t moves;
    double risk;   // How likely it is that Pac-man has been caught
};

using Decomposition = std::optional<std::vector<tfd_cpp::Task>>;

const Outlook& GetOutlook(const tfd_cpp::State& state)
{
    return std::any_cast<const Outlook&>(state.data);
}

tfd_cpp::Task Move(const Action& action) { return { MOVE, { action } }; }
tfd_cpp::Task GoTo(const Point& target) { return { GO_TO, { target } }; }
tfd_cpp::Task Play() { return { PLAY, {} }; }

// Knows the ways through the maze and where the ghosts could be.
class Forecast {
public:
    Forecast(const WorldState& worldState, const std::size_t horizon)
        : m_layout(worldState.layout)
        , m_exits(m_layout.Width() * m_layout.Height())
    {
        for (std::size_t y = 0; y < m_layout.Height(); y++) {
            for (std::size_t x = 0; x < m_layout.Width(); x++) {
                const Point point(static_cast<int>(x), static_cast<int>(y));
                if (!m_layout.Walls().Get(x, y))
                    m_exits[Index(point)] = get_possible_actions(point, m_layout.Walls());
            }
        }

        for (const auto& [id, ghost] : worldState.ghosts)
            m_ghosts.insert({ id, PredictGhost(ghost.point, horizon) });

        for (const auto& agent : m_layout.Agents())
            m_starts.insert({ agent.id, agent.point });
    }

    // The directions that are not blocked by a wall
    const std::vector<Direction>& Exits(const Point& point) const { return m_exits[Index(point)]; }

    // The number of moves between two points
    int Distance(const Point& from, const Point& target)
    {
        auto distances = m_distances.find(target);
        if (distances == m_distances.end())
            distances = m_distances.insert({ target, MeasureDistances(target) }).first;

        return distances->second[Index(from)];
    }

    // How likely it is that this ghost is there after some moves
    double Probability(const std::size_t ghostId, const std::size_t moves, const Point& point) const
    {
        return m_ghosts.at(ghostId).at(moves)[Index(point)];
    }

    // How likely it is that this ghost catches Pac-man there right after it has been eaten. It is
    // sent back to its start, is no longer scared and still moves in the same tick.
    double ProbabilityOfRevenge(const std::size_t ghostId, const Point& point) const
    {
        const auto& start = m_starts.at(ghostId);
        const auto& exits = Exits(start);
        const auto isWayToPoint
            = [&](const Direction& direction) { return move(start, direction) == point; };

        return std::any_of(exits.begin(), exits.end(), isWayToPoint)
            ? 1.0 / static_cast<double>(exits.size())
            : 0.0;
    }

    // The nearest food in each direction, nearest first
    std::vector<std::pair<Direction, Point>> FindFood(const WorldState& world) const
    {
        std::vector<std::pair<Direction, Point>> foods;
        std::vector<bool> visited(m_exits.size(), false);
        visited[Index(world.pacman.point)] = true;

        // Breadth-first search that remembers the first step to each point
        std::vector<std::pair<Point, Direction>> frontier;
        const auto visit = [&](const Point& point, const Direction& firstStep) {
            if (!visited[Index(point)]) {
                visited[Index(point)] = true;
                frontier.emplace_back(point, firstStep);
            }
        };

        for (const auto& direction : Exits(world.pacman.point))
            visit(move(world.pacman.point, direction), direction);

        for (std::size_t i = 0; i < frontier.size(); i++) {
            const auto [point, firstStep] = frontier[i];

            if (world.food.Get(point.x, point.y)) {
                const auto isSameDirection = [step = firstStep](const auto& food) {
                    return food.first == step;
                };
                if (std::none_of(foods.begin(), foods.end(), isSameDirection))
                    foods.emplace_back(firstStep, point);
            }

            for (const auto& direction : Exits(point))
                visit(move(point, direction), firstStep);
        }

        return foods;
    }

private:
    using Probabilities = std::vector<double>;

    std::size_t Index(const Point& point) const
    {
        return static_cast<std::size_t>(point.y) * m_layout.Width()
            + static_cast<std::size_t>(point.x);
    }

    std::vector<int> MeasureDistances(const Point& target) const
    {
        std::vector<int> distances(m_layout.Width() * m_layout.Height(), UNREACHABLE);
        distances[Index(target)] = 0;

        std::queue<Point> frontier({ target });
        while (!frontier.empty()) {
            const auto point = frontier.front();
            frontier.pop();

            for (const auto& direction : Exits(point)) {
                const auto neighbor = move(point, direction);
                if (distances[Index(neighbor)] == UNREACHABLE) {
                    distances[Index(neighbor)] = distances[Index(point)] + 1;
                    frontier.push(neighbor);
                }
            }
        }

        return distances;
    }

    std::vector<Probabilities> PredictGhost(const Point& start, const std::size_t horizon) const
    {
        std::map<Point, double> current { { start, 1.0 } };
        std::vector<Probabilities> prediction;

        while (true) {
            prediction.emplace_back(m_layout.Width() * m_layout.Height(), 0.0);
            for (const auto& [point, probability] : current)
                prediction.back()[Index(point)] = probability;

            if (prediction.size() > horizon)
                return prediction;

            std::map<Point, double> next;
            for (const auto& [point, probability] : current) {
                const auto& directions = Exits(point);
                if (directions.empty())
                    next[point] += probability;
                for (const auto& direction : directions)
                    next[move(point, direction)]
                        += probability / static_cast<double>(directions.size());
            }
            current = std::move(next);
        }
    }

    Layout m_layout;
    std::vector<std::vector<Direction>> m_exits;
    std::map<std::size_t, std::vector<Probabilities>> m_ghosts;
    std::map<std::size_t, Point> m_starts;
    std::map<Point, std::vector<int>> m_distances;
};

class Planner {
public:
    Planner(const WorldState& worldState, const TfdPacmanSettings& settings,
            const TimeLimit& timeLimit)
        : m_start(worldState)
        , m_settings(settings)
        , m_deadline(timeLimit)
        , m_forecast(worldState, std::max<std::size_t>(settings.horizon, 1))
        , m_domain("pacman")
    {
        AddOperators();
        AddMethods();
    }

    // Returns std::nullopt if every way is too risky.
    std::optional<Action> FirstMove(const double acceptableRisk)
    {
        m_acceptableRisk = acceptableRisk;
        m_triedMoves = 0;

        const tfd_cpp::PlanningProblem problem(m_domain, { "pacman", MakeOutlook() }, Play());
        const auto plan = tfd_cpp::TFD(problem).FindPlan();
        if (!plan || plan->empty())
            return std::nullopt;

        return std::any_cast<Action>(plan->front().task.parameters.front());
    }

    Action SafestMove() const { return MovesBySafety(MakeOutlook()).front(); }

private:
    Outlook MakeOutlook() const
    {
        Outlook outlook { m_start, {}, 0, 0.0 };
        outlook.world.ghosts.clear();
        for (const auto& [id, ghost] : m_start.ghosts)
            outlook.ghosts.insert({ id, ghost.status });

        return outlook;
    }

    // What the world looks like after this move
    Outlook Predict(const Outlook& outlook, const Action& action) const
    {
        Outlook next { NextState(outlook.world, { { 0, action } }), outlook.ghosts,
                       outlook.moves + 1, outlook.risk };
        const auto& point = next.world.pacman.point;

        if (next.world.scaredTimer == 0)
            SetStatus(next, AgentStatus::NORMAL);

        // Pac-man moves first and could run into a ghost.
        double risk = 0.0;
        for (const auto& [id, status] : next.ghosts)
            risk += m_forecast.Probability(id, outlook.moves, point)
                * (status == AgentStatus::NORMAL ? 1.0
                                                 : m_forecast.ProbabilityOfRevenge(id, point));

        if (next.world.capsules.size() < outlook.world.capsules.size())
            SetStatus(next, AgentStatus::SCARED);

        // Then the ghosts move and could run into Pac-man.
        for (const auto& [id, status] : next.ghosts)
            risk += status == AgentStatus::NORMAL ? m_forecast.Probability(id, next.moves, point)
                                                  : 0.0;

        next.risk += risk * std::pow(m_settings.riskDiscount, outlook.moves);

        return next;
    }

    static void SetStatus(Outlook& outlook, const AgentStatus& status)
    {
        for (auto& [id, ghostStatus] : outlook.ghosts)
            ghostStatus = status;
    }

    std::vector<Action> MovesBySafety(const Outlook& outlook) const
    {
        std::vector<std::pair<double, Action>> moves;
        for (const auto& direction : m_forecast.Exits(outlook.world.pacman.point))
            moves.emplace_back(Predict(outlook, direction).risk, direction);
        moves.emplace_back(Predict(outlook, Stop {}).risk, Stop {});

        std::stable_sort(moves.begin(), moves.end(),
                         [](const auto& lhs, const auto& rhs) { return lhs.first < rhs.first; });

        std::vector<Action> actions;
        for (const auto& [risk, action] : moves)
            actions.push_back(action);

        return actions;
    }

    // The planner would try every way before it gives up, which can take very long.
    bool GivesUp() const { return m_triedMoves >= m_settings.maxTriedMoves || m_deadline.Passed(); }

    bool IsDone(const Outlook& outlook) const
    {
        return outlook.moves >= m_settings.horizon || outlook.world.gameState.Over();
    }

    void AddOperators()
    {
        m_domain.AddOperator(
            MOVE,
            [this](const tfd_cpp::State& state,
                   const tfd_cpp::Parameters& parameters) -> std::optional<tfd_cpp::State> {
                m_triedMoves++;
                auto next = Predict(GetOutlook(state), std::any_cast<Action>(parameters.front()));
                if (next.risk > m_acceptableRisk)
                    return std::nullopt;

                return tfd_cpp::State { state.domainName, std::move(next) };
            });
    }

    // The planner tries the methods of a task in this order.
    void AddMethods()
    {
        AddPlayMethod([this](const Outlook& outlook) { return StopPlaying(outlook); });
        AddPlayMethod([this](const Outlook& outlook) { return GetCapsule(outlook); });
        for (std::size_t choice = 0; choice < MAX_DIRECTIONS; choice++)
            AddPlayMethod([this, choice](const Outlook& outlook) { return Eat(outlook, choice); });
        for (std::size_t choice = 0; choice <= MAX_DIRECTIONS; choice++)
            AddPlayMethod(
                [this, choice](const Outlook& outlook) { return Escape(outlook, choice); });

        AddGoToMethod([this](const Outlook& outlook, const Point& target) {
            return StopGoing(outlook, target);
        });
        for (std::size_t choice = 0; choice < MAX_DIRECTIONS; choice++)
            AddGoToMethod([this, choice](const Outlook& outlook, const Point& target) {
                return GetCloser(outlook, target, choice);
            });
    }

    void AddPlayMethod(const std::function<Decomposition(const Outlook&)>& method)
    {
        m_domain.AddMethod(PLAY,
                           [this, method](const tfd_cpp::State& state, const tfd_cpp::Parameters&) {
                               return GivesUp() ? std::nullopt : method(GetOutlook(state));
                           });
    }

    void AddGoToMethod(const std::function<Decomposition(const Outlook&, const Point&)>& method)
    {
        m_domain.AddMethod(
            GO_TO,
            [this, method](const tfd_cpp::State& state, const tfd_cpp::Parameters& parameters) {
                return GivesUp() ? std::nullopt
                                 : method(GetOutlook(state),
                                          std::any_cast<const Point&>(parameters.front()));
            });
    }

    Decomposition StopPlaying(const Outlook& outlook) const
    {
        if (!IsDone(outlook))
            return std::nullopt;

        return std::vector<tfd_cpp::Task> {};
    }

    Decomposition GetCapsule(const Outlook& outlook)
    {
        const auto& pacman = outlook.world.pacman.point;
        const auto isDangerous = [&](const auto& idAndGhost) {
            const auto& ghost = idAndGhost.second;
            const auto distance = m_forecast.Distance(pacman, ghost.point);
            return ghost.status == AgentStatus::NORMAL && distance != UNREACHABLE
                && distance <= m_settings.dangerDistance;
        };
        // Later in the plan nobody knows where the ghosts are.
        if (outlook.moves > 0 || outlook.world.scaredTimer > 0
            || std::none_of(m_start.ghosts.begin(), m_start.ghosts.end(), isDangerous))
            return std::nullopt;

        std::optional<Point> nearest;
        int nearestDistance = static_cast<int>(m_settings.horizon);
        for (const auto& capsule : outlook.world.capsules) {
            const auto distance = m_forecast.Distance(pacman, capsule);
            if (distance > 0 && distance < nearestDistance) {
                nearest = capsule;
                nearestDistance = distance;
            }
        }

        if (!nearest)
            return std::nullopt;

        return { { GoTo(*nearest), Play() } };
    }

    Decomposition Eat(const Outlook& outlook, const std::size_t choice)
    {
        const auto foods = m_forecast.FindFood(outlook.world);
        if (choice >= foods.size())
            return std::nullopt;

        const auto& [direction, food] = foods[choice];

        return { { Move(direction), GoTo(food), Play() } };
    }

    Decomposition Escape(const Outlook& outlook, const std::size_t choice) const
    {
        const auto moves = MovesBySafety(outlook);
        if (choice >= moves.size())
            return std::nullopt;

        return { { Move(moves[choice]), Play() } };
    }

    Decomposition StopGoing(const Outlook& outlook, const Point& target) const
    {
        if (outlook.world.pacman.point != target && !IsDone(outlook))
            return std::nullopt;

        return std::vector<tfd_cpp::Task> {};
    }

    Decomposition GetCloser(const Outlook& outlook, const Point& target, const std::size_t choice)
    {
        const auto& pacman = outlook.world.pacman.point;
        const auto& directions = m_forecast.Exits(pacman);
        if (choice >= directions.size()
            || m_forecast.Distance(move(pacman, directions[choice]), target)
                >= m_forecast.Distance(pacman, target))
            return std::nullopt;

        return { { Move(directions[choice]), GoTo(target) } };
    }

    WorldState m_start;
    TfdPacmanSettings m_settings;
    Deadline m_deadline;
    Forecast m_forecast;
    tfd_cpp::PlanningDomain m_domain;
    double m_acceptableRisk { 0.0 };
    std::size_t m_triedMoves { 0 };
};

}

TfdPacmanImpl::TfdPacmanImpl(const bool controlled, const TfdPacmanSettings& settings)
    : AgentImpl(controlled)
    , m_settings(settings)
{
}

void TfdPacmanImpl::StartGame(const WorldState& /*start*/, const std::size_t /*id*/,
                              const TimeLimit& timeLimit)
{
    m_timeLimit = timeLimit;
}

std::variant<Direction, Stop> TfdPacmanImpl::GetAction(const WorldState& worldState,
                                                       const std::size_t /*id*/)
{
    Planner planner(worldState, m_settings, m_timeLimit);

    for (const auto& acceptableRisk : m_settings.acceptableRisks) {
        if (const auto action = planner.FirstMove(acceptableRisk))
            return *action;
    }

    return planner.SafestMove();
}
