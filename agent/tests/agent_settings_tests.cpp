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
#include "agent_settings.h"
#include <cstddef>
#include <gtest/gtest.h>
#include <stdexcept>
#include <string>

namespace {

template <typename T> T ReadValue(const std::string& text, T value)
{
    AgentSettings("agent:value=" + text).Read("value", value);
    return value;
}

}

TEST(AgentSettingsTest, ReadsNameAndSettings)
{
    AgentSettings settings("Agent:Steps=3,risk=0.5,file=Some/File.txt,offset=-2");
    EXPECT_EQ(settings.AgentName(), "agent");

    std::size_t steps = 0;
    double risk = 0.0;
    std::string file;
    int offset = 0;
    int other = 7;
    settings.Read("steps", steps);
    settings.Read("risk", risk);
    settings.Read("file", file);
    settings.Read("offset", offset);
    settings.Read("other", other);

    EXPECT_EQ(steps, 3);
    EXPECT_EQ(risk, 0.5);
    EXPECT_EQ(file, "Some/File.txt");
    EXPECT_EQ(offset, -2);
    EXPECT_EQ(other, 7);
    EXPECT_NO_THROW(settings.CheckAllKnown());
}

TEST(AgentSettingsTest, NameIsEnough)
{
    const AgentSettings settings("agent");

    EXPECT_EQ(settings.AgentName(), "agent");
    EXPECT_NO_THROW(settings.CheckAllKnown());
}

TEST(AgentSettingsTest, RejectsWrongDescriptions)
{
    for (const auto& description :
         { "agent:", "agent:a", "agent:=1", "agent:a=1,", "agent:a=1,,b=2", "agent:a=1,A=2" })
        EXPECT_THROW(AgentSettings { description }, std::invalid_argument) << description;
}

TEST(AgentSettingsTest, RejectsWrongValues)
{
    for (const auto& text : { "", "x", "3x", "-1", "1.5", "99999999999999999999999" })
        EXPECT_THROW(ReadValue<std::size_t>(text, 0), std::invalid_argument) << text;
    for (const auto& text : { "", "x", "0.5x", "nan", "inf" })
        EXPECT_THROW(ReadValue(text, 0.0), std::invalid_argument) << text;

    EXPECT_EQ(ReadValue<std::size_t>("12", 0), 12);
    EXPECT_EQ(ReadValue("-1", 0.0), -1.0);
    EXPECT_EQ(ReadValue<std::string>("", "default"), "");
}

TEST(AgentSettingsTest, NamesTheKnownSettings)
{
    AgentSettings settings("agent:horizn=3");
    int horizon = 0;
    settings.Read("horizon", horizon);

    try {
        settings.CheckAllKnown();
        FAIL();
    } catch (const std::invalid_argument& e) {
        EXPECT_STREQ(e.what(), "agent has no setting \"horizn\", choose from: horizon");
    }
}

int main(int argc, char** argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
