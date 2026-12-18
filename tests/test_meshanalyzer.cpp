/**
 * @file test_meshanalyzer.cpp
 * @brief A MeshAnalyzer és ResourceManager modulok (statisztika, BVH ekvivalencia, outlier-szűrés,
 * Shrinkwrap, Laplacian Relaxáció, topológia-elemzés és quad-megőrző OBJ export) egységtesztjei.
 */

#include <gtest/gtest.h>
#include <cstdio>
#include <fstream>
#include <random>
#include <string>
#include <vector>

#include "MeshAnalyzer.h"
#include "ResourceManager.h"

/**
 * @brief Ellenőrzi a MeshAnalyzer::sigma populációs szórás képletének matematikai pontosságát.
 */
TEST(MeshAnalyzerTest, SigmaCalculationMatchesMath) {
    // Üres tömb -> 0
    EXPECT_FLOAT_EQ(MeshAnalyzer::sigma(0.0f, {}), 0.0f);

    // Azonos elemek -> szórás = 0
    EXPECT_FLOAT_EQ(MeshAnalyzer::sigma(5.0f, {5.0f, 5.0f, 5.0f}), 0.0f);

    // Klasszikus tankönyvi példa: [2, 4, 4, 4, 5, 5, 7, 9], átlag = 5.0, populációs szórás = 2.0
    std::vector<float> values = {2.0f, 4.0f, 4.0f, 4.0f, 5.0f, 5.0f, 7.0f, 9.0f};
    EXPECT_NEAR(MeshAnalyzer::sigma(5.0f, values), 2.0f, 1e-5f);
}

/**
 * @brief Igazolja, hogy a simpledistance teljes futása BVH-val és Brute-Force-szal azonos statisztikát és hőtérképet ad.
 */
TEST(MeshAnalyzerTest, SimpleDistanceBVHMatchesBruteForceExactly) {
    std::mt19937 rng(123);
    std::uniform_real_distribution<float> coordDist(-5.0f, 5.0f);

    std::vector<Vertex> lowPolyBase;
    for (int i = 0; i < 80; ++i) {
        lowPolyBase.push_back({glm::vec3(coordDist(rng), coordDist(rng), coordDist(rng)), glm::vec3(0.5f)});
    }

    std::vector<Vertex> highPoly;
    for (int i = 0; i < 300; ++i) {
        highPoly.push_back({glm::vec3(coordDist(rng), coordDist(rng), coordDist(rng)), glm::vec3(0.5f)});
    }

    std::vector<Vertex> lowPolySimple = lowPolyBase;
    std::vector<Vertex> lowPolyBVH = lowPolyBase;

    MeshAnalyzer::AnalysisStats statsSimple{};
    MeshAnalyzer::AnalysisStats statsBVH{};

    MeshAnalyzer::simpledistance(highPoly, lowPolySimple, 3.0f, true, &statsSimple, false);
    MeshAnalyzer::simpledistance(highPoly, lowPolyBVH,    3.0f, true, &statsBVH,    true);

    // A 4 fő metrikának pontosan egyeznie kell!
    EXPECT_NEAR(statsBVH.avg,      statsSimple.avg,      1e-4f);
    EXPECT_NEAR(statsBVH.szoras,   statsSimple.szoras,   1e-4f);
    EXPECT_NEAR(statsBVH.maxError, statsSimple.maxError, 1e-4f);
    EXPECT_EQ(statsBVH.outlierCount, statsSimple.outlierCount);

    // Minden egyes Low Poly pont hőtérkép-színe is egyezzen!
    ASSERT_EQ(lowPolyBVH.size(), lowPolySimple.size());
    for (size_t i = 0; i < lowPolyBVH.size(); ++i) {
        EXPECT_NEAR(lowPolyBVH[i].color.r, lowPolySimple[i].color.r, 1e-4f);
        EXPECT_NEAR(lowPolyBVH[i].color.g, lowPolySimple[i].color.g, 1e-4f);
        EXPECT_NEAR(lowPolyBVH[i].color.b, lowPolySimple[i].color.b, 1e-4f);
    }
}

/**
 * @brief Ellenőrzi, hogy a kiugró pont (outlier) felismerésre kerül és lila (1, 0, 1) színt kap a hőtérképen.
 */
TEST(MeshAnalyzerTest, OutlierDetectionColorsSpikePurple) {
    std::vector<Vertex> highPoly;
    std::vector<Vertex> lowPoly;

    // 10 db normál, szorosan illeszkedő pontpár (eltérés ~0.1)
    for (int i = 0; i < 10; ++i) {
        float x = static_cast<float>(i) * 2.0f;
        highPoly.push_back({glm::vec3(x, 0.0f, 0.0f), glm::vec3(0.5f)});
        lowPoly.push_back({glm::vec3(x, 0.1f, 0.0f), glm::vec3(0.5f)});
    }
    // 1 db extrém kiugró tüske (10.0 távolságra!)
    lowPoly.push_back({glm::vec3(0.0f, 10.0f, 0.0f), glm::vec3(0.5f)});

    MeshAnalyzer::AnalysisStats stats{};
    MeshAnalyzer::simpledistance(highPoly, lowPoly, 3.0f, true, &stats, true);

    EXPECT_EQ(stats.outlierCount, 1);
    EXPECT_NEAR(stats.maxError, 10.0f, 1e-4f);

    // Az utolsó (kiugró) pontnak lilának (1, 0, 1) kell lennie!
    const glm::vec3& spikeColor = lowPoly.back().color;
    EXPECT_FLOAT_EQ(spikeColor.r, 1.0f);
    EXPECT_FLOAT_EQ(spikeColor.g, 0.0f);
    EXPECT_FLOAT_EQ(spikeColor.b, 1.0f);
}

/**
 * @brief Validálja, hogy a Shrinkwrap a kiugró tüskét visszahúzza a High Poly felületre és megszünteti az outliert.
 */
TEST(MeshAnalyzerTest, ShrinkwrapPullsOutlierOntoHighPoly) {
    std::vector<Vertex> highPoly;
    std::vector<Vertex> lowPoly;

    for (int i = 0; i < 10; ++i) {
        float x = static_cast<float>(i) * 2.0f;
        highPoly.push_back({glm::vec3(x, 0.0f, 0.0f), glm::vec3(0.5f)});
        lowPoly.push_back({glm::vec3(x, 0.1f, 0.0f), glm::vec3(0.5f)});
    }
    lowPoly.push_back({glm::vec3(0.0f, 10.0f, 0.0f), glm::vec3(0.5f)});

    MeshAnalyzer::AnalysisStats beforeStats{};
    auto voronoi = MeshAnalyzer::simpledistance(highPoly, lowPoly, 3.0f, false, &beforeStats, true);
    ASSERT_TRUE(MeshAnalyzer::shrinkwrap(voronoi, lowPoly));

    MeshAnalyzer::AnalysisStats afterStats{};
    MeshAnalyzer::simpledistance(highPoly, lowPoly, 3.0f, false, &afterStats, true);

    // A maximális hibának drasztikusan le kell csökkennie (10.0 -> ~0.0)
    EXPECT_GT(beforeStats.maxError, 9.0f);
    EXPECT_NEAR(afterStats.maxError, 0.0f, 1e-4f);
    EXPECT_EQ(afterStats.outlierCount, 0);
}

/**
 * @brief Igazolja, hogy az eredeti poligon-topológia alapú Relax elkerüli a háromszögelés fantom-átlójának torzítását.
 */
TEST(MeshAnalyzerTest, RelaxPolygonTopologyAvoidsDiagonalBias) {
    // Egy 2x2-es négyzet (quad) 4 sarka:
    //  3(0,2) ---- 2(2,2)
    //    |      /    |
    //    |    /      |
    //  0(0,0) ---- 1(2,0)
    std::vector<Vertex> quadBase = {
        {glm::vec3(0.0f, 0.0f, 0.0f), {}}, // 0
        {glm::vec3(2.0f, 0.0f, 0.0f), {}}, // 1
        {glm::vec3(2.0f, 2.0f, 0.0f), {}}, // 2
        {glm::vec3(0.0f, 2.0f, 0.0f), {}}  // 3
    };
    std::vector<uint32_t> triIndices = {0, 1, 2, 0, 2, 3};
    std::vector<int> polyIndices = {0, 1, 2, 3, -1};

    // A) Poligon-topológia Relax: a 0-ás sarok csak az 1-es és 3-as szomszédot látja -> átlag = (1, 1, 0)
    std::vector<Vertex> quadPoly = quadBase;
    ASSERT_TRUE(MeshAnalyzer::relax(quadPoly, triIndices, polyIndices, 1.0f, true));
    EXPECT_NEAR(quadPoly[0].pos.x, 1.0f, 1e-5f);
    EXPECT_NEAR(quadPoly[0].pos.y, 1.0f, 1e-5f);

    // B) Háromszögelt Relax: a 0-2 fantom átló miatt (2-es pont duplán) elhúzódik (1.5, 1.5, 0) felé!
    std::vector<Vertex> quadTri = quadBase;
    ASSERT_TRUE(MeshAnalyzer::relax(quadTri, triIndices, polyIndices, 1.0f, false));
    EXPECT_NEAR(quadTri[0].pos.x, 1.5f, 1e-5f);
    EXPECT_NEAR(quadTri[0].pos.y, 1.5f, 1e-5f);
}

/**
 * @brief Ellenőrzi, hogy a ResourceManager::exportModell megőrzi a vegyes quad és háromszög lapokat az OBJ kimenetben.
 */
TEST(ResourceManagerTest, ExportModellPreservesQuadsAndTriangles) {
    std::vector<Vertex> verts = {
        {glm::vec3(0, 0, 0), {}},
        {glm::vec3(1, 0, 0), {}},
        {glm::vec3(1, 1, 0), {}},
        {glm::vec3(0, 1, 0), {}},
        {glm::vec3(2, 0.5f, 0), {}}
    };
    std::vector<uint32_t> triIndices = {0, 1, 2, 0, 2, 3, 1, 4, 2};
    std::vector<int> polyIndices = {0, 1, 2, 3, -1, 1, 4, 2, -1}; // 1 quad + 1 háromszög

    const std::string tempPath = "test_quad_export_tmp.obj";
    ASSERT_TRUE(ResourceManager::exportModell(tempPath, verts, triIndices, polyIndices));

    std::ifstream inFile(tempPath);
    ASSERT_TRUE(inFile.is_open());

    std::vector<std::string> faceLines;
    std::string line;
    while (std::getline(inFile, line)) {
        if (!line.empty() && line[0] == 'f') {
            faceLines.push_back(line);
        }
    }
    inFile.close();
    std::remove(tempPath.c_str()); // Ideiglenes tesztfájl eltakarítása

    ASSERT_EQ(faceLines.size(), 2u);
    EXPECT_EQ(faceLines[0], "f 1 2 3 4"); // Quad megőrizve!
    EXPECT_EQ(faceLines[1], "f 2 5 3");   // Háromszög megőrizve!
}

/**
 * @brief Validálja a topológiai elemzőt vegyes quad/tri/n-gon és degenerált (<3 pontos) elemek esetén.
 */
TEST(MeshAnalyzerTest, AnalyzeTopologyCountsFacesAndIgnoresDegenerate) {
    // 2 db quad (4 pont), 1 db háromszög (3 pont), 1 db ötszög (5 pont),
    // + 1 db hibás 2-pontos él (0,1,-1) és 1 db üres -1 elválasztó
    std::vector<int> polyIndices = {
        0, 1, 2, 3, -1,       // Quad #1
        4, 5, 6, 7, -1,       // Quad #2
        1, 2, 5, -1,          // Háromszög #1
        0, 2, 4, 6, 8, -1,    // Ötszög #1
        0, 1, -1,             // Érvénytelen (csak 2 pont -> eldobandó!)
        -1                    // Üres elválasztó -> eldobandó!
    };

    auto stats = MeshAnalyzer::analyzeTopology(polyIndices);

    EXPECT_EQ(stats.totalFaces, 4);
    EXPECT_EQ(stats.polygonCounts[3], 1);
    EXPECT_EQ(stats.polygonCounts[4], 2);
    EXPECT_EQ(stats.polygonCounts[5], 1);
    EXPECT_EQ(stats.polygonCounts.count(2), 0u); // 2-pontos él nem számíthat lapnak
    EXPECT_EQ(stats.polygonCounts.count(0), 0u);
    EXPECT_FLOAT_EQ(stats.quadRatio, 50.0f);     // 2 / 4 = 50%
}
