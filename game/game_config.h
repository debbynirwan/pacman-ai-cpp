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
#include <optional>
#include <string>

struct GameConfig {
    std::size_t scaredTick = 50;
    int foodEatingScore = 100;
    int ghostEatingScore = 200;
    int movementCost = 10;

    // How many steps away a ghost can be so that Pac-man still sees it. It cannot look through
    // walls: this is the length of the way. Pac-man sees all ghosts if there is no value.
    std::optional<std::size_t> sight {};
};

// Reads the rules of the game from a yaml file. Missing values keep their defaults.
GameConfig LoadGameConfig(const std::string& fileName);
