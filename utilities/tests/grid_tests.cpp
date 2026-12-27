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
#include "grid.h"
#include <gtest/gtest.h>
#include <stdexcept>

class GridTest : public ::testing::Test {
public:
    GridTest()
        : grid(4, 3, 0)
    {
    }

protected:
    Grid<int> grid;
};

TEST_F(GridTest, Size) { EXPECT_EQ(grid.Size(), 12); }

TEST_F(GridTest, SetGetIndex)
{
    grid.Set(1, 1, 200);

    EXPECT_EQ(grid.Get(1, 1), 200);
}

TEST_F(GridTest, OutOfRange)
{
    EXPECT_THROW(grid.Get(4, 4), std::out_of_range);
    EXPECT_THROW(grid.Set(5, 5, 0), std::out_of_range);
}

TEST_F(GridTest, AllInitialValues)
{
    EXPECT_TRUE(grid.AllInitialValues());

    grid.Set(1, 1, 200);
    grid.Set(1, 1, 300);
    grid.Set(2, 1, 200);
    EXPECT_FALSE(grid.AllInitialValues());
    EXPECT_EQ(grid.CountOtherValues(), 2);

    grid.Set(1, 1, 0);
    grid.Set(1, 1, 0);
    EXPECT_FALSE(grid.AllInitialValues());

    grid.Set(2, 1, 0);
    EXPECT_TRUE(grid.AllInitialValues());
}

int main(int argc, char** argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
