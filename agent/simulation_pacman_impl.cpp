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
#include "simulation_pacman_impl.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <stdexcept>

#include "agent_utils.h"
#include "game_rules.h"
#include "random_selector.h"
#include "visible_world.h"

namespace {

// Every kind of ghosts stays possible, because a ghost can make unlikely moves.
constexpr double SmallestBelief = 0.001;

// If the time is over, Pac-man still needs this many futures to compare moves. Its usual move is
// much worse than a decision that is not completely sure, so this is a small number.
constexpr std::size_t FewestFutures = 8;

// How Pac-man usually chooses its moves: the sum of these values and of 1 / distance to the nearest
// food should be high.
constexpr double Caught = -30.0;
constexpr std::array<double, 4> GhostNear { Caught, -15.0, -1.0, -0.5 };   // By distance
constexpr double MeetsGhostAtItsStart = -5.0;
constexpr double EatsFood = 2.0;
constexpr double EatsCapsuleInDanger = 3.0;
constexpr double Stops = -0.5;

// Ghosts further away than this do not matter for getting a capsule.
constexpr int DangerDistance = 6;

double Nearness(const int distance)
{
    return distance == Distances::Unreachable ? 0.0 : 1.0 / std::max(distance, 1);
}

int DistanceToFood(const WorldState& worldState, const Distances& distances)
{
    for (const auto& point : distances.Reached()) {
        if (worldState.food.Get(point.x, point.y))
            return distances.To(point);
    }

    return Distances::Unreachable;
}

int DistanceToCapsule(const WorldState& worldState, const Distances& distances)
{
    int nearest = Distances::Unreachable;
    for (const auto& capsule : worldState.capsules)
        nearest = std::min(nearest, distances.To(capsule));

    return nearest;
}

Point StartOf(const Agent& ghost, const Layout& layout)
{
    const auto& agents = layout.Agents();
    const auto start = std::find_if(agents.begin(), agents.end(),
                                    [&ghost](const Agent& agent) { return agent.id == ghost.id; });

    return start == agents.end() ? ghost.point : start->point;
}

// How good it is for Pac-man to be here after its next move
double ValueOf(const WorldState& worldState, const Distances& distances)
{
    double value = 0.0;
    bool danger = false;

    for (const auto& [id, ghost] : worldState.ghosts) {
        const int distance = distances.To(ghost.point);

        // The time runs out by one tick before Pac-man has made this move.
        const bool scared = ghost.status == AgentStatus::SCARED
            && (distance == Distances::Unreachable
                || static_cast<int>(worldState.scaredTimer) > distance + 1);
        if (scared) {
            // Pac-man eats it, and it comes back at its start.
            if (distance == 0 && distances.To(StartOf(ghost, worldState.layout)) <= 1)
                value += MeetsGhostAtItsStart;
            continue;
        }

        if (distance < static_cast<int>(GhostNear.size()))
            value += GhostNear.at(distance);
        danger = danger || distance <= DangerDistance;
    }

    const int food = DistanceToFood(worldState, distances);
    value += food == 0 ? EatsFood : Nearness(food);

    if (danger) {
        const int capsule = DistanceToCapsule(worldState, distances);
        value += capsule == 0 ? EatsCapsuleInDanger : Nearness(capsule);
    }

    return value;
}

}

void SimulationPacmanImpl::Average::Add(const double value)
{
    m_count++;
    m_sum += value;
    m_sumOfSquares += value * value;
}

double SimulationPacmanImpl::Average::Value() const
{
    return m_sum / static_cast<double>(std::max<std::size_t>(m_count, 1));
}

double SimulationPacmanImpl::Average::StandardError() const
{
    const auto count = static_cast<double>(std::max<std::size_t>(m_count, 1));
    const double variance = m_sumOfSquares / count - Value() * Value();

    return std::sqrt(std::max(variance, 0.0) / count);
}

SimulationPacmanImpl::SimulationPacmanImpl(const bool controlled,
                                           const SimulationPacmanSettings& settings)
    : AgentImpl(controlled)
    , m_settings(settings)
    , m_generator(settings.seed)
{
}

void SimulationPacmanImpl::StartGame(const WorldState& start, const std::size_t /*id*/,
                                     const TimeLimit& timeLimit)
{
    m_timeLimit = timeLimit;
    m_previous.reset();
    m_generator.seed(m_settings.seed);
    m_ghostGenerator.seed(m_settings.seed);

    // The map shows where all ghosts start, even if Pac-man does not see them.
    auto complete = start;
    for (const auto& agent : start.layout.Agents()) {
        if (agent.type == AgentType::GHOST)
            complete.ghosts.insert({ agent.id, agent });
    }
    m_guesses = { complete.ghosts };

    m_ghosts.clear();
    m_beliefs.clear();
    for (const auto& name : PredictableGhostNames()) {
        const auto& ghosts
            = m_ghosts.insert({ name, MakeGhosts(name, complete, m_ghostGenerator) }).first->second;
        ::StartGame(ghosts, complete, timeLimit);
        for (const auto& [id, ghost] : complete.ghosts)
            m_beliefs[id][name] = 1.0;
    }
}

std::variant<Direction, Stop> SimulationPacmanImpl::GetAction(const WorldState& worldState,
                                                              const std::size_t /*id*/)
{
    if (m_ghosts.empty())
        throw std::logic_error("StartGame has to be called before GetAction");

    const Deadline deadline(m_timeLimit);
    m_maze.Use(worldState.layout);
    if (m_previous)
        WatchGhosts(worldState);
    GuessWhereGhostsAre(worldState);
    m_previous = worldState;

    const auto usual = UsualMove(worldState);
    std::vector<Alternative> alternatives;
    for (const auto& exit : m_maze.Exits(worldState.pacman.point))
        alternatives.push_back({ exit.direction, {} });
    alternatives.push_back({ Stop {}, {} });
    alternatives.erase(std::remove_if(alternatives.begin(), alternatives.end(),
                                      [&](const auto& other) { return other.move == usual; }),
                       alternatives.end());

    // Moves that cannot be better than the usual one are given up early, so that more simulations
    // are left for the others.
    m_advantages = { { usual, 0.0 } };
    std::size_t simulations = 0;
    std::size_t compared = 0;
    while (!alternatives.empty() && simulations < m_settings.simulations && !deadline.Passed()) {
        for (std::size_t i = 0; i < m_settings.futures && !deadline.Passed(); i++, compared++)
            Compare(worldState, usual, alternatives);
        simulations += m_settings.futures * (alternatives.size() + 1);

        const auto isWorse = [this](const Alternative& alternative) {
            const auto& advantage = alternative.advantage;
            return advantage.Value() + m_settings.certainty * advantage.StandardError() <= 0.0;
        };
        const auto worse
            = std::stable_partition(alternatives.begin(), alternatives.end(),
                                    [&](const auto& other) { return !isWorse(other); });
        for (auto givenUp = worse; givenUp != alternatives.end(); ++givenUp)
            m_advantages.emplace_back(givenUp->move, givenUp->advantage.Value());
        alternatives.erase(worse, alternatives.end());
    }
    for (const auto& [move, advantage] : alternatives)
        m_advantages.emplace_back(move, advantage.Value());

    // The time was too short to find out if another move is better.
    if (compared < std::min(m_settings.futures, FewestFutures))
        return usual;

    auto best = usual;
    double bestAdvantage = 0.0;
    for (const auto& [move, advantage] : alternatives) {
        if (advantage.Value() > bestAdvantage
            && advantage.Value() > m_settings.certainty * advantage.StandardError()) {
            best = move;
            bestAdvantage = advantage.Value();
        }
    }

    return best;
}

// Simulates one future for each move. All of them have the same kinds of ghosts and the same random
// numbers, so that the moves are easier to compare.
void SimulationPacmanImpl::Compare(const WorldState& worldState, const Action& usual,
                                   std::vector<Alternative>& alternatives)
{
    auto world = worldState;
    world.ghosts = m_guesses.size() == 1
        ? m_guesses.front()
        : *SelectRandomly(m_guesses.begin(), m_guesses.end(), m_generator);
    const auto ghosts = GuessGhosts();
    const auto seed = m_generator();
    const auto simulate = [&](const Action& move) {
        m_ghostGenerator.seed(seed);
        return Simulate(world, move, ghosts);
    };

    const double usualResult = simulate(usual);
    for (auto& [move, advantage] : alternatives)
        advantage.Add(simulate(move) - usualResult);
}

void SimulationPacmanImpl::WatchGhosts(const WorldState& worldState)
{
    for (auto& [id, belief] : m_beliefs) {
        const auto ghostBefore = m_previous->ghosts.find(id);
        const auto ghostNow = worldState.ghosts.find(id);
        if (ghostBefore == m_previous->ghosts.end() || ghostNow == worldState.ghosts.end())
            continue;

        const auto& before = ghostBefore->second.point;
        const auto direction = point_to_direction(ghostNow->second.point - before);

        // It has not moved, or was eaten.
        if (!direction || move(before, *direction) != ghostNow->second.point)
            continue;

        double sum = 0.0;
        for (auto& [name, probability] : belief) {
            const auto& ghost = m_ghosts.at(name).at(id);
            double same = 1.0;   // No move is impossible.
            for (std::size_t sample = 0; sample < m_settings.samples; sample++)
                same += ghost->GetAction(*m_previous, id) == Action(*direction) ? 1.0 : 0.0;

            probability *= same;
            sum += probability;
        }
        for (auto& [name, probability] : belief)
            probability = std::max(probability / sum, SmallestBelief);
    }
}

void SimulationPacmanImpl::GuessWhereGhostsAre(const WorldState& worldState)
{
    if (worldState.ghosts.size() == m_beliefs.size()) {
        m_guesses = { worldState.ghosts };
        return;
    }

    // Everything was known until now if there is only one.
    m_guesses.resize(std::max<std::size_t>(m_settings.guesses, 1), GhostStates(m_guesses.front()));
    if (m_previous) {
        for (auto& guess : m_guesses)
            MoveGuess(guess, worldState);
    }

    for (const auto& [id, belief] : m_beliefs) {
        const auto seen = worldState.ghosts.find(id);
        if (seen == worldState.ghosts.end()) {
            GiveUpWrongGuesses(id, worldState);
            continue;
        }
        for (auto& guess : m_guesses)
            guess.at(id) = seen->second;
    }
}

// What the ghosts could have done while Pac-man made its last move
void SimulationPacmanImpl::MoveGuess(GhostStates& guess, const WorldState& worldState)
{
    auto world = *m_previous;
    world.ghosts = guess;

    AgentActions actions;
    const auto direction = point_to_direction(worldState.pacman.point - world.pacman.point);
    actions[0] = direction ? Action(*direction) : Action(Stop {});
    for (const auto& [id, ghost] : GuessGhosts())
        actions[id] = ghost->GetAction(world, id);
    Advance(world, actions);

    guess = world.ghosts;
}

// Pac-man would see a ghost if it was near. Replaces such guesses by others that are possible.
void SimulationPacmanImpl::GiveUpWrongGuesses(const std::size_t id, const WorldState& worldState)
{
    const auto& distances = m_maze.From(worldState.pacman.point);
    const auto isPossible
        = [&](const Point& point) { return !CanSee(worldState.config, distances, point); };

    std::vector<Point> possible;
    for (const auto& guess : m_guesses) {
        if (isPossible(guess.at(id).point))
            possible.push_back(guess.at(id).point);
    }
    if (possible.empty())
        std::copy_if(distances.Reached().begin(), distances.Reached().end(),
                     std::back_inserter(possible), isPossible);
    if (possible.empty())
        return;

    for (auto& guess : m_guesses) {
        auto& point = guess.at(id).point;
        if (!isPossible(point))
            point = *SelectRandomly(possible.begin(), possible.end(), m_generator);
    }
}

// Chooses who each ghost is in a simulation.
std::map<std::size_t, AgentImpl*> SimulationPacmanImpl::GuessGhosts()
{
    std::map<std::size_t, AgentImpl*> ghosts;
    for (const auto& [id, belief] : m_beliefs) {
        std::vector<double> probabilities;
        for (const auto& [name, probability] : belief)
            probabilities.push_back(probability);

        std::discrete_distribution<int> distribution(probabilities.begin(), probabilities.end());
        const auto& name = std::next(belief.begin(), distribution(m_generator))->first;
        ghosts.insert({ id, m_ghosts.at(name).at(id).get() });
    }

    return ghosts;
}

Action SimulationPacmanImpl::UsualMove(const WorldState& worldState)
{
    const auto& point = worldState.pacman.point;

    Action best = Stop {};
    double bestValue = ValueOf(worldState, m_maze.From(point)) + Stops;
    for (const auto& exit : m_maze.Exits(point)) {
        const double value = ValueOf(worldState, m_maze.From(exit.point));
        if (value > bestValue) {
            best = exit.direction;
            bestValue = value;
        }
    }

    return best;
}

// Returns 0 if Pac-man is caught, and more than 1 if it eats food on the way.
double SimulationPacmanImpl::Simulate(WorldState worldState, const Action& firstMove,
                                      const std::map<std::size_t, AgentImpl*>& ghosts)
{
    const auto food = worldState.food.CountOtherValues();

    AgentActions actions;
    for (std::size_t tick = 0; tick < m_settings.horizon && !worldState.gameState.Over(); tick++) {
        actions[0] = tick == 0 ? firstMove : UsualMove(worldState);
        for (const auto& [id, ghost] : ghosts)
            actions[id] = ghost->GetAction(worldState, id);
        Advance(worldState, actions);
    }

    if (worldState.gameState.Lost())
        return 0.0;

    return std::exp(m_settings.riskPerFood
                    * static_cast<double>(food - worldState.food.CountOtherValues()));
}
