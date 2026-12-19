#pragma once

// Accessory configuration and scanned-file data structures.

struct AccessoryPartConfig {
    bool enabled = false;
    float x = 0.f;
    float y = 0.f;
    float scale = 1.f;
    float rotation = 0.f; // degrees, relative to the icon's own rotation
    bool front = true; // true = in front of icon, false = behind
    bool lockRotation = false; // true = keep this part upright on screen instead of rotating with the player
};

// What we found on disk for one "part" (either Accessories/<folder>/<part>/ when part-subfolders
// exist, or Accessories/<folder>/ itself when they don't). We store the *exact* matched file path
// for each suffix, rather than reconstructing a filename later — the part folder's own name has
// no fixed relationship to the actual PNG filenames inside it (they might be "p1.png", or
// "crown1_p1.png", or anything else that merely *ends with* the right suffix).
struct AccessoryPartFiles {
    std::string name;         // display name = the part's own folder name
    std::string fullPath;     // full path to the folder that directly contains this part's PNGs
    std::string selfColorPath;
    std::string p1Path;
    std::string p2Path;
    std::string linePath;
    std::string glowPath;

    bool hasSelfColor() const { return !selfColorPath.empty(); }
    bool hasP1() const { return !p1Path.empty(); }
    bool hasP2() const { return !p2Path.empty(); }
    bool hasLine() const { return !linePath.empty(); }
    bool hasGlow() const { return !glowPath.empty(); }
    bool hasAnyFile() const { return hasSelfColor() || hasP1() || hasP2() || hasLine() || hasGlow(); }
};

// One top-level accessory (e.g. "crown"), containing multiple parts.
struct AccessoryFolder {
    std::string name;
    std::string fullPath;
    std::vector<AccessoryPartFiles> parts;
};

