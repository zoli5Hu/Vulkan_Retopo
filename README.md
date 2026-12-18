# 3D Retopo Tool (Vulkan API alapú Retopológia-elemző és Optimalizáló)

Ez a projekt egy BSc szakdolgozat (*„Retopológia-optimalizáló szoftver fejlesztése Vulkan API használatával”*) keretében készült, C++17 és Vulkan API alapú 3D retopológia-elemző és geometriai optimalizáló alkalmazás.

A szoftver egy nagy felbontású referencia (**High Poly**) és egy szerkesztett (**Low Poly**) 3D modell közötti felületi eltéréseket méri, hőtérképen és Blinn-Phong árnyékolással vizualizálja, elemzi a Low Poly háló poligon-topológiáját (Quad-arány), valamint automatikus geometriai optimalizációs lépéseket (**Shrinkwrap**, **Laplacian Relaxáció**, iteratív optimalizálás) és **quad-/poligon-megőrző `.obj` exportot** biztosít.

---

## 🚀 Fő Funkciók (Áttekintés)

- **Vulkan 3D Renderelő Motor:** Multiplatform (macOS / Windows), Z-Buffer, Solid & Wireframe mód, View-Space Blinn-Phong árnyékolás (`dFdx`/`dFdy` lapnormálokkal), Blender-stílusú Orbit/Pan/Zoom kamera.
- **Mesh Analízis (`MeshAnalyzer`):** Voronoi-régió alapú 3D súlypont-eltérés, populációs szórás ($\sigma$), $\mu + k\sigma$ kiugrópont-detektálás (lila outlier jelölés), színtérképes hőtérkép, valamint Low Poly topológia-elemzés (Tri / Quad / N-gon eloszlás és `Quad-arany %`).
- **Saját 8-adoló BVH / Ritka Octree (`BVH`):** Térbeli gyorsítóstruktúra ágvágással (*pruning*) a legközelebbi-pont kereséshez, élő `Simple vs. BVH` futásidő- és gyorsulásméréssel (`0%` pontosságvesztéssel).
- **Geometriai Optimalizáció:** `Shrinkwrap` felületre igazítás, **háromszögelt és eredeti poligon-topológia (átló nélküli) Laplacian Relaxáció**, egygombos iteratív optimalizálás, színes Előtte/Utána metrika-kiértékelés és `Reset Low Poly`.
- **Poligon-/Quad-megőrző OBJ I/O:** Eredeti négyszögek és n-gonok megőrzése saját legyező-háromszögeléssel (*fan triangulation*) a GPU-nak és natív mentési ablakkal (`NFD::SaveDialog`) Blender-kompatibilis exporthoz.
- **Erőforrás- és Minőségbiztosítás:** Valódi Vulkan fizikai VRAM foglalás mérése (`vkGetBufferMemoryRequirements`), 19/19 automatizált GoogleTest egységteszt, Vulkan Validation Layers és `0 leaks` ellenőrzött memóriabiztonság.

---

## 🏗️ Architektúra és Megvalósított Modulok

### I. Vulkan Renderelő Motor és Alaprendszer

#### 1. Ablakkezelés (GLFW)
- A projekt a **GLFW** könyvtárat használja a natív ablakok létrehozására és az operációs rendszer eseményeinek kezelésére.
- A CMake a `FetchContent` segítségével rögzített, stabil verzió-tagekről tölti le a függőségeket (`glfw 3.4`, `glm 1.0.3`, `tinyobjloader v2.0.0rc13`, `imgui v1.93.1`, `nfd v1.2.1`, `googletest release-1.12.1`), biztosítva a hosszú távú reprodukálhatóságot.

#### 2. Vulkan Inicializálás (`VkInstance`) és Debug Messenger (`VkDebugUtilsMessengerEXT`)
- **Validation Layers:** Debug módban automatikusan bekapcsolnak a Khronos hibaellenőrző rétegei, amik egyedi callback-en keresztül azonnal jelzik a hibás API-használatot vagy felszabadítatlan GPU erőforrásokat.
- **Portability (macOS):** Apple Silicon környezetben automatikusan betölti a `VK_KHR_portability_enumeration` kiterjesztéseket a MoltenVK futtatásához.

#### 3. Ablak Felszín, Hardverválasztás és Logikai Eszköz (`VkSurfaceKHR`, `VkPhysicalDevice`, `VkDevice`)
- A motor lekérdezi a rendelkezésre álló GPU-kat, megkeresi a grafikus (`VK_QUEUE_GRAPHICS_BIT`) és megjelenítő (`presentSupport`) sorokat (**Queue Families**), majd létrehozza a logikai eszközt és a sorokat (`std::set` deduplikációval).

#### 4. Swap Chain, Image View-k, Render Pass és Framebufferek
- Kétlépéses Vulkan lekérdezéssel feltérképezi a megjelenítési formátumokat, preferálva a `MAILBOX` (Triple Buffering) módot, `FIFO` (V-Sync) tartalékkal.
- Minden Swap Chain képhez létrejön az `VkImageView` és a `VkFramebuffer`, a rajzolási ciklust pedig a `VkRenderPass` szabályozza.

#### 5. Grafikus Futószalag (Graphics Pipeline — Solid & Wireframe) és Shaderek
- **GLSL és SPIR-V:** A `shaders/shader.vert` és `shaders/shader.frag` forráskódokat a CMake (`CompileShaders` target) automatikusan lefordítja SPIR-V binárisokra (`glslc`).
- **Kettős Pipeline:** A `Pipeline` osztály egyaránt létrehozza a kitöltött (**Solid**) és a drótvázas (**Wireframe**, `VK_POLYGON_MODE_LINE`) futószalagot, amelyek futásidőben modellenként kapcsolhatók.
- **View-Space Blinn-Phong Árnyékolás:** A fragment shader a kamera-térbeli pozíció (`fragViewPos`) hardveres deriváltjaiból (`dFdx`, `dFdy` keresztszorzat) számolja ki valós időben a felület normálvektorát (`surfaceNormal`). Ez 0 ms CPU-terheléssel azonnal frissíti az árnyékolást a vertexek elmozdításakor (Shrinkwrap/Relax), miközben külön védelem biztosítja, hogy a Wireframe vonalak és a hőtérkép színei is tisztán látszódjanak.

#### 6. Parancslisták, Mélységi Puffer (Z-Buffer) és Uniform Pufferek (UBO)
- **Command Pool & Command Buffers:** Aszinkron GPU parancsrögzítés képkockánként (`MAX_FRAMES_IN_FLIGHT`).
- **Z-Buffer:** Dedikált GPU mélységi kép (`VK_FORMAT_D32_SFLOAT`) a pontos 3D takaráskezeléshez.
- **Uniform Bufferek (UBO) és Deskriptorok:** Per-frame `UniformBufferObject` (Model, View, Projection mátrixok) perzisztens CPU–GPU memórialeképezéssel (`vkMapMemory`).

#### 7. Interaktív Kamera (Orbit / Pan / Zoom), Dear ImGui és Natív Fájlkezelő (NFD)
- **Blender-stílusú kamera:** Gömbkoordinátás (Yaw, Pitch, Radius) kameravezérlés +/- 89°-os Gimbal Lock védelemmel, `Shift` + egér Pan eltolással és görgős Zoommal.
- **Dear ImGui:** Közvetlenül a Vulkan RenderPass végén, saját `VkDescriptorPool`-ból renderelt, hardveresen gyorsított vezérlőfelület.
- **Native File Dialog (NFD):** Platformfüggetlen natív megnyitó (`NFD::OpenDialog`) és mentő (`NFD::SaveDialog`) ablakok, az ImGui kattintás-beragadást megelőző késleltetett (deferred) megnyitással.

#### 8. Slot-alapú VRAM Kezelés és Valódi Fizikai VRAM Mérés
- A motor két független slotot tart fenn (`0 = High Poly`, `1 = Low Poly`). Modellcserekor szigorú sorrendben fut a `vkDeviceWaitIdle` → `vkDestroyBuffer` → `vkFreeMemory` → CPU vektorok ürítése → új allokáció lánc.
- A `ResourceManager::createVertexBuffer` és `createIndexBuffer` visszaadja a Vulkan driver által a `vkGetBufferMemoryRequirements` hívás során megállapított tényleges fizikai memóriaméretet (`memRequirements.size`), amely KB/MB formátumban élőben látható az ImGui panelen.

---

### II. Poligon-megőrző Geometria Kezelés, Elemzés és Optimalizáció

#### 9. Poligon-megőrző OBJ Betöltés, Saját Háromszögelés és Export (`ResourceManager`)
- **Deduplikáció:** A `std::hash<Vertex>` és `std::unordered_map` kiszűri az ismétlődő csúcspontokat a VRAM csökkentése érdekében.
- **Eredeti Topológia Megőrzése (`triangulate = false`):** A `tinyobj::LoadObj` automatikus háromszögelése ki van kapcsolva, így betöltéskor két reprezentáció épül fel párhuzamosan:
  1. **CPU poligonlista (`ModelData::idicateschange`):** az eredeti háromszögek, négyszögek (quadok) és n-gonok csúcsindexei `-1` lapelválasztóval (*Primitive Restart* elv).
  2. **GPU Index Buffer (`ModelData::indices`):** saját **legyező-háromszögeléssel** (*fan triangulation*) előállított háromszögek a Vulkan rendereléshez.
- **Quad-megőrző Export (`exportModell`):** A `Low Poly` modell optimalizált csúcspontjait az eredeti poligon-topológiával (quadok és n-gonok szétvágása nélkül) menti `.obj` fájlba.

#### 10. Voronoi-alapú Felületi Eltérésmérés és Hőtérkép (`MeshAnalyzer::simpledistance`)
- Minden High Poly csúcsot a hozzá legközelebbi Low Poly csúcs Voronoi-régiójába sorol, majd kiszámolja a régió 3D súlypontjának (centroidjának) távolságát a Low Poly csúcstól.
- **Statisztikai kiugrópont-szűrés:** A régiótávolságok átlagából ($\mu$) és szórásából ($\sigma$) képezett $\mu + k\sigma$ (csúszkával állítható) küszöb alapján zöld→piros skálán színezi a normál eltéréseket, a kiugró hibákat (outliereket) pedig **lilával** emeli ki.
- Az üres Voronoi-régióval rendelkező, kiugró tüskékhez külön megkeresi a legközelebbi High Poly pontot, hogy a hőtérkép és a Shrinkwrap is helyesen kezelje őket.

#### 11. Saját 8-adoló BVH / Ritka Octree Gyorsítóstruktúra (`BVH`)
- A naiv $O(N \cdot M)$ legközelebbi-pont keresés felgyorsítására egy saját, rekurzív **8-adoló térbeli fa** épül a Low Poly csúcspontokra (`BVH::BuildBVH`, `BVH::BuildNode`):
  - Minden csomópont szoros tengelypárhuzamos befoglaló dobozt (AABB: `minbound`, `maxbound`) kap.
  - A középpont mentén 8 oktánsba osztja a pontokat, az üres oktánsokat eldobja (ritka fa), és `<= leafsize` pontszámnál vagy maximális mélységnél (illetve `nonEmptyCount <= 1` esetén) levélként lezárja.
- **Keresés ágvágással (`BVH::BVHSearch`):** Négyzetes távolsággal dolgozik (csak a gyökérben von `std::sqrt`-ot), a gyerek-dobozokat a ponttól mért távolságuk szerint növekvő sorrendbe rendezi, és azonnal vág (*pruning*), amint egy doboz fala messzebb van az addigi legjobb találatnál.
- Az ImGui panelen a **`BVH gyorsitas (Octree)`** kapcsolóval élőben összevethető a `Simple` és a `BVH` futási ideje, a gyorsulási szorzóval együtt.

#### 12. Optimalizációs Algoritmusok és Kiértékelés (`MeshAnalyzer::shrinkwrap`, `relax`)
- **Shrinkwrap:** A Voronoi-távolságok alapján minden érintett Low Poly csúcsot a legközelebbi High Poly csúcsra húz rá.
- **Laplacian Relaxáció (`relax`):** A csúcsokat a szomszédaik 3D súlypontja felé interpolálja (`glm::mix`, állítható `factor`). Az ImGui-ban kapcsolható:
  - **Eredeti poligon-topológia mód:** a `-1`-es poligonlistából csak a valódi lapélek mentén gyűjti a szomszédokat (elkerülve a háromszögelés fantom-átlói okozta torzítást).
  - **Háromszögelt mód:** a GPU Index Buffer alapján simít (összehasonlító méréshez).
- **Iteratív Optimalizálás és Metrikák:** Egygombos `Relax + Shrinkwrap` ciklus (1–10 iteráció), színes Előtte/Utána százalékos és darabszám-eltérések (`Atlagos tavolsag`, `Szoras`, `Maximalis hiba`, `Outlier-ek szama`), valamint `Reset Low Poly` gomb az eredeti állapot visszaállításához.

#### 13. Topológiai Elemző (`MeshAnalyzer::analyzeTopology`)
- A `-1` elválasztós poligonlistából egy `std::map<int, int>` hisztogrammal meghatározza a Low Poly háló lapösszetételét (háromszögek, quadok, N-gonok száma), kiszűrve a 3 csúcsnál kisebb érvénytelen elemeket, és kiszámítja a színezett **`Quad-arany (%)`** metrikát.

#### 14. Automatizált Egységtesztelés (Google Test — 19/19 teszt) és Memóriabiztonság
A tesztek modulárisan, három fájlban szerveződnek a `VulkanTests` target alatt:
- **`tests/test_main.cpp` (6 teszt):** GTest környezet, hiányzó shader kivételkezelés, `RetopoApp` példányosítás, `QueueFamilyIndices`, `Vertex` hash/egyenlőség, kamera Pitch satu (Gimbal Lock védelem).
- **`tests/test_bvh.cpp` (6 teszt):** Üres bemenet, levél-határértékek, kocka 8-felé bontása pontvesztés nélkül, pontos sarokkeresés, valamint **200×200 véletlen ponton 100%-os Brute-Force ekvivalencia**.
- **`tests/test_meshanalyzer.cpp` (7 teszt):** `sigma` matematikai ellenőrzés, `simpledistance` BVH vs. Brute-Force statisztika- és hőtérképszín-egyezés, outlier-detektálás és lila színezés, Shrinkwrap hatékonyság, poligon- vs. háromszögelt Relax különbség, quad-/háromszög-megőrző OBJ export, valamint `analyzeTopology` validálás.
- **Memóriabiztonság:** macOS alatt `MallocStackLogging=1 leaks --atExit -- ./cmake-build-debug/Pro` futtatással és aktív Vulkan Validation Layerekkel igazoltan **`0 leaks for 0 total leaked bytes`** eredmény.

---

## ⚙️ Fordítás, Futtatás és Tesztelés

### Előfeltételek
- C++17 kompatibilis fordító (Clang / GCC / MSVC)
- CMake 3.20+
- Vulkan SDK (beleértve a `glslc` shader fordítót; macOS-en MoltenVK)

### CLion beállítása (Windows / macOS)
Mivel a futtatható állomány a `cmake-build-debug` mappában jön létre, a lefordított shaderek (`shaders/vert.spv`, `shaders/frag.spv`) viszont a projekt gyökérkönyvtárából töltődnek be:

1. Nyisd meg a **Run/Debug Configurations** menüt (*Edit Configurations...*).
2. Válaszd ki a **Pro** targetet, és állítsd a **Working directory** mezőt a **projekt gyökérkönyvtárára** (ahol a `CMakeLists.txt` és a `shaders/` mappa található).
3. Az egységtesztek futtatásához válassz a futtató-menüben **`VulkanTests`** profilt (19/19 teszt, GUI ablak nélkül fut le ~10 ms alatt).
4. Memóriaszivárgás ellenőrzéshez (macOS):
   ```bash
   MallocStackLogging=1 leaks --atExit -- ./cmake-build-debug/Pro
   ```
   *(A jelentéshez az alkalmazás saját ablakának bezáró gombjával lépj ki, hogy a `cleanup()` rendesen lefusson.)*

---

## 📁 Projekt Struktúra
```text
Pro/
 ├── CMakeLists.txt            # Multiplatform build konfiguráció, rögzített FetchContent verziók
 ├── README.md                 # Architektúra, funkciók és használati dokumentáció
 ├── main.cpp                  # Belépési pont (RetopoApp indítás)
 ├── modells/                  # Teszt .obj és .mtl modellek (High Poly / Low Poly)
 ├── shaders/
 │   ├── shader.vert           # GLSL Vertex Shader (MVP + View-Space pozíció átadás)
 │   └── shader.frag           # GLSL Fragment Shader (dFdx/dFdy normál + Blinn-Phong + Wireframe)
 ├── src/
 │   ├── RetopoApp.cpp/h       # Alkalmazás mag (Fő ciklus, ImGui UI, Kamera, NFD, Slot kezelés)
 │   ├── VulkanContext.cpp/h   # Vulkan inicializálás, Validation Layers, Swapchain
 │   ├── ResourceManager.cpp/h # Poligon-megőrző OBJ I/O, Fan Triangulation, Vulkan Bufferek, VRAM mérés
 │   ├── Renderer.cpp/h        # Renderelési ciklus, Command Bufferek, Szinkronizáció
 │   ├── Pipeline.cpp/h        # Solid és Wireframe Graphics Pipeline, Shader modulok
 │   ├── VulkanUtils.cpp/h     # Vulkan segédfüggvények (Memóriatípusok, Image/Buffer műveletek)
 │   ├── MeshAnalyzer.cpp/h    # Voronoi-elemzés, szórás, hőtérkép, Shrinkwrap, Relax, Topológia-elemző
 │   ├── BVH.cpp/h             # Saját 8-adoló BVH / Ritka Octree építés és keresés (pruning)
 │   └── Vertex.h              # Vertex adatstruktúra (GLM), Vulkan attribútumok és std::hash
 └── tests/
     ├── test_main.cpp         # Alap-, Pipeline-, Kamera- és Vertex-tesztek (6 teszt)
     ├── test_bvh.cpp          # BVH/Octree építés és Brute-Force ekvivalencia tesztek (6 teszt)
     └── test_meshanalyzer.cpp # MeshAnalyzer, Relax, Topológia és Quad-OBJ export tesztek (7 teszt)
```
