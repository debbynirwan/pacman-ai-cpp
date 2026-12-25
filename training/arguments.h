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

#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

// Reads a number from the command line. Unlike std::stoul, it does not accept negative numbers or
// other text.
inline std::size_t ToNumber(const std::string& text)
{
    if (text.empty() || text.size() > 9
        || text.find_first_not_of("0123456789") != std::string::npos)
        throw std::invalid_argument("not a number from 0 to 999999999: " + text);

    return std::stoul(text);
}

// What is left on the command line from this position
inline std::vector<std::string> ArgumentsFrom(const int position, const int argc, char** argv)
{
    return { argv + position, argv + argc };   // NOLINT
}
