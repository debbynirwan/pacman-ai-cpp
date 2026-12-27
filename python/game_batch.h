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
#include <string>
#include <vector>

#include "game.h"

// Many games on the same map that are played at the same time
class GameBatch {
public:
    // jobs is how many threads play them. The results do not depend on it.
    GameBatch(const std::string& layoutFile, const std::string& ghosts, const GameConfig& config,
              const std::size_t size, const std::size_t jobs);

    // Starts some of the games again.
    void Reset(const std::vector<std::size_t>& which, const std::vector<Seed>& seeds);

    // There is one action for each game. Games for which play is false stay as they are. Nothing
    // moves if one of the actions is wrong or one of the games is over.
    void Step(const std::vector<std::size_t>& actions, const std::vector<bool>& play);

    // One after the other, see Game::WriteObservation
    void WriteObservations(float* values) const;

    const std::vector<Game>& Games() const { return m_games; }

private:
    void ForEach(const std::function<void(const std::size_t)>& run) const;

    std::size_t m_gamesPerJob;
    std::vector<Game> m_games;
};
