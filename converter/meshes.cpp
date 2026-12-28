#include "meshes.h"
#include <glad/glad.h>
#include <iostream>
#include <utility>
#include <fstream>
#include <GLFW/glfw3.h>
#include <string>
#include <pybind11/embed.h>
#include <pybind11/numpy.h>
#include <cstdlib>
#include <vector>
#include <glm/gtc/type_ptr.hpp>
#include <unordered_map>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/string_cast.hpp>
#include <cstdint>
#include <glm/glm.hpp>
#include "glm/ext.hpp"



namespace py = pybind11;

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
 * Call the Python OpenUSD loader and copy returned geometry into C++ containers.
 * Assumes packed arrays of XYZ floats, face indices/counts, and a 4x4 transform
 * in the memory layout expected by glm::make_mat4.
 */
std::vector<RawMesh> loadFromPython(const std::vector<std::string>& paths) {
	std::cout << "Starting python loader..." << std::endl;
	std::vector<RawMesh> result;
	pybind11::list pyPaths;
	for (const auto& p : paths) {
		pyPaths.append(p);
	}
	std::cout << "Calling python..." << std::endl;
	py::module loader = py::module::import("usd_loader");
	py::object pyMeshes = loader.attr("load_meshes")(pyPaths);
	std::cout << "Python returned " << std::endl;
	int meshCount = 0;
	int verts = 0;
	int brushCounter = 0;
	for (auto pyMesh : pyMeshes) {
		meshCount++;
		RawMesh mesh;
		mesh.name = pyMesh["name"].cast<std::string>();
		std::size_t found = mesh.name.find("sxmyjg cgyjc");
		if (/*found == std::string::npos && !(mesh.name.substr(0, 3) == "geo")*/true) {
			//mesh.mpu = pyMesh["mpu"].cast<float>();

			py::array_t<float> points = pyMesh["points"].cast<py::array_t<float>>();
			auto pbuf = points.request();

			float* pdata = static_cast<float*>(pbuf.ptr);
			size_t vertexCount = pbuf.shape[0];

			mesh.vertices.resize(vertexCount);
			for (size_t i = 0; i < vertexCount; i++) {
				mesh.vertices[i] = glm::vec3(
					pdata[i * 3 + 0],
					pdata[i * 3 + 1],
					pdata[i * 3 + 2]
				);
			}

			py::array_t<uint32_t> indices = pyMesh["indices"].cast<py::array_t<uint32_t>>();
			auto ibuf = indices.request();

			uint32_t* idata = static_cast<uint32_t*>(ibuf.ptr);
			mesh.indices.assign(idata, idata + ibuf.shape[0]);

			py::array_t<uint32_t> counts = pyMesh["counts"].cast<py::array_t<uint32_t>>();
			auto cbuf = counts.request();

			uint32_t* cdata = static_cast<uint32_t*>(cbuf.ptr);
			mesh.counts.assign(cdata, cdata + cbuf.shape[0]);

			py::array_t<float> matrix = pyMesh["matrix"].cast<py::array_t<float>>();
			auto mbuf = matrix.request();

			float* mdata = static_cast<float*>(mbuf.ptr);

			mesh.transform =glm::make_mat4(
					reinterpret_cast<float*>(mdata));
			/*if (mesh.name.substr(0, 3) == "geo") {
				std::cout << "Mesh " << mesh.name << "has matrix" << std::endl;
				std::cout << glm::to_string(mesh.transform) << std::endl;
				std::cout << std::endl;
			}*/

			verts += mesh.vertices.size();
			result.push_back(std::move(mesh));
		}

	}
	//std::cout << brushCounter << " of brushes was located" << std::endl;
	std::cout << meshCount << " of meshes imported" << std::endl;
	std::cout << verts << " of vertices imported" << std::endl;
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
		rawMeshes = loadFromPython(paths);
	}
	catch (py::error_already_set& e) {
		std::cerr << "Python error:\n" << e.what() << std::endl;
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





