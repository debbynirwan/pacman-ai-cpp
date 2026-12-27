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

#include "agent.h"
#include "grid.h"
#include "point.h"
#include <memory>
#include <ostream>
#include <string>
#include <vector>

// The map as it is at the start of a game. It never changes, so that copies share their data and
// are cheap.
class Layout {
public:
    // Throws std::filesystem::filesystem_error if the file cannot be read, and
    // std::invalid_argument if it is not a valid layout.
    Layout(const std::string& layoutFile);

    std::size_t Width() const;
    std::size_t Height() const;
    const Grid<bool>& Walls() const;
    const Grid<bool>& Food() const;
    const std::vector<Point>& Capsules() const;
    const std::vector<Agent>& Agents() const;

    // Only copies of the same layout are equal.
    bool operator==(const Layout& other) const { return m_data == other.m_data; }
    bool operator!=(const Layout& other) const { return m_data != other.m_data; }

private:
    struct Data;

    std::shared_ptr<const Data> m_data;
};

std::ostream& operator<<(std::ostream& os, const Layout& layout);
