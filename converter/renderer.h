#pragma once

#include <glad/glad.h>
#include "meshes.h"
#include "players.h"


/**
 * GPU-side representation of an indexed mesh.
 * indexCount is the number of indices passed to glDrawElements().
 */
struct RenderMesh {
	GLuint VAO = 0;
	GLuint VBO = 0;
	GLuint EBO = 0;
	GLsizei indexCount = 0;
};

// All functions below require a current OpenGL context with access to the buffers.

/**
 * Combines imported meshes into batches and uploads them to GPU buffers.
 */

std::vector<RenderMesh> BuildRenderMeshes(const std::vector<Mesh>& meshes);

/// Releases the GPU resources and empties the render mesh vector.
void ClearRenderMeshes(std::vector<RenderMesh>& meshes);

/// Releases one player's GPU buffers, resets their handles and preserves CPU path data.
void DeletePlayerBuffer(Player& player);

/// Releases every player's GPU buffers without removing the players.
void ClearPlayerBuffers(std::vector<Player>& players);

/// Uploads path positions into one vertex buffer per player, replacing any previous buffers.
void UploadPlayerPaths(std::vector<Player>& players);