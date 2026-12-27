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
#include "benchmark.h"
#include "distances.h"
#include "ghost_factory.h"
#include "pacman_factory.h"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <memory>
#include <random>
#include <stdexcept>
#include <thread>

namespace {

WorldState MakeWorld(const std::string& content)
{
    const std::string fileName = "generated_benchmark.lay";
    std::ofstream(fileName) << content;
    return { fileName };
}

WorldState MakeSmallWorld()
{
    return MakeWorld("%%%%%%%%%\n%...%...%\n%.%...%.%\n%...G...%\n%.%.%.%.%\n%P..%...%\n"
                     "%%%%%%%%%\n");
}

WorldState MakeHardWorld() { return { std::string(LAYOUT_DIRECTORY) + "/medium_5_ghosts.lay" }; }

BenchmarkSettings WithGames(const std::size_t games, const std::size_t jobs = 1)
{
    BenchmarkSettings settings;
    settings.games = games;
    settings.jobs = jobs;
    return settings;
}

}

TEST(LayoutsTest, FindsLayouts)
{
    const std::filesystem::path directory("generated_layouts");
    std::filesystem::remove_all(directory);
    std::filesystem::create_directories(directory / "more");
    EXPECT_THROW(FindLayouts(directory.string(), true), std::invalid_argument);

    for (const auto& name : { "b.lay", "a.lay", "notes.txt", "more/c.lay" })
        std::ofstream(directory / name) << "%";

    const std::vector<std::string> top { (directory / "a.lay").string(),
                                         (directory / "b.lay").string() };
    auto all = top;
    all.push_back((directory / "more" / "c.lay").string());
    EXPECT_EQ(FindLayouts(directory.string(), false), top);
    EXPECT_EQ(FindLayouts(directory.string(), true), all);
    EXPECT_EQ(FindLayouts(top.front(), true), std::vector<std::string> { top.front() });
}

TEST(LayoutsTest, AllFoodCanBeReached)
{
    const auto layouts = FindLayouts(LAYOUT_DIRECTORY, true);
    EXPECT_GE(layouts.size(), 6);

    for (const auto& layout : layouts) {
        const WorldState world(layout);
        const Distances distances({ world.pacman.point }, world.layout);
        EXPECT_FALSE(world.ghosts.empty()) << layout;

        for (std::size_t y = 0; y < world.layout.Height(); y++) {
            for (std::size_t x = 0; x < world.layout.Width(); x++) {
                if (world.food.Get(x, y))
                    EXPECT_NE(distances.To({ static_cast<int>(x), static_cast<int>(y) }),
                              Distances::Unreachable)
                        << layout << " " << x << " " << y;
            }
        }
    }
}

TEST(WinRateTest, KnowsHowSureItIs)
{
    const auto half = WinRateInterval(50, 100);
    EXPECT_NEAR(half.low, 0.4038, 0.0001);
    EXPECT_NEAR(half.high, 0.5962, 0.0001);

    const auto none = WinRateInterval(0, 10);
    EXPECT_NEAR(none.low, 0.0, 1e-9);
    EXPECT_NEAR(none.high, 0.2775, 0.0001);

    const auto all = WinRateInterval(10, 10);
    EXPECT_NEAR(all.low, 0.7225, 0.0001);
    EXPECT_NEAR(all.high, 1.0, 1e-9);

    const auto unknown = WinRateInterval(0, 0);
    EXPECT_EQ(unknown.low, 0.0);
    EXPECT_EQ(unknown.high, 1.0);
}

TEST(PlayTest, KeepsTheOrderOfMatches)
{
    const auto easy = MakeWorld("%%%%%\n%P..%\n%%%%%\n");
    const auto impossible = MakeWorld("%%%%%%%\n%P.%G.%\n%%%%%%%\n");
    const auto deadly = MakeWorld("%%%%%\n%PG.%\n%%%%%\n");
    const auto scores = Play(
        {
            {       easy, "random", "nearest_food" },
            { impossible, "random", "nearest_food" },
            {     deadly,  "chase",          "tfd" }
    },
        WithGames(3, 2));

    ASSERT_EQ(scores.size(), 3);
    EXPECT_EQ(scores.at(0).games, 3);
    EXPECT_EQ(scores.at(0).won, 3);
    EXPECT_EQ(scores.at(0).moves, 6);
    EXPECT_EQ(scores.at(0).points, 3 * (2 * 100 - 2 * 10));
    EXPECT_GT(scores.at(0).seconds, 0.0);
    EXPECT_GE(scores.at(0).seconds, scores.at(0).longestMove);

    EXPECT_EQ(scores.at(1).won, 0);
    EXPECT_EQ(scores.at(1).lost, 0);
    EXPECT_EQ(scores.at(2).lost, 3);
}

TEST(PlayTest, DoesNotDependOnTheNumberOfJobs)
{
    const auto world = MakeHardWorld();
    std::vector<Match> matches;
    for (const auto& ghosts : GhostNames())
        matches.push_back({ world, ghosts, "nearest_food" });

    const auto one = Play(matches, WithGames(50, 1));
    const auto many = Play(matches, WithGames(50, 4));
    for (std::size_t i = 0; i < matches.size(); i++) {
        EXPECT_EQ(one.at(i).games, 50);
        EXPECT_EQ(one.at(i).games, many.at(i).games);
        EXPECT_EQ(one.at(i).won, many.at(i).won);
        EXPECT_EQ(one.at(i).lost, many.at(i).lost);
        EXPECT_EQ(one.at(i).points, many.at(i).points);
        EXPECT_EQ(one.at(i).moves, many.at(i).moves);
    }
}

TEST(PlayTest, AllMatchesUseTheSameRandomNumbers)
{
    const Match match { MakeHardWorld(), "mixed", "nearest_food" };
    auto settings = WithGames(50, 2);
    const auto same = Play({ match, match }, settings);
    EXPECT_EQ(same.at(0).points, same.at(1).points);
    EXPECT_EQ(same.at(0).moves, same.at(1).moves);

    settings.seed++;
    EXPECT_NE(Play({ match }, settings).at(0).points, same.at(0).points);
}

TEST(PlayTest, HuntersAreHarderThanRandomGhosts)
{
    const auto world = MakeHardWorld();
    const auto scores = Play(
        {
            { world, "random", "nearest_food" },
            { world,  "chase", "nearest_food" }
    },
        WithGames(300, 2));

    EXPECT_GT(scores.at(0).won, scores.at(1).won + 100);
}

TEST(PlayTest, LearnedGhostsAreHarderThanHunters)
{
    const auto learned
        = "learned:weights=" + std::string(CONFIG_DIRECTORY) + "/ghost_weights.txt";
    RegisterLearnedGhosts("");
    const WorldState world(std::string(LAYOUT_DIRECTORY) + "/small_2_ghosts.lay");
    const auto scores = Play(
        {
            { world, "ambush", "nearest_food" },
            { world,  learned, "nearest_food" }
    },
        WithGames(300, 2));

    EXPECT_GT(scores.at(0).won, scores.at(1).won + 60);
}

TEST(PlayTest, PacmanWinsLessIfItCannotSeeGhosts)
{
    GameConfig blind;
    blind.sight = 0;
    const auto fileName = std::string(LAYOUT_DIRECTORY) + "/small_2_ghosts.lay";
    const auto scores = Play(
        {
            {        { fileName }, "chase", "nearest_food" },
            { { fileName, blind }, "chase", "nearest_food" }
    },
        WithGames(200, 2));

    EXPECT_GT(scores.at(0).won, scores.at(1).won + 60);
}

TEST(PlayTest, TellsAgentsAboutGamesAndTheTimeLimit)
{
    // Finds out what an agent is told
    struct Log {
        std::size_t starts = 0;
        std::size_t movesBeforeStart = 0;
        TimeLimit timeLimit {};
    };
    class LoggingAgent : public AgentImpl {
    public:
        LoggingAgent(const bool pacman, Log& log)
            : AgentImpl(pacman)
            , m_log(&log)
        {
        }

        void StartGame(const WorldState& start, const std::size_t id,
                       const TimeLimit& timeLimit) override
        {
            EXPECT_EQ(IsPacman(), id == 0);
            EXPECT_EQ(start.gameState.score, 0);
            m_log->starts++;
            m_log->timeLimit = timeLimit;
        }

        std::variant<Direction, Stop> GetAction(const WorldState& /*worldState*/,
                                                const std::size_t /*id*/) override
        {
            m_log->movesBeforeStart += m_log->starts == 0 ? 1 : 0;
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            return Direction::EAST;
        }

    private:
        Log* m_log;
    };

    Log pacman;
    Log ghosts;
    RegisterPacman("logging", [&pacman] { return std::make_unique<LoggingAgent>(true, pacman); });
    RegisterGhosts("logging", [&ghosts](const std::size_t /*id*/, std::mt19937& /*generator*/) {
        return std::make_unique<LoggingAgent>(false, ghosts);
    });

    const auto world = MakeWorld("%%%%%%%%\n%P..%GG%\n%%%%%%%%\n");
    auto settings = WithGames(3);
    const Match match { world, "logging", "logging" };
    EXPECT_EQ(Play({ match }, settings).at(0).lateMoves, 0);
    EXPECT_EQ(pacman.starts, 3);
    EXPECT_EQ(ghosts.starts, 6);
    EXPECT_FALSE(pacman.timeLimit);

    settings.timeLimit = std::chrono::milliseconds(1);
    EXPECT_EQ(Play({ match }, settings).at(0).lateMoves, 6);
    EXPECT_EQ(pacman.timeLimit, settings.timeLimit);
    EXPECT_EQ(ghosts.timeLimit, settings.timeLimit);

    settings.timeLimit = std::chrono::minutes(1);
    EXPECT_EQ(Play({ match }, settings).at(0).lateMoves, 0);
    EXPECT_EQ(pacman.movesBeforeStart + ghosts.movesBeforeStart, 0);
}

TEST(PlayTest, RejectsUnknownNames)
{
    const auto world = MakeSmallWorld();

    EXPECT_THROW(Play(
                     {
                         { world, "random", "unknown" }
    },
                     WithGames(5, 2)),
                 std::invalid_argument);
    EXPECT_THROW(Play(
                     {
                         { world, "unknown", "tfd" }
    },
                     WithGames(5, 2)),
                 std::invalid_argument);
}

int main(int argc, char** argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
