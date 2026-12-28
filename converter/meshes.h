#pragma once
#include <glad/glad.h>
#include <vector>
#include <string>
#include <glm/gtc/type_ptr.hpp>
#include <limits>
#include "players.h"

/** CPU-side geometry of one triangulated mesh in the viewer's Y-up coordinates. */
struct Mesh {
	std::vector<glm::vec3> vertices;
	std::vector<uint32_t> triangles;
	/** Name extracted from the .usd/.usda scene */
	std::string name;
	glm::vec3 centre = glm::vec3(0.0f); ///< Mean vertex position computed during import.
};

/**
 * Axis-aligned bounds in viewer coordinates.
 * Includes both actual crop and full scene limits
 */
struct BoundingBox {
	float Xplus = 0;
	float Xminus = 0;
	float Yplus = 0;
	float Yminus = 0;
	float Zplus = 0;
	float Zminus = 0;

	float lim_Xplus = std::numeric_limits<float>::lowest();
	float lim_Xminus = std::numeric_limits<float>::max();
	float lim_Yplus = std::numeric_limits<float>::lowest();
	float lim_Yminus = std::numeric_limits<float>::max();
	float lim_Zplus = std::numeric_limits<float>::lowest();
	float lim_Zminus = std::numeric_limits<float>::max();
};

/**
 * Import and triangulate meshes from USD files. Apply their world transformations,
 * convert them into viewer coordinates, and calculate the full scene bounds.
 *
 * @param paths Paths to the USD scene files.
 * @param randSampl Triangle sampling factor: 1 keeps all triangles;
 *                  larger values retain approximately 1/randSampl of them.
 * @param box Output bounding box; reset to full scene bounds after import.
 * @param target Non-null output pointer to the mean of the imported mesh centres;
 *               unchanged if no meshes are imported.
 * @return Transformed CPU-side meshes
 */
std::vector<Mesh> importMesh(const std::vector<std::string>& paths, int randSampl, BoundingBox& box, glm::vec3 *target);

/**
* Exports the entire imported scene in the .obj format
* 
* @param meshes Containers with meshes included in the scene 
* @param filename Name of the export file
*/
void exportMeshes(const std::vector<Mesh>& meshes, const std::string& filename, bool cubes, std::vector<Player>& players, int nPaths, bool crop, BoundingBox& box);

/**
 * Retain complete triangles with at least one vertex inside the current crop box.
 * Remove unused vertices and remap indices per mesh.
 */
std::vector<Mesh> CropMeshes(const std::vector<Mesh>& meshes, BoundingBox& box);

/** Test whether a point is inside or on the boundary of the current crop box. */
bool isInBounds(glm::vec3 vertex, BoundingBox& box);