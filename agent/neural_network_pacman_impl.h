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
#include <iosfwd>
#include <string>
#include <vector>

#include "agent_impl.h"
#include "distances.h"
#include "ghost_memory.h"

// Several layers of neurons. Each neuron adds up all values of the layer before, multiplied by its
// weights, plus its bias. Negative results become zero, except in the last layer.
//
// python/training/train_neural_network.py writes the file: a line of text to recognize it, a line
// with the sizes of all layers starting with the input, and then the weights and biases of each
// layer as little-endian 32-bit floats. The weights of the first input come first.
class NeuralNetwork {
public:
    // Throws std::invalid_argument if this is not a neural network.
    explicit NeuralNetwork(std::istream& is);

    std::size_t InputSize() const { return m_inputSize; }
    std::size_t OutputSize() const;

    // Throws std::invalid_argument if the input has another size.
    std::vector<float> Evaluate(const std::vector<float>& input) const;

private:
    struct Layer {
        std::vector<float> weights;
        std::vector<float> biases;   // One for each neuron
    };

    std::size_t m_inputSize { 0 };
    std::vector<Layer> m_layers;
};

// Throws std::invalid_argument if the file cannot be read, or the network does not have this many
// inputs and one output for each action.
NeuralNetwork LoadNeuralNetwork(const std::string& fileName, const std::size_t inputs);

// The possible move that the network rates highest
Action BestAction(const NeuralNetwork& network, const std::vector<float>& view,
                  const WorldState& worldState);

// Makes the move that the neural network rates highest. See pacman_view.h for what it sees.
class NeuralNetworkPacmanImpl : public AgentImpl {
public:
    NeuralNetworkPacmanImpl(const bool controlled, NeuralNetwork network);
    std::variant<Direction, Stop> GetAction(const WorldState& worldState,
                                            const std::size_t id) override;

private:
    NeuralNetwork m_network;
    Maze m_maze;
};

// Does the same, but also remembers the ghosts that it no longer sees. See ghost_memory.h.
class MemoryPacmanImpl : public AgentImpl {
public:
    MemoryPacmanImpl(const bool controlled, NeuralNetwork network);

    // Forgets the game before.
    void StartGame(const WorldState& start, const std::size_t id,
                   const TimeLimit& timeLimit) override;
    std::variant<Direction, Stop> GetAction(const WorldState& worldState,
                                            const std::size_t id) override;

private:
    NeuralNetwork m_network;
    GhostMemory m_memory;
    Maze m_maze;
};
