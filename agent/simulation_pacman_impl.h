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

#include <cstddef>
#include <map>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "agent_impl.h"
#include "distances.h"
#include "ghost_factory.h"

struct SimulationPacmanSettings {
    // How many games to simulate at most before each move, and how many moves each of them takes.
    // It simulates less if there is not enough time.
    std::size_t simulations = 400;
    std::size_t horizon = 30;

    // How often to simulate each possible move before giving up those that are not better
    std::size_t futures = 25;

    // Pac-man leaves its usual way only if another move is better by this many standard errors.
    // Otherwise it would waver between moves that are equally good.
    double certainty = 2.0;

    // How likely it is that Pac-man is caught before it eats the next food. This is what food is
    // worth: Pac-man takes about this risk to eat one more.
    double riskPerFood = 0.02;

    // How often to ask each kind of ghosts what it would have done, to find out who it is
    std::size_t samples = 20;

    // How many possibilities it remembers where the ghosts are that it does not see
    std::size_t guesses = 100;

    std::mt19937::result_type seed = 1;
};

// How likely each kind of ghosts is
using Belief = std::map<std::string, double>;

// Simulates what could happen after each possible move, and makes the one with the best average
// result. In the simulations, Pac-man goes to the nearest food and keeps away from ghosts.
//
// It knows all predictable kinds of ghosts in ghost_factory.h, but not which of them it plays
// against. It finds out by watching them: kinds that would often have moved like a ghost did become
// more likely.
//
// If it does not see all ghosts, it keeps many guesses where the others could be. It moves them
// like the ghosts would, and gives up those that it would see. Every simulation starts from one of
// them.
class SimulationPacmanImpl : public AgentImpl {
public:
    SimulationPacmanImpl(const bool controlled,
                         const SimulationPacmanSettings& settings = SimulationPacmanSettings());
    ~SimulationPacmanImpl() override = default;

    // The simulated ghosts refer to the generator of this object.
    SimulationPacmanImpl(const SimulationPacmanImpl&) = delete;
    SimulationPacmanImpl(SimulationPacmanImpl&&) = delete;
    SimulationPacmanImpl& operator=(const SimulationPacmanImpl&) = delete;
    SimulationPacmanImpl& operator=(SimulationPacmanImpl&&) = delete;

    // Forgets everything about the game before, so that it plays like a new Pac-man.
    void StartGame(const WorldState& start, const std::size_t id,
                   const TimeLimit& timeLimit) override;

    // Throws std::logic_error if the game has not been started.
    std::variant<Direction, Stop> GetAction(const WorldState& worldState,
                                            const std::size_t id) override;

    // How much better or worse each possible move was than the usual one, the last time it chose a
    // move. The usual move has 0.
    const std::vector<std::pair<Action, double>>& Advantages() const { return m_advantages; }

    // What it thinks about each ghost
    const std::map<std::size_t, Belief>& Beliefs() const { return m_beliefs; }

    // Where it thinks the ghosts could be
    const std::vector<std::map<std::size_t, Agent>>& Guesses() const { return m_guesses; }

private:
    // The average of some values, and how much it could be wrong
    class Average {
    public:
        void Add(const double value);
        double Value() const;
        double StandardError() const;

    private:
        std::size_t m_count { 0 };
        double m_sum { 0.0 };
        double m_sumOfSquares { 0.0 };
    };

    struct Alternative {
        Action move;
        Average advantage;   // How much better it is than the usual move
    };

    using GhostStates = std::map<std::size_t, Agent>;

    void WatchGhosts(const WorldState& worldState);
    void GuessWhereGhostsAre(const WorldState& worldState);
    void MoveGuess(GhostStates& guess, const WorldState& worldState);
    void GiveUpWrongGuesses(const std::size_t id, const WorldState& worldState);
    std::map<std::size_t, AgentImpl*> GuessGhosts();
    void Compare(const WorldState& worldState, const Action& usual,
                 std::vector<Alternative>& alternatives);
    Action UsualMove(const WorldState& worldState);
    double Simulate(WorldState worldState, const Action& firstMove,
                    const std::map<std::size_t, AgentImpl*>& ghosts);

    SimulationPacmanSettings m_settings;
    std::mt19937 m_generator;
    std::mt19937 m_ghostGenerator;   // Used by the simulated ghosts
    std::map<std::string, Ghosts> m_ghosts;
    std::map<std::size_t, Belief> m_beliefs;
    std::vector<GhostStates> m_guesses;   // Only one if it sees all ghosts
    std::vector<std::pair<Action, double>> m_advantages;
    TimeLimit m_timeLimit;
    std::optional<WorldState> m_previous;   // The last state it has seen in this game
    Maze m_maze;
};
