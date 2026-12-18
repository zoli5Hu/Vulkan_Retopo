#pragma once

#include <vector>
#include <cstddef>
#include <glm/glm.hpp>
#include "Vertex.h"


/**
 * @class BVH
 * @brief Térbeli gyorsítóstruktúra (8-adoló BVH / Ritka Octree) a legközelebbi csúcspont gyors kereséséhez.
 *
 * A Low Poly háló csúcspontjait szoros tengelypárhuzamos befoglaló dobozokba (AABB) rendezi,
 * az üres oktánsokat eldobja, majd kereséskor ágvágással (pruning) O(log M) várható időben
 * találja meg egy tetszőleges High Poly ponthoz a legközelebbi Low Poly pontot.
 */
class BVH {
public:
    /**
     * @struct BWHnode
     * @brief A térbeli fa egyetlen csomópontját (befoglaló dobozát) leíró struktúra.
     */
    struct BWHnode {
        glm::vec3 minbound;                  /**< A befoglaló doboz minimális (x, y, z) sarokpontja. */
        glm::vec3 maxbound;                  /**< A befoglaló doboz maximális (x, y, z) sarokpontja. */
        std::vector<uint32_t> pointers;      /**< Levél csomópont esetén a dobozba tartozó csúcspontok indexei. */
        std::vector<BWHnode> childrenNodes;  /**< Belső csomópont esetén a nem üres gyerek-oktánsok listája (max. 8 db). */
    };

    /**
     * @brief Felépíti a 8-adoló BVH/Octree gyorsítófát a megadott csúcspont-listából.
     * @param lowpoly A bedobozolandó csúcspontok tömbje (általában a Low Poly modell pontjai).
     * @param node Kimeneti paraméter, amelybe a felépített fa gyökércsomópontja kerül.
     * @param leafsize Egy levéldobozban megengedett maximális csúcspontszám (alapértelmezett: 3).
     * @return Igaz, ha a fa sikeresen felépült; hamis üres bemenet esetén.
     */
    static bool BuildBVH(const std::vector<Vertex> &lowpoly, BWHnode &node, int leafsize = 3);

    /**
     * @brief Rekurzívan felépít egy csomópontot: kiszámolja a szoros AABB dobozát, és szükség esetén 8 oktánsra osztja.
     * @param lowpoly Az összes csúcspontot tartalmazó referencia tömb.
     * @param indicates Az aktuális csomópontba tartozó csúcspontok indexei.
     * @param node Az aktuálisan épített csomópont referenciája.
     * @param leafsize Maximális elemszám egy levél csomópontban.
     * @param depth Hátralévő maximális rekurziós mélység (végtelen rekurzió elleni biztosíték).
     */
    static void BuildNode(const std::vector<Vertex> &lowpoly, const std::vector<uint32_t> &indicates, BWHnode &node, int leafsize, int depth);

    /**
     * @brief Megkeresi a megadott High Poly ponthoz legközelebbi Low Poly csúcspontot a BVH fában ágvágással (pruning).
     * @param lowpoly A Low Poly csúcspontok tömbje, amelyre a fa indexei mutatnak.
     * @param node Az aktuálisan vizsgált csomópont (külső híváskor a gyökér).
     * @param highpoly_point A keresett lekérdezési pont (High Poly csúcspont).
     * @param outDistance Kimeneti paraméter: a legközelebbi ponttól mért euklideszi távolság (rekurzió közben négyzetes távolság).
     * @param outIndex Kimeneti paraméter: a legközelebbi csúcspont indexe a lowpoly vektorban.
     * @param isRoot Igaz a gyökérszintű belépési híváskor (inicializálja outDistance-t és a végén gyököt von).
     * @return Igaz, ha sikerült érvényes legközelebbi pontot találni; hamis üres fa vagy üres pontlista esetén.
     */
    static bool BVHSearch(const std::vector<Vertex> &lowpoly, const BWHnode &node, const Vertex& highpoly_point, float &outDistance, uint32_t &outIndex, bool isRoot = true);
};


