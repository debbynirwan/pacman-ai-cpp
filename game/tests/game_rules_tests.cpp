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
#include "game_rules.h"
#include <fstream>
#include <gtest/gtest.h>
#include <stdexcept>

class GameRulesTest : public ::testing::Test {
public:
    GameRulesTest()
        : gameRules("game_rules.lay", LoadGameConfig("../../configs/configs.yaml"))
    {
    }   // 20 x 5

protected:
    GameRules gameRules;
};

TEST_F(GameRulesTest, ScaredTimer)
{
    std::map<std::size_t, Action> actions;

    auto state_before = gameRules.GetCurrentWorldState();
    EXPECT_EQ(state_before.scaredTimer, 0);

    for (const auto& [id, ghost] : state_before.ghosts) {
        EXPECT_EQ(ghost.status, AgentStatus::NORMAL);
    }

    actions.insert({ 0, Direction::SOUTH });
    gameRules.Tick(actions);
    gameRules.Tick(actions);
    auto state_after = gameRules.GetCurrentWorldState();

    EXPECT_TRUE(state_after.scaredTimer > 0);

    for (const auto& [id, ghost] : state_after.ghosts) {
        EXPECT_EQ(ghost.status, AgentStatus::SCARED);
    }

    gameRules.Tick(actions);

    EXPECT_EQ(gameRules.GetCurrentWorldState().scaredTimer, state_after.scaredTimer - 1);
}

TEST_F(GameRulesTest, PacmanWon)
{
    std::map<std::size_t, Action> actions;

    auto state_before = gameRules.GetCurrentWorldState();
    EXPECT_FALSE(state_before.gameState.won.has_value());

    actions.insert({ 0, Direction::WEST });
    gameRules.Tick(actions);
    auto state_after = gameRules.GetCurrentWorldState();

    EXPECT_TRUE(state_after.gameState.won.value());
}

TEST_F(GameRulesTest, DecrementScore)
{
    std::map<std::size_t, Action> actions;

    auto state_before = gameRules.GetCurrentWorldState();
    EXPECT_EQ(state_before.gameState.score, 0);

    actions.insert({ 0, Direction::EAST });
    gameRules.Tick(actions);
    auto state_after = gameRules.GetCurrentWorldState();

    EXPECT_TRUE(state_after.gameState.score < 0);
}

TEST_F(GameRulesTest, IncrementScore)
{
    std::map<std::size_t, Action> actions;

    auto state_before = gameRules.GetCurrentWorldState();
    EXPECT_EQ(state_before.gameState.score, 0);

    actions.insert({ 0, Direction::WEST });
    gameRules.Tick(actions);
    auto state_after = gameRules.GetCurrentWorldState();

    EXPECT_TRUE(state_after.gameState.score > 0);
}

TEST_F(GameRulesTest, CannotWinAndLose)
{
    auto state = gameRules.GetCurrentWorldState();
    state.ghosts.at(1).point = Point(14, 1);

    // Pac-man eats the last food at (15, 1), and then the ghost catches Pac-man there.
    state = NextState(state, { { 0, Direction::WEST }, { 1, Direction::EAST } });

    EXPECT_TRUE(state.gameState.Lost());
    EXPECT_FALSE(state.gameState.Won());
}

TEST_F(GameRulesTest, GhostsAreNormalAfterScaredTimerHasExpired)
{
    auto state = gameRules.GetCurrentWorldState();
    state.config.scaredTick = 1;
    state = NextState(state, { { 0, Direction::SOUTH } });
    state = NextState(state, { { 0, Direction::SOUTH } });
    EXPECT_EQ(state.ghosts.at(1).status, AgentStatus::SCARED);

    state = NextState(state, {});
    EXPECT_EQ(state.scaredTimer, 0);
    EXPECT_EQ(state.ghosts.at(1).status, AgentStatus::NORMAL);
}

TEST_F(GameRulesTest, NextStateDoesNotChangeTheGame)
{
    const auto before = gameRules.GetCurrentWorldState();
    const auto next = NextState(before, { { 0, Direction::WEST } });

    EXPECT_TRUE(next.gameState.Won());
    EXPECT_EQ(next.pacman.point, Point(15, 1));
    EXPECT_FALSE(before.gameState.Over());
    EXPECT_EQ(before.pacman.point, Point(16, 1));
    EXPECT_EQ(gameRules.GetCurrentWorldState().pacman.point, Point(16, 1));

    // It predicts what the game does.
    const auto& actual = gameRules.Tick({ { 0, Direction::WEST } });
    EXPECT_EQ(actual.pacman.point, next.pacman.point);
    EXPECT_EQ(actual.gameState.score, next.gameState.score);
}

TEST_F(GameRulesTest, AdvanceDoesTheSameAsNextState)
{
    auto state = gameRules.GetCurrentWorldState();
    const auto next = NextState(state, { { 0, Direction::WEST } });
    Advance(state, { { 0, Direction::WEST } });

    EXPECT_EQ(state.pacman.point, next.pacman.point);
    EXPECT_EQ(state.gameState.score, next.gameState.score);
    EXPECT_TRUE(state.gameState.Won());
}

TEST_F(GameRulesTest, NothingChangesAfterTheGameIsOver)
{
    const auto won = NextState(gameRules.GetCurrentWorldState(), { { 0, Direction::WEST } });
    const auto after = NextState(won, { { 0, Direction::WEST } });

    EXPECT_EQ(after.pacman.point, won.pacman.point);
    EXPECT_EQ(after.gameState.score, won.gameState.score);
}

TEST(GameConfigTest, ReadsSight)
{
    const auto load = [](const std::string& content) {
        const std::string fileName = "generated_config.yaml";
        std::ofstream(fileName) << "configs:\n  scared_tick: 50\n" << content;
        return LoadGameConfig(fileName);
    };

    EXPECT_FALSE(load("").sight);
    EXPECT_EQ(load("  sight: 0\n").sight, 0);
    EXPECT_EQ(load("  sight: 5\n").sight, 5);
    EXPECT_THROW(load("  sight: -1\n"), std::invalid_argument);
}

int main(int argc, char** argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
