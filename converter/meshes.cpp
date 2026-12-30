#include "meshes.h"
#include <glad/glad.h>
#include <iostream>
#include <utility>
#include <fstream>
#include <GLFW/glfw3.h>
#include <string>
#include <cstdlib>
#include <vector>
#include <glm/gtc/type_ptr.hpp>
#include <unordered_map>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/string_cast.hpp>
#include <cstdint>
#include <glm/glm.hpp>
#include "glm/ext.hpp"
#include <algorithm>
#include <exception>

#include <pxr/base/gf/interval.h>
#include <pxr/base/gf/matrix4d.h>
#include <pxr/base/vt/array.h>
#include <pxr/usd/sdf/layer.h>
#include <pxr/usd/usd/stage.h>
#include <pxr/usd/usd/primRange.h>
#include <pxr/usd/usdGeom/mesh.h>
#include <pxr/usd/usdGeom/tokens.h>
#include <pxr/usd/usdGeom/xformable.h>
#include <pxr/usd/usdSkel/bakeSkinning.h>


/**
* Auxiliary container for mesh processing
*/
struct RawMesh {
	std::vector<glm::vec3> vertices;
	std::vector<uint32_t> indices;
	std::vector<uint32_t> counts;
	std::string name;
	float mpu;
	glm::mat4 transform;
};



bool isInBounds(glm::vec3 vertex, BoundingBox& box) {
	if (vertex.x > box.Xplus) return false;
	if (vertex.x < box.Xminus) return false;
	if (vertex.y > box.Yplus) return false;
	if (vertex.y < box.Yminus) return false;
	if (vertex.z > box.Zplus) return false;
	if (vertex.z < box.Zminus) return false;
	return true;
}


std::vector<Mesh> CropMeshes(const std::vector<Mesh>& meshes, BoundingBox& box) {
	std::vector<Mesh> reducedMeshes;

	for (auto& mesh : meshes) {
		Mesh reducedmesh;
		std::vector<bool> vertexUsed(mesh.vertices.size(), false);

		for (uint32_t i = 0; i < mesh.triangles.size(); i += 3) {
			if (isInBounds(mesh.vertices[mesh.triangles[i]], box) || isInBounds(mesh.vertices[mesh.triangles[i + 1]], box) || isInBounds(mesh.vertices[mesh.triangles[i + 2]], box)) {
				reducedmesh.triangles.push_back(mesh.triangles[i]);
				reducedmesh.triangles.push_back(mesh.triangles[i + 1]);
				reducedmesh.triangles.push_back(mesh.triangles[i + 2]);
				vertexUsed[mesh.triangles[i]] = true;
				vertexUsed[mesh.triangles[i + 1]] = true;
				vertexUsed[mesh.triangles[i + 2]] = true;
			}
		}
		uint32_t vertexCount = 0;
		std::unordered_map<uint32_t, uint32_t> reducedOffset;
		for (uint32_t i = 0; i < mesh.vertices.size(); i++) {
			if (vertexUsed[i]) {
				reducedmesh.vertices.push_back(mesh.vertices[i]);
				reducedOffset[i] = vertexCount;
				vertexCount++;
			}
		}
		for (uint32_t i = 0; i < reducedmesh.triangles.size(); i++) {
			reducedmesh.triangles[i] = reducedOffset[reducedmesh.triangles[i]];
		}
		if (!reducedmesh.vertices.empty()) {
			reducedmesh.name = mesh.name;
			reducedMeshes.push_back(std::move(reducedmesh));
		}
	}
	return reducedMeshes;
}


/**
 * Loads visible USD meshes and their world transformations
 * at time code 0 from a composed stage.
 */
std::vector<RawMesh> LoadUsdMeshes(
	const std::vector<std::string>& paths)
{
	std::vector<RawMesh> result;

	if (paths.empty())
		return result;

	const pxr::UsdTimeCode time(0.0);

	// Compose the input files into a single anonymous layer.
	auto layer = pxr::SdfLayer::CreateAnonymous(".usda");
	layer->SetSubLayerPaths(paths);

	auto stage = pxr::UsdStage::Open(layer);

	if (!stage) {
		std::cerr << "Failed to open USD stage\n";
		return result;
	}

	// Bake skeletal deformations at the selected time code.
	std::cout << "Baking skinning...\n";

	if (!pxr::UsdSkelBakeSkinning(
		pxr::UsdPrimRange(
			stage->GetPseudoRoot(),
			pxr::UsdTraverseInstanceProxies()
		),
		pxr::GfInterval(0.0, 0.0)))
	{
		std::cerr << "Warning: Skinning bake failed\n";
	}

	size_t vertexCount = 0;

	// Include meshes referenced through instance proxies.
	for (const auto& prim : pxr::UsdPrimRange(
		stage->GetPseudoRoot(),
		pxr::UsdTraverseInstanceProxies()))
	{
		if (!prim.IsA<pxr::UsdGeomMesh>())
			continue;

		pxr::UsdGeomImageable imageable(prim);

		if (imageable.ComputeVisibility(time)
			== pxr::UsdGeomTokens->invisible)
			continue;

		const auto purpose = imageable.ComputePurpose();

		if (purpose != pxr::UsdGeomTokens->default_ &&
			purpose != pxr::UsdGeomTokens->render)
			continue;

		pxr::UsdGeomMesh usdMesh(prim);

		pxr::VtArray<pxr::GfVec3f> points;
		pxr::VtArray<int> indices;
		pxr::VtArray<int> counts;

		if (!usdMesh.GetPointsAttr().Get(&points, time) ||
			!usdMesh.GetFaceVertexIndicesAttr().Get(&indices, time) ||
			!usdMesh.GetFaceVertexCountsAttr().Get(&counts, time))
			continue;

		if (points.empty())
			continue;

		// Protect triangulation from invalid mesh topology.
		if (!pxr::UsdGeomMesh::ValidateTopology(
			indices, counts, points.size()))
			continue;

		if (std::any_of(counts.cbegin(), counts.cend(),
			[](int count) { return count < 3; }))
			continue;

		RawMesh mesh{};
		mesh.name = prim.GetName().GetString();

		mesh.vertices.reserve(points.size());

		for (const auto& point : std::as_const(points)) {
			mesh.vertices.emplace_back(
				point[0], point[1], point[2]
			);
		}

		mesh.indices.assign(indices.cbegin(), indices.cend());
		mesh.counts.assign(counts.cbegin(), counts.cend());

		const pxr::GfMatrix4d transform =
			pxr::UsdGeomXformable(prim)
			.ComputeLocalToWorldTransform(time);

		// Convert USD row-vector convention to GLM column-vector convention.
		for (int col = 0; col < 4; ++col) {
			for (int row = 0; row < 4; ++row) {
				mesh.transform[col][row] =
					static_cast<float>(transform[col][row]);
			}
		}

		vertexCount += mesh.vertices.size();

		result.push_back(std::move(mesh));
	}

	std::cout << result.size() << " meshes imported\n";
	std::cout << vertexCount << " vertices imported\n";

	return result;
}


void applyTransform(RawMesh& mesh) {
	for (auto& v : mesh.vertices) {
		glm::vec4 tmp = mesh.transform * glm::vec4(v, 1.0f);
		v = glm::vec3(tmp);
	}
}

/**
* Convert quads and polygons with more than 3 edges into triangles
*/
std::vector<uint32_t> triangulate(const RawMesh& mesh, int randSampl) {
	std::vector<uint32_t> triangles;
	std::vector<uint32_t> ret;

	uint32_t offset = 0;

	for (uint32_t count : mesh.counts) {
		if (count == 3) {
			triangles.insert(triangles.end(),
				mesh.indices.begin() + offset,
				mesh.indices.begin() + offset + 3);
		}
		else {
			std::vector<uint32_t> vertices;
			for (int i = 0; i < count; i++) {
				vertices.push_back(mesh.indices[offset + i]);
			}
			for (int i = 1; i < count - 1; i++) {
				triangles.insert(triangles.end(), {
					vertices[0], vertices[i], vertices[i + 1]
					});
			}
		}

		offset += count;
	}
	if (randSampl > 1) {
		for (size_t i = 0; i + 2 < triangles.size(); i += 3) {
			if (rand() % randSampl == 0) {
				ret.insert(ret.end(), {
					triangles[i],
					triangles[i + 1],
					triangles[i + 2]
					});
			}
		}
	}
	else {
		ret = triangles;
	}
	return ret;
}

/**
* Mesh orientation fix
*/
void rotateMesh(Mesh& mesh) {
	glm::mat4 rotation = glm::rotate(glm::mat4(1.0f), glm::radians(90.0f), glm::vec3(-1.0f, 0.0f, 0.0f));
	glm::mat4 scale = glm::scale(glm::mat4(1.0f), glm::vec3(0.025f));
	for (auto& v : mesh.vertices) {
		glm::vec4 transform = rotation * glm::vec4(v, 1.0f);
		transform = scale * transform;
		v = glm::vec3(transform);
	}
		return;
}



std::vector<Mesh> importMesh(const std::vector<std::string>& paths, int randSampl, BoundingBox& box, glm::vec3 *target) {
	box = BoundingBox{};

	std::vector<RawMesh> rawMeshes;

	try {
		rawMeshes = LoadUsdMeshes(paths);
	}
	catch (const std::exception& e) {
		std::cerr << "USD loading error: " << e.what() << '\n';
		return {};
	}
	std::cout << "Imported " << rawMeshes.size() << " meshes" << std::endl;
	std::vector<Mesh> meshes;
	meshes.reserve(rawMeshes.size());
	std::cout << "Rotating meshes..." << std::endl;
	for(auto& m : rawMeshes){
		if (m.vertices.empty()) continue;
		applyTransform(m);

		auto triangles = triangulate(m, randSampl);
		Mesh tmp;
		tmp.vertices = std::move(m.vertices);
		tmp.triangles = std::move(triangles);
		tmp.name = m.name;
		rotateMesh(tmp);
		meshes.push_back(tmp);
	}


	glm::vec3 camEye = glm::vec3(0.0f);
	for (auto& mesh : meshes) {
		for (auto& vert : mesh.vertices) {
			mesh.centre += vert;
			if (vert.x > box.lim_Xplus) box.lim_Xplus = vert.x;
			if (vert.x < box.lim_Xminus) box.lim_Xminus = vert.x;
			if (vert.y > box.lim_Yplus) box.lim_Yplus = vert.y;
			if (vert.y < box.lim_Yminus) box.lim_Yminus = vert.y;
			if (vert.z > box.lim_Zplus) box.lim_Zplus = vert.z;
			if (vert.z < box.lim_Zminus) box.lim_Zminus = vert.z;
		}
		mesh.centre /= static_cast<float>(mesh.vertices.size());
		camEye += mesh.centre;
	}
	if(!meshes.empty()) *target = camEye / static_cast<float>(meshes.size());

	box.Xplus = box.lim_Xplus;
	box.Xminus = box.lim_Xminus;
	box.Yplus = box.lim_Yplus;
	box.Yminus = box.lim_Yminus;
	box.Zplus = box.lim_Zplus;
	box.Zminus = box.lim_Zminus;



	std::cout << "Returning mesh..." << std::endl;
	return meshes;
}

std::vector<glm::vec3> GetCube(glm::vec3 point) {
	//point = glm::vec3(0.0f);
	std::vector<glm::vec3> ret(8);
	ret[0] = glm::vec3(point.x - 0.5f, point.y, point.z - 0.5f);
	ret[1] = glm::vec3(point.x + 0.5f, point.y, point.z - 0.5f);
	ret[2] = glm::vec3(point.x + 0.5f, point.y, point.z + 0.5f);
	ret[3] = glm::vec3(point.x - 0.5f, point.y, point.z + 0.5f);
	ret[4] = glm::vec3(point.x - 0.5f, point.y + 3.0f, point.z - 0.5f);
	ret[5] = glm::vec3(point.x + 0.5f, point.y + 3.0f, point.z - 0.5f);
	ret[6] = glm::vec3(point.x + 0.5f, point.y + 3.0f, point.z + 0.5f);
	ret[7] = glm::vec3(point.x - 0.5f, point.y + 3.0f, point.z + 0.5f);
	return ret;
}



void exportMeshes(const std::vector<Mesh>& meshes, const std::string& filename, bool cubes, std::vector<Player>& players, int nPaths, bool crop, BoundingBox& box) {
	std::vector<Mesh> reducedMeshes;
	if (crop) {
		reducedMeshes = CropMeshes(meshes, box);
	}
	const std::vector<Mesh>& meshesToExport =
		crop ? reducedMeshes : meshes;
	std::ofstream file(filename);
	if (!file.is_open()) {
		throw std::runtime_error("Cannot open file: " + filename);
	}
	int vertexOffset = 1;
	for (const auto& mesh : meshesToExport) {

		file << "o " << mesh.name << "\n";

		for (const auto& v : mesh.vertices) {
			file << "v " << v.x << " " << v.y << " " << v.z << "\n";
		}


		for (int i = 0; i < mesh.triangles.size(); i+=3) {
			file << "f " << mesh.triangles[i] + vertexOffset << " " << mesh.triangles[i + 1] + vertexOffset << " " << mesh.triangles[i + 2] + vertexOffset << "\n";
		}

		vertexOffset += mesh.vertices.size();
	}

	if (cubes) {
		std::vector<Player> newPlayers = GetPathsCount(players, nPaths);
		//need to create a cube at the starting position of every player
		for (auto& p : newPlayers) {
			file << "o player\_" << p.id << "\n";
			glm::vec3 start = p.positions[p.pathStart];
			for (auto& v : GetCube(start)) {
				file << "v " << v.x << " " << v.y << " " << v.z << "\n";
			}
			file << "f " << vertexOffset + 0 << " " << vertexOffset + 2 << " " << vertexOffset + 1 << "\n";
			file << "f " << vertexOffset + 0 << " " << vertexOffset + 3 << " " << vertexOffset + 2 << "\n";
			file << "f " << vertexOffset + 0 << " " << vertexOffset + 1 << " " << vertexOffset + 5 << "\n";
			file << "f " << vertexOffset + 0 << " " << vertexOffset + 5 << " " << vertexOffset + 4 << "\n";
			file << "f " << vertexOffset + 1 << " " << vertexOffset + 2 << " " << vertexOffset + 6 << "\n";
			file << "f " << vertexOffset + 0 << " " << vertexOffset + 6 << " " << vertexOffset + 5 << "\n";
			file << "f " << vertexOffset + 2 << " " << vertexOffset + 3 << " " << vertexOffset + 6 << "\n";
			file << "f " << vertexOffset + 3 << " " << vertexOffset + 7 << " " << vertexOffset + 6 << "\n";
			file << "f " << vertexOffset + 4 << " " << vertexOffset + 5 << " " << vertexOffset + 6 << "\n";
			file << "f " << vertexOffset + 4 << " " << vertexOffset + 6 << " " << vertexOffset + 7 << "\n";
			file << "f " << vertexOffset + 3 << " " << vertexOffset + 0 << " " << vertexOffset + 4 << "\n";
			file << "f " << vertexOffset + 4 << " " << vertexOffset + 7 << " " << vertexOffset + 3 << "\n";

			vertexOffset += 8;
		}
	}

	file.close();
	std::cout << "Exported scene to " << filename << std::endl;
}





