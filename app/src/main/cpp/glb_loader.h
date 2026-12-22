#pragma once

#include <cstdint>
#include <vector>

// Extracts interleaved (px, py, pz, nx, ny, nz) triangles from a glTF 2.0 .glb binary buffer,
// normalized so the mesh fits within height = 1.0, centered in X/Z, with bottom at Y = -0.5.
bool loadGlbTriangles(const uint8_t* data, size_t size, std::vector<float>& outVerts,
                      bool rotateXNeg90 = false);
