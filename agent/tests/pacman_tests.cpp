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
#include "tfd_pacman_impl.h"
#include <algorithm>
#include <chrono>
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

Action TfdAction(const WorldState& worldState,
                 const TfdPacmanSettings& settings = TfdPacmanSettings())
{
    return TfdPacmanImpl(true, settings).GetAction(worldState, 0);
}

}

TEST(PacmanFactoryTest, MakesBuiltInPacmen)
{
    EXPECT_NE(MakePacman("random"), nullptr);
    EXPECT_NE(MakePacman("Nearest_Food"), nullptr);
    EXPECT_NE(MakePacman("tfd"), nullptr);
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

TEST(PacmanFactoryTest, MakesPacmenWithSettings)
{
    EXPECT_NE(MakePacman("tfd:horizon=3,risk_discount=0.5,max_tried_moves=9,danger_distance=2"),
              nullptr);
    EXPECT_NE(MakePacman("simulation:simulations=9,horizon=3,futures=2,certainty=1,"
                         "risk_per_food=0.1,samples=5,seed=8"),
              nullptr);

    EXPECT_THROW(MakePacman("tfd:horizn=3"), std::invalid_argument);
    EXPECT_THROW(MakePacman("tfd:horizon=far"), std::invalid_argument);
    EXPECT_THROW(MakePacman("nearest_food:horizon=3"), std::invalid_argument);
    EXPECT_EQ(MakePacman("unknown:horizon=3"), nullptr);
}

TEST(PacmanFactoryTest, RegisteredPacmenCanHaveSettings)
{
    int level = 1;
    RegisterPacman("with_level", [&level](AgentSettings& settings) {
        settings.Read("level", level);
        return MakePacman("random");
    });

    EXPECT_NE(MakePacman("With_Level:level=5"), nullptr);
    EXPECT_EQ(level, 5);
    EXPECT_THROW(MakePacman("with_level:other=5"), std::invalid_argument);

    const auto maker = [] { return MakePacman("random"); };
    EXPECT_THROW(RegisterPacman("name:x", maker), std::invalid_argument);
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

TEST(TfdPacmanTest, GoesToNearestFood)
{
    const auto action = TfdAction(MakeWorld("%%%%%%%%\n%.  P .%\n%%%%%%%%\n"));

    EXPECT_EQ(std::get<Direction>(action), Direction::EAST);
}

TEST(TfdPacmanTest, AvoidsGhosts)
{
    const auto action = TfdAction(MakeWorld("%%%%%%%%%\n%.  P G.%\n%%%%%%%%%\n"));

    EXPECT_EQ(std::get<Direction>(action), Direction::WEST);
}

TEST(TfdPacmanTest, GetsCapsuleIfGhostIsNear)
{
    // The food is nearer than the capsule.
    const std::string withoutGhost = "%%%%%%%%%%%%\n%.o  P .   %\n%%%%%%%%%%%%\n";
    const std::string withGhost = "%%%%%%%%%%%%\n%.o  P .  G%\n%%%%%%%%%%%%\n";

    EXPECT_EQ(std::get<Direction>(TfdAction(MakeWorld(withoutGhost))), Direction::EAST);
    EXPECT_EQ(std::get<Direction>(TfdAction(MakeWorld(withGhost))), Direction::WEST);
}

TEST(TfdPacmanTest, DoesNotEatGhostNextToItsStart)
{
    // The ghost would come back at its start, which is next to where Pac-man eats it.
    auto world = MakeWorld("%%%%%%%%%\n%.. G P %\n%%%%%%%%%\n");
    world.ghosts.begin()->second.point.x++;
    world.ghosts.begin()->second.status = AgentStatus::SCARED;
    world.scaredTimer = 20;

    const auto action = TfdAction(world);
    EXPECT_TRUE(std::holds_alternative<Stop>(action)
                || std::get<Direction>(action) == Direction::EAST);

    // It is safe to eat the ghost further away.
    world = MakeWorld("%%%%%%%%%\n%G.  . P%\n%%%%%%%%%\n");
    world.ghosts.begin()->second.point.x = 6;
    world.ghosts.begin()->second.status = AgentStatus::SCARED;
    world.scaredTimer = 20;
    EXPECT_EQ(std::get<Direction>(TfdAction(world)), Direction::WEST);
}

TEST(TfdPacmanTest, TakesSafestMoveIfThereIsNoPlan)
{
    const auto world = MakeWorld("%%%%%%%%%\n%.  PG .%\n%%%%%%%%%\n");
    TfdPacmanSettings settings;

    settings.maxTriedMoves = 0;
    EXPECT_EQ(std::get<Direction>(TfdAction(world, settings)), Direction::WEST);

    settings.horizon = 0;
    EXPECT_EQ(std::get<Direction>(TfdAction(world, settings)), Direction::WEST);

    settings.acceptableRisks.clear();
    EXPECT_EQ(std::get<Direction>(TfdAction(world, settings)), Direction::WEST);
}

TEST(TfdPacmanTest, StopsIfItCannotMove)
{
    const auto action = TfdAction(MakeWorld("%%%%%\n%P%.%\n%%%%%\n"));

    EXPECT_TRUE(std::holds_alternative<Stop>(action));
}

TEST(TfdPacmanTest, WinsWithoutGhosts)
{
    auto world = MakeWorld("%%%%%%%\n%P.%..%\n%...%.%\n%.%...%\n%%%%%%%\n");

    for (int tick = 0; tick < 100 && !world.gameState.Over(); tick++)
        world = NextState(world, { { 0, TfdAction(world) } });

    EXPECT_TRUE(world.gameState.Won());
}

TEST(TfdPacmanTest, KeepsTheTimeLimit)
{
    // Both directions are safe for one move, but only a plan leads to the food.
    const auto world = MakeWorld("%%%%%%%%%%%%%%\n%. P        G%\n%%%%%%%%%%%%%%\n");
    TfdPacmanImpl pacman(true);

    pacman.StartGame(world, 0, std::chrono::seconds(0));
    EXPECT_EQ(pacman.GetAction(world, 0), Action(Direction::EAST));

    // A new game can have another limit.
    pacman.StartGame(world, 0, {});
    EXPECT_EQ(pacman.GetAction(world, 0), Action(Direction::WEST));
}

int main(int argc, char** argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
