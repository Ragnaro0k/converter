#pragma once
#include <glad/glad.h>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtc/type_ptr.hpp>
#include <vector>
#include <string>


/**
 * Camera path in the viewer's Y-up coordinate system.
 * Consecutive original points define one-second animation intervals.
 * Intermediate points refine the path's shape without changing its duration.
 */
struct Camera {
	std::vector<glm::vec3> positions = {};
	std::vector<bool> original; ///< True for original timing points.
	int origSize;
};


/**
 * Sampled arc-length lookup table for one interval between original points.
 */
struct ArcLengthTable {
	std::vector<glm::vec3> samples;
	std::vector<float> normalizedDistance;
	float length = 0.0f; ///< Approximate total arc length.

};

/** Camera position and look-at target in viewer coordinates. */
struct CameraPose {
	glm::vec3 position;
	glm::vec3 target;
};

/**
 * Evaluate a camera position for preview or animation export.
 *
 * @param pathLUT One lookup table per one-second animation interval.
 * @param jointSpeeds Speeds at the interval boundaries.
 * @param segment Valid index into pathLUT.
 * @param time Normalized time within the interval, in [0, 1].
 * @return Position at the given time and a target up to 0.5 seconds ahead.
 */
CameraPose EvaluateCameraPose(const std::vector<ArcLengthTable>& pathLUT, const std::vector<float>& jointSpeeds, size_t segment, float time);

/**
 * Construct one arc-length lookup table per pair of consecutive original points.
 *
 * @param camera Path with matching positions/original arrays, consistent
 *               origSize, and original points at both ends.
 * @param curves Switch between Catmull-Rom interpolation and straight lines.
 * @return Lookup tables in animation order; empty if an endpoint is not original.
 */
std::vector<ArcLengthTable> GetPath(const Camera& camera, bool curves);

/**
 * Export a 60 FPS camera animation as a text file with Z-up view matrices.
 * The first two lines contain frame count and FPS.
 *
 * @param pName Output file path.
 * @param pathLUT Lookup tables for the complete animation.
 * @param jointSpeeds Boundary speeds calculated for pathLUT.
 * @throws std::runtime_error If the output file cannot be opened or written.
 */
void exportCamera(const std::string& pName, const std::vector<ArcLengthTable>& pathLUT, const std::vector<float>& jointSpeeds);

/**
 * Evaluate a position using a cubic Hermite distance profile and the arc-length LUT.
 *
 * @param table Lookup table for one interval.
 * @param time Normalized interval time, in [0, 1].
 * @param startSpeed Speed at the start of the one-second interval.
 * @param endSpeed Speed at the end of the interval.
 */
glm::vec3 EvaluateHermiteArcLength(const ArcLengthTable& table, float time, float startSpeed, float endSpeed);

/**
 * Compute a shared speed at each interval boundary to avoid speed discontinuities.
 *
 * @return One speed per boundary.
 */
std::vector<float> CalculateJointSpeeds(const std::vector<ArcLengthTable>& pathLUT);

