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
#pragma once

#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>

// The name of an agent and the settings that are not the default ones, written like
//
//   simulation:horizon=20,futures=50
//
// Names are not case sensitive.
class AgentSettings {
public:
    // Throws std::invalid_argument if it is not written like this.
    explicit AgentSettings(const std::string& description);

    const std::string& AgentName() const { return m_agentName; }

    // Changes the value if there is a setting with this name. Throws std::invalid_argument if it
    // does not fit to the type of the value.
    template <typename T> void Read(const std::string& name, T& value)
    {
        m_known.insert(name);
        const auto setting = m_settings.find(name);
        if (setting == m_settings.end())
            return;

        if constexpr (std::is_same_v<T, std::string>) {
            value = setting->second;
        } else {
            // Streams would turn negative numbers into large ones.
            const bool isNegative = setting->second.find('-') == 0;
            std::istringstream stream(setting->second);
            T number {};
            if ((std::is_unsigned_v<T> && isNegative) || !(stream >> number) || !stream.eof())
                throw std::invalid_argument(m_agentName + " cannot use " + name + "="
                                            + setting->second);
            value = number;
        }
    }

    // Call this after reading all settings. Throws std::invalid_argument if there are others.
    void CheckAllKnown() const;

private:
    std::string m_agentName;
    std::map<std::string, std::string> m_settings;
    std::set<std::string> m_known;
};
