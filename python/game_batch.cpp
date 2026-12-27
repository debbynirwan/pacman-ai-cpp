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
#include "game_batch.h"

#include <algorithm>
#include <future>
#include <memory>
#include <stdexcept>

GameBatch::GameBatch(const std::string& layoutFile, const std::string& ghosts,
                     const GameConfig& config, const std::size_t size, const std::size_t jobs)
    : m_gamesPerJob(1)
{
    if (size == 0)
        throw std::invalid_argument("there must be at least 1 game");
    if (jobs == 0)
        throw std::invalid_argument("there must be at least 1 job");

    m_gamesPerJob = size / jobs + (size % jobs == 0 ? 0 : 1);

    // Threads cannot share ghosts.
    const auto start = std::make_shared<const WorldState>(layoutFile, config);
    std::shared_ptr<SharedGhosts> shared;
    m_games.reserve(size);
    for (std::size_t i = 0; i < size; i++) {
        if (i % m_gamesPerJob == 0)
            shared = std::make_shared<SharedGhosts>(ghosts, *start);
        m_games.emplace_back(start, shared, static_cast<Seed>(i));
    }
}

void GameBatch::Reset(const std::vector<std::size_t>& which, const std::vector<Seed>& seeds)
{
    if (which.size() != seeds.size())
        throw std::invalid_argument("there must be one seed for each game");

    for (std::size_t i = 0; i < which.size(); i++)
        m_games.at(which.at(i)).Reset(seeds.at(i));
}

void GameBatch::Step(const std::vector<std::size_t>& actions, const std::vector<bool>& play)
{
    if (actions.size() != m_games.size() || play.size() != m_games.size())
        throw std::invalid_argument("there must be one action for each game");
    for (std::size_t i = 0; i < m_games.size(); i++) {
        if (play[i] && actions[i] >= ActionCount)
            throw std::invalid_argument("an action must be from 0 to 4");
        if (play[i] && m_games[i].World().gameState.Over())
            throw std::logic_error("a game is over, call reset() to play it again");
    }

    ForEach([&](const std::size_t i) {
        if (play[i])
            m_games[i].Step(actions[i]);
    });
}

void GameBatch::WriteObservations(float* values) const
{
    const auto size = m_games.front().ObservationSize();
    ForEach([&](const std::size_t i) { m_games[i].WriteObservation(values + i * size); });
}

// This thread does the first part itself.
void GameBatch::ForEach(const std::function<void(const std::size_t)>& run) const
{
    const auto runFrom = [&](const std::size_t begin) {
        const auto end = std::min(begin + m_gamesPerJob, m_games.size());
        for (std::size_t i = begin; i < end; i++)
            run(i);
    };

    std::vector<std::future<void>> others;
    for (std::size_t begin = m_gamesPerJob; begin < m_games.size(); begin += m_gamesPerJob)
        others.push_back(std::async(std::launch::async, runFrom, begin));
    runFrom(0);
    for (auto& other : others)
        other.get();
}
