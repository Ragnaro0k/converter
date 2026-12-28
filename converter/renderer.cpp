#include "renderer.h"
#include <vector>
#include <utility>
#include <GLFW/glfw3.h>

// Target vertex count per batch.
const size_t MAX_VERTICES_PER_BUFFER = 1'000'000;


/**
 * Creates an indexed, position-only GPU mesh from the supplied CPU data.
 */
RenderMesh UploadRenderMesh(const std::vector<glm::vec3>& vertices, const std::vector<uint32_t>& triangles) {
	RenderMesh mesh;
	mesh.indexCount = static_cast<GLsizei>(triangles.size());
	glGenVertexArrays(1, &mesh.VAO);
	glGenBuffers(1, &mesh.VBO);
	glGenBuffers(1, &mesh.EBO);

	glBindVertexArray(mesh.VAO);


	glBindBuffer(GL_ARRAY_BUFFER, mesh.VBO);
	glBufferData(GL_ARRAY_BUFFER,
		vertices.size() * sizeof(glm::vec3),
		vertices.data(),
		GL_STATIC_DRAW);


	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh.EBO);
	glBufferData(GL_ELEMENT_ARRAY_BUFFER,
		triangles.size() * sizeof(uint32_t),
		triangles.data(),
		GL_STATIC_DRAW);


	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), (void*)0);
	glEnableVertexAttribArray(0);

	glBindVertexArray(0);

	return mesh;
}

std::vector<RenderMesh> BuildRenderMeshes(const std::vector<Mesh>& meshes) {
	std::vector<RenderMesh> renderMesh;
	uint32_t vertexOffset = 0;
	std::vector<glm::vec3> vertices;
	std::vector<uint32_t> triangles;
	for (auto& mesh : meshes) {
		vertices.insert(vertices.end(), mesh.vertices.begin(), mesh.vertices.end());
		for (uint32_t idx : mesh.triangles) {
			triangles.push_back(idx + vertexOffset);
		}
		vertexOffset += static_cast<uint32_t>(mesh.vertices.size());
		if (vertexOffset > MAX_VERTICES_PER_BUFFER) {
			//std::cout << "Buffer limit reached, creating new buffer..." << std::endl;
			renderMesh.push_back(UploadRenderMesh(vertices, triangles));
			vertices.clear();
			triangles.clear();
			vertexOffset = 0;
		}
	}
	if (!vertices.empty()) {
		renderMesh.push_back(UploadRenderMesh(vertices, triangles));
	}
	return renderMesh;
}

void ClearRenderMeshes(std::vector<RenderMesh>& meshes) {
	for (auto& mesh : meshes) {
		glDeleteVertexArrays(1, &mesh.VAO);
		glDeleteBuffers(1, &mesh.VBO);
		glDeleteBuffers(1, &mesh.EBO);
		mesh.indexCount = 0;
	}
	meshes.clear();
}

void DeletePlayerBuffer(Player& player)
{
	glDeleteVertexArrays(1, &player.VAO);
	glDeleteBuffers(1, &player.VBO);

	player.VAO = 0;
	player.VBO = 0;
}

void ClearPlayerBuffers(std::vector<Player>& players)
{
	for (auto& player : players) {
		DeletePlayerBuffer(player);
	}
}

void UploadPlayerPaths(std::vector<Player>& players)
{
	for (auto& p : players) {
		DeletePlayerBuffer(p);

		glGenVertexArrays(1, &p.VAO);
		glGenBuffers(1, &p.VBO);

		glBindVertexArray(p.VAO);
		glBindBuffer(GL_ARRAY_BUFFER, p.VBO);

		glBufferData(
			GL_ARRAY_BUFFER,
			p.positions.size() * sizeof(glm::vec3),
			p.positions.data(),
			GL_STATIC_DRAW
		);

		glVertexAttribPointer(
			0, 3, GL_FLOAT, GL_FALSE,
			sizeof(glm::vec3), nullptr
		);

		glEnableVertexAttribArray(0);
		glBindVertexArray(0);
	}
}