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
#include "benchmark.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <future>
#include <memory>
#include <random>
#include <stdexcept>

#include "ghost_factory.h"
#include "pacman_factory.h"
#include "training.h"

namespace {

// Measures how long a Pac-man thinks.
class TimedPacman : public AgentImpl {
public:
    TimedPacman(const std::string& name)
        : AgentImpl(true)
        , m_pacman(MakePacman(name))
    {
        if (m_pacman == nullptr)
            throw std::invalid_argument("unknown pacman name \"" + name + "\"");
    }

    void StartGame(const WorldState& start, const std::size_t id,
                   const TimeLimit& timeLimit) override
    {
        m_timeLimit = timeLimit;
        m_pacman->StartGame(start, id, timeLimit);
    }

    std::variant<Direction, Stop> GetAction(const WorldState& worldState,
                                            const std::size_t id) override
    {
        const auto begin = std::chrono::steady_clock::now();
        const auto action = m_pacman->GetAction(worldState, id);
        const auto duration = std::chrono::steady_clock::now() - begin;
        const auto seconds = std::chrono::duration<double>(duration).count();

        m_seconds += seconds;
        m_longestMove = std::max(m_longestMove, seconds);
        m_lateMoves += m_timeLimit && duration > *m_timeLimit ? 1 : 0;

        return action;
    }

    double Seconds() const { return m_seconds; }
    double LongestMove() const { return m_longestMove; }
    std::size_t LateMoves() const { return m_lateMoves; }

private:
    std::unique_ptr<AgentImpl> m_pacman;
    TimeLimit m_timeLimit;
    double m_seconds { 0.0 };
    double m_longestMove { 0.0 };
    std::size_t m_lateMoves { 0 };
};

Score PlayOnce(const Match& match, const std::size_t seed, const TimeLimit& timeLimit)
{
    std::mt19937 generator(static_cast<std::mt19937::result_type>(seed));
    const auto ghosts = MakeGhosts(match.ghosts, match.start, generator);
    TimedPacman pacman(match.pacman);
    constexpr std::size_t maxTicks = 2000;
    const auto result = PlayGame(match.start, pacman, ghosts, maxTicks, timeLimit);

    Score score;
    score.games = 1;
    score.won = result.won ? 1 : 0;
    score.lost = result.lost ? 1 : 0;
    score.points = result.score;
    score.moves = result.ticks;
    score.seconds = pacman.Seconds();
    score.longestMove = pacman.LongestMove();
    score.lateMoves = pacman.LateMoves();

    return score;
}

template <typename Iterator> void AddLayouts(const std::string& path, std::vector<std::string>& to)
{
    for (const auto& entry : Iterator(path)) {
        if (entry.is_regular_file() && entry.path().extension() == ".lay")
            to.push_back(entry.path().string());
    }
}

}

std::vector<std::string> FindLayouts(const std::string& path, const bool withSubdirectories)
{
    if (!std::filesystem::is_directory(path))
        return { path };

    std::vector<std::string> layouts;
    if (withSubdirectories)
        AddLayouts<std::filesystem::recursive_directory_iterator>(path, layouts);
    else
        AddLayouts<std::filesystem::directory_iterator>(path, layouts);
    if (layouts.empty())
        throw std::invalid_argument("there are no layouts (*.lay) in " + path);

    std::sort(layouts.begin(), layouts.end());

    return layouts;
}

Interval WinRateInterval(const std::size_t won, const std::size_t games)
{
    if (games == 0)
        return { 0.0, 1.0 };

    constexpr double z = 1.96;   // 95% of a normal distribution is this near to its center.
    const auto n = static_cast<double>(games);
    const double rate = static_cast<double>(won) / n;
    const double center = (rate + z * z / (2 * n)) / (1 + z * z / n);
    const double distance
        = z / (1 + z * z / n) * std::sqrt(rate * (1 - rate) / n + z * z / (4 * n * n));

    return { std::max(center - distance, 0.0), std::min(center + distance, 1.0) };
}

Score& Score::operator+=(const Score& other)
{
    games += other.games;
    won += other.won;
    lost += other.lost;
    points += other.points;
    moves += other.moves;
    seconds += other.seconds;
    longestMove = std::max(longestMove, other.longestMove);
    lateMoves += other.lateMoves;

    return *this;
}

std::vector<Score> Play(const std::vector<Match>& matches, const BenchmarkSettings& settings)
{
    // Every job takes the next game that nobody has played yet.
    std::atomic<std::size_t> next { 0 };
    const auto play = [&] {
        std::vector<Score> scores(matches.size());
        for (auto i = next++; i < matches.size() * settings.games; i = next++) {
            const auto match = i / settings.games;
            scores.at(match) += PlayOnce(matches.at(match), settings.seed + i % settings.games,
                                         settings.timeLimit);
        }

        return scores;
    };

    std::vector<std::future<std::vector<Score>>> jobs;
    for (std::size_t job = 0; job < std::max<std::size_t>(settings.jobs, 1); job++)
        jobs.push_back(std::async(std::launch::async, play));

    std::vector<Score> total(matches.size());
    for (auto& job : jobs) {
        const auto scores = job.get();
        for (std::size_t match = 0; match < matches.size(); match++)
            total.at(match) += scores.at(match);
    }

    return total;
}
