/**
 * @file benchmark.cpp
 * @brief Automatizált teljesítmény-, optimalizáció- és topológia-mérő (Benchmark) futtató a szakdolgozathoz.
 *
 * Automatikusan felderíti a modells/data_test/ könyvtárban található High Poly / Low Poly modellpárokat
 * (almappánként vagy prefix alapján), lefuttatja rajtuk az A (Simple vs. BVH + VRAM + Topológia),
 * B (Optimalizációs lépések) és C (Poligon vs. Háromszögelt Relax) méréseket, majd a táblázatokat
 * kiírja a konzolra és .csv fájlokba (Apple Numbers / Pages grafikonokhoz).
 */

#include <algorithm>
#include <chrono>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <string>
#include <vector>

#include "MeshAnalyzer.h"
#include "ResourceManager.h"

namespace fs = std::filesystem;

struct ModelPair {
    std::string name;
    fs::path highPath;
    fs::path lowPath;
};

static std::string toLowerStr(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

static std::string formatBytes(size_t bytes) {
    char buf[64];
    if (bytes >= 1024 * 1024) {
        std::snprintf(buf, sizeof(buf), "%.2f MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
    } else {
        std::snprintf(buf, sizeof(buf), "%.1f KB", static_cast<double>(bytes) / 1024.0);
    }
    return std::string(buf);
}

static double pctDiff(float current, float base) {
    if (base <= 0.0f) return 0.0;
    return ((static_cast<double>(current) - static_cast<double>(base)) / static_cast<double>(base)) * 100.0;
}

/**
 * @brief Megkeresi a modells/data_test könyvtárat az aktuális vagy a szülő mappából indulva.
 */
static fs::path findDataTestDir() {
    std::vector<fs::path> candidates = {
        "modells/data_test",
        "../modells/data_test",
        "../../modells/data_test"
    };
    for (const auto &c : candidates) {
        if (fs::exists(c) && fs::is_directory(c)) {
            return fs::canonical(c);
        }
    }
    return {};
}

/**
 * @brief Felderíti az összes közös nevű *_H.obj (High Poly) és *_L.obj (Low Poly) párt a data_test mappában.
 */
static std::vector<ModelPair> discoverModelPairs(const fs::path &dataDir) {
    std::map<std::string, std::pair<fs::path, fs::path>> grouped;

    for (const auto &entry : fs::directory_iterator(dataDir)) {
        if (!entry.is_regular_file()) continue;
        if (toLowerStr(entry.path().extension().string()) != ".obj") continue;

        std::string stem = entry.path().stem().string();
        if (stem.size() < 3) continue;

        std::string suffix = toLowerStr(stem.substr(stem.size() - 2));
        std::string baseName = stem.substr(0, stem.size() - 2);

        if (suffix == "_h") {
            grouped[baseName].first = entry.path();
        } else if (suffix == "_l") {
            grouped[baseName].second = entry.path();
        }
    }

    std::vector<ModelPair> pairs;
    for (const auto &[name, paths] : grouped) {
        if (!paths.first.empty() && !paths.second.empty()) {
            pairs.push_back({name, paths.first, paths.second});
        }
    }
    return pairs;
}

int main() {
    fs::path dataDir = findDataTestDir();
    if (dataDir.empty()) {
        std::cerr << "Hiba: Nem talalhato a 'modells/data_test' mappa! "
                     "Ellenorizd a Working Directory beallitast." << std::endl;
        return 1;
    }

    auto pairs = discoverModelPairs(dataDir);
    if (pairs.empty()) {
        std::cerr << "Hiba: Nem talalhato egyetlen *_H.obj / *_L.obj par sem itt: "
                  << dataDir << std::endl;
        return 1;
    }

#ifdef NDEBUG
    const std::string buildMode = "Release";
#else
    const std::string buildMode = "Debug";
#endif

    const int timingRuns = 3;
    const float sigmaMultiplier = 3.0f;
    const float relaxFactor = 0.2f;

    std::cout << "=====================================================================\n";
    std::cout << " 3D Retopo Tool - Automatizalt Benchmark Futtato (" << buildMode << " build)\n";
    std::cout << " Adatmappa: " << dataDir.string() << "\n";
    std::cout << " Talalt modellparok szama: " << pairs.size()
              << " | Futasido atlagolasa: " << timingRuns << " futas\n";
    std::cout << "=====================================================================\n\n";

    // CSV kimeneti fájlok előkészítése a data_test mappába
    fs::path csvAPath = dataDir / "benchmark_A_perf.csv";
    fs::path csvBPath = dataDir / "benchmark_B_opt.csv";
    fs::path csvCPath = dataDir / "benchmark_C_relax.csv";

    std::ofstream csvA(csvAPath);
    std::ofstream csvB(csvBPath);
    std::ofstream csvC(csvCPath);

    csvA << "Modell,BuildMod,HP_Pontok,HP_VRAM_KB,LP_Pontok,LP_VRAM_KB,Osszes_VRAM_KB,"
            "LP_Lapok,Tri_db,Quad_db,Ngon_db,Quad_Arany_Pct,"
            "Simple_ms,BVH_ms,Gyorsulas_x,Init_Atlag,Init_Szoras,Init_MaxHiba,Init_Outlier\n";

    csvB << "Modell,Lepes,Atlag,Atlag_Diff_Pct,Szoras,Szoras_Diff_Pct,"
            "MaxHiba,MaxHiba_Diff_Pct,Outlier_db,Outlier_Diff_db\n";

    csvC << "Modell,RelaxMod,Atlag,Atlag_Diff_Pct,Szoras,Szoras_Diff_Pct,"
            "MaxHiba,MaxHiba_Diff_Pct,Outlier_db,Outlier_Diff_db\n";

    ResourceManager resourceManager(VK_NULL_HANDLE, VK_NULL_HANDLE);

    for (const auto &mp : pairs) {
        std::cout << ">>> MODELL: " << mp.name << "\n";
        std::cout << "    HP: " << mp.highPath.filename().string()
                  << " | LP: " << mp.lowPath.filename().string() << "\n";

        std::vector<Vertex> hpVertices, lpOriginalVertices;
        std::vector<uint32_t> hpIndices, lpIndices;
        std::vector<int> hpPoly, lpPoly;

        resourceManager.loadModel(mp.highPath.string(), hpVertices, hpIndices, hpPoly);
        resourceManager.loadModel(mp.lowPath.string(), lpOriginalVertices, lpIndices, lpPoly);

        size_t hpBytes = hpVertices.size() * sizeof(Vertex) + hpIndices.size() * sizeof(uint32_t);
        size_t lpBytes = lpOriginalVertices.size() * sizeof(Vertex) + lpIndices.size() * sizeof(uint32_t);
        size_t totalBytes = hpBytes + lpBytes;

        auto topo = MeshAnalyzer::analyzeTopology(lpPoly);
        int triCount = topo.polygonCounts.count(3) ? topo.polygonCounts.at(3) : 0;
        int quadCount = topo.polygonCounts.count(4) ? topo.polygonCounts.at(4) : 0;
        int ngonCount = 0;
        for (const auto &[sides, cnt] : topo.polygonCounts) {
            if (sides >= 5) ngonCount += cnt;
        }

        // --- A) TELJESÍTMÉNY ÉS VRAM MÉRÉS (Simple vs. BVH, 3 futás átlaga) ---
        double simpleTotalMs = 0.0;
        double bvhTotalMs = 0.0;
        MeshAnalyzer::AnalysisStats baseStats{};

        for (int r = 0; r < timingRuns; ++r) {
            auto lpCopy = lpOriginalVertices;
            auto t0 = std::chrono::high_resolution_clock::now();
            MeshAnalyzer::simpledistance(hpVertices, lpCopy, sigmaMultiplier, true, nullptr, false);
            auto t1 = std::chrono::high_resolution_clock::now();
            simpleTotalMs += std::chrono::duration<double, std::milli>(t1 - t0).count();
        }

        for (int r = 0; r < timingRuns; ++r) {
            auto lpCopy = lpOriginalVertices;
            auto t0 = std::chrono::high_resolution_clock::now();
            MeshAnalyzer::simpledistance(hpVertices, lpCopy, sigmaMultiplier, true, &baseStats, true);
            auto t1 = std::chrono::high_resolution_clock::now();
            bvhTotalMs += std::chrono::duration<double, std::milli>(t1 - t0).count();
        }

        double simpleAvgMs = simpleTotalMs / timingRuns;
        double bvhAvgMs = bvhTotalMs / timingRuns;
        double speedup = (bvhAvgMs > 0.0) ? (simpleAvgMs / bvhAvgMs) : 0.0;

        std::cout << std::fixed << std::setprecision(2);
        std::cout << "  [A] HP: " << hpVertices.size() << " pont (" << formatBytes(hpBytes)
                  << ") | LP: " << lpOriginalVertices.size() << " pont (" << formatBytes(lpBytes)
                  << ") | Osszes: " << formatBytes(totalBytes) << "\n";
        std::cout << "      Topologia: " << topo.totalFaces << " lap (Tri: " << triCount
                  << ", Quad: " << quadCount << ", N-gon: " << ngonCount
                  << ") | Quad-arany: " << std::setprecision(1) << topo.quadRatio << "%\n";
        std::cout << std::setprecision(2);
        std::cout << "      Simple: " << simpleAvgMs << " ms | BVH: " << bvhAvgMs
                  << " ms | Gyorsulas: " << speedup << "x\n";
        std::cout << std::setprecision(4);
        std::cout << "      0. Kiindulo -> Atlag: " << baseStats.avg
                  << " | Szoras: " << baseStats.szoras
                  << " | Max: " << baseStats.maxError
                  << " | Outlier: " << baseStats.outlierCount << " db\n";

        csvA << mp.name << "," << buildMode << ","
             << hpVertices.size() << "," << std::fixed << std::setprecision(2) << (hpBytes / 1024.0) << ","
             << lpOriginalVertices.size() << "," << (lpBytes / 1024.0) << "," << (totalBytes / 1024.0) << ","
             << topo.totalFaces << "," << triCount << "," << quadCount << "," << ngonCount << ","
             << std::setprecision(1) << topo.quadRatio << ","
             << std::setprecision(2) << simpleAvgMs << "," << bvhAvgMs << "," << speedup << ","
             << std::setprecision(4) << baseStats.avg << "," << baseStats.szoras << ","
             << baseStats.maxError << "," << baseStats.outlierCount << "\n";

        // Segédlambda a B és C sorok egységes kiírásához
        auto logOptRow = [&](std::ofstream &csvOut, const std::string &stepName,
                             const MeshAnalyzer::AnalysisStats &st) {
            double dAvg = pctDiff(st.avg, baseStats.avg);
            double dSz = pctDiff(st.szoras, baseStats.szoras);
            double dMax = pctDiff(st.maxError, baseStats.maxError);
            int dOut = st.outlierCount - baseStats.outlierCount;

            std::cout << "      " << std::left << std::setw(26) << stepName << std::right
                      << " | Atlag: " << std::setprecision(4) << st.avg << " (" << std::showpos << std::setprecision(1) << dAvg << "%)" << std::noshowpos
                      << " | Szoras: " << std::setprecision(4) << st.szoras << " (" << std::showpos << std::setprecision(1) << dSz << "%)" << std::noshowpos
                      << " | Max: " << std::setprecision(4) << st.maxError << " (" << std::showpos << std::setprecision(1) << dMax << "%)" << std::noshowpos
                      << " | Out: " << st.outlierCount << " (" << std::showpos << dOut << ")\n" << std::noshowpos;

            csvOut << mp.name << "," << stepName << ","
                   << std::setprecision(4) << st.avg << "," << std::setprecision(2) << dAvg << ","
                   << std::setprecision(4) << st.szoras << "," << std::setprecision(2) << dSz << ","
                   << std::setprecision(4) << st.maxError << "," << std::setprecision(2) << dMax << ","
                   << st.outlierCount << "," << dOut << "\n";
        };

        // --- B) OPTIMALIZÁCIÓS LÉPÉSEK ---
        std::cout << "  [B] Optimalizacios lepesek (Poligon topologia Relax = BE, factor = 0.2):\n";
        logOptRow(csvB, "0. Kiindulo", baseStats);

        // B1: Csak Shrinkwrap (1x)
        {
            auto lp = lpOriginalVertices;
            MeshAnalyzer::AnalysisStats st{};
            auto vor = MeshAnalyzer::simpledistance(hpVertices, lp, sigmaMultiplier, false, nullptr, true);
            MeshAnalyzer::shrinkwrap(vor, lp);
            MeshAnalyzer::simpledistance(hpVertices, lp, sigmaMultiplier, false, &st, true);
            logOptRow(csvB, "1. Shrinkwrap (1x)", st);
        }

        // B2: Csak Relax (0.2, 1x)
        {
            auto lp = lpOriginalVertices;
            MeshAnalyzer::AnalysisStats st{};
            MeshAnalyzer::relax(lp, lpIndices, lpPoly, relaxFactor, true);
            MeshAnalyzer::simpledistance(hpVertices, lp, sigmaMultiplier, false, &st, true);
            logOptRow(csvB, "2. Relax (0.2, 1x)", st);
        }

        // B3: Iteratív (Relax 0.2 + Shrinkwrap, 3x)
        {
            auto lp = lpOriginalVertices;
            MeshAnalyzer::AnalysisStats st{};
            for (int it = 0; it < 3; ++it) {
                MeshAnalyzer::relax(lp, lpIndices, lpPoly, relaxFactor, true);
                auto vor = MeshAnalyzer::simpledistance(hpVertices, lp, sigmaMultiplier, false, nullptr, true);
                MeshAnalyzer::shrinkwrap(vor, lp);
            }
            MeshAnalyzer::simpledistance(hpVertices, lp, sigmaMultiplier, false, &st, true);
            logOptRow(csvB, "3. Iterativ (3x)", st);
        }

        // B4: Iteratív (Relax 0.2 + Shrinkwrap, 5x)
        {
            auto lp = lpOriginalVertices;
            MeshAnalyzer::AnalysisStats st{};
            for (int it = 0; it < 5; ++it) {
                MeshAnalyzer::relax(lp, lpIndices, lpPoly, relaxFactor, true);
                auto vor = MeshAnalyzer::simpledistance(hpVertices, lp, sigmaMultiplier, false, nullptr, true);
                MeshAnalyzer::shrinkwrap(vor, lp);
            }
            MeshAnalyzer::simpledistance(hpVertices, lp, sigmaMultiplier, false, &st, true);
            logOptRow(csvB, "4. Iterativ (5x)", st);
        }

        // B5: Túlsimított esettanulmány (Relax 1.0, 10x Shrinkwrap nélkül)
        {
            auto lp = lpOriginalVertices;
            MeshAnalyzer::AnalysisStats st{};
            for (int it = 0; it < 10; ++it) {
                MeshAnalyzer::relax(lp, lpIndices, lpPoly, 1.0f, true);
            }
            MeshAnalyzer::simpledistance(hpVertices, lp, sigmaMultiplier, false, &st, true);
            logOptRow(csvB, "5. Tulsimitott (1.0, 10x)", st);
        }

        // --- C) QUAD / POLIGON VS. HÁROMSZÖGELT RELAX (5x) ---
        std::cout << "  [C] Poligon vs. Haromszogelt Relax (factor = 0.2, 5x):\n";
        {
            auto lp = lpOriginalVertices;
            MeshAnalyzer::AnalysisStats st{};
            for (int it = 0; it < 5; ++it) {
                MeshAnalyzer::relax(lp, lpIndices, lpPoly, relaxFactor, true);
            }
            MeshAnalyzer::simpledistance(hpVertices, lp, sigmaMultiplier, false, &st, true);
            logOptRow(csvC, "Poligon Relax BE (5x)", st);
        }
        {
            auto lp = lpOriginalVertices;
            MeshAnalyzer::AnalysisStats st{};
            for (int it = 0; it < 5; ++it) {
                MeshAnalyzer::relax(lp, lpIndices, lpPoly, relaxFactor, false);
            }
            MeshAnalyzer::simpledistance(hpVertices, lp, sigmaMultiplier, false, &st, true);
            logOptRow(csvC, "Haromszogelt Relax (5x)", st);
        }

        std::cout << "\n";
    }

    csvA.close();
    csvB.close();
    csvC.close();

    std::cout << "=====================================================================\n";
    std::cout << " Kesz! CSV tablazatok elmentve (Numbers/Pages-be importalhato):\n";
    std::cout << "  - " << csvAPath.string() << "\n";
    std::cout << "  - " << csvBPath.string() << "\n";
    std::cout << "  - " << csvCPath.string() << "\n";
    std::cout << "=====================================================================\n";
    return 0;
}
