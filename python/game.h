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

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <vector>

#include "game_rules.h"
#include "ghost_factory.h"
#include "pacman_view.h"

// What an observation consists of. Each of them is a picture of the whole map.
enum Plane : std::size_t { WALLS, FOOD, CAPSULES, PACMAN, GHOSTS, SCARED_GHOSTS, PLANE_COUNT };

using Seed = std::mt19937::result_type;

// The ghosts of several games on the same map. They only remember distances, which are the same in
// all these games, so that it is faster and needs less memory if games share them. Do not use it in
// several threads at the same time.
class SharedGhosts {
public:
    SharedGhosts(const std::string& name, const WorldState& start);

    // The ghosts refer to the generator of this object.
    SharedGhosts(const SharedGhosts&) = delete;
    SharedGhosts(SharedGhosts&&) = delete;
    SharedGhosts& operator=(const SharedGhosts&) = delete;
    SharedGhosts& operator=(SharedGhosts&&) = delete;
    ~SharedGhosts() = default;

    void Start(const WorldState& start) const;

    // All random choices come from this generator, which belongs to one of the games.
    AgentActions Actions(const WorldState& worldState, std::mt19937& generator);

private:
    std::mt19937 m_generator;
    Ghosts m_ghosts;
};

// A game that is played step by step
class Game {
public:
    // The same seed gives the same game as in the benchmark.
    Game(std::shared_ptr<const WorldState> start, std::shared_ptr<SharedGhosts> ghosts,
         const Seed seed);

    // Another game that is in the same state. Its ghosts will make the same random choices, or
    // others if there is a seed.
    Game Copy(const std::optional<Seed>& seed) const;

    void Reset(const Seed seed);
    void Step(const std::size_t action);

    // Without ghosts that Pac-man does not see. Writes ObservationSize() values, plane by plane and
    // row by row.
    void WriteObservation(float* values) const;
    std::size_t ObservationSize() const;

    // Which actions are not blocked by a wall. Pac-man can always stop.
    std::array<bool, ActionCount> ActionMask() const { return PossibleActions(m_world); }

    // What the neural network sees, or what it would see if its sight was not limited
    std::vector<float> View(const bool seeAll) const;

    // In the format of a layout file. Ghosts that are scared are shown as S.
    std::string Text() const;

    std::size_t Id() const { return m_id; }
    std::size_t Ticks() const { return m_ticks; }
    const WorldState& World() const { return m_world; }

private:
    std::shared_ptr<const WorldState> m_start;
    std::shared_ptr<SharedGhosts> m_ghosts;
    std::shared_ptr<Maze> m_maze;
    WorldState m_world;
    std::mt19937 m_generator;   // Used by the ghosts
    std::size_t m_id { 0 };     // Every game has a different one.
    std::size_t m_ticks { 0 };
};
