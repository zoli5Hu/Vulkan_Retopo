#include "BVH.h"



bool BVH::BuildBVH(const std::vector<Vertex> &lowpoly, BWHnode& node , int leafsize) {
    if (lowpoly.empty()) {
        return false;
    }
    if (node.vertices.empty()) {
        //find max x,y,z min x,y,z
        std::vector<Vertex> vertices(6, lowpoly[0]);
        for (int i = 0; i < lowpoly.size(); i++) {
            if (vertices[0].pos.x > lowpoly[i].pos.x) {
                vertices[0] = lowpoly[i];
            }
            if (vertices[1].pos.x < lowpoly[i].pos.x) {
                vertices[1] = lowpoly[i];
            }
            if (vertices[2].pos.y > lowpoly[i].pos.y) {
                vertices[2] = lowpoly[i];
            }
            if (vertices[3].pos.y < lowpoly[i].pos.y) {
                vertices[3] = lowpoly[i];
            }
            if (vertices[4].pos.z > lowpoly[i].pos.z) {
                vertices[4] = lowpoly[i];
            }
            if (vertices[5].pos.z < lowpoly[i].pos.z) {
                vertices[5] = lowpoly[i];
            }
        }
        node.vertices = vertices;
    }
    return true;
};

//true az egyenes
bool BVH::isRotation(const std::vector<Vertex>& vertices) {

    if (vertices.size() != 6) {
        return false;
    }
    if (vertices[0].pos.y != vertices[1].pos.y || vertices[0].pos.z != vertices[1].pos.z) {
        return false;
    }
    if (vertices[2].pos.x != vertices[3].pos.x || vertices[2].pos.z != vertices[3].pos.z) {
        return false;
    }
    if (vertices[4].pos.x != vertices[5].pos.x || vertices[4].pos.y != vertices[5].pos.y) {
        return false;
    }
    return true;
}


