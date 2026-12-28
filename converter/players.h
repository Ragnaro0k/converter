#pragma once
#include <vector>
#include <string>
#include <glad/glad.h>
#include <glm/glm.hpp>

struct BoundingBox;

/** One player path in viewer (Y-up) coordinates. */
struct Player {
	std::string name;
	std::vector<glm::vec3> positions;
	GLuint VAO = 0;
	GLuint VBO = 0;
	int id;
	int pathStart = 0;
};

/**
 * Expand the original paths into a list of export-only paths.
 * Each generated path copies an existing path and starts at a distinct offset.
 *
 * @param players Original paths, with pathStart equal to zero.
 * @param nPaths Desired total path count. Existing paths are never removed.
 * @return Original paths and as many distinct variants as available.
 */
std::vector<Player> GetPathsCount(std::vector<Player> players, int nPaths);

/**
 * Export frame-by-frame player translation matrices for Orchard Project.
 * The file starts with frame and object counts, followed by one column-major
 * matrix per player per frame, in frame-major order. Translation is relative
 * to each proxy's starting position and converted to Z-up.
 * PlayerNames.txt is written beside the motion file.
 *
 * @param pName Output motion file path.
 * @param players Source paths; each must contain at least two valid positions.
 * @param nPaths Desired total number of exported paths.
 * @param fps30 Use 30 FPS if true; otherwise use 60 FPS.
 * @throws std::runtime_error On an invalid path, motion file open/write failure,
 *         or inability to open the player names file.
 */
void ExportPaths(
	const std::string& pName,
	const std::vector<Player>& players,
	int nPaths, bool fps30);

/**
 * Import player waypoints from USD using the Python loader, transform them into
 * viewer coordinates, and retain positions inside the current crop box.
 *
 * @param path Source USD file containing player paths.
 * @param box Current crop bounds in viewer coordinates.
 * @return Paths containing at least two positions, with sequential IDs
 *         and no uploaded OpenGL buffers.
 */
std::vector<Player> importPlayers(
	const std::string& path, BoundingBox& box);