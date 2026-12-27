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
#include "simulation_pacman_impl.h"
#include <fstream>
#include <gtest/gtest.h>

namespace {

WorldState MakeWorld(const std::string& content)
{
    const std::string fileName = "generated_simulation.lay";
    std::ofstream(fileName) << content;
    return { fileName };
}

SimulationPacmanSettings WithSimulations(const std::size_t simulations)
{
    SimulationPacmanSettings settings;
    settings.simulations = simulations;
    return settings;
}

Action SimulationAction(const WorldState& world, const SimulationPacmanSettings& settings = {})
{
    return SimulationPacmanImpl(true, settings).GetAction(world, 0);
}

// What Pac-man thinks about a ghost after it has watched it for some time
Belief Watch(const std::string& ghostsName, WorldState world, const int ticks)
{
    std::mt19937 generator(3);
    const auto ghosts = MakeGhosts(ghostsName, world, generator);
    SimulationPacmanImpl pacman(true, WithSimulations(0));

    for (int tick = 0; tick < ticks && !world.gameState.Over(); tick++) {
        pacman.GetAction(world, 0);
        Advance(world, GhostActions(ghosts, world));
    }

    return pacman.Beliefs().at(1);
}

std::size_t CountWins(const WorldState& start, const SimulationPacmanSettings& settings)
{
    std::size_t won = 0;
    for (std::mt19937::result_type seed = 100; seed < 120; seed++) {
        auto world = start;
        std::mt19937 generator(seed);
        const auto ghosts = MakeGhosts("chase", world, generator);
        SimulationPacmanImpl pacman(true, settings);

        for (int tick = 0; tick < 300 && !world.gameState.Over(); tick++) {
            auto actions = GhostActions(ghosts, world);
            actions[0] = pacman.GetAction(world, 0);
            Advance(world, actions);
        }
        won += world.gameState.Won() ? 1 : 0;
    }

    return won;
}

}

TEST(SimulationPacmanTest, CanBeChosenByName) { EXPECT_NE(MakePacman("simulation"), nullptr); }

TEST(SimulationPacmanTest, GoesToNearestFood)
{
    const auto world = MakeWorld("%%%%%%%%%\n%.   P .%\n%%%%%%%%%\n");

    EXPECT_EQ(SimulationAction(world), Action(Direction::EAST));
    EXPECT_EQ(SimulationAction(world, WithSimulations(0)), Action(Direction::EAST));
}

TEST(SimulationPacmanTest, KeepsAwayFromGhosts)
{
    const auto world = MakeWorld("%%%%%%%%%%%\n%.    PG .%\n%%%%%%%%%%%\n");

    EXPECT_EQ(SimulationAction(world), Action(Direction::WEST));
    EXPECT_EQ(SimulationAction(world, WithSimulations(0)), Action(Direction::WEST));
}

TEST(SimulationPacmanTest, SimulationsShowTraps)
{
    // The nearest food is in a dead end, and a ghost comes from behind.
    const auto world = MakeWorld("%%%%%%%%%%%%%%\n"
                                 "%G   P ......%\n"
                                 "%%%%% %%%%%%%%\n"
                                 "%           .%\n"
                                 "% %%%%%%%%%% %\n"
                                 "%            %\n"
                                 "%%%%%%%%%%%%%%\n");

    EXPECT_EQ(SimulationAction(world, WithSimulations(0)), Action(Direction::EAST));
    EXPECT_EQ(SimulationAction(world), Action(Direction::SOUTH));
}

TEST(SimulationPacmanTest, WinsMoreOftenWithSimulations)
{
    const auto world = MakeWorld("%%%%%%%%%%%%%\n"
                                 "%....G......%\n"
                                 "%.%%.%%%.%%.%\n"
                                 "%.%.......%.%\n"
                                 "%.%%.%%%.%%.%\n"
                                 "%G....P.....%\n"
                                 "%%%%%%%%%%%%%\n");
    auto settings = WithSimulations(60);
    settings.futures = 15;
    settings.horizon = 20;

    EXPECT_GT(CountWins(world, settings), CountWins(world, WithSimulations(0)) + 4);
}

TEST(SimulationPacmanTest, FindsOutWhoTheGhostIs)
{
    const auto world = MakeWorld("%%%%%%%%%%%%%%%%%%%%%%%%\n%.P                   G%\n"
                                 "%%%%%%%%%%%%%%%%%%%%%%%%\n");

    const auto chaser = Watch("chase", world, 15);
    EXPECT_GT(chaser.at("chase"), 10 * chaser.at("random"));

    const auto random = Watch("random", world, 60);
    EXPECT_GT(random.at("random"), 10 * random.at("chase"));
    for (const auto& [name, probability] : random)
        EXPECT_GT(probability, 0.0) << name;
}

TEST(SimulationPacmanTest, CanPlaySeveralGames)
{
    SimulationPacmanImpl pacman(true, WithSimulations(20));

    pacman.GetAction(MakeWorld("%%%%%%%%%\n%.P  G G%\n%%%%%%%%%\n"), 0);
    EXPECT_EQ(pacman.Beliefs().size(), 2);

    pacman.GetAction(MakeWorld("%%%%%%%%%%%%\n%.P      G %\n%%%%%%%%%%%%\n"), 0);
    EXPECT_EQ(pacman.Beliefs().size(), 1);

    EXPECT_EQ(pacman.GetAction(MakeWorld("%%%%%\n%.P %\n%%%%%\n"), 0), Action(Direction::WEST));
    EXPECT_TRUE(pacman.Beliefs().empty());
}

TEST(SimulationPacmanTest, SameSeedGivesSameMoves)
{
    auto world = MakeWorld("%%%%%%%%%%%%\n"
                           "%....P  G .%\n"
                           "%.%%%%%%%%.%\n"
                           "%..........%\n"
                           "%%%%%%%%%%%%\n");
    SimulationPacmanImpl first(true, WithSimulations(30));
    SimulationPacmanImpl second(true, WithSimulations(30));

    for (int tick = 0; tick < 10 && !world.gameState.Over(); tick++) {
        const auto action = first.GetAction(world, 0);
        EXPECT_EQ(action, second.GetAction(world, 0));
        AgentActions actions;
        actions[0] = action;
        actions[1] = Direction::WEST;
        Advance(world, actions);
    }
}

TEST(SimulationPacmanTest, StopsIfItCannotMove)
{
    EXPECT_EQ(SimulationAction(MakeWorld("%%%%%\n%P%.%\n%%%%%\n")), Action(Stop {}));
}

TEST(SimulationPacmanTest, AcceptsExtremeSettings)
{
    const auto world = MakeWorld("%%%%%%%%%\n%.   PG.%\n%%%%%%%%%\n");
    SimulationPacmanSettings settings;

    settings.horizon = 0;
    EXPECT_EQ(SimulationAction(world, settings), Action(Direction::WEST));

    settings.horizon = 10;
    settings.futures = 0;
    EXPECT_EQ(SimulationAction(world, settings), Action(Direction::WEST));

    settings.samples = 0;
    EXPECT_NO_THROW(SimulationAction(world, settings));
}

int main(int argc, char** argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
