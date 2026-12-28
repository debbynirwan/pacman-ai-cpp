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
#include "planning_graph_pacman_impl.h"
#include "visible_world.h"
#include <chrono>
#include <fstream>
#include <gtest/gtest.h>
#include <optional>

namespace {

WorldState MakeWorld(const std::string& content, const std::optional<std::size_t>& sight = {})
{
    const std::string fileName = "planning_graph.lay";
    std::ofstream(fileName) << content;
    GameConfig config;
    config.sight = sight;

    return { fileName, config };
}

Action FirstAction(const WorldState& worldState, const PlanningGraphPacmanSettings& settings
                                                 = PlanningGraphPacmanSettings())
{
    PlanningGraphPacmanImpl pacman(true, settings);
    StartPacman(pacman, worldState, {});

    return PacmanAction(pacman, worldState);
}

// Only survival counts for it.
PlanningGraphPacmanSettings Patient()
{
    PlanningGraphPacmanSettings settings;
    settings.patience = 1.0;
    settings.hunger = 0.0;

    return settings;
}

void Scare(WorldState& world, const std::size_t timer)
{
    for (auto& [id, ghost] : world.ghosts)
        ghost.status = AgentStatus::SCARED;
    world.scaredTimer = timer;
}

}

TEST(PlanningGraphPacmanTest, CanBeMadeWithSettings)
{
    EXPECT_NE(MakePacman("planning_graph"), nullptr);
    EXPECT_NE(MakePacman("planning_graph:horizon=5,risk_discount=1,patience=0.9,hunger=0"),
              nullptr);
    EXPECT_THROW(MakePacman("planning_graph:horizn=5"), std::invalid_argument);
}

TEST(PlanningGraphPacmanTest, GoesToNearestFood)
{
    EXPECT_EQ(FirstAction(MakeWorld("%%%%%%%%\n%.  P .%\n%%%%%%%%\n")), Action(Direction::EAST));
}

TEST(PlanningGraphPacmanTest, GoesToFoodBeyondTheLastLayer)
{
    PlanningGraphPacmanSettings settings;
    settings.horizon = 2;

    const auto world = MakeWorld("%%%%%%%%%%%%%%%\n%.    P      .%\n%%%%%%%%%%%%%%%\n");
    EXPECT_EQ(FirstAction(world, settings), Action(Direction::WEST));
}

TEST(PlanningGraphPacmanTest, AvoidsGhosts)
{
    EXPECT_EQ(FirstAction(MakeWorld("%%%%%%%%%\n%.  P G.%\n%%%%%%%%%\n")), Action(Direction::WEST));
}

TEST(PlanningGraphPacmanTest, DoesNotGetTrapped)
{
    // The nearest food is in a dead end, and the ghost gets there before Pac-man is out again.
    const std::string withoutGhost = "%%%%%%%%%%%\n"
                                     "%.  P     %\n"
                                     "%%%% %%%% %\n"
                                     "%         %\n"
                                     "%.%%%%%%% %\n"
                                     "%         %\n"
                                     "%%%%%%%%%%%\n";
    auto withGhost = withoutGhost;
    withGhost[withGhost.find('P') + 3] = 'G';

    EXPECT_EQ(FirstAction(MakeWorld(withoutGhost)), Action(Direction::WEST));
    EXPECT_NE(FirstAction(MakeWorld(withGhost)), Action(Direction::WEST));
}

TEST(PlanningGraphPacmanTest, TakesARiskOnlyForTheLastFood)
{
    // The food is in a dead end, and the ghost could block the way out. If it was the last one,
    // Pac-man has won before that.
    const std::string lastFood = "%%%%%%%%%%%\n"
                                 "%.P G     %\n"
                                 "%% %%%%%% %\n"
                                 "%         %\n"
                                 "%%%%%%%%%%%\n";
    auto moreFood = lastFood;
    moreFood[moreFood.rfind(' ')] = '.';

    EXPECT_EQ(FirstAction(MakeWorld(lastFood), Patient()), Action(Direction::WEST));
    EXPECT_EQ(FirstAction(MakeWorld(moreFood), Patient()), Action(Direction::SOUTH));
}

TEST(PlanningGraphPacmanTest, GetsCapsuleIfThereIsNoOtherWayOut)
{
    // Both ways are dead ends, and the ghost could follow.
    const std::string withoutCapsule = "%%%%%%%%%%%\n"
                                       "%.   P    %\n"
                                       "%%%%% %%%%%\n"
                                       "%.   G    %\n"
                                       "%%%%%%%%%%%\n";
    auto withCapsule = withoutCapsule;
    withCapsule[withCapsule.find('P') + 4] = 'o';

    EXPECT_EQ(FirstAction(MakeWorld(withoutCapsule), Patient()), Action(Direction::WEST));
    EXPECT_EQ(FirstAction(MakeWorld(withCapsule), Patient()), Action(Direction::EAST));

    // This one does not last until Pac-man has passed the ghost.
    auto shortEffect = MakeWorld(withCapsule);
    shortEffect.config.scaredTick = 1;
    EXPECT_EQ(FirstAction(shortEffect, Patient()), Action(Direction::WEST));
}

TEST(PlanningGraphPacmanTest, PassesScaredGhosts)
{
    // The ghost starts far away from where Pac-man meets it.
    auto world = MakeWorld("%%%%%%%%%%%%%%%\n%G.     P     %\n%%%%%%%%%%%%%%%\n");
    world.ghosts.begin()->second.point.x = 7;
    EXPECT_NE(FirstAction(world), Action(Direction::WEST));

    Scare(world, 20);
    EXPECT_EQ(FirstAction(world), Action(Direction::WEST));

    // It is dangerous again before Pac-man gets there.
    Scare(world, 1);
    EXPECT_NE(FirstAction(world), Action(Direction::WEST));
}

TEST(PlanningGraphPacmanTest, DoesNotEatGhostNextToItsStart)
{
    // The ghost would come back at its start, which is next to where Pac-man eats it.
    auto world = MakeWorld("%%%%%%%%%\n%.. G P %\n%%%%%%%%%\n");
    world.ghosts.begin()->second.point.x++;
    Scare(world, 20);

    EXPECT_NE(FirstAction(world), Action(Direction::WEST));
}

TEST(PlanningGraphPacmanTest, RemembersGhostsThatItNoLongerSees)
{
    const std::string map = "%%%%%%%%%%%%\n"
                            "%.   P    .%\n"
                            "%%%%%%%%%%%%\n";
    auto withGhost = map;
    withGhost[withGhost.find('P') - 2] = 'G';

    // Pac-man sees the first ghost only at the start.
    const auto world = MakeWorld(withGhost, 1);
    ASSERT_TRUE(VisibleWorld(world).ghosts.empty());

    EXPECT_EQ(FirstAction(MakeWorld(map, 1)), Action(Direction::WEST));
    EXPECT_EQ(FirstAction(world), Action(Direction::EAST));
}

TEST(PlanningGraphPacmanTest, LosesItsPatience)
{
    // The ghost stays next to the food.
    const auto world = MakeWorld("%%%%%%%%%%%%\n%     P.G  %\n%%%%%%%%%%%%\n");
    const auto waitsFor = [&world](const double hunger) {
        PlanningGraphPacmanSettings settings;
        settings.hunger = hunger;
        PlanningGraphPacmanImpl pacman(true, settings);
        StartPacman(pacman, world, {});

        int moves = 0;
        while (moves < 200 && PacmanAction(pacman, world) != Action(Direction::EAST))
            moves++;

        // It is patient again in a new game.
        StartPacman(pacman, world, {});
        EXPECT_NE(PacmanAction(pacman, world), Action(Direction::EAST));

        return moves;
    };

    EXPECT_EQ(waitsFor(0.0), 200);
    EXPECT_LT(waitsFor(0.05), 200);
    EXPECT_GT(waitsFor(0.05), 0);
}

TEST(PlanningGraphPacmanTest, StopsIfItCannotMoveOrPlan)
{
    EXPECT_EQ(FirstAction(MakeWorld("%%%%%\n%P%.%\n%%%%%\n")), Action(Stop {}));

    PlanningGraphPacmanSettings settings;
    settings.horizon = 0;
    EXPECT_EQ(FirstAction(MakeWorld("%%%%%\n%P .%\n%%%%%\n"), settings), Action(Stop {}));
}

TEST(PlanningGraphPacmanTest, SurvivesWithoutFoodThatItCanReach)
{
    EXPECT_EQ(FirstAction(MakeWorld("%%%%%%%%%\n%    PG %\n%%%%%%%%%\n%.      %\n%%%%%%%%%\n")),
              Action(Direction::WEST));
}

TEST(PlanningGraphPacmanTest, WinsWithoutGhosts)
{
    auto world = MakeWorld("%%%%%%%\n%P.%..%\n%...%.%\n%.%...%\n%%%%%%%\n");
    PlanningGraphPacmanImpl pacman(true);
    StartPacman(pacman, world, {});

    for (int tick = 0; tick < 100 && !world.gameState.Over(); tick++)
        Advance(world, { { 0, PacmanAction(pacman, world) } });

    EXPECT_TRUE(world.gameState.Won());
}

int main(int argc, char** argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
