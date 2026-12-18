#include "graph_recognition.h"

#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <string>

namespace {
int failures = 0;

void expect(bool condition, const std::string &message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << '\n';
    ++failures;
  }
}

std::vector<VertexCandidate> horizontalVertices() {
  return {{{55.0f, 120.0f}, 22.0f}, {{305.0f, 120.0f}, 22.0f}};
}

void drawNodes(cv::Mat &image) {
  cv::circle(image, {55, 120}, 22, cv::Scalar(0), 3, cv::LINE_AA);
  cv::circle(image, {305, 120}, 22, cv::Scalar(0), 3, cv::LINE_AA);
}

void testDetectsCircularVertices() {
  cv::Mat image(320, 420, CV_8UC1, cv::Scalar(255));
  cv::circle(image, {100, 110}, 22, cv::Scalar(0), 3, cv::LINE_AA);
  cv::circle(image, {300, 220}, 22, cv::Scalar(0), 3, cv::LINE_AA);

  VertexDetectionSettings settings;
  settings.minimumCenterDistance = 50;
  settings.minimumRadius = 15;
  settings.maximumRadius = 30;
  settings.houghAccumulatorThreshold = 24.0;

  const auto candidates = detectVertexCandidates(image, settings);
  expect(!candidates.empty(), "at least one drawn circle should be detected");

  bool foundFirst = false;
  bool foundSecond = false;
  for (const auto &candidate : candidates) {
    foundFirst = foundFirst || (std::hypot(candidate.center.x - 100.0f,
                                           candidate.center.y - 110.0f) < 8.0f);
    foundSecond =
        foundSecond || (std::hypot(candidate.center.x - 300.0f,
                                   candidate.center.y - 220.0f) < 8.0f);
  }
  expect(foundFirst, "the first circle center should be close to its source");
  expect(foundSecond, "the second circle center should be close to its source");
}


void testDetectsHollowVertexWithLetterAndConnectedEdge() {
  cv::Mat image(220, 360, CV_8UC1, cv::Scalar(245));
  cv::circle(image, {90, 110}, 20, cv::Scalar(0), 3, cv::LINE_AA);
  cv::putText(image, "A", {83, 117}, cv::FONT_HERSHEY_SIMPLEX, 0.65,
              cv::Scalar(0), 2, cv::LINE_AA);
  cv::line(image, {110, 110}, {330, 110}, cv::Scalar(0), 3, cv::LINE_AA);

  VertexDetectionSettings settings;
  settings.minimumCenterDistance = 30;
  settings.minimumRadius = 12;
  settings.maximumRadius = 28;
  settings.houghAccumulatorThreshold = 18.0;

  const auto candidates = detectVertexCandidates(image, settings);
  int nearNodeCount = 0;
  for (const VertexCandidate &candidate : candidates) {
    if (std::hypot(candidate.center.x - 90.0f,
                   candidate.center.y - 110.0f) < 12.0f)
      ++nearNodeCount;
  }
  expect(nearNodeCount == 1,
         "a hollow vertex with a letter and connected edge should be detected exactly once");
}

void testDetectsFilledVerticesConnectedToEdges() {
  cv::Mat image(260, 420, CV_8UC1, cv::Scalar(245));
  // Solid nodes with edge shafts touching their boundaries.
  cv::circle(image, {65, 130}, 13, cv::Scalar(0), cv::FILLED, cv::LINE_AA);
  cv::circle(image, {355, 130}, 13, cv::Scalar(0), cv::FILLED, cv::LINE_AA);
  cv::line(image, {78, 130}, {342, 130}, cv::Scalar(0), 3, cv::LINE_AA);

  VertexDetectionSettings settings;
  settings.minimumCenterDistance = 45;
  settings.minimumRadius = 8;
  settings.maximumRadius = 28;
  settings.houghAccumulatorThreshold = 24.0;

  const auto candidates = detectVertexCandidates(image, settings);
  const auto near = [&candidates](float x) {
    return std::any_of(candidates.begin(), candidates.end(),
                       [x](const VertexCandidate &candidate) {
                         return std::hypot(candidate.center.x - x,
                                           candidate.center.y - 130.0f) < 7.0f;
                       });
  };
  expect(near(65.0f), "a filled left vertex should be detected");
  expect(near(355.0f), "a filled right vertex should be detected");
  expect(candidates.size() == 2,
         "each filled physical vertex should produce only one candidate");
}

void testRejectsStandaloneRoundDigitsAsVertices() {
  cv::Mat image(220, 420, CV_8UC1, cv::Scalar(245));
  cv::putText(image, "6", {95, 120}, cv::FONT_HERSHEY_SIMPLEX, 2.2,
              cv::Scalar(0), 4, cv::LINE_AA);
  cv::putText(image, "9", {285, 120}, cv::FONT_HERSHEY_SIMPLEX, 2.2,
              cv::Scalar(0), 4, cv::LINE_AA);

  VertexDetectionSettings settings;
  settings.minimumCenterDistance = 25;
  settings.minimumRadius = 8;
  settings.maximumRadius = 35;
  settings.houghAccumulatorThreshold = 18.0;

  const auto candidates = detectVertexCandidates(image, settings);
  for (const auto &candidate : candidates) {
    expect(std::hypot(candidate.center.x - 105.0f,
                      candidate.center.y - 95.0f) > 25.0f,
           "a standalone 6, including an off-center loop fit, must not be a vertex");
    expect(std::hypot(candidate.center.x - 295.0f,
                      candidate.center.y - 95.0f) > 25.0f,
           "a standalone 9, including an off-center loop fit, must not be a vertex");
  }
}

void testIgnoresWeightDigitsAndArrowheadsDuringVertexDetection() {
  cv::Mat image(260, 500, CV_8UC1, cv::Scalar(245));
  cv::circle(image, {60, 130}, 20, cv::Scalar(0), 3, cv::LINE_AA);
  cv::circle(image, {440, 130}, 20, cv::Scalar(0), 3, cv::LINE_AA);
  cv::line(image, {80, 130}, {420, 130}, cv::Scalar(0), 3, cv::LINE_AA);

  // Make the weight digit large enough to generate a Hough-circle candidate
  // before geometric validation. It must still not become a graph vertex.
  cv::putText(image, "6", {245, 120}, cv::FONT_HERSHEY_SIMPLEX, 1.4,
              cv::Scalar(0), 2, cv::LINE_AA);
  const std::vector<cv::Point> arrow = {
      {420, 130}, {390, 112}, {390, 148}};
  cv::fillConvexPoly(image, arrow, cv::Scalar(0), cv::LINE_AA);

  VertexDetectionSettings settings;
  settings.minimumCenterDistance = 60;
  settings.minimumRadius = 10;
  settings.maximumRadius = 60;
  settings.houghAccumulatorThreshold = 32.0;

  const auto candidates = detectVertexCandidates(image, settings);
  const auto near = [&candidates](float x, float y) {
    return std::any_of(candidates.begin(), candidates.end(),
                       [x, y](const VertexCandidate &candidate) {
                         return std::hypot(candidate.center.x - x,
                                           candidate.center.y - y) < 9.0f;
                       });
  };
  expect(near(60.0f, 130.0f),
         "the left hollow vertex must survive a connected edge");
  expect(near(440.0f, 130.0f),
         "the right hollow vertex must survive an arrowhead at its edge");
  if (candidates.size() != 2) {
    std::cerr << "DEBUG: expected exactly 2 vertices, got "
              << candidates.size() << '\\n';
    for (std::size_t i = 0; i < candidates.size(); ++i) {
      const VertexCandidate &candidate = candidates[i];
      const float digitDistance =
          std::hypot(candidate.center.x - 245.0f,
                     candidate.center.y - 105.0f);
      const float arrowDistance =
          std::hypot(candidate.center.x - 400.0f,
                     candidate.center.y - 130.0f);
      std::cerr << "  candidate[" << i << "]: center=("
                << candidate.center.x << ", " << candidate.center.y
                << "), radius=" << candidate.radius
                << ", distance-to-weight-digit=" << digitDistance
                << ", distance-to-arrowhead=" << arrowDistance << '\\n';
    }
  }
  expect(candidates.size() == 2,
         "an edge-weight digit and arrowhead must not become extra vertices");
}

void testRejectsTriangularArrowheadsAsVertices() {
  cv::Mat image(300, 520, CV_8UC1, cv::Scalar(245));

  // Three arrowheads with different orientations. Their filled interiors
  // create distance-transform peaks, but none has a circular radial profile.
  const std::vector<cv::Point> right = {
      {110, 80}, {72, 56}, {72, 104}};
  const std::vector<cv::Point> down = {
      {260, 150}, {236, 112}, {284, 112}};
  const std::vector<cv::Point> left = {
      {410, 230}, {448, 206}, {448, 254}};
  cv::fillConvexPoly(image, right, cv::Scalar(0), cv::LINE_AA);
  cv::fillConvexPoly(image, down, cv::Scalar(0), cv::LINE_AA);
  cv::fillConvexPoly(image, left, cv::Scalar(0), cv::LINE_AA);

  VertexDetectionSettings settings;
  settings.minimumCenterDistance = 24;
  settings.minimumRadius = 6;
  settings.maximumRadius = 40;
  settings.houghAccumulatorThreshold = 18.0;

  const auto candidates = detectVertexCandidates(image, settings);
  if (!candidates.empty()) {
    std::cerr << "DEBUG: triangular-arrowhead candidates: "
              << candidates.size() << '\\n';
    for (std::size_t i = 0; i < candidates.size(); ++i) {
      const VertexCandidate &candidate = candidates[i];
      std::cerr << "  candidate[" << i << "]: center=("
                << candidate.center.x << ", " << candidate.center.y
                << "), radius=" << candidate.radius << '\\n';
    }
  }
  expect(candidates.empty(),
         "filled triangular arrowheads in different orientations must not become vertices");
}

void testSortsVerticesInReadingOrder() {
  std::vector<VertexCandidate> vertices = {{{300.0f, 205.0f}, 20.0f},
                                           {{80.0f, 102.0f}, 20.0f},
                                           {{210.0f, 100.0f}, 20.0f},
                                           {{80.0f, 205.0f}, 20.0f},
                                           {{300.0f, 100.0f}, 20.0f}};

  sortVertexCandidatesReadingOrder(vertices);
  const std::vector<cv::Point2f> expected = {{80.0f, 102.0f},
                                             {210.0f, 100.0f},
                                             {300.0f, 100.0f},
                                             {80.0f, 205.0f},
                                             {300.0f, 205.0f}};
  expect(vertices.size() == expected.size(),
         "reading-order sort should preserve every vertex");
  for (std::size_t i = 0; i < std::min(vertices.size(), expected.size()); ++i) {
    expect(std::abs(vertices[i].center.x - expected[i].x) < 0.01f &&
               std::abs(vertices[i].center.y - expected[i].y) < 0.01f,
           "vertices should be ordered top-to-bottom, then left-to-right");
  }
}

void testDetectsStraightEdge() {
  cv::Mat image(240, 360, CV_8UC1, cv::Scalar(255));
  drawNodes(image);
  cv::line(image, {78, 120}, {282, 120}, cv::Scalar(0), 3, cv::LINE_AA);

  const auto edges = detectEdgeCandidates(image, horizontalVertices());
  expect(edges.size() == 1,
         "one straight line should produce exactly one edge candidate");
  if (!edges.empty()) {
    expect(edges[0].u == 0 && edges[0].v == 1,
           "the straight edge should connect the expected vertex indices");
    expect(edges[0].confidence >= 0.35f,
           "the straight edge should have a valid confidence score");
  }
}

void testRejectsPartialStraightLine() {
  cv::Mat image(240, 360, CV_8UC1, cv::Scalar(255));
  drawNodes(image);
  // This segment crosses the middle of the candidate corridor but does
  // not reach either vertex. It must not be promoted to a graph edge.
  cv::line(image, {125, 120}, {235, 120}, cv::Scalar(0), 3, cv::LINE_AA);

  const auto edges = detectEdgeCandidates(image, horizontalVertices());
  expect(edges.empty(),
         "a partial line that does not reach both vertices must be rejected");
}

void testDetectsCurvedEdgeAboveAxis() {
  cv::Mat image(260, 360, CV_8UC1, cv::Scalar(255));
  drawNodes(image);
  const std::vector<cv::Point> curve = {
      {78, 120}, {105, 90}, {180, 80}, {255, 90}, {282, 120}};
  cv::polylines(image, curve, false, cv::Scalar(0), 3, cv::LINE_AA);

  const auto edges = detectEdgeCandidates(image, horizontalVertices());
  expect(edges.size() == 1,
         "a single upward-bowed curve should produce one edge candidate");
  if (!edges.empty())
    expect(edges[0].u == 0 && edges[0].v == 1,
           "the upward curve should connect the expected vertices");
}

void testDetectsCurvedEdgeBelowAxis() {
  cv::Mat image(280, 360, CV_8UC1, cv::Scalar(255));
  drawNodes(image);
  const std::vector<cv::Point> curve = {
      {78, 120}, {105, 150}, {180, 160}, {255, 150}, {282, 120}};
  cv::polylines(image, curve, false, cv::Scalar(0), 3, cv::LINE_AA);

  const auto edges = detectEdgeCandidates(image, horizontalVertices());
  expect(edges.size() == 1,
         "a single downward-bowed curve should produce one edge candidate");
}

void testDetectsBroadCurvedEdge() {
  cv::Mat image(320, 420, CV_8UC1, cv::Scalar(255));
  const std::vector<VertexCandidate> vertices = {{{55.0f, 150.0f}, 22.0f},
                                                 {{365.0f, 150.0f}, 22.0f}};
  cv::circle(image, {55, 150}, 22, cv::Scalar(0), 3, cv::LINE_AA);
  cv::circle(image, {365, 150}, 22, cv::Scalar(0), 3, cv::LINE_AA);
  // The curve bows 105 pixels away from the chord. This exceeds the
  // previous detector's effective 45-pixel sagitta limit.
  const std::vector<cv::Point> curve = {
      {67, 133}, {132, 71}, {210, 45}, {288, 71}, {353, 133}};
  cv::polylines(image, curve, false, cv::Scalar(0), 3, cv::LINE_AA);

  const auto edges = detectEdgeCandidates(image, vertices);
  expect(edges.size() == 1,
         "a broad arc should be detected as one edge candidate");
}

void testDetectsArrowheadDirection() {
  cv::Mat image(240, 360, CV_8UC1, cv::Scalar(255));
  drawNodes(image);
  cv::line(image, {78, 120}, {282, 120}, cv::Scalar(0), 3, cv::LINE_AA);
  // Filled triangular arrowhead whose tip is at the right-hand vertex.
  // Place the triangle noticeably before the target vertex, as in many
  // digital graph diagrams rather than directly against the node circle.
  const std::vector<cv::Point> arrow = {{255, 120}, {225, 102}, {225, 138}};
  cv::fillConvexPoly(image, arrow, cv::Scalar(0), cv::LINE_AA);

  auto edges = detectEdgeCandidates(image, horizontalVertices());
  expect(edges.size() == 1, "arrowed connection should remain one edge");
  if (!edges.empty()) {
    expect(!edges[0].directed,
           "topology detection alone must not interpret arrowheads");
    expect(edges[0].weight == 1 && edges[0].weightConfidence == 0.0f,
           "topology detection alone must not interpret edge-weight text");
  }
  detectEdgeDirections(image, horizontalVertices(), edges);
  if (!edges.empty()) {
    expect(edges[0].directed, "the direction stage should detect the arrowhead");
    expect(!edges[0].reversed, "right-pointing arrow should point from u to v");
  }
}

void testIgnoresArrowheadNearEndpointRing() {
  cv::Mat image(240, 360, CV_8UC1, cv::Scalar(255));
  drawNodes(image);
  cv::line(image, {78, 120}, {282, 120}, cv::Scalar(0), 3, cv::LINE_AA);
  const std::vector<cv::Point> realArrow = {{255, 120}, {225, 102}, {225, 138}};
  cv::fillConvexPoly(image, realArrow, cv::Scalar(0), cv::LINE_AA);
  // A second, unrelated triangular mark close to the left vertex must not
  // make this connection appear bidirectional.
  const std::vector<cv::Point> nearbyMark = {{86, 120}, {105, 105}, {105, 135}};
  cv::fillConvexPoly(image, nearbyMark, cv::Scalar(0), cv::LINE_AA);

  auto edges = detectEdgeCandidates(image, horizontalVertices());
  detectEdgeDirections(image, horizontalVertices(), edges);
  expect(edges.size() == 1, "endpoint-noise test should keep one edge");
  if (!edges.empty()) {
    expect(edges[0].directed, "the real arrowhead should remain detected");
    expect(!edges[0].reversed && !edges[0].bidirectional,
           "an arrow-like mark beside a node must not reverse direction");
  }
}

void testDoesNotInventEdgeWithoutConnection() {
  cv::Mat image(240, 360, CV_8UC1, cv::Scalar(255));
  drawNodes(image);
  expect(
      detectEdgeCandidates(image, horizontalVertices()).empty(),
      "separate vertices without a connecting mark should not create an edge");
}

void testRejectsUnrelatedCurve() {
  cv::Mat image(260, 360, CV_8UC1, cv::Scalar(255));
  drawNodes(image);
  cv::ellipse(image, {180, 35}, {45, 18}, 0.0, 0.0, 360.0, cv::Scalar(0), 3,
              cv::LINE_AA);

  expect(detectEdgeCandidates(image, horizontalVertices()).empty(),
         "a curve away from both vertices should not create an edge");
}

void testRejectsInvalidInput() {
  expect(detectVertexCandidates(cv::Mat{}).empty(),
         "an empty image should produce no vertex candidates");

  cv::Mat image(80, 80, CV_8UC1, cv::Scalar(255));
  VertexDetectionSettings invalid;
  invalid.minimumRadius = 40;
  invalid.maximumRadius = 10;
  expect(detectVertexCandidates(image, invalid).empty(),
         "invalid radius settings should produce no candidates");
  expect(detectEdgeCandidates(cv::Mat{}, horizontalVertices()).empty(),
         "an empty image should produce no edge candidates");
}
} // namespace

int main() {
  testDetectsCircularVertices();
  testDetectsHollowVertexWithLetterAndConnectedEdge();
  testDetectsFilledVerticesConnectedToEdges();
  testRejectsStandaloneRoundDigitsAsVertices();
  testIgnoresWeightDigitsAndArrowheadsDuringVertexDetection();
  testRejectsTriangularArrowheadsAsVertices();
  testSortsVerticesInReadingOrder();
  testDetectsStraightEdge();
  testRejectsPartialStraightLine();
  testDetectsCurvedEdgeAboveAxis();
  testDetectsCurvedEdgeBelowAxis();
  testDetectsBroadCurvedEdge();
  testDetectsArrowheadDirection();
  testIgnoresArrowheadNearEndpointRing();
  testDoesNotInventEdgeWithoutConnection();
  testRejectsUnrelatedCurve();
  testRejectsInvalidInput();

  if (failures != 0) {
    std::cerr << failures << " graph-recognition test(s) failed.\n";
    return 1;
  }
  std::cout << "All graph-recognition tests passed.\n";
  return 0;
}
