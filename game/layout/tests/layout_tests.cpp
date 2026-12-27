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
#include "layout.h"
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <stdexcept>

namespace {

Layout MakeLayout(const std::string& content)
{
    const std::string fileName = "generated.lay";
    std::ofstream(fileName) << content;
    return { fileName };
}

}

class LayoutTest : public ::testing::Test {
public:
    LayoutTest()
        : layout("sample.lay")
    {
    }

protected:
    Layout layout;
};

TEST_F(LayoutTest, Dimension)
{
    EXPECT_EQ(layout.Width(), 20);
    EXPECT_EQ(layout.Height(), 5);
}

TEST_F(LayoutTest, Walls)
{
    Grid<bool> walls = layout.Walls();

    EXPECT_EQ(walls.Get(0, 0), true);
    EXPECT_EQ(walls.Get(2, 1), false);
    EXPECT_EQ(walls.Get(19, 4), true);
    EXPECT_THROW(walls.Get(20, 5), std::out_of_range);
}

TEST_F(LayoutTest, Food)
{
    Grid<bool> food = layout.Food();

    EXPECT_EQ(food.Get(0, 0), false);
    EXPECT_EQ(food.Get(1, 1), true);
    EXPECT_EQ(food.Get(18, 3), true);
    EXPECT_THROW(food.Get(20, 5), std::out_of_range);
}

TEST_F(LayoutTest, Capsules)
{
    std::vector<Point> capsules = layout.Capsules();

    EXPECT_EQ(capsules.size(), 1);
    EXPECT_EQ(capsules[0], Point(16, 3));
}

TEST_F(LayoutTest, Agents)
{
    std::vector<Agent> agents = layout.Agents();

    EXPECT_EQ(agents.size(), 1);
    EXPECT_EQ(agents[0].id, 0);
    EXPECT_EQ(agents[0].type, AgentType::PACMAN);
    EXPECT_EQ(agents[0].status, AgentStatus::NORMAL);
    EXPECT_EQ(agents[0].point, Point(16, 1));
}

TEST(LayoutFileTest, OnlyCopiesAreEqual)
{
    const auto layout = MakeLayout("%%%\n%P%\n%%%\n");
    const auto copy = layout;

    EXPECT_TRUE(copy == layout);
    EXPECT_TRUE(MakeLayout("%%%\n%P%\n%%%\n") != layout);
}

TEST(LayoutFileTest, AcceptsWindowsLineEndingsAndTrailingEmptyLines)
{
    auto layout = MakeLayout("%%%\r\n%P%\r\n%%%\r\n\r\n");

    EXPECT_EQ(layout.Width(), 3);
    EXPECT_EQ(layout.Height(), 3);
}

TEST(LayoutFileTest, RejectsInvalidLayouts)
{
    EXPECT_THROW(MakeLayout(""), std::invalid_argument);
    EXPECT_THROW(MakeLayout("%%%%%\n%P.\n%%%%%\n"), std::invalid_argument);   // uneven rows
    EXPECT_THROW(MakeLayout("%%%\n%.%\n%%%\n"), std::invalid_argument);       // no Pac-man
    EXPECT_THROW(MakeLayout("%%%%\n%PP%\n%%%%\n"), std::invalid_argument);    // two Pac-men
    EXPECT_THROW(MakeLayout("%%%%\n%P. \n%%%%\n"), std::invalid_argument);    // open border
}

TEST(LayoutFileTest, RejectsUnreadableFiles)
{
    EXPECT_THROW(Layout("does_not_exist.lay"), std::filesystem::filesystem_error);
    EXPECT_THROW(Layout("."), std::filesystem::filesystem_error);
}

int main(int argc, char** argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
