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
#include "ghost_memory.h"
#include "neural_network_pacman_impl.h"
#include "visible_world.h"
#include <algorithm>
#include <fstream>
#include <gtest/gtest.h>
#include <numeric>
#include <optional>
#include <sstream>

namespace {

WorldState MakeWorld(const std::string& content, const std::optional<std::size_t>& sight)
{
    const std::string fileName = "generated_memory.lay";
    std::ofstream(fileName) << content;
    GameConfig config;
    config.sight = sight;
    return { fileName, config };
}

// The ghost starts at x = 6.
WorldState MakeCorridor(const std::optional<std::size_t>& sight)
{
    return MakeWorld("%%%%%%%%%%\n%Po   G .%\n%%%%%%%%%%\n", sight);
}

// Plays one move and remembers what Pac-man sees.
void Play(WorldState& world, GhostMemory& memory, const Action& pacman, const Action& ghost)
{
    Advance(world, {
                       { 0, pacman },
                       { 1, ghost  }
    });
    memory.Update(VisibleWorld(world));
}

float PlaceOf(const RememberedGhost& ghost, const WorldState& world, const Point& point)
{
    return ghost.places.at(point.y * world.layout.Width() + point.x);
}

float SumOf(const RememberedGhost& ghost)
{
    return std::accumulate(ghost.places.begin(), ghost.places.end(), 0.0F);
}

}

TEST(GhostMemoryTest, KnowsWhereGhostsStart)
{
    const auto world = MakeCorridor(1);
    GhostMemory memory;
    memory.Start(VisibleWorld(world));
    memory.Update(VisibleWorld(world));

    ASSERT_EQ(memory.Ghosts().size(), 1);
    EXPECT_FALSE(memory.Ghosts().at(1).seen);
    EXPECT_EQ(PlaceOf(memory.Ghosts().at(1), world, Point(6, 1)), 1.0F);
}

TEST(GhostMemoryTest, GuessesWhereGhostsGo)
{
    auto world = MakeCorridor(1);
    GhostMemory memory;
    memory.Start(VisibleWorld(world));
    memory.Update(VisibleWorld(world));
    const auto& ghost = memory.Ghosts().at(1);

    Play(world, memory, Stop {}, Direction::WEST);
    EXPECT_EQ(PlaceOf(ghost, world, Point(6, 1)), 0.0F);
    EXPECT_EQ(PlaceOf(ghost, world, Point(5, 1)), 0.5F);
    EXPECT_EQ(PlaceOf(ghost, world, Point(7, 1)), 0.5F);

    // Pac-man would see it at x = 2, but it could be further away again.
    Play(world, memory, Stop {}, Direction::WEST);
    Play(world, memory, Stop {}, Direction::WEST);
    Play(world, memory, Stop {}, Direction::EAST);
    EXPECT_FALSE(ghost.seen);
    EXPECT_EQ(PlaceOf(ghost, world, Point(2, 1)), 0.0F);
    EXPECT_GT(PlaceOf(ghost, world, Point(4, 1)), 0.0F);
    EXPECT_NEAR(SumOf(ghost), 1.0F, 1e-5F);
}

TEST(GhostMemoryTest, IsSureAboutGhostsThatItSees)
{
    auto world = MakeCorridor(4);
    GhostMemory memory;
    memory.Start(VisibleWorld(world));
    memory.Update(VisibleWorld(world));
    const auto& ghost = memory.Ghosts().at(1);

    Play(world, memory, Stop {}, Direction::WEST);
    EXPECT_TRUE(ghost.seen);
    EXPECT_EQ(PlaceOf(ghost, world, Point(5, 1)), 1.0F);
    Play(world, memory, Stop {}, Direction::EAST);
    EXPECT_FALSE(ghost.seen);
    EXPECT_EQ(PlaceOf(ghost, world, Point(6, 1)), 1.0F);   // It would still be seen at x = 4.
}

TEST(GhostMemoryTest, NoticesWhoHunts)
{
    for (const bool hunts : { true, false }) {
        auto world = MakeCorridor(std::nullopt);
        GhostMemory memory;
        memory.Start(VisibleWorld(world));
        memory.Update(VisibleWorld(world));
        const auto& ghost = memory.Ghosts().at(1);
        EXPECT_EQ(ghost.Hunts(), 0.5F);

        Play(world, memory, Stop {}, hunts ? Direction::WEST : Direction::EAST);
        EXPECT_NEAR(ghost.Hunts(), hunts ? 2.0F / 3 : 1.0F / 3, 1e-6F);
    }
}

TEST(GhostMemoryTest, ForgetsTheGameBefore)
{
    const auto start = MakeCorridor(3);
    auto world = start;
    GhostMemory memory;
    memory.Start(VisibleWorld(world));
    memory.Update(VisibleWorld(world));
    for (int i = 0; i < 3; i++)
        Play(world, memory, Stop {}, Direction::WEST);
    ASSERT_GT(memory.Ghosts().at(1).choices, RememberedGhost().choices);

    memory.Start(VisibleWorld(start));
    memory.Update(VisibleWorld(start));
    const auto& ghost = memory.Ghosts().at(1);
    EXPECT_FALSE(ghost.seen);
    EXPECT_EQ(ghost.status, AgentStatus::NORMAL);
    EXPECT_EQ(ghost.choices, RememberedGhost().choices);
    EXPECT_EQ(PlaceOf(ghost, start, Point(6, 1)), 1.0F);
}

TEST(GhostMemoryTest, KnowsWhenHiddenGhostsAreScared)
{
    auto world = MakeCorridor(1);
    world.config.scaredTick = 2;
    GhostMemory memory;
    memory.Start(VisibleWorld(world));
    memory.Update(VisibleWorld(world));
    const auto& ghost = memory.Ghosts().at(1);

    EXPECT_EQ(ghost.status, AgentStatus::NORMAL);
    Play(world, memory, Direction::EAST, Direction::EAST);
    EXPECT_EQ(ghost.status, AgentStatus::SCARED);
    Play(world, memory, Stop {}, Stop {});
    EXPECT_EQ(ghost.status, AgentStatus::SCARED);
    Play(world, memory, Stop {}, Stop {});
    EXPECT_EQ(ghost.status, AgentStatus::NORMAL);

    memory.Start(VisibleWorld(world));   // Forgets everything
    EXPECT_EQ(PlaceOf(memory.Ghosts().at(1), world, Point(6, 1)), 1.0F);
}

TEST(GhostMemoryTest, KnowsWhereEatenGhostsAre)
{
    auto world = MakeWorld("%%%%%%%%%%\n%Po G   .%\n%%%%%%%%%%\n", 1);
    GhostMemory memory;
    memory.Start(VisibleWorld(world));
    memory.Update(VisibleWorld(world));
    const auto& ghost = memory.Ghosts().at(1);

    Play(world, memory, Direction::EAST, Direction::WEST);
    EXPECT_TRUE(ghost.seen);
    EXPECT_EQ(ghost.status, AgentStatus::SCARED);
    Play(world, memory, Direction::EAST, Direction::EAST);   // It moves on from its start.
    ASSERT_EQ(world.ghosts.at(1).status, AgentStatus::NORMAL);
    EXPECT_FALSE(ghost.seen);
    EXPECT_EQ(ghost.status, AgentStatus::NORMAL);
    EXPECT_GT(PlaceOf(ghost, world, Point(5, 1)), 0.5F);
}

// Pac-man never rules out the place where a ghost really is, unless it has eaten one of several
// ghosts that it did not see, and does not know which one.
TEST(GhostMemoryTest, IsAlmostNeverCompletelyWrong)
{
    std::size_t hidden = 0;
    std::size_t wrong = 0;
    std::size_t scared = 0;
    double probability = 0.0;
    for (const auto* const layout : { "/medium_5_ghosts.lay", "/test/open_4_ghosts.lay" }) {
        for (std::mt19937::result_type seed = 0; seed < 60; seed++) {
            GameConfig config;
            config.sight = seed % 4;
            WorldState world(std::string(LAYOUT_DIRECTORY) + layout, config);
            std::mt19937 generator(seed);
            const auto ghosts = MakeGhosts(seed % 2 == 0 ? "mixed" : "random", world, generator);
            GhostMemory memory;
            memory.Start(VisibleWorld(world));

            bool eaten = false;
            for (int tick = 0; tick < 200 && !world.gameState.Over(); tick++) {
                memory.Update(VisibleWorld(world));
                eaten = eaten
                    || (world.scaredTimer > 0
                        && std::any_of(world.ghosts.begin(), world.ghosts.end(),
                                       [](const auto& ghost) {
                                           return ghost.second.status == AgentStatus::NORMAL;
                                       }));
                for (const auto& [id, ghost] : memory.Ghosts()) {
                    const auto& real = world.ghosts.at(id);
                    const bool possible = ghost.status == real.status
                        && PlaceOf(ghost, world, real.point) > 0.0F;
                    ASSERT_TRUE(possible || eaten) << layout << " " << seed << " " << tick;
                    wrong += possible ? 0 : 1;
                    ASSERT_NEAR(SumOf(ghost), 1.0F, 1e-3F);
                    if (!ghost.seen) {
                        hidden++;
                        scared += real.status == AgentStatus::SCARED ? 1 : 0;
                        probability += PlaceOf(ghost, world, real.point);
                    }
                }

                // Pac-man walks around, and meets ghosts and capsules on the way.
                auto actions = GhostActions(ghosts, world);
                const auto moves
                    = get_possible_actions(world.pacman.point, world.layout.Walls());
                actions[0] = moves.at(generator() % moves.size());
                Advance(world, actions);
            }
        }
    }

    EXPECT_LT(static_cast<double>(wrong) / static_cast<double>(hidden), 0.02);

    // It knows much more than that they can be anywhere.
    EXPECT_GT(scared, 100);
    EXPECT_GT(probability / static_cast<double>(hidden), 0.1);
}

TEST(GhostMemoryTest, ShowsWhatItRemembers)
{
    auto world = MakeCorridor(1);
    GhostMemory memory;
    Maze maze;
    memory.Start(VisibleWorld(world));
    memory.Update(VisibleWorld(world));
    Play(world, memory, Stop {}, Direction::EAST);

    const auto visible = VisibleWorld(world);
    const auto view = DescribeMemory(visible, memory, maze);
    const auto without = DescribeView(visible, maze);
    ASSERT_EQ(view.size(), MemoryViewSize);
    EXPECT_TRUE(std::equal(without.begin(), without.end(), view.begin()));

    // Pac-man is at x = 1. The ghost is at x = 5 or 7.
    const auto at = [&](const std::size_t picture, const int x) {
        return view.at(ViewSize + (picture * ViewWidth + ViewRadius) * ViewWidth + ViewRadius + x
                       - 1);
    };
    EXPECT_EQ(at(0, 5), 0.5F);
    EXPECT_EQ(at(0, 6), 0.0F);
    EXPECT_EQ(at(0, 7), 0.5F);
    EXPECT_EQ(at(1, 1), 1.0F);
    EXPECT_EQ(at(1, 2), 1.0F);
    EXPECT_EQ(at(1, 3), 0.5F);
    EXPECT_EQ(at(1, 5), 0.0F);
    EXPECT_EQ(at(2, 5), 0.25F);   // The half of its hunting ghosts
    EXPECT_EQ(at(3, 5), 0.0F);

    const auto numbers = view.end() - MemoryNumbers;
    EXPECT_FLOAT_EQ(numbers[0], 0.2F);
    EXPECT_EQ(numbers[1], 0.0F);
    EXPECT_EQ(numbers[2], 0.5F);

    // Scared ghosts are in another picture.
    Play(world, memory, Direction::EAST, Direction::WEST);
    const auto scared = DescribeMemory(VisibleWorld(world), memory, maze);
    const auto begin = scared.begin() + ViewSize;
    constexpr std::ptrdiff_t picture = ViewWidth * ViewWidth;
    EXPECT_EQ(std::count_if(begin, begin + picture, [](const float v) { return v > 0; }), 0);
    EXPECT_GT(std::count_if(begin + 3 * picture, begin + 4 * picture,
                            [](const float v) { return v > 0; }),
              0);
    EXPECT_FLOAT_EQ((scared.end() - MemoryNumbers)[1], 0.2F);
}

int main(int argc, char** argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
