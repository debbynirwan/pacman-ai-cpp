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
#include "game_config.h"

#include "yaml-cpp/yaml.h"
#include <stdexcept>

GameConfig LoadGameConfig(const std::string& fileName)
{
    const auto configs = YAML::LoadFile(fileName)["configs"];
    GameConfig config;

    if (!configs)
        return config;

    const auto scaredTick = configs["scared_tick"].as<int>(static_cast<int>(config.scaredTick));
    if (scaredTick < 0)
        throw std::invalid_argument("scared_tick must not be negative in " + fileName);

    if (configs["sight"]) {
        const auto sight = configs["sight"].as<int>();
        if (sight < 0)
            throw std::invalid_argument("sight must not be negative in " + fileName);

        config.sight = static_cast<std::size_t>(sight);
    }

    config.scaredTick = static_cast<std::size_t>(scaredTick);
    config.foodEatingScore = configs["food_eating_score"].as<int>(config.foodEatingScore);
    config.ghostEatingScore = configs["ghost_eating_score"].as<int>(config.ghostEatingScore);
    config.movementCost = configs["movement_cost"].as<int>(config.movementCost);

    return config;
}
