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
#include "point.h"
#include <gtest/gtest.h>
#include <map>

TEST(PointTest, EqualityTest)
{
    Point p1(1, 1);
    Point p2(2, 1);
    Point p3(1, 1);

    EXPECT_EQ(p1, p3);
    EXPECT_NE(p1, p2);
}

TEST(PointTest, AdditionTest)
{
    Point p1(1, 1);
    Point p2(2, 1);
    Point p3(3, 2);

    EXPECT_EQ((p1 + p2), p3);
}

TEST(PointTest, SubtractionTest)
{
    Point p1(1, 1);
    Point p2(2, 1);
    Point p3(-1, 0);

    EXPECT_EQ((p1 - p2), p3);
}

TEST(PointTest, OrderingIsConsistent)
{
    Point p1(1, 5);
    Point p2(2, 3);
    Point p3(1, 6);

    EXPECT_TRUE(p1 < p2);
    EXPECT_FALSE(p2 < p1);
    EXPECT_TRUE(p1 < p3);
    EXPECT_FALSE(p3 < p1);
    EXPECT_FALSE(p1 < p1);
}

TEST(PointTest, UsableAsMapKey)
{
    std::map<Point, int> values;
    for (int y = 0; y < 10; y++) {
        for (int x = 0; x < 10; x++)
            values[Point(x, y)] = y * 10 + x;
    }

    ASSERT_EQ(values.size(), 100);
    for (int y = 0; y < 10; y++) {
        for (int x = 0; x < 10; x++) {
            auto itr = values.find(Point(x, y));
            ASSERT_TRUE(itr != values.end());
            EXPECT_EQ(itr->second, y * 10 + x);
        }
    }
}

int main(int argc, char** argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
