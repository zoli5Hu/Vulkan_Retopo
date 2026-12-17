#version 450

// Ezt az adatot kaptuk a Vertex Shadertől
layout(location = 0) in vec3 fragColor;
layout(location = 1) in vec3 fragViewPos;

// Ez lesz a végleges pixel színe a képernyőn (RGBA)
layout(location = 0) out vec4 outColor;

void main() {
    // 1. Lap normálvektorának számítása hardveres deriváltakkal (dFdx / dFdy)
    vec3 tangentX = dFdx(fragViewPos); // 1 pixel jobbra lépve a 3D felületen
    vec3 tangentY = dFdy(fragViewPos); // 1 pixel lefelé lépve a 3D felületen
    vec3 rawNormal = cross(tangentX, tangentY);

    // Védelem Wireframe módhoz (1px vonalon a keresztszorzat ~0 lehet)
    if (length(rawNormal) < 1e-6) {
        outColor = vec4(fragColor, 1.0);
        return;
    }

    vec3 surfaceNormal = normalize(rawNormal);
    vec3 dirToCamera = normalize(-fragViewPos); // View-Space-ben a kamera az (0,0,0) origóban van
    if (dot(surfaceNormal, dirToCamera) < 0.0) {
        surfaceNormal = -surfaceNormal; // A normál mindig a kamera felé nézzen
    }

    // 2. Blinn-Phong stúdió megvilágítás (kamera mellől, enyhén jobbról-felülről)
    vec3 dirToLight = normalize(vec3(0.4, 0.7, 1.0));
    vec3 halfwayDir = normalize(dirToLight + dirToCamera); // Fény és kamera közötti félúti vektor

    float ambient  = 0.22;
    float diffuse  = 0.78 * max(dot(surfaceNormal, dirToLight), 0.0);
    float specular = 0.25 * pow(max(dot(surfaceNormal, halfwayDir), 0.0), 32.0);

    vec3 finalColor = (ambient + diffuse) * fragColor + specular * vec3(1.0);
    outColor = vec4(clamp(finalColor, 0.0, 1.0), 1.0);
}