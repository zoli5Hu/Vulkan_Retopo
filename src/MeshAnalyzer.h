#pragma once

#include <map>
#include <unordered_map>
#include <vector>
#include <glm/glm.hpp>
#include "ResourceManager.h"

/**
 * @class MeshAnalyzer
 * @brief A High Poly és Low Poly modellek közötti felületi eltérések elemzéséért,
 * hőtérképes vizualizációjáért, topológiai statisztikájáért és geometriai optimalizálásáért
 * (Shrinkwrap, Laplacian Relaxáció) felelős modul.
 */
class MeshAnalyzer {
public:
    MeshAnalyzer() = default;
    ~MeshAnalyzer() = default;

    /**
     * @struct AnalysisStats
     * @brief A felületi eltérés-elemzés összefoglaló statisztikai mutatóit tároló struktúra.
     */
    struct AnalysisStats {
        float avg;        /**< A Voronoi-régiók súlypont-eltéréseinek átlagos távolsága. */
        float szoras;     /**< A régió-távolságok populációs szórása (sigma). */
        float maxError;   /**< A legnagyobb mért felületi eltérés (beleértve a kiugró pontokat). */
        int outlierCount; /**< A (avg + sigmaMultiplier * szoras) küszöböt meghaladó kiugró csúcsok száma. */
    };

    /**
     * @struct TopologyStats
     * @brief A Low Poly háló poligon-összetételét és négyszög-arányát leíró struktúra.
     */
    struct TopologyStats {
        std::map<int, int> polygonCounts; /**< Oldalszám -> darabszám (pl. 3: háromszögek, 4: quadok, 5+: n-gonok). */
        int totalFaces = 0;               /**< Érvényes (legalább 3 csúcsú) lapok száma. */
        float quadRatio = 0.0f;           /**< Négyszögek (quadok) aránya százalékban (0..100%). */
    };

    /**
     * @brief Voronoi-partícionálással kiszámítja a High Poly és Low Poly hálók közötti felületi eltéréseket,
     * opcionálisan hőtérképre színezi a Low Poly csúcsokat és kitölti az elemzési statisztikát.
     * @param highPolyVertices A referencia High Poly modell csúcspontjai.
     * @param lowPolyVertices A vizsgált Low Poly modell csúcspontjai (colorizeOn esetén a színük frissül).
     * @param sigmaMultiplier Az outlier-küszöb szórás-szorzója (alapértelmezett: 3.0).
     * @param colorizeOn Ha igaz, zöld->piros (normál) és lila (outlier) hőtérkép-színeket ír a csúcsokba.
     * @param stats Opcionális kimeneti mutató a statisztikai mutatók (átlag, szórás, max hiba, outlier db) eltárolásához.
     * @param useBVH Ha igaz, a saját 8-adoló BVH/Octree gyorsítófát használja; ha hamis, a Brute-Force keresést.
     * @return Voronoi-térkép: Low Poly csúcs -> (hozzá tartozó High Poly csúcsok és távolságaik).
     */
    static std::unordered_map<Vertex, std::unordered_map<Vertex, float>> simpledistance(
        const std::vector<Vertex> &highPolyVertices,
        std::vector<Vertex> &lowPolyVertices,
        float sigmaMultiplier = 3.0f,
        bool colorizeOn = true,
        AnalysisStats* stats = nullptr,
        bool useBVH = true);

    /**
     * @brief Kiszámítja egy adatsor populációs szórását (szigma) a megadott átlaghoz képest.
     * @param avg Az adatsor számtani átlaga.
     * @param numbers A vizsgált lebegőpontos értékek vektora.
     * @return A populációs szórás értéke (üres vektor esetén 0.0f).
     */
    static float sigma(float avg, const std::vector<float> &numbers);

    /**
     * @brief Shrinkwrap optimalizáció: minden Voronoi-térképben szereplő Low Poly csúcsot a hozzá legközelebbi High Poly csúcs pozíciójára igazít.
     * @param distances A simpledistance által számított Voronoi-távolság térkép.
     * @param lowPolyVertex A módosítandó Low Poly csúcspontok listája.
     * @return Igaz sikeres végrehajtás esetén, hamis üres bemenetnél.
     */
    static bool shrinkwrap(std::unordered_map<Vertex, std::unordered_map<Vertex, float>> &distances, std::vector<Vertex> &lowPolyVertex);

    /**
     * @brief Laplacian relaxáció (simítás): a csúcspontokat a szomszédaik átlagos pozíciója felé interpolálja.
     * @param lowPolyVertices A simítandó Low Poly csúcspontok listája.
     * @param lowPolyIndices A háromszögelt GPU indexlista (háromszögelt módhoz).
     * @param polygonIndices Az eredeti, -1 elválasztós poligon-indexlista (quad/n-gon él alapú módhoz).
     * @param factor Simítási erősség (0.0 = nincs mozgás, 1.0 = teljes ugrás a szomszédok súlypontjába).
     * @param usePolygonTopology Ha igaz és a polygonIndices nem üres, az eredeti poligon-élek mentén (átló nélkül) keres szomszédokat.
     * @return Igaz sikeres simítás esetén, hamis üres bemenetnél.
     */
    static bool relax(std::vector<Vertex> &lowPolyVertices,
                      const std::vector<uint32_t> &lowPolyIndices,
                      const std::vector<int> &polygonIndices,
                      float factor = 0.5f,
                      bool usePolygonTopology = true);

    /**
     * @brief Elemzi a modell eredeti poligon-topológiáját a -1 elválasztós indexlistából.
     * Megszámolja az oldalszám szerinti lapokat (Tri, Quad, N-gon), kiszűri a 3 csúcsnál kisebb
     * degenerált elemeket, és kiszámítja a Quad-arányt százalékban.
     * @param polygonIndices Az eredeti lapokat tartalmazó, -1 elválasztós indexlista.
     * @return A kiszámított TopologyStats struktúra.
     */
    static TopologyStats analyzeTopology(const std::vector<int> &polygonIndices);
};
