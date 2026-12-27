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

#include "names.h"

AgentSettings::AgentSettings(const std::string& description)
{
    const auto colon = description.find(':');
    m_agentName = ToLower(description.substr(0, colon));
    if (colon == std::string::npos)
        return;

    auto begin = colon;
    while (begin != std::string::npos) {
        const auto end = description.find(',', begin + 1);
        const auto setting = description.substr(begin + 1, end - begin - 1);
        const auto equals = setting.find('=');
        const auto name = ToLower(setting.substr(0, equals));
        if (name.empty() || equals == std::string::npos
            || !m_settings.insert({ name, setting.substr(equals + 1) }).second)
            throw std::invalid_argument("settings must be different and look like "
                                        "name:setting=value,setting=value, but this is "
                                        + description);
        begin = end;
    }
}

void AgentSettings::CheckAllKnown() const
{
    for (const auto& [name, value] : m_settings) {
        if (m_known.count(name) > 0)
            continue;

        std::string message = m_agentName + " has no setting \"" + name + "\"";
        if (!m_known.empty())
            message += ", choose from:";
        for (const auto& known : m_known)
            message += " " + known;
        throw std::invalid_argument(message);
    }
}
