#include "BVH.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

/**
 * @brief Előkészíti az indexlistát és elindítja a BVH/Octree fa rekurzív felépítését.
 * @param lowpoly A Low Poly csúcspontok listája.
 * @param node Kimeneti gyökércsomópont.
 * @param leafsize Maximális pontszám egy levéldobozban.
 * @return Igaz sikeres építés esetén, hamis üres bemenetnél.
 */
bool BVH::BuildBVH(const std::vector<Vertex> &lowpoly, BWHnode &node, int leafsize) {
    if (lowpoly.empty()) {
        return false;
    }
    // Előző fa tartalmának ürítése újrafelhasználás esetén
    node = BWHnode();

    std::vector<uint32_t> indicates;
    indicates.reserve(lowpoly.size());

    for (uint32_t i = 0; i < lowpoly.size(); ++i) {
        indicates.push_back(i);
    }

    BuildNode(lowpoly, indicates, node, leafsize, 20);
    return true;
};

/**
 * @brief Rekurzívan kiszámítja a csomópont szoros befoglaló dobozát (AABB), majd 8 oktánsra bontja a teret.
 * Az üres oktánsokat eldobja (ritka fa), és megáll, ha a pontszám eléri a leafsize küszöböt vagy a mélységi korlátot.
 * @param lowpoly Az összes csúcspontot tartalmazó referencia tömb.
 * @param indicates Az aktuális csomópontba eső csúcspont-indexek.
 * @param node A feltöltendő csomópont.
 * @param leafsize Maximális pontszám levélenként.
 * @param depth Hátralévő rekurziós mélység.
 */
void BVH::BuildNode(const std::vector<Vertex> &lowpoly, const std::vector<uint32_t> &indicates, BWHnode &node, int leafsize, int depth) {
    // 1. Szoros tengelypárhuzamos befoglaló doboz (AABB) meghatározása
    node.minbound = lowpoly[indicates[0]].pos;
    node.maxbound = lowpoly[indicates[0]].pos;

    for (int i = 0; i < indicates.size(); ++i) {
        node.maxbound = glm::max(node.maxbound, lowpoly[indicates[i]].pos);
        node.minbound = glm::min(node.minbound, lowpoly[indicates[i]].pos);
    }

    // 2. Megállási feltétel: levél létrehozása
    if (indicates.size() <= leafsize || depth <= 0) {
        node.pointers = indicates;
        return;
    }

    // 3. Tér felosztása 8 oktánsra a befoglaló doboz középpontja mentén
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

    // 4. Biztonsági fék: ha minden pont ugyanabba az 1 oktánsba esett (pl. egybeeső pontok), levélként zárjuk le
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

    // 5. Fa-tisztítás és rekurzió: csak a nem üres oktánsokból építünk gyerek csomópontot
    for (int i = 0; i < 8; ++i) {
        if (childIndicates[i].empty()) {
            continue;
        }
        BWHnode child;
        BuildNode(lowpoly, childIndicates[i], child, leafsize, depth - 1);
        node.childrenNodes.push_back(std::move(child));
    }
};

/**
 * @brief Rekurzív legközelebbi-pont keresés a BVH/Octree fában négyzetes távolsággal és ágvágással (pruning).
 * A gyökérhíváskor inicializálja a távolságot és visszatérés előtt von négyzetgyököt, így a belső
 * lépésekben elkerüli a költséges sqrt műveleteket.
 * @param lowpoly A Low Poly csúcspontok listája.
 * @param node Az aktuálisan vizsgált csomópont.
 * @param highpoly_point A keresett 3D pont.
 * @param outDistance Kimeneti legkisebb távolság (belső hívások során négyzetes távolság).
 * @param outIndex Kimeneti legközelebbi csúcspont-index.
 * @param isRoot Igaz külső (gyökérszintű) hívásnál, hamis rekurzív hívásoknál.
 * @return Igaz, ha a keresés talált érvényes csúcspontot; hamis üres adatszerkezet esetén.
 */
bool BVH::BVHSearch(const std::vector<Vertex> &lowpoly , const BWHnode &node, const Vertex &highpoly_point, float &outDistance , uint32_t &outIndex, bool isRoot) {
    if (isRoot) {
        outDistance = std::numeric_limits<float>::max();
    }
    // Üres pontlista vagy üres csomópont ellenőrzése
    if (lowpoly.empty() || (node.childrenNodes.empty() && node.pointers.empty())) {
        return false;
    }

    // Levél csomópont: a benne lévő csúcspontok közvetlen távolságvizsgálata
    if (!node.pointers.empty()) {
        for (int i = 0; i < node.pointers.size(); ++i) {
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

    // 1. lépés: Gyerek-dobozok négyzetes távolságának mérése és növekvő sorba rendezése
    std::array<std::pair<float, int>, 8> childOrder;
    int count = static_cast<int>(node.childrenNodes.size());

    for (int i = 0; i < count; ++i) {
        glm::vec3 boundmin = node.childrenNodes[i].minbound;
        glm::vec3 boundmax = node.childrenNodes[i].maxbound;

        glm::vec3 closest = glm::clamp(highpoly_point.pos, boundmin, boundmax);
        glm::vec3 diff = highpoly_point.pos - closest;
        float boxDistSq = glm::dot(diff, diff);

        childOrder[i] = {boxDistSq, i}; // {doboz négyzetes távolsága, gyerek indexe}
    }

    std::sort(childOrder.begin(), childOrder.begin() + count); // Legközelebbi doboz kerül előre

    // 2. lépés: Bejárás sorrendben; amint egy doboz fala messzebb van az eddigi legjobb találatnál, vágunk
    for (int i = 0; i < count; ++i) {
        if (childOrder[i].first >= outDistance) {
            break; // Ágvágás (pruning): a további dobozok még távolabb vannak
        }
        BVHSearch(lowpoly, node.childrenNodes[childOrder[i].second], highpoly_point, outDistance, outIndex, false);
    }
    if (isRoot) {
        outDistance = std::sqrt(outDistance);
    }
    return true;
};

