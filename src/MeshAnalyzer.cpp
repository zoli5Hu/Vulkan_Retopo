#include "MeshAnalyzer.h"
#include "BVH.h"
#include <cmath>
#include <limits>
#include <algorithm>

float MeshAnalyzer::sigma(float avg, const std::vector<float> &numbers) {
    if (numbers.empty()) {
        return 0.0f;
    }
    float varianceSum = 0.0f;
    for (const auto &num: numbers) {
        float diff = num - avg;
        varianceSum += diff * diff;
    }
    return std::sqrt(varianceSum / numbers.size());
}

std::unordered_map<Vertex, std::unordered_map<Vertex, float> > MeshAnalyzer::simpledistance(
    const std::vector<Vertex> &highPolyVertices, std::vector<Vertex> &lowPolyVertices, float sigmaMultiplier,
    bool colorizeOn, AnalysisStats *stats, bool useBVH) {
    std::unordered_map<Vertex, std::unordered_map<Vertex, float> > result;
    float avg = 0.0f;
    if (highPolyVertices.empty() || lowPolyVertices.empty()) {
        return result;
    }

    if (useBVH) {
        BVH::BWHnode root;
        BVH::BuildBVH(lowPolyVertices, root, 8);
        for (const auto &highPolyVertex: highPolyVertices) {
            float minDistancec = 0.0f;
            uint32_t closestIdx = 0;
            if (BVH::BVHSearch(lowPolyVertices, root, highPolyVertex, minDistancec, closestIdx)) {
                result[lowPolyVertices[closestIdx]][highPolyVertex] = minDistancec;
            }
        }
    } else {
        for (auto &highPolyVertex: highPolyVertices) {
            float minDistancec = std::numeric_limits<float>::max();

            Vertex closestVertex;
            for (auto &lowPolyVertex: lowPolyVertices) {
                float distance = glm::distance(highPolyVertex.pos, lowPolyVertex.pos);
                if (minDistancec > distance) {
                    minDistancec = distance;
                    closestVertex = lowPolyVertex;
                }
            }
            result[closestVertex][highPolyVertex] = minDistancec;
        }
    }

    // 1. Minden Voronoi-régióra kiszámoljuk a régió súlypontjának (centroid) távolságát a Low Poly csúcstól
    std::unordered_map<Vertex, float> regionDistances;
    std::vector<float> allRegionDistances;
    allRegionDistances.reserve(result.size());

    for (const auto &regionPair: result) {
        const Vertex &lowVertex = regionPair.first;
        glm::vec3 sulyPont(0.0f);
        for (const auto &highPair: regionPair.second) {
            sulyPont += highPair.first.pos; // A régióba tartozó High Poly pontok pozícióinak összeadása
        }
        sulyPont /= static_cast<float>(regionPair.second.size()); // Súlypont (átlagos pozíció) a régióban

        float pukliDist = glm::distance(lowVertex.pos, sulyPont);
        regionDistances[lowVertex] = pukliDist;
        allRegionDistances.push_back(pukliDist);
        avg += pukliDist;
    }

    if (!allRegionDistances.empty()) {
        avg /= static_cast<float>(allRegionDistances.size());
    }


    // 2. A régiók súlypont-távolságaiból számoljuk a szórást (sigma) és a határt
    float stdDev = sigma(avg, allRegionDistances);
    float sigmabordertop = avg + (sigmaMultiplier * stdDev);

    // 3. Színezés
    int errorcount = 0;
    float maxerror = 0;
    for (auto &color: lowPolyVertices) {
        // 1 low alap vertex
        float maxDist = 0.0f;
        auto it = regionDistances.find(color);
        Vertex closestHigh = Vertex();
        if (it != regionDistances.end()) {
            maxDist = it->second;
        } else {
            // Ha nincs saját Voronoi-régiója (kilógó pont), megnézzük a hozzá legközelebbi High Poly pont távolságát
            maxDist = std::numeric_limits<float>::max();
            for (const auto &highPolyVertex: highPolyVertices) {
                float dist = glm::distance(color.pos, highPolyVertex.pos);
                if (dist < maxDist) {
                    maxDist = dist;
                    closestHigh = highPolyVertex;
                }
            }
        }

        if (sigmabordertop > 0.0f) {
            if (maxDist > maxerror) {
                maxerror = maxDist;
            }
            if (maxDist <= sigmabordertop) {
                // Ha a szórás tartományán belül van, 0 és sigmabordertop között normalizáljuk (0.0 = zöld, 1.0 = piros)
                float normalizedValue = glm::clamp(maxDist / sigmabordertop, 0.0f, 1.0f);
                if (colorizeOn) {
                    color.color = glm::vec3(normalizedValue, 1.0f - normalizedValue, 0.0f); // Zöld -> Piros skála
                }
            } else {
                // Ha a szigmás határon kívül van, lilára színezzük (kiugró érték / outlier)
                errorcount++;
                if (colorizeOn) {
                    color.color = glm::vec3(1.0f, 0.0f, 1.0f); // Lila szín
                }
                if (it == regionDistances.end()) {
                    result[color][closestHigh] = maxDist;
                }
            }
        } else {
            color.color = glm::vec3(0.0f, 1.0f, 0.0f);
        }
    }
    if (stats != nullptr) {
        stats->avg = avg;
        stats->szoras = stdDev;
        stats->outlierCount = errorcount;
        stats->maxError = maxerror;
    }
    return result;
}

// low vertex , high vertex , lowvertex távolság hightól
bool MeshAnalyzer::shrinkwrap(std::unordered_map<Vertex, std::unordered_map<Vertex, float> > distances,
                              std::vector<Vertex> &lowPolyVertex) {
    if (distances.empty() || lowPolyVertex.empty()) {
        return false;
    }
    for (auto &original_lowpoly: lowPolyVertex) {
        auto it = distances.find(original_lowpoly);
        if (it != distances.end()) {
            float min = std::numeric_limits<float>::max();
            glm::vec3 minVec3;
            for (auto &df: it->second) {
                if (df.second < min) {
                    min = df.second;
                    minVec3 = df.first.pos;
                }
            }
            original_lowpoly.pos = minVec3;
        }
    }
    return true;
};

bool MeshAnalyzer::relax(std::vector<Vertex> &lowPolyVertices, const std::vector<uint32_t> &lowPolyIndices,
                         const std::vector<int> &polygonIndices, float factor, bool usePolygonTopology) {
    if (lowPolyVertices.empty() || lowPolyIndices.empty()) {
        return false;
    }
    //egy idiateshez több indicates
    std::unordered_map<uint32_t, std::vector<uint32_t> > neighbors;

    if (usePolygonTopology && !polygonIndices.empty()) {
        std::vector<uint32_t> idxs;
        for (auto pi: polygonIndices) {
            if (pi != -1) {
                idxs.push_back(pi);
            } else {
                for (int i = 0; i < idxs.size(); i++) {
                    if (i + 1 == idxs.size()) {
                        neighbors[idxs[i]].push_back(idxs[0]);
                        neighbors[idxs[i]].push_back(idxs[i - 1]);
                        continue;
                    }
                    if (i - 1 < 0) {
                        neighbors[idxs[i]].push_back(idxs[i + 1]);
                        neighbors[idxs[i]].push_back(idxs[idxs.size() - 1]);
                        continue;
                    }
                    neighbors[idxs[i]].push_back(idxs[i + 1]);
                    neighbors[idxs[i]].push_back(idxs[i - 1]);
                }
                idxs.clear();
            }
        }
    } else {
        for (size_t i = 0; i + 2 < lowPolyIndices.size(); i += 3) {
            uint32_t idx0 = lowPolyIndices[i];
            uint32_t idx1 = lowPolyIndices[i + 1];
            uint32_t idx2 = lowPolyIndices[i + 2];

            neighbors[idx0].push_back(idx1);
            neighbors[idx0].push_back(idx2);
            neighbors[idx1].push_back(idx0);
            neighbors[idx1].push_back(idx2);
            neighbors[idx2].push_back(idx0);
            neighbors[idx2].push_back(idx1);
        }
    }

    std::vector<Vertex> originalVertices = lowPolyVertices;
    for (auto &s: neighbors) {
        glm::vec3 avg = glm::vec3(0.0f);
        for (auto n: s.second) {
            avg += originalVertices[n].pos;
        }
        avg /= static_cast<float>(s.second.size());
        lowPolyVertices[s.first].pos = glm::mix(originalVertices[s.first].pos, avg, factor);
    }
    return true;
}

MeshAnalyzer::TopologyStats MeshAnalyzer::analyzeTopology(const std::vector<int> &polygonIndices) {
    TopologyStats stats{};
    int currentFaceVertices = 0;

    for (int idx : polygonIndices) {
        if (idx == -1) {
            if (currentFaceVertices >= 3) {
                stats.polygonCounts[currentFaceVertices]++;
                stats.totalFaces++;
            }
            currentFaceVertices = 0;
        } else {
            currentFaceVertices++;
        }
    }

    // Ha az utolsó lap mögött nem volt lezáró -1
    if (currentFaceVertices >= 3) {
        stats.polygonCounts[currentFaceVertices]++;
        stats.totalFaces++;
    }

    if (stats.totalFaces > 0) {
        auto quadIt = stats.polygonCounts.find(4);
        int quadCount = (quadIt != stats.polygonCounts.end()) ? quadIt->second : 0;
        stats.quadRatio = (static_cast<float>(quadCount) / static_cast<float>(stats.totalFaces)) * 100.0f;
    }

    return stats;
}
