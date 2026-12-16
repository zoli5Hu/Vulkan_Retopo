#pragma once

#include <vector>
#include <cstddef>
#include <glm/glm.hpp>
#include "Vertex.h"




class BVH {
public:
    struct BWHnode {
        std::vector<Vertex> vertices; //hatérolók
    };

    static bool BuildBVH(const std::vector<Vertex> &lowpoly, BWHnode& node , int leafsize = 3);
    static bool isRotation(const std::vector<Vertex>& vertices);
};

