#include "glb_loader.h"
#include "math3d.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

namespace {

uint32_t readU32(const uint8_t* p) {
    uint32_t v;
    std::memcpy(&v, p, 4);
    return v;
}

// Minimal JSON helper for extracting integer fields from flat glTF JSON arrays
struct JsonSlice {
    const char* s = nullptr;
    size_t len = 0;
};

bool findKey(const std::string& json, size_t start, size_t end, const std::string& key, size_t& valStart) {
    std::string needle = "\"" + key + "\"";
    size_t pos = json.find(needle, start);
    if (pos == std::string::npos || pos >= end) return false;
    pos = json.find(':', pos + needle.size());
    if (pos == std::string::npos || pos >= end) return false;
    ++pos;
    while (pos < end && (json[pos] == ' ' || json[pos] == '\t' || json[pos] == '\n' || json[pos] == '\r')) ++pos;
    valStart = pos;
    return pos < end;
}

size_t findMatching(const std::string& json, size_t openPos, char openCh, char closeCh) {
    int depth = 0;
    bool inStr = false;
    for (size_t i = openPos; i < json.size(); ++i) {
        char c = json[i];
        if (c == '"' && (i == 0 || json[i - 1] != '\\')) inStr = !inStr;
        if (inStr) continue;
        if (c == openCh) ++depth;
        else if (c == closeCh) {
            --depth;
            if (depth == 0) return i;
        }
    }
    return std::string::npos;
}

bool parseIntAt(const std::string& json, size_t pos, int& out) {
    if (pos >= json.size()) return false;
    char* endPtr = nullptr;
    long v = std::strtol(json.c_str() + pos, &endPtr, 10);
    if (endPtr == json.c_str() + pos) return false;
    out = static_cast<int>(v);
    return true;
}

std::vector<std::pair<size_t, size_t>> splitObjectsInArray(const std::string& json, size_t arrStart, size_t arrEnd) {
    std::vector<std::pair<size_t, size_t>> objs;
    size_t i = arrStart + 1;
    while (i < arrEnd) {
        size_t oStart = json.find('{', i);
        if (oStart == std::string::npos || oStart >= arrEnd) break;
        size_t oEnd = findMatching(json, oStart, '{', '}');
        if (oEnd == std::string::npos || oEnd > arrEnd) break;
        objs.push_back({oStart, oEnd});
        i = oEnd + 1;
    }
    return objs;
}

struct AccessorInfo {
    int bufferView = -1;
    int byteOffset = 0;
    int componentType = 0;
    int count = 0;
};

struct BufferViewInfo {
    int byteOffset = 0;
    int byteStride = 0;
};

} // namespace

bool loadGlbTriangles(const uint8_t* data, size_t size, std::vector<float>& outVerts,
                      bool rotateXNeg90) {
    if (!data || size < 20) return false;
    if (readU32(data) != 0x46546C67u) return false; // "glTF"

    size_t offset = 12;
    std::string jsonStr;
    const uint8_t* binPtr = nullptr;
    size_t binSize = 0;

    while (offset + 8 <= size) {
        uint32_t chunkLen = readU32(data + offset);
        uint32_t chunkType = readU32(data + offset + 4);
        offset += 8;
        if (offset + chunkLen > size) return false;

        if (chunkType == 0x4E4F534Au) { // JSON
            jsonStr.assign(reinterpret_cast<const char*>(data + offset), chunkLen);
        } else if (chunkType == 0x004E4942u) { // BIN
            binPtr = data + offset;
            binSize = chunkLen;
        }
        offset += chunkLen;
    }

    if (jsonStr.empty() || !binPtr) return false;

    // Parse bufferViews
    std::vector<BufferViewInfo> views;
    size_t bvStart = 0;
    if (findKey(jsonStr, 0, jsonStr.size(), "bufferViews", bvStart) && jsonStr[bvStart] == '[') {
        size_t bvEnd = findMatching(jsonStr, bvStart, '[', ']');
        for (auto [s, e] : splitObjectsInArray(jsonStr, bvStart, bvEnd)) {
            BufferViewInfo info;
            size_t vp = 0;
            if (findKey(jsonStr, s, e, "byteOffset", vp)) parseIntAt(jsonStr, vp, info.byteOffset);
            if (findKey(jsonStr, s, e, "byteStride", vp)) parseIntAt(jsonStr, vp, info.byteStride);
            views.push_back(info);
        }
    }

    // Parse accessors
    std::vector<AccessorInfo> accessors;
    size_t accStart = 0;
    if (findKey(jsonStr, 0, jsonStr.size(), "accessors", accStart) && jsonStr[accStart] == '[') {
        size_t accEnd = findMatching(jsonStr, accStart, '[', ']');
        for (auto [s, e] : splitObjectsInArray(jsonStr, accStart, accEnd)) {
            AccessorInfo info;
            size_t vp = 0;
            if (findKey(jsonStr, s, e, "bufferView", vp)) parseIntAt(jsonStr, vp, info.bufferView);
            if (findKey(jsonStr, s, e, "byteOffset", vp)) parseIntAt(jsonStr, vp, info.byteOffset);
            if (findKey(jsonStr, s, e, "componentType", vp)) parseIntAt(jsonStr, vp, info.componentType);
            if (findKey(jsonStr, s, e, "count", vp)) parseIntAt(jsonStr, vp, info.count);
            accessors.push_back(info);
        }
    }

    // Find first primitive's POSITION, NORMAL, indices
    size_t meshStart = 0;
    if (!findKey(jsonStr, 0, jsonStr.size(), "meshes", meshStart) || jsonStr[meshStart] != '[') return false;
    size_t meshEnd = findMatching(jsonStr, meshStart, '[', ']');
    size_t primStart = 0;
    if (!findKey(jsonStr, meshStart, meshEnd, "primitives", primStart) || jsonStr[primStart] != '[') return false;
    size_t primEnd = findMatching(jsonStr, primStart, '[', ']');
    auto prims = splitObjectsInArray(jsonStr, primStart, primEnd);
    if (prims.empty()) return false;

    auto [ps, pe] = prims[0];
    int posAcc = -1, normAcc = -1, idxAcc = -1;
    size_t vp = 0;
    if (findKey(jsonStr, ps, pe, "POSITION", vp)) parseIntAt(jsonStr, vp, posAcc);
    if (findKey(jsonStr, ps, pe, "NORMAL", vp)) parseIntAt(jsonStr, vp, normAcc);
    if (findKey(jsonStr, ps, pe, "indices", vp)) parseIntAt(jsonStr, vp, idxAcc);

    if (posAcc < 0 || posAcc >= static_cast<int>(accessors.size())) return false;

    auto readVec3 = [&](int accIdx, int i) -> Vec3 {
        const auto& a = accessors[accIdx];
        const auto& v = views[a.bufferView];
        int stride = v.byteStride > 0 ? v.byteStride : 12;
        size_t off = static_cast<size_t>(v.byteOffset + a.byteOffset + i * stride);
        if (off + 12 > binSize) return {0, 0, 0};
        float f[3];
        std::memcpy(f, binPtr + off, 12);
        if (rotateXNeg90) return {f[0], f[2], -f[1]};
        return {f[0], f[1], f[2]};
    };

    // Compute bounds to normalize mesh
    int vCount = accessors[posAcc].count;
    Vec3 minB = {1e9f, 1e9f, 1e9f};
    Vec3 maxB = {-1e9f, -1e9f, -1e9f};
    std::vector<Vec3> positions(vCount);
    std::vector<Vec3> normals(vCount, {0, 1, 0});

    for (int i = 0; i < vCount; ++i) {
        Vec3 p = readVec3(posAcc, i);
        positions[i] = p;
        minB.x = std::min(minB.x, p.x); maxB.x = std::max(maxB.x, p.x);
        minB.y = std::min(minB.y, p.y); maxB.y = std::max(maxB.y, p.y);
        minB.z = std::min(minB.z, p.z); maxB.z = std::max(maxB.z, p.z);
        if (normAcc >= 0 && normAcc < static_cast<int>(accessors.size())) {
            normals[i] = normalize(readVec3(normAcc, i));
        }
    }

    Vec3 center = {(minB.x + maxB.x) * 0.5f, (minB.y + maxB.y) * 0.5f, (minB.z + maxB.z) * 0.5f};
    float height = std::max(1e-4f, maxB.y - minB.y);
    float invScale = 1.0f / height;

    for (auto& p : positions) {
        p = (p - center) * invScale;
    }

    // Build triangle list
    std::vector<uint32_t> indices;
    if (idxAcc >= 0 && idxAcc < static_cast<int>(accessors.size())) {
        const auto& a = accessors[idxAcc];
        const auto& v = views[a.bufferView];
        size_t base = static_cast<size_t>(v.byteOffset + a.byteOffset);
        indices.resize(a.count);
        for (int i = 0; i < a.count; ++i) {
            if (a.componentType == 5123) { // UNSIGNED_SHORT
                uint16_t idx = 0;
                if (base + i * 2 + 2 <= binSize) std::memcpy(&idx, binPtr + base + i * 2, 2);
                indices[i] = idx;
            } else if (a.componentType == 5125) { // UNSIGNED_INT
                uint32_t idx = 0;
                if (base + i * 4 + 4 <= binSize) std::memcpy(&idx, binPtr + base + i * 4, 4);
                indices[i] = idx;
            }
        }
    } else {
        indices.resize(vCount);
        for (int i = 0; i < vCount; ++i) indices[i] = static_cast<uint32_t>(i);
    }

    outVerts.clear();
    outVerts.reserve(indices.size() * 6);
    for (uint32_t idx : indices) {
        if (idx >= positions.size()) continue;
        const Vec3& p = positions[idx];
        const Vec3& n = normals[idx];
        outVerts.push_back(p.x); outVerts.push_back(p.y); outVerts.push_back(p.z);
        outVerts.push_back(n.x); outVerts.push_back(n.y); outVerts.push_back(n.z);
    }
    return !outVerts.empty();
}
