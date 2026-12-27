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
#include "training.h"

#include <algorithm>
#include <stdexcept>
#include <utility>
#include <vector>

#include "agent_utils.h"
#include "random_selector.h"
#include "visible_world.h"

namespace {

struct Move {
    Action action;
    Features features;
    double value;
};

std::vector<Move> PossibleMoves(const WorldState& worldState, const Weights& weights)
{
    std::vector<Move> moves;
    const auto add = [&](const Action& action) {
        const auto features = DescribeMove(worldState, action);
        moves.push_back({ action, features, Value(features, weights) });
    };

    add(Stop {});
    for (const auto& direction :
         get_possible_actions(worldState.pacman.point, worldState.layout.Walls()))
        add(direction);

    return moves;
}

const Move& Best(const std::vector<Move>& moves)
{
    return *std::max_element(moves.begin(), moves.end(), [](const Move& lhs, const Move& rhs) {
        return lhs.value < rhs.value;
    });
}

double Reward(const WorldState& before, const WorldState& after, const TrainingSettings& settings)
{
    const double points = after.gameState.score - before.gameState.score;
    double reward = points / std::max(before.config.foodEatingScore, 1);

    if (after.gameState.Won())
        reward += settings.winReward;
    if (after.gameState.Lost())
        reward += settings.loseReward;

    return reward;
}

GameResult ResultOf(const WorldState& worldState, const std::size_t ticks)
{
    const auto& state = worldState.gameState;

    return { state.Won(), state.Lost(), state.score, ticks,
             worldState.food.CountOtherValues() };
}

}

GameResult PlayGame(WorldState worldState, AgentImpl& pacman, const Ghosts& ghosts,
                    const std::size_t maxTicks, const TimeLimit& timeLimit)
{
    StartPacman(pacman, worldState, timeLimit);
    StartGame(ghosts, worldState, timeLimit);

    std::size_t ticks = 0;
    for (; ticks < maxTicks && !worldState.gameState.Over(); ticks++) {
        auto actions = GhostActions(ghosts, worldState);
        actions.insert({ 0, PacmanAction(pacman, worldState) });
        worldState = NextState(worldState, actions);
    }

    return ResultOf(worldState, ticks);
}

Weights Train(const std::vector<WorldState>& starts, const TrainingSettings& settings,
              std::mt19937& generator,
              const std::function<void(std::size_t game, const GameResult&)>& onGameOver)
{
    if (settings.games == 0 || starts.empty())
        throw std::invalid_argument("cannot learn without playing games");

    std::vector<Ghosts> ghosts;
    for (const auto& start : starts)
        ghosts.push_back(MakeGhosts(settings.ghosts, start, generator));

    Weights weights {};
    Weights sum {};
    std::size_t summed = 0;
    std::uniform_real_distribution<double> chance(0.0, 1.0);

    for (std::size_t game = 0; game < settings.games; game++) {
        const double left = 1.0 - static_cast<double>(game) / static_cast<double>(settings.games);
        const double learningRate = settings.learningRate * left;
        const double exploration = settings.exploration * left;

        auto world = starts.at(game % starts.size());
        StartGame(ghosts.at(game % starts.size()), world, {});
        auto moves = PossibleMoves(world, weights);
        std::size_t ticks = 0;
        for (; ticks < settings.maxTicks && !world.gameState.Over(); ticks++) {
            const auto move = chance(generator) < exploration
                ? *SelectRandomly(moves.begin(), moves.end(), generator)
                : Best(moves);

            auto actions = GhostActions(ghosts.at(game % starts.size()), world);
            actions.insert({ 0, move.action });
            auto next = NextState(world, actions);

            double target = Reward(world, next, settings);
            if (!next.gameState.Over()) {
                moves = PossibleMoves(next, weights);
                target += settings.discount * Best(moves).value;
            }

            const double error = target - Value(move.features, weights);
            for (std::size_t i = 0; i < FeatureCount; i++)
                weights.at(i) += learningRate * error * move.features.at(i);

            world = std::move(next);
        }

        if (game >= settings.games / 2) {
            for (std::size_t i = 0; i < FeatureCount; i++)
                sum.at(i) += weights.at(i);
            summed++;
        }

        if (onGameOver)
            onGameOver(game, ResultOf(world, ticks));
    }

    for (auto& weight : sum)
        weight /= static_cast<double>(summed);

    return sum;
}
