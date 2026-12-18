/**
 * @file test_bvh.cpp
 * @brief A 8-adoló BVH / Ritka Octree térbeli gyorsítóstruktúra automatizált GoogleTest egységtesztjei.
 * Ellenőrzi a faépítés peremfeltételeit, a pontvesztés-mentes 8-felé osztást, valamint a keresés
 * 100%-os ekvivalenciáját a Brute-Force referenciával.
 */

#include <random>
#include <gtest/gtest.h>
#include "BVH.h"

/**
 * @brief Rekurzív segédfüggvény, amely összeszámolja a fa leveleiben tárolt összes csúcspont-indexet.
 * @param node A vizsgált BVH csomópont.
 * @return A csomópont alatti levelekben található csúcspont-indexek száma.
 */
int countLeafPoints(const BVH::BWHnode& node) {
    if (node.childrenNodes.empty()) {
        return static_cast<int>(node.pointers.size());
    }
    int total = 0;
    for (const auto& child : node.childrenNodes) {
        total += countLeafPoints(child);
    }
    return total;
}

/**
 * @brief Ellenőrzi, hogy üres pontlistára a BuildBVH biztonságosan false-szal tér vissza.
 */
TEST(BVHTest, EmptyInputReturnsFalse) {
    std::vector<Vertex> emptyVertices;
    BVH::BWHnode root;
    EXPECT_FALSE(BVH::BuildBVH(emptyVertices, root, 3));
}

/**
 * @brief Ellenőrzi, hogy leafsize-nál nem nagyobb pontszámnál egyetlen levél jön létre pontos AABB határokkal.
 */
TEST(BVHTest, SmallModelIsSingleLeaf) {
    std::vector<Vertex> points = {
        {glm::vec3(-1.0f, 0.0f, 2.0f), glm::vec3(1.0f)},
        {glm::vec3( 3.0f, 4.0f,-5.0f), glm::vec3(1.0f)},
        {glm::vec3( 0.0f,-2.0f, 1.0f), glm::vec3(1.0f)}
    };
    BVH::BWHnode root;
    EXPECT_TRUE(BVH::BuildBVH(points, root, 3));

    EXPECT_TRUE(root.childrenNodes.empty()); // nincs gyerek
    EXPECT_EQ(root.pointers.size(), 3);      // mind a 3 pont itt van

    EXPECT_FLOAT_EQ(root.minbound.x, -1.0f);
    EXPECT_FLOAT_EQ(root.minbound.y, -2.0f);
    EXPECT_FLOAT_EQ(root.minbound.z, -5.0f);
    EXPECT_FLOAT_EQ(root.maxbound.x,  3.0f);
    EXPECT_FLOAT_EQ(root.maxbound.y,  4.0f);
    EXPECT_FLOAT_EQ(root.maxbound.z,  2.0f);
}

/**
 * @brief Ellenőrzi, hogy egy kocka 8 sarka 8 külön gyerek-oktánsba oszlik fel pontvesztés nélkül.
 */
TEST(BVHTest, CubeSubdividesWithoutLosingPoints) {
    std::vector<Vertex> cubeCorners = {
        {glm::vec3(-1,-1,-1), {}}, {glm::vec3( 1,-1,-1), {}},
        {glm::vec3(-1, 1,-1), {}}, {glm::vec3( 1, 1,-1), {}},
        {glm::vec3(-1,-1, 1), {}}, {glm::vec3( 1,-1, 1), {}},
        {glm::vec3(-1, 1, 1), {}}, {glm::vec3( 1, 1, 1), {}}
    };
    BVH::BWHnode root;
    EXPECT_TRUE(BVH::BuildBVH(cubeCorners, root, 2));

    EXPECT_EQ(root.childrenNodes.size(), 8); // mind a 8 sarok külön oktánsba került!
    EXPECT_TRUE(root.pointers.empty());      // a gyökér belső csomópont, üres
    EXPECT_EQ(countLeafPoints(root), 8);     // egyetlen pont sem veszett el!
}


/**
 * @brief Ellenőrzi, hogy üres fa és pontlista esetén a BVHSearch biztonságosan false-t ad vissza.
 */
TEST(BVHTest, SearchEmptyInputReturnsFalse) {
    std::vector<Vertex> emptyVertices;
    BVH::BWHnode root;
    float dist = 0.0f;
    uint32_t idx = 0;
    Vertex query{glm::vec3(0.0f), glm::vec3(1.0f)};
    EXPECT_FALSE(BVH::BVHSearch(emptyVertices, root, query, dist, idx));
}

/**
 * @brief Kézzel ellenőrzött geometriai elrendezésen validálja a pontos indexet és euklideszi távolságot.
 */
TEST(BVHTest, SearchFindsExactCorner) {
    std::vector<Vertex> points = {
        {glm::vec3(-2.0f, 0.0f, 0.0f), {}}, // index 0
        {glm::vec3( 2.0f, 0.0f, 0.0f), {}}, // index 1
        {glm::vec3( 0.0f, 2.0f, 0.0f), {}}, // index 2
        {glm::vec3( 0.0f,-2.0f, 0.0f), {}}, // index 3
        {glm::vec3( 0.0f, 0.0f, 2.0f), {}}, // index 4
        {glm::vec3( 0.0f, 0.0f,-2.0f), {}}  // index 5
    };

    BVH::BWHnode root;
    ASSERT_TRUE(BVH::BuildBVH(points, root, 2));

    // A (2.0, 0.5, 0.0) ponthoz az 1-es indexű (2, 0, 0) van legközelebb, távolság = 0.5
    Vertex query{glm::vec3(2.0f, 0.5f, 0.0f), {}};
    float dist = 0.0f;
    uint32_t idx = 0;

    ASSERT_TRUE(BVH::BVHSearch(points, root, query, dist, idx));
    EXPECT_EQ(idx, 1u);
    EXPECT_NEAR(dist, 0.5f, 1e-5f);
}

/**
 * @brief 200 véletlen Low Poly ponton és 200 lekérdezési ponton igazolja a BVH és Brute-Force keresés egyezését.
 */
TEST(BVHTest, SearchMatchesBruteForceExactly) {
    std::mt19937 rng(42);
    std::uniform_real_distribution<float> dist(-10.0f, 10.0f);

    std::vector<Vertex> lowpoly;
    for (int i = 0; i < 200; ++i) {
        lowpoly.push_back({glm::vec3(dist(rng), dist(rng), dist(rng)), glm::vec3(1.0f)});
    }

    BVH::BWHnode root;
    ASSERT_TRUE(BVH::BuildBVH(lowpoly, root, 3));

    std::uniform_real_distribution<float> queryDist(-15.0f, 15.0f);
    for (int q = 0; q < 200; ++q) {
        Vertex query{glm::vec3(queryDist(rng), queryDist(rng), queryDist(rng)), glm::vec3(1.0f)};

        // Brute-Force referencia
        float bruteMinDist = std::numeric_limits<float>::max();
        for (size_t i = 0; i < lowpoly.size(); ++i) {
            float d = glm::distance(query.pos, lowpoly[i].pos);
            if (d < bruteMinDist) {
                bruteMinDist = d;
            }
        }

        // Saját BVH keresés
        float bvhDist = 0.0f;
        uint32_t bvhIndex = 0;
        ASSERT_TRUE(BVH::BVHSearch(lowpoly, root, query, bvhDist, bvhIndex));

        EXPECT_NEAR(bvhDist, bruteMinDist, 1e-4f);
        EXPECT_NEAR(glm::distance(query.pos, lowpoly[bvhIndex].pos), bruteMinDist, 1e-4f);
    }
}