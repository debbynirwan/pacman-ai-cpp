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

#include <chrono>
#include <optional>

// How long an agent may think about a move. There is no limit if it is not set.
using TimeLimit = std::optional<std::chrono::steady_clock::duration>;

// Tells an agent when to stop thinking about a move. It starts when it is made.
class Deadline {
public:
    explicit Deadline(const TimeLimit& timeLimit)
    {
        // Some time is left to finish the last thought.
        if (timeLimit)
            m_end = std::chrono::steady_clock::now() + *timeLimit * 4 / 5;
    }

    bool Passed() const { return m_end && std::chrono::steady_clock::now() >= *m_end; }

private:
    std::optional<std::chrono::steady_clock::time_point> m_end;
};
