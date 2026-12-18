#ifndef GRAPH_RECOGNITION_H
#define GRAPH_RECOGNITION_H

#include "raylib.h"

#include <opencv2/core.hpp>

#include <string>
#include <vector>

// Coordinates and radius are measured in the original image's pixel space.
struct VertexCandidate {
  Vector2 center{};
  float radius = 0.0f;
};

struct VertexDetectionSettings {
  int blurKernel = 5;
  int minimumCenterDistance = 36;
  int minimumRadius = 10;
  int maximumRadius = 60;
  double houghHighThreshold = 120.0;
  double houghAccumulatorThreshold = 32.0;
};

// Loads an image, converts it to grayscale, reduces noise, and improves
// local contrast. The result is suitable for the first recognition steps.
bool preprocessGraphImage(const std::string &imagePath, cv::Mat &grayscale,
                          std::string &error);

// A proposed connection between two entries in the vertex-candidate array.
// Curved and straight connections share this topology-only result type.
struct EdgeCandidate {
  int u = -1;
  int v = -1;
  float confidence = 0.0f;
  // Arrowhead metadata. reversed means the arrow points from v to u.
  bool directed = false;
  bool reversed = false;
  bool bidirectional = false;
  float directionConfidence = 0.0f;
  // Weight OCR metadata. Unreadable labels retain the safe default of 1.
  int weight = 1;
  float weightConfidence = 0.0f;
};

// Finds circular vertex candidates in a preprocessed grayscale image.
// This function only returns suggestions; it never modifies the graph.
std::vector<VertexCandidate>
detectVertexCandidates(const cv::Mat &grayscale,
                       const VertexDetectionSettings &settings = {});

// Sorts detections in stable reading order: top-to-bottom rows,
// then left-to-right within each row. Safe to call after manual additions.
void sortVertexCandidatesReadingOrder(std::vector<VertexCandidate> &vertices);

// Detects straight and broad curved connections between pairs
// of known vertices. u/v are indices into the supplied vertex list.
// Results are suggestions only; the graph is never modified.
std::vector<EdgeCandidate>
detectEdgeCandidates(const cv::Mat &grayscale,
                     const std::vector<VertexCandidate> &vertices);

// Arrowhead interpretation is a separate pass over existing edge candidates.
void detectEdgeDirections(const cv::Mat &grayscale,
                          const std::vector<VertexCandidate> &vertices,
                          std::vector<EdgeCandidate> &edges);

// Optional numeric OCR assigns weights to existing edges; it cannot create edges.
void detectEdgeWeights(const cv::Mat &grayscale,
                       const std::vector<VertexCandidate> &vertices,
                       std::vector<EdgeCandidate> &edges);

#endif
