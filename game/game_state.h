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

#include "agent.h"
#include "game_config.h"
#include "layout.h"
#include "point.h"
#include <iostream>
#include <map>
#include <optional>

struct GameState {
    GameState()
        : lost(std::nullopt)
        , won(std::nullopt)
        , score(0)
    {
    }

    bool Won() const { return won.value_or(false); }
    bool Lost() const { return lost.value_or(false); }
    bool Over() const { return Won() || Lost(); }

    std::optional<bool> lost;
    std::optional<bool> won;
    int score;
};

struct WorldState {
    WorldState(const std::string& layoutFile, const GameConfig& gameConfig = GameConfig())
        : pacman()
        , food(0, 0, false)
        , scaredTimer(0)
        , layout(layoutFile)
        , config(gameConfig)
    {
        capsules = layout.Capsules();
        food = layout.Food();

        for (const auto& agent : layout.Agents()) {
            if (agent.type == AgentType::PACMAN) {
                pacman = agent;
            } else {
                ghosts.insert({ agent.id, agent });
            }
        }
    }

    Agent pacman;
    std::map<std::size_t, Agent> ghosts;
    std::vector<Point> capsules;
    Grid<bool> food;
    std::size_t scaredTimer;
    GameState gameState;
    Layout layout;
    GameConfig config;
};

std::ostream& operator<<(std::ostream& os, const GameState& gameState);
