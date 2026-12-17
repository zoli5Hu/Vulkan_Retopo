#include "BVH.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

//az a feladata hogy elindítsa rekurziót és átadja az indacates tömböt
bool BVH::BuildBVH(const std::vector<Vertex> &lowpoly, BWHnode &node, int leafsize) {
    if (lowpoly.empty()) {
        return false;
    }
    //ha lenne benne vlamai ürítás
    node = BWHnode();

    std::vector<uint32_t> indicates;
    indicates.reserve(lowpoly.size());

    for (uint32_t i = 0; i < lowpoly.size(); ++i) {
        indicates.push_back(i);
    }

    BuildNode(lowpoly, indicates, node, leafsize, 20);
    return true;
};

void BVH::BuildNode(const std::vector<Vertex> &lowpoly, const std::vector<uint32_t> &indicates, BWHnode &node, int leafsize, int depth) {
    //körülhatároló doboz meghatározása
    node.minbound = lowpoly[indicates[0]].pos;
    node.maxbound = lowpoly[indicates[0]].pos;

    for (int i = 0; i < indicates.size(); ++i) {
        node.maxbound = glm::max(node.maxbound, lowpoly[indicates[i]].pos);
        node.minbound = glm::min(node.minbound, lowpoly[indicates[i]].pos);
    }

    if (indicates.size() <= leafsize || depth <= 0) {
        node.pointers = indicates;
        return;
    }
    //8 adolás
    std::vector<uint32_t> childIndicates[8];

    glm::vec3 center = (node.minbound + node.maxbound) * 0.5f;
    for (int i = 0; i < indicates.size(); ++i) {
        glm::vec3 pos = lowpoly[indicates[i]].pos;

        int childIndex = 0;
        if (pos.x > center.x) childIndex += 1;
        if (pos.y > center.y) childIndex += 2;
        if (pos.z > center.z) childIndex += 4;

        childIndicates[childIndex].push_back(indicates[i]);
    }





    // Biztonsági fék: ha valamiért minden pont 1 kosárba esett, legyen levél
    int nonEmptyCount = 0;
    for (int i = 0; i < 8; ++i) {
        if (!childIndicates[i].empty()) {
            nonEmptyCount++;
        }
    }
    if (nonEmptyCount <= 1) {
        node.pointers = indicates;
        return;
    }

    // Fa-tisztítás + rekurzió: csak a nem üres kosarakból építünk gyereket!
    for (int i = 0; i < 8; ++i) {
        if (childIndicates[i].empty()) {
            continue;
        }
        BWHnode child;
        BuildNode(lowpoly, childIndicates[i], child, leafsize, depth - 1);
        node.childrenNodes.push_back(std::move(child));
    }

};

bool BVH::BVHSearch(const std::vector<Vertex> &lowpoly , const BWHnode &node, const Vertex &highpoly_point, float &outDistance , uint32_t &outIndex, bool isRoot) {
    if (isRoot) {
        outDistance = std::numeric_limits<float>::max();
    }
    //nem üres
    if (lowpoly.empty() || (node.childrenNodes.empty() && node.pointers.empty())) {
        return false;
    }

    if (!node.pointers.empty()) {
        for (int i = 0; i < node.pointers.size(); ++i) {
            //kiszámolom a távolságot a highpoly pont és a lowpoly pont között és beíro ma ciklus végén a legjobbat
            glm::vec3 diff = highpoly_point.pos - lowpoly[node.pointers[i]].pos;
            float dist = glm::dot(diff, diff);
            if (dist < outDistance) {
                outDistance = dist;
                outIndex = node.pointers[i];
            }
        }
        if (isRoot) {
            outDistance = std::sqrt(outDistance);
        }
        return true;
    }


    //megnézzük a gyerekek boundja mennyire közel van a highpoly ponthoz és kiválasztjuk a legközelebbit

    // 1. CIKLUS: Csak lemérjük mindegyik gyerek-doboz távolságát, majd sorba rendezzük őket
    std::array<std::pair<float, int>, 8> childOrder;
    int count = static_cast<int>(node.childrenNodes.size());

    for (int i = 0; i < count; ++i) {
        glm::vec3 boundmin = node.childrenNodes[i].minbound;
        glm::vec3 boundmax = node.childrenNodes[i].maxbound;

        glm::vec3 closest = glm::clamp(highpoly_point.pos, boundmin, boundmax);
        glm::vec3 diff = highpoly_point.pos - closest;
        float boxDistSq = glm::dot(diff, diff);

        childOrder[i] = {boxDistSq, i}; // {doboz távolsága, hányadik gyerek}
    }

    std::sort(childOrder.begin(), childOrder.begin() + count); // legközelebbi doboz kerül előre!

    // 2. CIKLUS: Végigmegyünk a sorba rendezett gyerekeken (FIGYELEM: nincs előtte "return"!)
    for (int i = 0; i < count; ++i) {
        if (childOrder[i].first >= outDistance) {
            break; // Ha az eddigi legjobb pontunk közelebb van, mint ez a doboz -> VÁGÁS!
        }
        BVHSearch(lowpoly, node.childrenNodes[childOrder[i].second], highpoly_point, outDistance, outIndex, false);
    }
    if (isRoot) {
        outDistance = std::sqrt(outDistance);
    }
    return true;




};

