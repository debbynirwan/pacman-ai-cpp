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
#include "neural_network_pacman_impl.h"
#include "pacman_factory.h"
#include "pacman_view.h"
#include "visible_world.h"
#include <algorithm>
#include <cstring>
#include <fstream>
#include <gtest/gtest.h>
#include <limits>
#include <optional>
#include <random>
#include <sstream>
#include <stdexcept>

namespace {

WorldState MakeWorld(const std::string& content)
{
    const std::string fileName = "generated_network.lay";
    std::ofstream(fileName) << content;
    return { fileName };
}

std::string ToBytes(const std::vector<float>& values)
{
    std::string bytes;
    for (const auto value : values) {
        std::uint32_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        for (int i = 0; i < 4; i++)
            bytes += static_cast<char>(bits >> (8 * i) & 0xFF);
    }

    return bytes;
}

const std::string Header = "pacman-ai-cpp neural network 1\n";

NeuralNetwork Read(const std::string& content)
{
    std::istringstream stream(content);
    return NeuralNetwork(stream);
}

// Rates actions only by one number of the view.
std::string RateBy(const std::size_t input, const std::vector<float>& weights)
{
    std::vector<float> values(ViewSize * ActionCount + ActionCount, 0.0F);
    std::copy(weights.begin(), weights.end(),
              values.begin() + static_cast<std::ptrdiff_t>(input * ActionCount));

    return Header + std::to_string(ViewSize) + " 5\n" + ToBytes(values);
}

std::vector<float> View(const WorldState& world)
{
    Maze maze;
    return DescribeView(world, maze);
}

float Picture(const std::vector<float>& view, const std::size_t picture, const int x, const int y)
{
    return view.at((picture * ViewWidth + ViewRadius + y) * ViewWidth + ViewRadius + x);
}

}

TEST(NeuralNetworkTest, AddsUpWeights)
{
    // Two inputs, two hidden neurons and one output
    const auto network
        = Read(Header + "2 2 1\n" + ToBytes({ 1, 2, 3, -4 }) + ToBytes({ 0.5F, 1 })
               + ToBytes({ 2, 10 }) + ToBytes({ -100 }));

    EXPECT_EQ(network.InputSize(), 2);
    EXPECT_EQ(network.OutputSize(), 1);

    // 1 + 6 + 0.5 = 7.5, and 2 - 8 + 1 is negative.
    EXPECT_EQ(network.Evaluate({ 1, 2 }), std::vector<float> { 2 * 7.5F - 100 });
    EXPECT_EQ(network.Evaluate({ 1, 0 }), std::vector<float> { 2 * 1.5F + 10 * 3 - 100 });
    EXPECT_THROW(network.Evaluate({ 1 }), std::invalid_argument);
}

TEST(NeuralNetworkTest, RejectsWrongFiles)
{
    const auto numbers = ToBytes({ 1, 2, 3 });
    EXPECT_NO_THROW(Read(Header + "2 1\n" + numbers));

    for (const auto& content :
         { std::string(), std::string("something\n2 1\n") + numbers, Header,
           Header + "2\n" + numbers, Header + "2 x\n" + numbers,
           Header + "2 1 x\n" + numbers, Header + "0 1\n" + numbers,
           Header + "2 0\n" + numbers, Header + "-1 1\n" + numbers,
           Header + "2 1\n" + numbers.substr(1), Header + "2 1\n" + ToBytes({ 1, 2 }),
           Header + "2 1\n" + ToBytes({ 1, std::numeric_limits<float>::quiet_NaN(), 2 }) })
        EXPECT_THROW(Read(content), std::invalid_argument) << content;

    EXPECT_THROW(LoadNeuralNetwork("nowhere.bin", ViewSize), std::invalid_argument);
    std::ofstream("small.bin") << Header + "2 1\n" + numbers;
    EXPECT_THROW(LoadNeuralNetwork("small.bin", ViewSize), std::invalid_argument);
}

TEST(PacmanViewTest, IsCenteredOnPacman)
{
    const auto view = View(MakeWorld("%%%%%%%%\n%.P  oG%\n%  %%%%%\n%%%%%%%%\n"));
    ASSERT_EQ(view.size(), ViewSize);

    enum { WALLS, FOOD, CAPSULES, DANGEROUS, SCARED, NEAR, LEAD };
    EXPECT_EQ(Picture(view, WALLS, 0, 0), 0.0F);
    EXPECT_EQ(Picture(view, WALLS, 0, -1), 1.0F);
    EXPECT_EQ(Picture(view, WALLS, 6, 6), 1.0F);   // Outside of the map
    EXPECT_EQ(Picture(view, FOOD, -1, 0), 1.0F);
    EXPECT_EQ(Picture(view, FOOD, 1, 0), 0.0F);
    EXPECT_EQ(Picture(view, CAPSULES, 3, 0), 1.0F);
    EXPECT_EQ(Picture(view, DANGEROUS, 4, 0), 1.0F);
    EXPECT_EQ(Picture(view, SCARED, 4, 0), 0.0F);
    EXPECT_EQ(Picture(view, NEAR, 0, 0), 1.0F);
    EXPECT_EQ(Picture(view, NEAR, 3, 0), 0.75F);

    // Pac-man and the ghost get to the point between them at the same time.
    EXPECT_EQ(Picture(view, LEAD, 2, 0), 0.0F);
    EXPECT_GT(Picture(view, LEAD, 1, 0), 0.0F);
    EXPECT_LT(Picture(view, LEAD, 3, 0), 0.0F);
}

TEST(PacmanViewTest, ShowsScaredGhosts)
{
    auto world = MakeWorld("%%%%%%%\n%.Po G%\n%%%%%%%\n");
    Advance(world, { { 0, Direction::EAST } });
    const auto view = View(world);

    EXPECT_EQ(Picture(view, 3, 2, 0), 0.0F);
    EXPECT_EQ(Picture(view, 4, 2, 0), 1.0F);
    EXPECT_EQ(Picture(view, 6, 2, 0), 1.0F);   // No ghost is dangerous.
}

TEST(PacmanViewTest, DescribesPossibleActions)
{
    const auto world = MakeWorld("%%%%%%%\n%.P  G%\n%%%%%%%\n");
    const auto view = View(world);
    const auto possible = PossibleActions(world);
    EXPECT_EQ(possible, (std::array<bool, ActionCount> { true, false, false, true, true }));

    auto position = view.begin() + ViewPictures * ViewWidth * ViewWidth;
    for (std::size_t i = 0; i < ActionCount; i++) {
        const std::vector<float> actual(position, position + FeatureCount);
        std::vector<float> expected(FeatureCount, 0.0F);
        if (possible.at(i)) {
            const auto features = DescribeMove(world, AllActions().at(i));
            std::copy(features.begin(), features.end(), expected.begin());
        }
        EXPECT_EQ(actual, expected) << i;
        position += FeatureCount;
    }
}

TEST(NeuralNetworkPacmanTest, MakesTheBestPossibleMove)
{
    const auto world = MakeWorld("%%%%%%%\n%.P  G%\n%%%%%%%\n");
    const auto center = ViewRadius * ViewWidth + ViewRadius;
    const std::size_t foodInTheWest = ViewWidth * ViewWidth + center - 1;
    const auto choose = [&](const std::vector<float>& ratings) {
        const auto network = Read(RateBy(foodInTheWest, ratings));
        return NeuralNetworkPacmanImpl(true, network).GetAction(world, 0);
    };

    // The order is stop, north, south, east and west. There are walls in the north and south.
    EXPECT_EQ(choose({ 1, 9, 9, 2, 3 }), Action(Direction::WEST));
    EXPECT_EQ(choose({ 1, 9, 9, 3, 2 }), Action(Direction::EAST));
    EXPECT_EQ(choose({ 1, 9, 9, -3, -2 }), Action(Stop {}));
}

namespace {

// How many of 50 games it wins on the smallest map
int CountWins(const std::string& name, const std::optional<std::size_t>& sight)
{
    static const bool registered = [] {
        const std::string directory(CONFIG_DIRECTORY);
        RegisterTrainedPacmen(directory + "/q_learning_weights.txt",
                              directory + "/neural_network.bin",
                              directory + "/memory_network.bin");
        return true;
    }();
    EXPECT_TRUE(registered);

    GameConfig config;
    config.sight = sight;
    const WorldState start(std::string(LAYOUT_DIRECTORY) + "/small_2_ghosts.lay", config);
    const auto pacman = MakePacman(name);

    int won = 0;
    for (std::mt19937::result_type seed = 0; seed < 50; seed++) {
        auto world = start;
        std::mt19937 generator(seed);
        const auto ghosts = MakeGhosts("mixed", world, generator);
        StartPacman(*pacman, world, {});
        for (int tick = 0; tick < 1000 && !world.gameState.Over(); tick++) {
            auto actions = GhostActions(ghosts, world);
            actions[0] = PacmanAction(*pacman, world);
            Advance(world, actions);
        }
        won += world.gameState.Won() ? 1 : 0;
    }

    return won;
}

}

TEST(NeuralNetworkPacmanTest, HasLearnedToPlay)
{
    EXPECT_GT(CountWins("neural_network", std::nullopt), 40);

    EXPECT_NE(MakePacman("q_learning"), nullptr);
    EXPECT_THROW(MakePacman("neural_network:network=nowhere.bin"), std::invalid_argument);
    EXPECT_THROW(MakePacman("neural_network:weights=x"), std::invalid_argument);
}

TEST(MemoryPacmanTest, HasLearnedToPlay)
{
    EXPECT_GT(CountWins("memory", std::nullopt), 40);
    EXPECT_GT(CountWins("memory", 3), 40);

    // Networks with and without a memory do not see the same.
    const std::string directory(CONFIG_DIRECTORY);
    EXPECT_THROW(MakePacman("memory:network=" + directory + "/neural_network.bin"),
                 std::invalid_argument);
    EXPECT_THROW(MakePacman("neural_network:network=" + directory + "/memory_network.bin"),
                 std::invalid_argument);
}

TEST(MemoryPacmanTest, ForgetsTheGameBefore)
{
    const auto file = std::string(CONFIG_DIRECTORY) + "/memory_network.bin";
    MemoryPacmanImpl experienced(true, LoadNeuralNetwork(file, MemoryViewSize));
    MemoryPacmanImpl fresh(true, LoadNeuralNetwork(file, MemoryViewSize));

    GameConfig config;
    config.sight = 1;
    const WorldState start(std::string(LAYOUT_DIRECTORY) + "/medium_5_ghosts.lay", config);
    const auto play = [&start](MemoryPacmanImpl& pacman, const std::mt19937::result_type seed) {
        auto world = start;
        std::mt19937 generator(seed);
        const auto ghosts = MakeGhosts("chase", world, generator);
        StartPacman(pacman, world, {});
        std::vector<Action> moves;
        for (int tick = 0; tick < 60 && !world.gameState.Over(); tick++) {
            auto actions = GhostActions(ghosts, world);
            actions[0] = PacmanAction(pacman, world);
            moves.push_back(actions[0]);
            Advance(world, actions);
        }
        return moves;
    };

    play(experienced, 1);
    EXPECT_EQ(play(experienced, 2), play(fresh, 2));
}

int main(int argc, char** argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
