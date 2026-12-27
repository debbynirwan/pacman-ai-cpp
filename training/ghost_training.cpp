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
#include "ghost_training.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <future>
#include <memory>
#include <numeric>
#include <random>
#include <stdexcept>
#include <utility>

#include "pacman_factory.h"
#include "training.h"

namespace {

// Weights can become any number, but only how large they are compared to each other matters.
constexpr double FirstDeviation = 3.0;

// Keeps later generations from being all the same too early.
constexpr double ExtraDeviation = 1.0;

struct Result {
    double won = 0.0;
    double eaten = 0.0;   // The share of food
};

// The same ghosts play all games of a team on a map, because they remember its distances.
std::vector<Ghosts> MakeTeam(const GhostWeights& weights, const std::vector<WorldState>& starts,
                             const double skill, std::mt19937& generator)
{
    std::vector<Ghosts> team;
    for (const auto& start : starts) {
        Ghosts ghosts;
        for (const auto& [id, ghost] : start.ghosts)
            ghosts.insert(
                { id, std::make_unique<LearnedGhostImpl>(false, weights, skill, generator) });
        team.push_back(std::move(ghosts));
    }

    return team;
}

Result PlayAgainst(AgentImpl& pacman, const Ghosts& ghosts, const WorldState& start)
{
    constexpr std::size_t maxTicks = 1000;
    const auto result = PlayGame(start, pacman, ghosts, maxTicks);
    const auto food = static_cast<double>(std::max<std::size_t>(start.food.CountOtherValues(), 1));

    return { result.won ? 1.0 : 0.0, 1.0 - static_cast<double>(result.foodLeft) / food };
}

std::vector<std::unique_ptr<AgentImpl>> MakePacmen(const std::vector<std::string>& names)
{
    std::vector<std::unique_ptr<AgentImpl>> pacmen;
    for (const auto& name : names) {
        pacmen.push_back(MakePacman(name));
        if (pacmen.back() == nullptr)
            throw std::invalid_argument("unknown pacman name \"" + name + "\"");
    }

    return pacmen;
}

}

GhostWeights TrainGhosts(const std::vector<WorldState>& starts,
                         const GhostTrainingSettings& settings,
                         const std::function<void(const GhostGeneration&)>& onGeneration)
{
    if (starts.empty() || settings.pacmen.empty() || settings.games == 0
        || settings.generations == 0 || settings.best == 0 || settings.best > settings.teams)
        throw std::invalid_argument("ghosts cannot learn without playing games");

    std::mt19937 generator(static_cast<std::mt19937::result_type>(settings.seed));
    std::normal_distribution<double> normal;
    GhostWeights center {};
    GhostWeights deviation {};
    deviation.fill(FirstDeviation);

    for (std::size_t generation = 0; generation < settings.generations; generation++) {
        std::vector<GhostWeights> teams(settings.teams);
        for (auto& team : teams) {
            for (std::size_t i = 0; i < GhostFeatureCount; i++)
                team.at(i) = center.at(i) + deviation.at(i) * normal(generator);
        }

        // All teams play the same games, so that luck does not decide who is the best.
        std::atomic<std::size_t> next { 0 };
        const auto play = [&] {
            const auto pacmen = MakePacmen(settings.pacmen);
            std::mt19937 ghostGenerator;
            std::vector<Ghosts> ghosts;
            auto current = teams.size();

            std::vector<Result> results(teams.size());
            for (auto i = next++; i < teams.size() * settings.games; i = next++) {
                const auto team = i / settings.games;
                if (team != current) {
                    ghosts = MakeTeam(teams.at(team), starts, settings.skill, ghostGenerator);
                    current = team;
                }

                const auto game = i % settings.games;
                const auto map = game % starts.size();
                const auto seed = settings.seed + generation * settings.games + game;
                ghostGenerator.seed(static_cast<std::mt19937::result_type>(seed));
                const auto result
                    = PlayAgainst(*pacmen.at(game / starts.size() % pacmen.size()), ghosts.at(map),
                                  starts.at(map));
                results.at(team).won += result.won;
                results.at(team).eaten += result.eaten;
            }

            return results;
        };

        std::vector<std::future<std::vector<Result>>> jobs;
        for (std::size_t job = 0; job < std::max<std::size_t>(settings.jobs, 1); job++)
            jobs.push_back(std::async(std::launch::async, play));

        std::vector<Result> results(teams.size());
        for (auto& job : jobs) {
            const auto part = job.get();
            for (std::size_t team = 0; team < teams.size(); team++) {
                results.at(team).won += part.at(team).won;
                results.at(team).eaten += part.at(team).eaten;
            }
        }

        std::vector<std::size_t> order(teams.size());
        std::iota(order.begin(), order.end(), 0);
        std::sort(order.begin(), order.end(), [&](const std::size_t lhs, const std::size_t rhs) {
            return results.at(lhs).won + results.at(lhs).eaten
                < results.at(rhs).won + results.at(rhs).eaten;
        });
        order.resize(settings.best);

        const auto count = static_cast<double>(settings.best);
        const double left = 1.0
            - static_cast<double>(generation + 1) / static_cast<double>(settings.generations);
        for (std::size_t i = 0; i < GhostFeatureCount; i++) {
            double sum = 0.0;
            for (const auto team : order)
                sum += teams.at(team).at(i);
            center.at(i) = sum / count;

            double squares = 0.0;
            for (const auto team : order)
                squares += std::pow(teams.at(team).at(i) - center.at(i), 2);
            deviation.at(i) = std::sqrt(squares / count) + ExtraDeviation * left * left;
        }

        if (onGeneration) {
            double won = 0.0;
            for (const auto team : order)
                won += results.at(team).won;
            onGeneration({ generation + 1, center,
                           won / count / static_cast<double>(settings.games) });
        }
    }

    return center;
}
