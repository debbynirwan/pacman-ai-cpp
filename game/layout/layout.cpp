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
#include <algorithm>
#include <cerrno>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <system_error>

#include "layout.h"

struct Layout::Data {
    Data(const std::size_t width, const std::size_t height)
        : width(width)
        , height(height)
        , walls(width, height, false)
        , food(width, height, false)
    {
    }

    std::size_t width;
    std::size_t height;
    Grid<bool> walls;
    Grid<bool> food;
    std::vector<Point> capsules;
    std::vector<Agent> agents;
};

namespace {

std::vector<std::string> ReadLines(const std::string& layoutFile)
{
    std::ifstream inputFile(layoutFile);
    if (!inputFile || std::filesystem::is_directory(layoutFile)) {
        throw std::filesystem::filesystem_error(
            "cannot read layout file", layoutFile,
            std::make_error_code(std::filesystem::exists(layoutFile)
                                     ? std::errc::permission_denied
                                     : std::errc::no_such_file_or_directory));
    }

    std::vector<std::string> lines;
    std::string line;
    while (std::getline(inputFile, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        lines.push_back(line);
    }

    while (!lines.empty() && lines.back().empty())
        lines.pop_back();

    return lines;
}

[[noreturn]] void ThrowInvalid(const std::string& layoutFile, const std::string& reason)
{
    throw std::invalid_argument("invalid layout file " + layoutFile + ": " + reason);
}

}

Layout::Layout(const std::string& layoutFile)
{
    const auto lines = ReadLines(layoutFile);
    if (lines.empty())
        ThrowInvalid(layoutFile, "it is empty");

    const auto width = lines.front().size();
    const auto height = lines.size();
    for (const auto& line : lines) {
        if (line.size() != width)
            ThrowInvalid(layoutFile, "all rows must have the same length");
    }

    auto data = std::make_shared<Data>(width, height);
    std::size_t ghost_id = 1;
    std::size_t pacman_count = 0;

    // process characters vertically
    for (std::size_t x = 0; x < width; x++) {
        for (std::size_t y = 0; y < height; y++) {
            const char ch = lines.at(y).at(x);
            const Point point { static_cast<int>(x), static_cast<int>(y) };
            const bool border = x == 0 || y == 0 || x == width - 1 || y == height - 1;

            if (border && ch != '%')
                ThrowInvalid(layoutFile, "it must be surrounded by walls (%)");

            if (ch == '%') {
                data->walls.Set(x, y, true);
            } else if (ch == '.') {
                data->food.Set(x, y, true);
            } else if (ch == 'o') {
                data->capsules.push_back(point);
            } else if (ch == 'P') {
                data->agents.push_back({ 0, AgentType::PACMAN, AgentStatus::NORMAL, point });
                pacman_count++;
            } else if (ch == 'G' || (ch >= '1' && ch <= '9')) {
                data->agents.push_back({ ghost_id, AgentType::GHOST, AgentStatus::NORMAL, point });
                ghost_id++;
            }
        }
    }

    if (pacman_count != 1)
        ThrowInvalid(layoutFile, "it must have exactly one Pac-man (P)");

    m_data = std::move(data);
}

std::size_t Layout::Width() const { return m_data->width; }

std::size_t Layout::Height() const { return m_data->height; }

const Grid<bool>& Layout::Walls() const { return m_data->walls; }

const Grid<bool>& Layout::Food() const { return m_data->food; }

const std::vector<Point>& Layout::Capsules() const { return m_data->capsules; }

const std::vector<Agent>& Layout::Agents() const { return m_data->agents; }

std::ostream& operator<<(std::ostream& os, const Layout& layout)
{
    os << "width: " << layout.Width() << ";"
       << "height: " << layout.Height();
    return os;
}
