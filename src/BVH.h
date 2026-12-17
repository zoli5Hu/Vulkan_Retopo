#pragma once

#include <vector>
#include <cstddef>
#include <glm/glm.hpp>
#include "Vertex.h"


class BVH {
public:

    struct BWHnode {
        glm::vec3 minbound;
        glm::vec3 maxbound;
        std::vector<uint32_t> pointers;
        std::vector<BWHnode> childrenNodes;
    };
    //külső meghívó tisztább
    static bool BuildBVH(const std::vector<Vertex> &lowpoly, BWHnode &node, int leafsize = 3);
    //recursive fg
    static void BuildNode(const std::vector<Vertex> &lowpoly, const std::vector<uint32_t> &indicates, BWHnode &node, int leafsize, int depth);
    //kereséss kell távolság kell legközelebbii pont és minez a highpoly ponthoz
    static bool BVHSearch(const std::vector<Vertex> &lowpoly, const BWHnode &node, const Vertex& highpoly_point, float &outDistance, uint32_t &outIndex, bool isRoot = true);
};


