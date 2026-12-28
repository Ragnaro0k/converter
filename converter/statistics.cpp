#include "statistics.h"
#include <glm/glm.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>



/**
 * Counts triangle AABB overlaps with a regular 3D grid inside the bounding box.
 * Each cell stores the number of triangle AABBs mapped to it.
 *
 * @param segmentsAABB Flattened grid of per-cell overlap counts.
 * @param meshes Meshes whose triangles are analyzed.
 * @param box Spatial bounds of the grid.
 * @param xStep, yStep, zStep Cell dimensions along the corresponding axes.
 * @param segmentsRow Number of cells along each axis.
 * @return Total triangle-cell overlap count, including repeated hits to the same cell.
 */
int getAABBvector(std::vector<int>& segmentsAABB, const std::vector<Mesh>& meshes, BoundingBox& box,
	float xStep, float yStep, float zStep, const int segmentsRow) {

	int cellsCovered = 0;
	for (auto& m : meshes) {
		for (int i = 0; i < m.triangles.size(); i += 3) {
			glm::vec3 v0 = m.vertices[m.triangles[i]];
			glm::vec3 v1 = m.vertices[m.triangles[i + 1]];
			glm::vec3 v2 = m.vertices[m.triangles[i + 2]];

			glm::vec3 minP = glm::min(glm::min(v0, v1), v2);
			glm::vec3 maxP = glm::max(glm::max(v0, v1), v2);

			int minX = static_cast<int>((minP.x - box.Xminus) / xStep);
			int maxX = static_cast<int>((maxP.x - box.Xminus) / xStep);

			int minY = static_cast<int>((minP.y - box.Yminus) / yStep);
			int maxY = static_cast<int>((maxP.y - box.Yminus) / yStep);

			int minZ = static_cast<int>((minP.z - box.Zminus) / zStep);
			int maxZ = static_cast<int>((maxP.z - box.Zminus) / zStep);

			minX = std::clamp(minX, 0, segmentsRow - 1);
			maxX = std::clamp(maxX, 0, segmentsRow - 1);
			minY = std::clamp(minY, 0, segmentsRow - 1);
			maxY = std::clamp(maxY, 0, segmentsRow - 1);
			minZ = std::clamp(minZ, 0, segmentsRow - 1);
			maxZ = std::clamp(maxZ, 0, segmentsRow - 1);


			for (int z = minZ; z <= maxZ; z++) {
				for (int y = minY; y <= maxY; y++) {
					for (int x = minX; x <= maxX; x++) {
						cellsCovered++;
						segmentsAABB[y * segmentsRow + x + z * segmentsRow * segmentsRow]++;
					}
				}
			}
		}
	}
	return cellsCovered;
}


void exportStats(const std::vector<Mesh>& meshes, std::string fname, bool reduced, BoundingBox& box) {

	std::vector<Mesh> reducedMeshes = CropMeshes(meshes, box);

	std::cout << "Starting data export..." << std::endl;
	int segmentsRow = 128;
	int triangles = 0;
	int verts = 0;
	float sizeX = -1;
	float sizeY = -1;
	float sizeZ = -1;
	float volume = -1;
	float density = -1; // triangles divided by volume; triangles per cubic metre
	float avArea = 0; // Accumulates triangle areas before calculating their mean.
	float distribution = 0;
	float occupancyRatio = -1;
	int objects = 0;
	double cv = -1;


	sizeX = box.Xplus - box.Xminus;
	sizeY = box.Yplus - box.Yminus;
	sizeZ = box.Zplus - box.Zminus;
	volume = sizeX * sizeY * sizeZ;

	float xStep = sizeX / segmentsRow;
	float yStep = sizeY / segmentsRow;
	float zStep = sizeZ / segmentsRow;

	// Compare two occupancy approximations: one cell per triangle centroid
	// versus all cells spanned by each triangle's bounding box.
	std::vector<int> segments(segmentsRow * segmentsRow * segmentsRow, 0);
	std::vector<int> segmentsAABB(segmentsRow * segmentsRow * segmentsRow, 0);
	int AABBcoverage = getAABBvector(segmentsAABB, reducedMeshes, box, xStep, yStep, zStep, segmentsRow);


	std::cout << "Initiating for loop..." << std::endl;
	for (auto& m : reducedMeshes) {
		objects++;
		triangles += m.triangles.size() / 3;
		verts += m.vertices.size();

		for (int i = 0; i < m.triangles.size(); i += 3) {
			glm::vec3 vec1 = glm::vec3(m.vertices[m.triangles[i + 1]] - m.vertices[m.triangles[i]]);
			glm::vec3 vec2 = glm::vec3(m.vertices[m.triangles[i + 2]] - m.vertices[m.triangles[i]]);
			float area = glm::length(glm::cross(vec1, vec2)) / 2;
			avArea += area;

			// Assign each triangle to the cell containing its centroid, clamped to the grid.
			glm::vec3 centroid = glm::vec3(m.vertices[m.triangles[i]] + m.vertices[m.triangles[i + 1]] + m.vertices[m.triangles[i + 2]]);
			centroid /= 3;
			int x = (centroid.x - box.Xminus) / xStep;
			int y = (centroid.y - box.Yminus) / yStep;
			int z = (centroid.z - box.Zminus) / zStep;
			x = std::clamp(x, 0, segmentsRow - 1);
			y = std::clamp(y, 0, segmentsRow - 1);
			z = std::clamp(z, 0, segmentsRow - 1);

			segments[y * segmentsRow + x + z * segmentsRow * segmentsRow]++;


		}

	}
	// Convert the average area from square metres to square centimetres.
	avArea = (avArea / static_cast<float>(triangles)) * 10000;
	density = static_cast<float>(triangles) / volume;

	// Shannon entropy of the triangle counts in non-empty centroid cells.
	int fullCells = 0;
	for (auto& cell : segments) {
		if (cell > 0) {
			fullCells++;
			float p = static_cast<float>(cell) / static_cast<float>(triangles);
			distribution -= p * glm::log2(p);
		}
	}

	// Normalize by the maximum entropy for the number of occupied cells.
	// A single occupied cell has zero maximum entropy.
	if (fullCells > 0) distribution = distribution / glm::log2(static_cast<float>(fullCells));

	
	// Percentage of grid cells containing at least one triangle centroid.
	occupancyRatio = (static_cast<float>(fullCells) / static_cast<float>(segmentsRow * segmentsRow * segmentsRow)) * 100;
	double mean = static_cast<double>(triangles) /
		static_cast<double>(fullCells);
	double squaredSum = 0.0;
	std::ofstream file(fname);
	if (!file.is_open()) {
		throw std::runtime_error("Cannot open file: " + fname + "_stats.txt");
	}

	// Coefficient of variation: standard deviation divided by the mean
	// triangle count, considering occupied centroid cells only.
	for (auto cell : segments)
	{
		if (cell > 0)
		{
			double diff = cell - mean;
			squaredSum += diff * diff;
		}
	}
	double variance = squaredSum / fullCells;
	double stddev = std::sqrt(variance);
	cv = stddev / mean;

	// Gini coefficient measures inequality of counts among occupied cells.
	// Sort the counts to evaluate the rank-weighted formula.
	std::vector<int> occupancies;
	for (auto cell : segments) {
		if (cell > 0) occupancies.push_back(cell);
	}
	std::sort(occupancies.begin(), occupancies.end());
	double sum = 0.0;
	double weightedSum = 0.0;
	for (int i = 0; i < occupancies.size(); ++i) {
		double x = occupancies[i];
		sum += x;
		weightedSum += (i + 1) * x;
	}
	double n = static_cast<double>(occupancies.size());
	double gini = (2.0 * weightedSum) / (n * sum) - (n + 1.0) / n;

	// Including empty cells measures inequality over the entire grid.
	std::sort(segments.begin(), segments.end());
	sum = 0.0;
	weightedSum = 0.0;
	for (int i = 0; i < segments.size(); ++i) {
		double x = segments[i];
		sum += x;
		weightedSum += (i + 1) * x;
	}
	double n2 = static_cast<double>(segments.size());
	double giniFull = (2.0 * weightedSum) / (n2 * sum) - (n2 + 1.0) / n2;

	// AABB entropy and occupancy currently count only cells with multiple
	// overlaps, while AABBcoverage counts all triangle-cell overlaps.
	int AABBfullCells = 0;
	float AABBdistribution = 0;
	for (auto& cell : segmentsAABB) {
		if (cell > 1) {
			AABBfullCells++;
			float p = static_cast<float>(cell) / static_cast<float>(AABBcoverage);
			AABBdistribution -= p * glm::log2(p);
		}
	}
	if (AABBfullCells > 1) AABBdistribution = AABBdistribution / glm::log2(static_cast<float>(AABBfullCells));
	else AABBdistribution = 0;

	// Average number of grid cells spanned by one triangle's AABB.
	double avgTriangleSegments = static_cast<double>(AABBcoverage) / static_cast<double>(triangles);
	float AABBoccupancyRatio = (static_cast<float>(AABBfullCells) / static_cast<float>(segmentsRow * segmentsRow * segmentsRow)) * 100;

	// Repeat the Gini calculation for AABB overlap counts, including
	// singly occupied cells in the non-empty set.
	std::vector<int> AABBoccupancies;
	for (auto cell : segmentsAABB) {
		if (cell > 0) AABBoccupancies.push_back(cell);
	}
	std::sort(AABBoccupancies.begin(), AABBoccupancies.end());
	double AABBsum = 0.0;
	double AABBweightedSum = 0.0;
	for (int i = 0; i < AABBoccupancies.size(); ++i) {
		double x = AABBoccupancies[i];
		AABBsum += x;
		AABBweightedSum += (i + 1) * x;
	}
	double AABBn = static_cast<double>(AABBoccupancies.size());
	double AABBgini = (2.0 * AABBweightedSum) / (AABBn * AABBsum) - (AABBn + 1.0) / AABBn;

	// AABB Gini coefficient over all cells, including empty cells.
	std::sort(segmentsAABB.begin(), segmentsAABB.end());
	AABBsum = 0.0;
	AABBweightedSum = 0.0;
	for (int i = 0; i < segmentsAABB.size(); ++i) {
		double AABBx = segmentsAABB[i];
		AABBsum += AABBx;
		AABBweightedSum += (i + 1) * AABBx;
	}
	double AABBn2 = static_cast<double>(segmentsAABB.size());
	double AABBginiFull = (2.0 * AABBweightedSum) / (AABBn2 * AABBsum) - (AABBn2 + 1.0) / AABBn2;

	file << "Number of segments used to divide the scene: " << segmentsRow << "^3" << std::endl;
	file << "Number of meshes: " << objects << std::endl;
	file << "Number of triangles: " << triangles << std::endl;
	file << "Average number of triangles per object: " << static_cast<float>(triangles) / static_cast<float>(objects) << std::endl;
	file << "Number of vertices: " << verts << std::endl;
	file << "Volume in cubic metres: " << volume << " (" << sizeX << " * " << sizeY << " * " << sizeZ << ")" << std::endl;
	file << "Average surface area of a single triangle (square cm): " << avArea << std::endl;
	file << "Average triangle count per 1 cubic metre: " << density << std::endl;
	file << std::endl;
	file << "Data based on triangle centroids:" << std::endl;
	file << "Scene occupancy ratio (segments containing at least one triangle): " << occupancyRatio << "%" << std::endl;
	file << "Coefficient of variation: " << cv << std::endl;
	file << "Normalized triangle distribution (0 = high amount of clusters, 1 = even distribution): " << distribution << std::endl;
	file << "Gini coefficient of occupied cells (1 = all triangle centroids present in a single cell, 0 = triangles centroids are evenly distributed): " << gini << std::endl;
	file << "Gini coefficient of all cells (includes empty cells in the calculation): " << giniFull << std::endl;
	file << std::endl;
	file << "Data based on triangle AABB dimensions:" << std::endl;
	file << "Average triangle segments coverage (average number of segments a triangle covers): " << avgTriangleSegments << std::endl;
	file << "Triangle AABB occupancy ratio (segments containing at least one triangle): " << AABBoccupancyRatio << "%" << std::endl;
	file << "Normalized triangle distribution (0 = high amount of clusters, 1 = even distribution): " << AABBdistribution << std::endl;
	file << "Gini coefficient of occupied cells (1 = all triangle centroids present in a single cell, 0 = triangles centroids are evenly distributed): " << AABBgini << std::endl;
	file << "Gini coefficient of all cells (includes empty cells in the calculation): " << AABBginiFull << std::endl;

	file << std::endl;
	file << "Bounding box values:" << std::endl;
	file << "X size: " << (box.Xplus - box.Xminus) / (box.lim_Xplus - box.lim_Xminus) << std::endl;
	file << "X offset: " << (box.Xminus - box.lim_Xminus) / (box.lim_Xplus - box.lim_Xminus) << std::endl;
	file << "Y size: " << (box.Yplus - box.Yminus) / (box.lim_Yplus - box.lim_Yminus) << std::endl;
	file << "Y offset: " << (box.Yminus - box.lim_Yminus) / (box.lim_Yplus - box.lim_Yminus) << std::endl;
	file << "Z size: " << (box.Zplus - box.Zminus) / (box.lim_Zplus - box.lim_Zminus) << std::endl;
	file << "Z offset: " << (box.Zminus - box.lim_Zminus) / (box.lim_Zplus - box.lim_Zminus) << std::endl;

	file.close();
	std::cout << "Statistics exported to " << fname << std::endl;

}