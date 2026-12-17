#include <gtest/gtest.h>
#include "BVH.h"

// Segédfüggvény a 3. teszthez: összeszámolja, hány pont van összesen a levelekben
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

// 1. Teszt: Üres bemenetre false-t ad, nem omlik össze
TEST(BVHTest, EmptyInputReturnsFalse) {
    std::vector<Vertex> emptyVertices;
    BVH::BWHnode root;
    EXPECT_FALSE(BVH::BuildBVH(emptyVertices, root, 3));
}

// 2. Teszt: 3 pont (<= leafsize) -> 1 db levél, pontos min/max doboz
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

// 3. Teszt: Kocka 8 sarka (leafsize = 2) -> tényleg 8 gyerekre bontja, 1 pont sem vész el!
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
