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

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <fstream>
#include <istream>
#include <iterator>
#include <ostream>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>

// What agents have learned: one line for each weight with its name, a colon and the value.

template <std::size_t Count> using WeightNames = std::array<std::string_view, Count>;

template <std::size_t Count>
void WriteNamedWeights(std::ostream& os, const WeightNames<Count>& names,
                       const std::array<double, Count>& weights)
{
    for (std::size_t i = 0; i < Count; i++)
        os << names.at(i) << ": " << weights.at(i) << "\n";
}

// Throws std::invalid_argument if a weight is missing, unknown or not a number.
template <std::size_t Count>
std::array<double, Count> ReadNamedWeights(std::istream& is, const WeightNames<Count>& names)
{
    std::array<double, Count> weights {};
    std::set<std::string> found;

    std::string name;
    while (is >> name) {
        if (name.back() == ':')
            name.pop_back();

        const auto position = std::find(names.begin(), names.end(), name);
        if (position == names.end() || !found.insert(name).second)
            throw std::invalid_argument("unknown or repeated weight: " + name);

        auto& weight = weights.at(std::distance(names.begin(), position));
        if (!(is >> weight) || !std::isfinite(weight))
            throw std::invalid_argument("weight is not a number: " + name);
    }

    if (found.size() != Count)
        throw std::invalid_argument("weights are missing");

    return weights;
}

// Also throws std::invalid_argument if the file cannot be read.
template <std::size_t Count>
std::array<double, Count> LoadNamedWeights(const std::string& fileName,
                                           const WeightNames<Count>& names)
{
    std::ifstream file(fileName);
    if (!file)
        throw std::invalid_argument("cannot read weights from " + fileName);

    try {
        return ReadNamedWeights(file, names);
    } catch (const std::invalid_argument& e) {
        throw std::invalid_argument(fileName + ": " + e.what());
    }
}
