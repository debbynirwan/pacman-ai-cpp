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
#include "pacman_factory.h"
#include "random_ghost_impl.h"
#include <algorithm>
#include <fstream>
#include <gtest/gtest.h>
#include <stdexcept>

namespace {

WorldState MakeWorld(const std::string& content)
{
    const std::string fileName = "generated.lay";
    std::ofstream(fileName) << content;
    return { fileName };
}

Action NearestFoodAction(const WorldState& worldState)
{
    return MakePacman("nearest_food")->GetAction(worldState, 0);
}

}

TEST(PacmanFactoryTest, MakesBuiltInPacmen)
{
    EXPECT_NE(MakePacman("random"), nullptr);
    EXPECT_NE(MakePacman("Nearest_Food"), nullptr);
    EXPECT_EQ(MakePacman("unknown"), nullptr);
}

TEST(PacmanFactoryTest, MakesRegisteredPacman)
{
    const auto maker = [] { return MakePacman("random"); };
    RegisterPacman("Mine", maker);

    EXPECT_NE(MakePacman("mine"), nullptr);

    const auto names = PacmanNames();
    EXPECT_NE(std::find(names.begin(), names.end(), "mine"), names.end());

    EXPECT_THROW(RegisterPacman("MINE", maker), std::invalid_argument);
    EXPECT_THROW(RegisterPacman("random", maker), std::invalid_argument);
    EXPECT_THROW(RegisterPacman("", maker), std::invalid_argument);
}

TEST(NearestFoodPacmanTest, GoesToNearestFood)
{
    const auto action = NearestFoodAction(MakeWorld("%%%%%%%%\n%.  P .%\n%%%%%%%%\n"));

    EXPECT_EQ(std::get<Direction>(action), Direction::EAST);
}

TEST(NearestFoodPacmanTest, AvoidsGhosts)
{
    const auto action = NearestFoodAction(MakeWorld("%%%%%%%%%\n%.  P G.%\n%%%%%%%%%\n"));

    EXPECT_EQ(std::get<Direction>(action), Direction::WEST);
}

TEST(NearestFoodPacmanTest, RunsAwayIfThereIsNoSafeWay)
{
    const auto action = NearestFoodAction(MakeWorld("%%%%%%%%%\n%   PG .%\n%%%%%%%%%\n"));

    EXPECT_EQ(std::get<Direction>(action), Direction::WEST);
}

TEST(NearestFoodPacmanTest, WinsWithoutGhosts)
{
    auto world = MakeWorld("%%%%%%%\n%P.%..%\n%...%.%\n%.%...%\n%%%%%%%\n");

    for (int tick = 0; tick < 100 && !world.gameState.Over(); tick++)
        world = NextState(world, { { 0, NearestFoodAction(world) } });

    EXPECT_TRUE(world.gameState.Won());
}

int main(int argc, char** argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
