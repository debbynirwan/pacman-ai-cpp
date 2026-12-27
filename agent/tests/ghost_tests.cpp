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
#include "agent_utils.h"
#include "ghost_factory.h"
#include "hunting_ghost_impl.h"
#include <algorithm>
#include <fstream>
#include <gtest/gtest.h>
#include <stdexcept>

namespace {

WorldState MakeWorld(const std::string& content)
{
    const std::string fileName = "generated_ghosts.lay";
    std::ofstream(fileName) << content;
    return { fileName };
}

// Pac-man and the ghosts are on opposite sides of a ring.
WorldState MakeRing()
{
    return MakeWorld("%%%%%%%%%%%%%\n%     P     %\n%.%%%%%%%%%.%\n%    G G    %\n%%%%%%%%%%%%%\n");
}

HuntingGhostSettings WithSkill(const double skill)
{
    HuntingGhostSettings settings;
    settings.skill = skill;
    return settings;
}

Action HuntingAction(const WorldState& world, const Hunt hunt, const std::size_t id = 1,
                     const HuntingGhostSettings& settings = WithSkill(1.0))
{
    std::mt19937 generator(1);
    return HuntingGhostImpl(false, hunt, generator, settings).GetAction(world, id);
}

Direction HuntingDirection(const WorldState& world, const Hunt hunt, const std::size_t id = 1)
{
    return std::get<Direction>(HuntingAction(world, hunt, id));
}

}

TEST(GhostFactoryTest, MakesAllGhostsOfTheWorld)
{
    const auto world = MakeRing();
    std::mt19937 generator(1);

    for (const auto& name : { "random", "chase", "ambush", "Mixed" }) {
        const auto ghosts = MakeGhosts(name, world, generator);
        EXPECT_EQ(ghosts.size(), 2);

        const auto actions = GhostActions(ghosts, world);
        EXPECT_EQ(actions.size(), 2);
        EXPECT_EQ(actions.count(1), 1);
        EXPECT_EQ(actions.count(2), 1);
    }

    EXPECT_THROW(MakeGhosts("unknown", world, generator), std::invalid_argument);
}

TEST(GhostFactoryTest, MakesRegisteredGhosts)
{
    class LazyGhost : public AgentImpl {
    public:
        LazyGhost()
            : AgentImpl(false)
        {
        }

        std::variant<Direction, Stop> GetAction(const WorldState&, const std::size_t) override
        {
            return Stop {};
        }
    };

    const auto maker
        = [](const std::size_t, std::mt19937&) { return std::make_unique<LazyGhost>(); };
    RegisterGhosts("Lazy", maker);

    const auto world = MakeRing();
    std::mt19937 generator(1);
    for (const auto& [id, action] : GhostActions(MakeGhosts("lazy", world, generator), world))
        EXPECT_TRUE(std::holds_alternative<Stop>(action));

    const auto names = GhostNames();
    EXPECT_EQ(std::count(names.begin(), names.end(), "lazy"), 1);

    EXPECT_THROW(RegisterGhosts("LAZY", maker), std::invalid_argument);
    EXPECT_THROW(RegisterGhosts("random", maker), std::invalid_argument);
    EXPECT_THROW(RegisterGhosts("", maker), std::invalid_argument);
}

TEST(GhostFactoryTest, SameSeedGivesSameMoves)
{
    const auto world = MakeRing();
    const auto moves = [&world](const std::string& name) {
        std::mt19937 generator(5);
        const auto ghosts = MakeGhosts(name, world, generator);
        std::vector<Direction> directions;
        for (int i = 0; i < 20; i++) {
            for (const auto& [id, action] : GhostActions(ghosts, world))
                directions.push_back(std::get<Direction>(action));
        }
        return directions;
    };

    for (const auto& name : { "random", "chase", "ambush", "mixed" })
        EXPECT_EQ(moves(name), moves(name)) << name;
}

TEST(HuntingGhostTest, ChasesOnTheShortestWay)
{
    // Pac-man is in the east, but the way there starts in the west.
    const auto world
        = MakeWorld("%%%%%%%%\n%      %\n% %%%%%%\n% G%P  %\n% %%%% %\n%      %\n%%%%%%%%\n");

    EXPECT_EQ(HuntingDirection(world, Hunt::CHASE), Direction::WEST);
    EXPECT_EQ(HuntingDirection(MakeWorld("%%%%%%%%\n% G  P %\n%%%%%%%%\n"), Hunt::CHASE),
              Direction::EAST);
}

TEST(HuntingGhostTest, RunsAwayWhileScared)
{
    auto world = MakeWorld("%%%%%%%%\n% G  P %\n%%%%%%%%\n");
    world.ghosts.at(1).status = AgentStatus::SCARED;

    EXPECT_EQ(HuntingDirection(world, Hunt::CHASE), Direction::WEST);
    EXPECT_EQ(HuntingDirection(world, Hunt::AMBUSH), Direction::WEST);
}

TEST(HuntingGhostTest, AmbushBlocksDifferentWaysOut)
{
    auto world = MakeRing();
    EXPECT_EQ(HuntingDirection(world, Hunt::AMBUSH, 1), Direction::WEST);
    EXPECT_EQ(HuntingDirection(world, Hunt::AMBUSH, 2), Direction::EAST);

    // Both are in the west now. Only one of them stays there, and the other one goes around.
    world.ghosts.at(1).point = { 4, 3 };
    world.ghosts.at(2).point = { 4, 3 };
    EXPECT_EQ(HuntingDirection(world, Hunt::CHASE, 2), Direction::WEST);
    EXPECT_EQ(HuntingDirection(world, Hunt::AMBUSH, 1), Direction::WEST);
    EXPECT_EQ(HuntingDirection(world, Hunt::AMBUSH, 2), Direction::EAST);
}

TEST(HuntingGhostTest, AmbushChasesIfPacmanIsNear)
{
    auto world = MakeRing();
    // The way out that it would wait at is behind it.
    world.ghosts.at(1).point = { 3, 1 };
    EXPECT_EQ(HuntingDirection(world, Hunt::AMBUSH, 1), Direction::EAST);

    // There is no point that is far enough away to wait at.
    EXPECT_EQ(HuntingDirection(MakeWorld("%%%%%%\n%GP  %\n%%%%%%\n"), Hunt::AMBUSH),
              Direction::EAST);
}

TEST(HuntingGhostTest, MakesMistakes)
{
    const auto world = MakeWorld("%%%%%%%%\n%  G P %\n%%%%%%%%\n");
    const auto countChases = [&world](const double skill) {
        std::mt19937 generator(1);
        HuntingGhostImpl ghost(false, Hunt::CHASE, generator, WithSkill(skill));
        int chases = 0;
        for (int i = 0; i < 1000; i++)
            chases += std::get<Direction>(ghost.GetAction(world, 1)) == Direction::EAST ? 1 : 0;
        return chases;
    };

    EXPECT_EQ(countChases(1.0), 1000);
    EXPECT_NEAR(countChases(0.8), 900, 40);   // Half of the random moves are right, too.
    EXPECT_NEAR(countChases(0.0), 500, 60);
}

TEST(HuntingGhostTest, CanBeLockedIn)
{
    for (const auto hunt : { Hunt::CHASE, Hunt::AMBUSH }) {
        EXPECT_TRUE(std::holds_alternative<Stop>(
            HuntingAction(MakeWorld("%%%%%%%%\n%G%P   %\n%%%%%%%%\n"), hunt)));
        // It can move, but not reach Pac-man.
        EXPECT_NO_THROW(HuntingAction(MakeWorld("%%%%%%%%%%%\n%  G%P    %\n%%%%%%%%%%%\n"), hunt));
    }
}

TEST(GhostFactoryTest, MakesGhostsWithSettings)
{
    const auto world = MakeRing();
    std::mt19937 generator(1);

    for (const auto& name : { "chase", "ambush", "mixed" }) {
        const std::string description(name);
        EXPECT_NO_THROW(MakeGhosts(description + ":skill=1,ambush_distance=3", world, generator));
        EXPECT_THROW(MakeGhosts(description + ":skill=1.1", world, generator),
                     std::invalid_argument);
        EXPECT_THROW(MakeGhosts(description + ":skil=1", world, generator), std::invalid_argument);
    }
    EXPECT_THROW(MakeGhosts("random:skill=1", world, generator), std::invalid_argument);

    // Without skill, a ghost also turns away from Pac-man, which is on its right.
    const auto corridor = MakeWorld("%%%%%%%%%\n%.  G  P%\n%%%%%%%%%\n");
    const auto countChasing = [&](const std::string& description) {
        const auto ghosts = MakeGhosts(description, corridor, generator);
        int chasing = 0;
        for (int i = 0; i < 100; i++)
            chasing += GhostActions(ghosts, corridor).at(1) == Action(Direction::EAST) ? 1 : 0;
        return chasing;
    };
    EXPECT_EQ(countChasing("chase:skill=1"), 100);
    EXPECT_LT(countChasing("chase:skill=0"), 80);
}

int main(int argc, char** argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
