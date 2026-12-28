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
#include "ghost_factory.h"
#include "hunting_ghost_impl.h"
#include "pacman_factory.h"
#include "simulation_pacman_impl.h"
#include "visible_world.h"
#include <algorithm>
#include <fstream>
#include <gtest/gtest.h>
#include <optional>

namespace {

WorldState MakeWorld(const std::string& content, const std::optional<std::size_t>& sight)
{
    const std::string fileName = "generated_visible.lay";
    std::ofstream(fileName) << content;
    GameConfig config;
    config.sight = sight;
    return { fileName, config };
}

// Ghost 1 is 2 steps away. Ghost 2 is behind a wall, 8 steps away.
WorldState MakeWalls(const std::optional<std::size_t>& sight)
{
    return MakeWorld("%%%%%%%\n%P G .%\n%%%%% %\n%  G  %\n%%%%%%%\n", sight);
}

// Remembers what it gets to see.
class Watcher : public AgentImpl {
public:
    Watcher()
        : AgentImpl(true)
    {
    }

    void StartGame(const WorldState& start, const std::size_t, const TimeLimit&) override
    {
        atStart = start.ghosts.size();
    }

    std::variant<Direction, Stop> GetAction(const WorldState& worldState,
                                            const std::size_t) override
    {
        atMove = worldState.ghosts.size();
        return Stop {};
    }

    std::size_t atStart = 100;
    std::size_t atMove = 100;
};

SimulationPacmanSettings WithoutSimulations()
{
    SimulationPacmanSettings settings;
    settings.simulations = 0;
    return settings;
}

}

TEST(VisibleWorldTest, HidesGhostsThatAreTooFarAway)
{
    const auto visible = [](const std::optional<std::size_t>& sight) {
        return VisibleWorld(MakeWalls(sight)).ghosts;
    };

    EXPECT_EQ(visible(std::nullopt).size(), 2);
    EXPECT_EQ(visible(0).size(), 0);
    EXPECT_EQ(visible(1).size(), 0);
    ASSERT_EQ(visible(2).size(), 1);
    EXPECT_EQ(visible(2).count(1), 1);
    EXPECT_EQ(visible(7).size(), 1);   // It does not look through the wall.
    EXPECT_EQ(visible(8).size(), 2);
}

TEST(VisibleWorldTest, ShowsEverythingElse)
{
    const auto world = MakeWalls(1);
    const auto visible = VisibleWorld(world);

    EXPECT_EQ(visible.food.CountOtherValues(), world.food.CountOtherValues());
    EXPECT_EQ(visible.pacman.point, world.pacman.point);
    EXPECT_EQ(visible.layout, world.layout);
}

TEST(VisibleWorldTest, PacmanOnlyGetsWhatItSees)
{
    Watcher pacman;
    StartPacman(pacman, MakeWalls(2), {});
    PacmanAction(pacman, MakeWalls(2));
    EXPECT_EQ(pacman.atStart, 1);
    EXPECT_EQ(pacman.atMove, 1);

    StartPacman(pacman, MakeWalls(std::nullopt), {});
    PacmanAction(pacman, MakeWalls(std::nullopt));
    EXPECT_EQ(pacman.atStart, 2);
    EXPECT_EQ(pacman.atMove, 2);
}

TEST(VisibleWorldTest, EveryPacmanCanPlay)
{
    const auto start = MakeWorld("%%%%%%%%%%%%%\n"
                                 "%....G......%\n"
                                 "%.%%.%%%.%%.%\n"
                                 "%o%.......%o%\n"
                                 "%.%%.%%%.%%.%\n"
                                 "%G....P....G%\n"
                                 "%%%%%%%%%%%%%\n",
                                 2);

    for (const auto& name :
         { "random", "nearest_food", "tfd", "planning_graph", "simulation:simulations=60,horizon=15",
           "simulation:simulations=60,horizon=15,guesses=1",
           "simulation:simulations=60,horizon=15,guesses=0" }) {
        const auto pacman = MakePacman(name);
        for (std::mt19937::result_type seed = 0; seed < 5; seed++) {
            std::mt19937 generator(seed);
            auto world = start;
            const auto ghosts = MakeGhosts("mixed", world, generator);
            StartPacman(*pacman, world, {});
            for (int tick = 0; tick < 100 && !world.gameState.Over(); tick++) {
                auto actions = GhostActions(ghosts, world);
                actions[0] = PacmanAction(*pacman, world);
                Advance(world, actions);
            }
            EXPECT_LT(world.gameState.score, 10000) << name;
        }
    }
}

TEST(GuessesTest, KnowsWhereSeenGhostsAre)
{
    SimulationPacmanImpl pacman(true, WithoutSimulations());
    const auto world = MakeWalls(std::nullopt);
    StartPacman(pacman, world, {});
    PacmanAction(pacman, world);

    ASSERT_EQ(pacman.Guesses().size(), 1);
    EXPECT_EQ(pacman.Guesses().front().at(2).point, Point(3, 3));
}

TEST(GuessesTest, FollowsGhostsThatItDoesNotSee)
{
    SimulationPacmanImpl pacman(true, WithoutSimulations());
    auto world = MakeWorld("%%%%%%%%%%%%%%%%%%%\n%P       G       .%\n%%%%%%%%%%%%%%%%%%%\n", 3);
    StartPacman(pacman, world, {});

    // The map shows where ghosts start.
    PacmanAction(pacman, world);
    EXPECT_EQ(pacman.Guesses().size(), SimulationPacmanSettings().guesses);
    for (const auto& guess : pacman.Guesses())
        EXPECT_EQ(guess.at(1).point, Point(9, 1));

    // Pac-man stops, and does not see where the ghost goes.
    for (int tick = 1; tick <= 6; tick++) {
        Advance(world, { { 0, Stop {} }, { 1, Direction::EAST } });
        PacmanAction(pacman, world);

        for (const auto& guess : pacman.Guesses()) {
            const auto& point = guess.at(1).point;
            EXPECT_LE(std::abs(point.x - 9), tick);
            EXPECT_GT(point.x, 1 + 3) << "Pac-man would see it";
        }
    }

    // It could be in many places now.
    const auto isAt = [&](const int x) {
        return std::any_of(pacman.Guesses().begin(), pacman.Guesses().end(),
                           [x](const auto& guess) { return guess.at(1).point.x == x; });
    };
    EXPECT_TRUE(isAt(5));
    EXPECT_TRUE(isAt(9));

    // Now it comes back, and there is no doubt anymore.
    world.ghosts.at(1).point = Point(4, 1);
    PacmanAction(pacman, world);
    ASSERT_EQ(pacman.Guesses().size(), 1);
    EXPECT_EQ(pacman.Guesses().front().at(1).point, Point(4, 1));
}

TEST(GuessesTest, KnowsThatHiddenGhostsAreScared)
{
    SimulationPacmanImpl pacman(true, WithoutSimulations());
    auto world = MakeWorld("%%%%%%%%%%%%%%%%%%%\n%Po              G%\n%%%%%%%%%%%%%%%%%%%\n", 3);
    world.food.Set(1, 1, true);   // Otherwise Pac-man has already won.
    StartPacman(pacman, world, {});
    PacmanAction(pacman, world);
    EXPECT_EQ(pacman.Guesses().front().at(1).status, AgentStatus::NORMAL);

    Advance(world, { { 0, Direction::EAST }, { 1, Stop {} } });
    PacmanAction(pacman, world);
    ASSERT_GT(world.scaredTimer, 0);
    for (const auto& guess : pacman.Guesses())
        EXPECT_EQ(guess.at(1).status, AgentStatus::SCARED);
}

TEST(GuessesTest, DoesNotKnowSecretGhosts)
{
    RegisterGhosts(
        "secret",
        [](const std::size_t, std::mt19937& generator) {
            return std::make_unique<HuntingGhostImpl>(false, Hunt::CHASE, generator);
        },
        Predictable::NO);

    SimulationPacmanImpl pacman(true, WithoutSimulations());
    StartPacman(pacman, MakeWalls(std::nullopt), {});
    EXPECT_EQ(pacman.Beliefs().at(1).count("chase"), 1);
    EXPECT_EQ(pacman.Beliefs().at(1).count("secret"), 0);
}

int main(int argc, char** argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
