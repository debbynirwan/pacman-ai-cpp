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
#include "ghost_training.h"
#include "pacman_factory.h"
#include "training.h"
#include <fstream>
#include <gtest/gtest.h>
#include <sstream>
#include <stdexcept>

namespace {

WorldState MakeWorld(const std::string& content)
{
    const std::string fileName = "generated.lay";
    std::ofstream(fileName) << content;
    return { fileName };
}

// A ghost starts in the middle, so that it is hard to win without learning to avoid it.
WorldState MakeSmallWorld()
{
    return MakeWorld("%%%%%%%%%\n%...%...%\n%.%...%.%\n%...G...%\n%.%.%.%.%\n%P..%...%\n"
                     "%%%%%%%%%\n");
}

double Get(const Features& features, const Feature feature)
{
    return features.at(static_cast<std::size_t>(feature));
}

void MakeScared(WorldState& world, const std::size_t ticks)
{
    for (auto& [id, ghost] : world.ghosts)
        ghost.status = AgentStatus::SCARED;
    world.scaredTimer = ticks;
}

std::size_t CountWins(const WorldState& start, const Weights& weights, const std::size_t games)
{
    QLearningPacmanImpl pacman(true, weights);
    std::size_t won = 0;
    for (std::size_t game = 0; game < games; game++) {
        std::mt19937 generator(static_cast<std::mt19937::result_type>(1000 + game));
        won += PlayGame(start, pacman, MakeGhosts("random", start, generator), 500).won ? 1 : 0;
    }

    return won;
}

}

TEST(FeaturesTest, DescribesFood)
{
    const auto world = MakeWorld("%%%%%%%%\n%.   P.%\n%%%%%%%%\n");
    const auto east = DescribeMove(world, Direction::EAST);
    const auto west = DescribeMove(world, Direction::WEST);

    EXPECT_EQ(Get(east, Feature::EATS_FOOD), 1.0);
    EXPECT_DOUBLE_EQ(Get(east, Feature::FOOD_NEAR), 1.0 / 5.0);
    EXPECT_EQ(Get(west, Feature::EATS_FOOD), 0.0);
    EXPECT_DOUBLE_EQ(Get(west, Feature::FOOD_NEAR), 1.0 / 2.0);
    EXPECT_EQ(Get(DescribeMove(world, Stop {}), Feature::STOPS), 1.0);
    EXPECT_EQ(Get(east, Feature::STOPS), 0.0);
}

TEST(FeaturesTest, DescribesDangerousGhosts)
{
    const auto world = MakeWorld("%%%%%%%%%\n%.  P G.%\n%%%%%%%%%\n");
    const auto stop = DescribeMove(world, Stop {});
    const auto east = DescribeMove(world, Direction::EAST);

    EXPECT_EQ(Get(stop, Feature::GHOST_1_AWAY), 0.0);
    EXPECT_EQ(Get(stop, Feature::GHOST_2_AWAY), 1.0);
    EXPECT_EQ(Get(stop, Feature::BLOCKED), 0.5);
    EXPECT_EQ(Get(east, Feature::GHOST_1_AWAY), 1.0);
    EXPECT_EQ(Get(east, Feature::CAUGHT), 0.0);

    auto near = world;
    near.ghosts.begin()->second.point.x--;
    EXPECT_EQ(Get(DescribeMove(near, Direction::EAST), Feature::CAUGHT), 1.0);
}

TEST(FeaturesTest, ScaredGhostsAreDangerousOnlyIfTimeRunsOut)
{
    auto world = MakeWorld("%%%%%%%%%\n%.  P G.%\n%%%%%%%%%\n");

    MakeScared(world, 20);
    EXPECT_EQ(Get(DescribeMove(world, Stop {}), Feature::GHOST_2_AWAY), 0.0);
    EXPECT_EQ(Get(DescribeMove(world, Stop {}), Feature::TRAPPED), 0.0);

    MakeScared(world, 2);
    EXPECT_EQ(Get(DescribeMove(world, Stop {}), Feature::GHOST_2_AWAY), 1.0);
}

TEST(FeaturesTest, EatenGhostIsDangerousAtItsStart)
{
    auto world = MakeWorld("%%%%%%%%%\n%.  G P.%\n%%%%%%%%%\n");
    world.ghosts.begin()->second.point.x++;
    MakeScared(world, 20);
    const auto west = DescribeMove(world, Direction::WEST);

    EXPECT_EQ(Get(west, Feature::EATS_GHOST), 1.0);
    EXPECT_EQ(Get(west, Feature::CAUGHT), 0.0);
    EXPECT_EQ(Get(west, Feature::GHOST_1_AWAY), 1.0);
}

TEST(FeaturesTest, DescribesCapsulesOnlyInDanger)
{
    const auto safe = MakeWorld("%%%%%%%%%%%%\n%.o  P .   %\n%%%%%%%%%%%%\n");
    const auto danger = MakeWorld("%%%%%%%%%%%%\n%.o  P .  G%\n%%%%%%%%%%%%\n");

    EXPECT_EQ(Get(DescribeMove(safe, Direction::WEST), Feature::CAPSULE_NEAR), 0.0);
    EXPECT_EQ(Get(DescribeMove(danger, Direction::WEST), Feature::CAPSULE_NEAR), 1.0 / 2.0);

    auto near = danger;
    near.pacman.point.x = 3;
    EXPECT_EQ(Get(DescribeMove(near, Direction::WEST), Feature::EATS_CAPSULE), 1.0);
}

TEST(FeaturesTest, TrappedDependsOnSpace)
{
    const auto trapped = MakeWorld("%%%%%%%%%\n%G P G .%\n%%%%%%%%%\n");
    const auto free
        = MakeWorld("%%%%%%%%%%%%%%%%%%%%\n%.              P G%\n%%%%%%%%%%%%%%%%%%%%\n");

    EXPECT_EQ(Get(DescribeMove(trapped, Stop {}), Feature::TRAPPED), 1.0);
    EXPECT_LT(Get(DescribeMove(free, Stop {}), Feature::TRAPPED), 0.5);
}

TEST(WeightsTest, ReadsWhatItWrites)
{
    Weights weights {};
    for (std::size_t i = 0; i < FeatureCount; i++)
        weights.at(i) = static_cast<double>(i) - 2.5;

    std::stringstream stream;
    WriteWeights(stream, weights);
    EXPECT_EQ(ReadWeights(stream), weights);
}

TEST(WeightsTest, RejectsBadFiles)
{
    std::stringstream complete;
    WriteWeights(complete, {});

    const auto read = [](const std::string& content) {
        std::istringstream stream(content);
        return ReadWeights(stream);
    };

    EXPECT_NO_THROW(read(complete.str()));
    EXPECT_THROW(read(""), std::invalid_argument);
    EXPECT_THROW(read("caught: 1\n"), std::invalid_argument);
    EXPECT_THROW(read(complete.str() + "caught: 1\n"), std::invalid_argument);
    EXPECT_THROW(read(complete.str() + "other: 1\n"), std::invalid_argument);
    EXPECT_THROW(read("caught: much\n"), std::invalid_argument);
    EXPECT_THROW(LoadWeights("missing.txt"), std::invalid_argument);
}

TEST(QLearningPacmanTest, MakesMoveWithHighestValue)
{
    const auto world = MakeWorld("%%%%%%%%\n%.  P .%\n%%%%%%%%\n");
    Weights weights {};

    weights.at(static_cast<std::size_t>(Feature::FOOD_NEAR)) = 1.0;
    EXPECT_EQ(std::get<Direction>(QLearningPacmanImpl(true, weights).GetAction(world, 0)),
              Direction::EAST);

    weights.at(static_cast<std::size_t>(Feature::STOPS)) = 5.0;
    EXPECT_TRUE(
        std::holds_alternative<Stop>(QLearningPacmanImpl(true, weights).GetAction(world, 0)));
}

TEST(TrainingTest, SameSeedGivesSameGame)
{
    const auto start = MakeSmallWorld();
    QLearningPacmanImpl pacman(true, {});
    std::mt19937 first(3);
    std::mt19937 second(3);

    const auto result = PlayGame(start, pacman, MakeGhosts("mixed", start, first), 50);
    const auto again = PlayGame(start, pacman, MakeGhosts("mixed", start, second), 50);
    EXPECT_EQ(result.ticks, again.ticks);
    EXPECT_EQ(result.score, again.score);
}

TEST(TrainingTest, StopsGamesThatTakeTooLong)
{
    QLearningPacmanImpl pacman(true, {});
    const auto result = PlayGame(MakeWorld("%%%%%\n%P .%\n%%%%%\n"), pacman, {}, 7);

    EXPECT_FALSE(result.won);
    EXPECT_FALSE(result.lost);
    EXPECT_EQ(result.ticks, 7);
}

TEST(TrainingTest, LearnsToWin)
{
    const auto start = MakeSmallWorld();
    TrainingSettings settings;
    settings.games = 200;
    std::size_t games = 0;
    std::mt19937 generator(1);

    const auto weights = Train({ start }, settings, generator,
                               [&games](const std::size_t, const GameResult&) { games++; });

    EXPECT_EQ(games, 200);
    EXPECT_EQ(CountWins(start, {}, 100), 0);
    EXPECT_GT(CountWins(start, weights, 100), 70);
    EXPECT_LT(weights.at(static_cast<std::size_t>(Feature::CAUGHT)), 0.0);
    EXPECT_GT(weights.at(static_cast<std::size_t>(Feature::EATS_FOOD)), 0.0);
}

TEST(TrainingTest, PlaysOnAllWorldsInTurn)
{
    const auto safe = MakeWorld("%%%%%\n%P .%\n%%%%%\n");
    // The ghost can only go to Pac-man.
    const auto deadly = MakeWorld("%%%%%%\n%PG%.%\n%%%%%%\n");
    TrainingSettings settings;
    settings.games = 4;
    settings.maxTicks = 1;
    std::mt19937 generator(1);

    std::vector<bool> lost;
    Train({ safe, deadly }, settings, generator,
          [&lost](const std::size_t, const GameResult& result) { lost.push_back(result.lost); });
    EXPECT_EQ(lost, (std::vector<bool> { false, true, false, true }));
}

TEST(TrainingTest, UsesChosenGhosts)
{
    TrainingSettings settings;
    settings.games = 20;
    const auto train = [&settings](const std::string& ghosts) {
        settings.ghosts = ghosts;
        std::mt19937 generator(1);
        return Train({ MakeSmallWorld() }, settings, generator);
    };

    EXPECT_EQ(train("chase"), train("chase"));
    EXPECT_NE(train("chase"), train("random"));
    EXPECT_THROW(train("unknown"), std::invalid_argument);
}

TEST(TrainingTest, NeedsGames)
{
    TrainingSettings settings;
    settings.games = 0;
    std::mt19937 generator(1);

    EXPECT_THROW(Train({ MakeSmallWorld() }, settings, generator), std::invalid_argument);

    settings.games = 1;
    EXPECT_THROW(Train({}, settings, generator), std::invalid_argument);
}

TEST(GhostTrainingTest, LearnsToCatchPacman)
{
    GhostTrainingSettings settings;
    settings.pacmen = { "nearest_food" };
    settings.generations = 4;
    settings.teams = 12;
    settings.best = 3;
    settings.games = 10;
    settings.jobs = 4;

    const std::vector<WorldState> starts { MakeSmallWorld() };
    std::vector<GhostGeneration> generations;
    const auto weights = TrainGhosts(
        starts, settings,
        [&](const GhostGeneration& generation) { generations.push_back(generation); });

    ASSERT_EQ(generations.size(), 4);
    EXPECT_EQ(generations.back().number, 4);
    EXPECT_EQ(generations.back().weights, weights);

    const auto countWins = [&](const GhostWeights& ghostWeights) {
        std::size_t won = 0;
        for (std::mt19937::result_type seed = 1000; seed < 1200; seed++) {
            std::mt19937 generator(seed);
            Ghosts ghosts;
            ghosts.insert(
                { 1, std::make_unique<LearnedGhostImpl>(false, ghostWeights, 0.8, generator) });
            won += PlayGame(starts.front(), *MakePacman("nearest_food"), ghosts, 300).won ? 1 : 0;
        }
        return won;
    };
    EXPECT_LT(countWins(weights) + 20, countWins({}));
}

TEST(GhostTrainingTest, DoesNotDependOnTheNumberOfJobs)
{
    GhostTrainingSettings settings;
    settings.pacmen = { "nearest_food", "tfd" };
    settings.generations = 2;
    settings.teams = 4;
    settings.best = 2;
    settings.games = 4;

    const auto one = TrainGhosts({ MakeSmallWorld() }, settings);
    settings.jobs = 4;
    EXPECT_EQ(TrainGhosts({ MakeSmallWorld() }, settings), one);
    settings.seed++;
    EXPECT_NE(TrainGhosts({ MakeSmallWorld() }, settings), one);
}

TEST(GhostTrainingTest, RejectsWrongSettings)
{
    const std::vector<WorldState> starts { MakeSmallWorld() };
    GhostTrainingSettings settings;
    settings.games = 1;
    settings.pacmen = { "nobody" };
    EXPECT_THROW(TrainGhosts(starts, settings), std::invalid_argument);
    settings.pacmen = {};
    EXPECT_THROW(TrainGhosts(starts, settings), std::invalid_argument);
    settings.pacmen = { "tfd" };
    EXPECT_THROW(TrainGhosts({}, settings), std::invalid_argument);
    settings.best = settings.teams + 1;
    EXPECT_THROW(TrainGhosts(starts, settings), std::invalid_argument);
}

int main(int argc, char** argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
