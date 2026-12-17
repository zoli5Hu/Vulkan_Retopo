#pragma once

#include <map>
#include <unordered_map>
#include <vector>
#include <glm/glm.hpp>
#include "ResourceManager.h"

/**
 * @class MeshAnalyzer
 * @brief A High Poly és Low Poly modellek közötti felületi eltérések (puklik),
 * Voronoi-régiók és hőtérképes (heatmap) színezés számításáért felelős modul.
 */
class MeshAnalyzer {
public:
    MeshAnalyzer() = default;
    ~MeshAnalyzer() = default;

    struct AnalysisStats{
        float avg;
        float szoras;
        float maxError;
        int outlierCount;
    };

    struct TopologyStats {
        std::map<int, int> polygonCounts; ///< Oldalszám -> darabszám (pl. 3: háromszögek, 4: quadok, 5+: n-gonok)
        int totalFaces = 0;               ///< Érvényes (legalább 3 csúcsú) lapok száma
        float quadRatio = 0.0f;           ///< Négyszögek (quadok) aránya százalékban (0..100%)
    };

    //egyszerű összehasonlítás távolságra
    static std::unordered_map<Vertex, std::unordered_map<Vertex, float>> simpledistance(const std::vector<Vertex> &highPolyVertices, std::vector<Vertex> &lowPolyVertices, float sigmaMultiplier = 3.0f, bool colorizeOn = true, AnalysisStats* stats = nullptr, bool useBVH = true);
    static float sigma(float avg, const std::vector<float> &numbers);
    static bool shrinkwrap(std::unordered_map<Vertex, std::unordered_map<Vertex, float>> distances, std::vector<Vertex> &lowPolyVertex);

    static bool relax(std::vector<Vertex> &lowPolyVertices,const std::vector<uint32_t> &lowPolyIndices,const std::vector<int> &polygonIndices,float factor = 0.5f,bool usePolygonTopology = true);
    static TopologyStats analyzeTopology(const std::vector<int> &polygonIndices);
};
