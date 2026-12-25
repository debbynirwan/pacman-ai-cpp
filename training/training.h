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
#include <functional>
#include <random>

#include "agent_impl.h"
#include "game_rules.h"
#include "q_learning_pacman_impl.h"

struct GameResult {
    bool won;
    bool lost;
    int score;
    std::size_t ticks;
};

// The ghosts move like RandomGhostImpl, but the same generator always gives the same game.
AgentActions RandomGhostActions(const WorldState& worldState, std::mt19937& generator);

// Plays a game without a display. A game that takes too long is neither won nor lost.
GameResult PlayGame(WorldState worldState, AgentImpl& pacman, std::mt19937& generator,
                    const std::size_t maxTicks = 2000);

struct TrainingSettings {
    std::size_t games = 2000;

    // How much later rewards count, compared to one tick earlier
    double discount = 0.8;

    // How much to change the weights after each move, and how often to try a random move. Both
    // become smaller during the training and reach zero at the end.
    double learningRate = 0.01;
    double exploration = 0.1;

    // Added to the rewards, which are the changes of the score divided by the score for food
    double winReward = 5.0;
    double loseReward = -40.0;

    std::size_t maxTicks = 2000;
};

// Learns the weights with approximate Q-learning. It does not know the rules or what the ghosts
// will do, but only sees what happens after each move:
//
//   error   = reward + discount * value of the best next move - value of the move
//   weights = weights + learning rate * error * features of the move
//
// The result is the average of the weights in the second half of the training, because single games
// change them a lot. Throws std::invalid_argument if there are no games to play.
Weights Train(const WorldState& start, const TrainingSettings& settings, std::mt19937& generator,
              const std::function<void(std::size_t game, const GameResult&)>& onGameOver = {});
