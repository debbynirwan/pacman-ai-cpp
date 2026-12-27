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
#include "agent.h"
#include <gtest/gtest.h>

TEST(AgentTest, EqualityTest)
{
    Agent agent1 { 1, AgentType::GHOST, AgentStatus::NORMAL, Point(0, 0) };

    Agent agent2 { 1, AgentType::GHOST, AgentStatus::NORMAL, Point(0, 0) };

    Agent agent3 { 1, AgentType::GHOST, AgentStatus::NORMAL, Point(0, 1) };

    Agent agent4 { 1, AgentType::GHOST, AgentStatus::SCARED, Point(0, 0) };

    Agent agent5 { 1, AgentType::PACMAN, AgentStatus::NORMAL, Point(0, 0) };

    Agent agent6 { 2, AgentType::GHOST, AgentStatus::NORMAL, Point(0, 0) };

    EXPECT_EQ(agent1, agent2);
    EXPECT_NE(agent1, agent3);
    EXPECT_NE(agent1, agent4);
    EXPECT_NE(agent1, agent5);
    EXPECT_NE(agent1, agent6);
}

TEST(AgentTest, ActionsCanBeCompared)
{
    EXPECT_EQ(Action(Stop {}), Action(Stop {}));
    EXPECT_EQ(Action(Direction::EAST), Action(Direction::EAST));
    EXPECT_NE(Action(Direction::EAST), Action(Direction::WEST));
    EXPECT_NE(Action(Direction::EAST), Action(Stop {}));
}

int main(int argc, char** argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
