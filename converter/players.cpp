#include "players.h"
#include "meshes.h"
#include <vector>
#include <iostream>
#include <fstream>
#include <pybind11/embed.h>
#include <unordered_set>
#include <utility>
#include <glm/gtc/matrix_transform.hpp>
#include <stdexcept>
#include <filesystem>
#include <algorithm>


// Apply the same Z-up to Y-up rotation and 0.025 scale as imported scene meshes.
void RotatePlayers(std::vector<Player>& players) {
	glm::mat4 rotation = glm::rotate(glm::mat4(1.0f), glm::radians(90.0f), glm::vec3(-1.0f, 0.0f, 0.0f));
	glm::mat4 scale = glm::scale(glm::mat4(1.0f), glm::vec3(0.025f));
	for (auto& p : players) {
		for (auto& pos : p.positions) {
			glm::vec4 transform = rotation * glm::vec4(pos, 1.0f);
			transform = scale * transform;
			pos = glm::vec3(transform);
		}
	}
	return;
}


// Scrap positions not passing through the scene
void FilterPositions(Player& player, BoundingBox& box) {
	std::vector<glm::vec3> newPositions;

	for (auto& pos : player.positions) {
		if (isInBounds(pos, box)) newPositions.push_back(pos);
	}
	player.positions = newPositions;
}

namespace py = pybind11;


std::vector<Player> GetPathsCount(std::vector<Player> players, int nPaths){
    const size_t originalCount = players.size();

    if (players.empty() || nPaths <= 0 || static_cast<size_t>(nPaths) <= originalCount) return players;

    const size_t desiredCount = static_cast<size_t>(nPaths);

    std::vector<std::unordered_set<size_t>> usedIndices(originalCount);

    size_t loop = 1;

    while (players.size() < desiredCount) {
        bool expanded = false;

        for (size_t i = 0; i < originalCount && players.size() < desiredCount; ++i) {

            if (players[i].positions.size() < 3) continue;

            const size_t segmentCount = players[i].positions.size() - 1;

            // Skip paths with no unused starting indices.
            if (usedIndices[i].size() >= segmentCount - 1) continue;

            const size_t divisor = segmentCount > 10 ? 10 : 2;
            const size_t shift = segmentCount / divisor;
            const size_t overflow = (loop * shift) / segmentCount;

            size_t startIdx = (loop * shift + overflow) % segmentCount;

            // Index 0 is reserved for the original path.
            while (startIdx == 0 || usedIndices[i].contains(startIdx)) {
                startIdx = (startIdx + 1) % segmentCount;
            }

            usedIndices[i].insert(startIdx);

            Player newPath = players[i];

            newPath.pathStart = static_cast<int>(startIdx);
            newPath.id = static_cast<int>(players.size());
            newPath.name = "player_" + std::to_string(newPath.id);

            // Generated paths are used only for export.
            newPath.VAO = 0;
            newPath.VBO = 0;

            players.push_back(std::move(newPath));
            expanded = true;
        }

        if (!expanded) break;

        ++loop;
    }

    return players;
}



void ExportPaths(const std::string& pName, const std::vector<Player>& players, int nPaths, bool fps30){
    if (players.empty())
        return;

    std::vector<Player> newPlayers = GetPathsCount(players, nPaths);

    size_t seconds = 0;

    for (const auto& p : newPlayers) {
        if (p.positions.size() < 2) throw std::runtime_error("Invalid player path");

        seconds = std::max(seconds, p.positions.size());
    }

    const int fps = fps30 ? 30 : 60;
    const size_t frameCount = seconds * fps;

    std::ofstream file(pName);

    if (!file) throw std::runtime_error("Failed to open motion file");

    file << frameCount << "\n";
    file << newPlayers.size() << "\n";

    for (size_t i = 0; i < seconds; ++i) {
        for (int t = 0; t < fps; ++t) {
            float delta = static_cast<float>(t) / fps;

            for (const auto& p : newPlayers) {
                size_t point = (i + p.pathStart) % (p.positions.size() - 1);

                glm::vec3 position = glm::mix(p.positions[point], p.positions[point + 1], delta);

                glm::vec3 displacement = position - p.positions[p.pathStart];

                // Convert from Y-up to Z-up.
                displacement = glm::vec3(displacement.x, -displacement.z, displacement.y);

                glm::mat4 out = glm::translate(glm::mat4(1.0f), displacement);

                for (int col = 0; col < 4; ++col) {
                    for (int row = 0; row < 4; ++row) {
                        file << out[col][row];

                        if (col != 3 || row != 3) file << " ";
                    }
                }

                file << "\n";
            }
        }
    }

    file.close();

    if (!file)
        throw std::runtime_error("Failed to write motion data");

    // Export player identifiers.
    std::filesystem::path namesPath =
        std::filesystem::path(pName).parent_path() / "PlayerNames.txt";

    std::ofstream namesFile(namesPath);

    if (!namesFile)
        throw std::runtime_error("Failed to open player names file");

    namesFile << "Copy the next line into the motion.select variable in OP\n";

    for (const auto& p : newPlayers) {
        namesFile << "\"player_" << p.id << "\", ";
    }

    namesFile << "\n";
}


std::vector<Player> importPlayers(const std::string& path, BoundingBox& box){
	std::vector<Player> players;

	try {
		py::module loader = py::module::import("usd_loader");
		py::list pyPlayers = loader.attr("load_players")(path).cast<py::list>();

		players.reserve(pyPlayers.size());

		int counter = 0;

		for (auto player : pyPlayers) {
			Player tmp{};
			tmp.name = "player_" + std::to_string(counter++);

			py::list positions = player.cast<py::list>();
			tmp.positions.reserve(positions.size());

			for (auto position : positions) {
				py::tuple p = position.cast<py::tuple>();

				tmp.positions.emplace_back(
					p[0].cast<float>(),
					p[1].cast<float>(),
					p[2].cast<float>()
				);
			}

			players.push_back(std::move(tmp));
		}
	}
	catch (const py::error_already_set& e) {
		std::cerr << "Python error: " << e.what() << std::endl;
		return {};
	}

	RotatePlayers(players);

	for (auto& p : players) {
		FilterPositions(p, box);
	}

	std::erase_if(players, [](const Player& p) {
		return p.positions.size() < 2;
		});

	for (size_t i = 0; i < players.size(); ++i) {
		players[i].id = static_cast<int>(i);
	}

	return players;
}