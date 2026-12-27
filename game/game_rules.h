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

#include <map>
#include <string>

#include "agent.h"
#include "game_state.h"

using AgentActions = std::map<std::size_t, Action>;

// What the world looks like if the agents take these actions. Planners can use this to look
// ahead, because it changes neither the given state nor the running game. Agents without an
// action stay where they are. Nothing changes anymore once the game is over.
WorldState NextState(const WorldState& worldState, const AgentActions& agentActions);

// Does the same, but changes the given state. This is faster if nobody needs the old one.
void Advance(WorldState& worldState, const AgentActions& agentActions);

class GameRules {
public:
    GameRules(const std::string& layoutFile, const GameConfig& config);

    const WorldState& Tick(const AgentActions& agentActions);
    const Layout& GetLayout() const { return m_worldState.layout; }
    const WorldState& GetCurrentWorldState() const { return m_worldState; }

private:
    WorldState m_worldState;
};
