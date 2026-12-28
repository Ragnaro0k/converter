#include "camera.h"
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cstdint>
#include <iterator>
#include <stdexcept>
#include <vector>
#include <iostream>
#include <fstream>


float HermiteDistance(float t, float length, float startSpeed, float endSpeed) {
    t = std::clamp(t, 0.0f, 1.0f);

    float t2 = t * t;
    float t3 = t2 * t;

    return
        (t3 - 2.0f * t2 + t) * startSpeed +
        (-2.0f * t3 + 3.0f * t2) * length +
        (t3 - t2) * endSpeed;
}

/**
* Calculates a position on the path according to Catmull-rom curve
*
* @param points Sequence of control points on the path
* @param segment Index of the first first control point
* @param t Normalized time
* @return Position on the curve
*/
glm::vec3 CatmullRomSegment(const std::vector<glm::vec3>& points, int segment, float t) {
    t = std::clamp(t, 0.0f, 1.0f);

    const glm::vec3& p1 = points[segment + 1];
    const glm::vec3& p2 = points[segment + 2];

    const glm::vec3& p0 =
        points[segment];

    const glm::vec3& p3 =
        points[segment + 3];

    float t2 = t * t;
    float t3 = t2 * t;

    return 0.5f * (2.0f * p1 + (-p0 + p2) * t + (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t2 + (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * t3);
}

glm::vec3 LineSegment(const std::vector<glm::vec3>& points, int segment, float t) {

    t = std::clamp(t, 0.0f, 1.0f);

    const glm::vec3& p1 = points[segment + 1];
    const glm::vec3& p2 = points[segment + 2];

    return (1 - t) * p1 + t * p2;
}

/**
* Construct a lookup table for camera path
*
* @param points Control points on the path
* @param curves Switch between Catmull Rom curve and straightline path variant
* @param samplesPerSegment Number of samples per segment
* @return Lookup table for the path segment
*/
ArcLengthTable BuildArcLengthTable(const std::vector<glm::vec3>& points, bool curves, int samplesPerSegment = 100) {
    ArcLengthTable table;

    int numSegments = static_cast<int>(points.size()) - 3;

    // Sample the spline
    for (int i = 0; i < numSegments; ++i)
    {
        for (int j = 0; j < samplesPerSegment; ++j)
        {
            float t =
                static_cast<float>(j) /
                static_cast<float>(samplesPerSegment);

            glm::vec3 p = curves ? CatmullRomSegment(points, i, t) : LineSegment(points, i, t);

            table.samples.push_back(p);

        }
    }

    // Add final endpoint
    table.samples.push_back(points[points.size() - 2]);

    // First sample is at distance 0
    table.normalizedDistance.push_back(0.0f);

    float totalLength = 0.0f;

    // Calculate cumulative distances
    for (size_t i = 1; i < table.samples.size(); ++i)
    {
        float distance =
            glm::length(
                table.samples[i] -
                table.samples[i - 1]
            );

        totalLength += distance;

        table.normalizedDistance.push_back(totalLength);
    }
    table.length = totalLength;

    // Normalize to [0, 1]
    if (totalLength > 0.0f)
    {
        for (float& d : table.normalizedDistance)
        {
            d /= totalLength;
        }
    }

    return table;
}

// Locate the requested normalized distance, then interpolate between the two neighboring positions.
glm::vec3 EvaluateArcLength(const std::vector<glm::vec3>& table, float t, std::vector<float> normalizedDistance) {
    t = std::clamp(t, 0.0f, 1.0f);

    const std::vector<float>& distances = normalizedDistance;
    const auto& samples = table;

    // Find first distance >= t
    auto it = std::lower_bound(
        distances.begin(),
        distances.end(),
        t
    );

    if (it == distances.begin()) {
        return samples.front();
    }

    if (it == distances.end()) {
        return samples.back();
    }

    size_t i = std::distance(distances.begin(), it);

    float t0 = distances[i - 1];
    float t1 = distances[i];

    float alpha = (t - t0) / (t1 - t0);

    return glm::mix(
        samples[i - 1],
        samples[i],
        alpha
    );
}

glm::vec3 EvaluateHermiteArcLength(const ArcLengthTable& table, float time, float startSpeed, float endSpeed) {
    float distance = HermiteDistance(
        time,
        table.length,
        startSpeed,
        endSpeed
    );

    float normalizedDistance = table.length > 0.0f
        ? distance / table.length
        : 0.0f;

    normalizedDistance = std::clamp(
        normalizedDistance, 0.0f, 1.0f
    );

    return EvaluateArcLength(
        table.samples,
        normalizedDistance,
        table.normalizedDistance
    );
}

std::vector<ArcLengthTable> GetPath(const Camera& camera, bool curves) {
    std::vector<ArcLengthTable> ret;
    if (!camera.original[0] || !camera.original[camera.original.size() - 1]) return ret;
    int offset = 0;
    for (int i = 0; i < camera.origSize-1; i++) {
        std::vector<glm::vec3> points;
        points.push_back(i == 0 ? camera.positions[i + offset] : camera.positions[i - 1 + offset]);
        points.push_back(camera.positions[i + offset]);
        while (!camera.original[i + offset + 1]) {
            points.push_back(camera.positions[i + offset + 1]);
            offset++;
        }
        points.push_back(camera.positions[i + offset + 1]);
        points.push_back(i == camera.origSize - 2 ? camera.positions[i + offset + 1] : camera.positions[i + offset + 2]);
        ret.push_back(BuildArcLengthTable(points, curves));
    }
    return ret;
}


CameraPose EvaluateCameraPose(const std::vector<ArcLengthTable>& pathLUT, const std::vector<float>& jointSpeeds, size_t segment, float time) {
    CameraPose pose;

    pose.position = EvaluateHermiteArcLength(
        pathLUT[segment],
        time,
        jointSpeeds[segment],
        jointSpeeds[segment + 1]
    );

    float viewT = time + 0.5f;
    size_t viewSegment = segment;

    if (viewT >= 1.0f) {
        if (viewSegment + 1 < pathLUT.size()) {
            viewSegment++;
            viewT -= 1.0f;
        }
        else {
            viewT = 1.0f;
        }
    }

    pose.target = EvaluateHermiteArcLength(
        pathLUT[viewSegment],
        viewT,
        jointSpeeds[viewSegment],
        jointSpeeds[viewSegment + 1]
    );

    return pose;
}

void exportCamera(const std::string& pName, const std::vector<ArcLengthTable>& pathLUT, const std::vector<float>& jointSpeeds){
    if (pathLUT.empty())
        return;

    std::ofstream file(pName);

    if (!file)
        throw std::runtime_error("Failed to open camera export file");

    constexpr int fps = 60;
    const size_t frameCount = pathLUT.size() * fps;

    file << frameCount << "\n";
    file << fps << "\n";

    for (size_t i = 0; i < pathLUT.size(); ++i) {
        for (int t = 0; t < fps; ++t) {
            float time = static_cast<float>(t) / fps;

            CameraPose pose = EvaluateCameraPose(pathLUT, jointSpeeds, i, time);

            // Convert from Y-up to Z-up.
            glm::vec3 position(pose.position.x, -pose.position.z, pose.position.y);

            glm::vec3 target(pose.target.x, -pose.target.z, pose.target.y);

            glm::mat4 view = glm::lookAt(position, target, glm::vec3(0.0f, 0.0f, 1.0f));

            // Export matrix in column-major order.
            for (int col = 0; col < 4; ++col) {
                for (int row = 0; row < 4; ++row) {
                    file << view[col][row];
                    if (col != 3 || row != 3)
                        file << " ";
                }
            }

            file << "\n";
        }
    }

    file.close();

    if (!file)
        throw std::runtime_error("Failed to export camera");
}

std::vector<float> CalculateJointSpeeds(
    const std::vector<ArcLengthTable>& pathLUT)
{
    if (pathLUT.empty())
        return {};

    std::vector<float> speeds(pathLUT.size() + 1);

    speeds.front() = pathLUT.front().length;
    speeds.back() = pathLUT.back().length;

    for (size_t i = 1; i < pathLUT.size(); ++i) {
        speeds[i] = std::min(
            pathLUT[i - 1].length,
            pathLUT[i].length
        );
    }

    return speeds;
}
