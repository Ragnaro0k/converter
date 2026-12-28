#pragma once

#include "meshes.h"
#include <vector>
#include <string>


/**
 * Exports geometry and spatial distribution statistics to a text file.
 *
 * @param meshes Imported scene meshes.
 * @param fname Output file path.
 * @param reduced Intended crop switch.
 * @param box Region to analyze.
 */
void exportStats(const std::vector<Mesh>& meshes, std::string fname, bool reduced, BoundingBox& box);