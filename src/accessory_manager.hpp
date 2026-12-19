#pragma once

// AccessoryManager: accessory discovery and settings persistence.

// =============================================================================================
//  AccessoryManager — singleton: disk scanning + settings persistence
// =============================================================================================
class AccessoryManager {
protected:
    std::vector<AccessoryFolder> m_folders;

    // settings[playerKey][modeKey][folderName]        -> folder visible?
    std::map<std::string, std::map<std::string, std::map<std::string, bool>>> m_folderVisible;
    // settings[playerKey][modeKey][folderName][partName] -> part config
    std::map<std::string, std::map<std::string, std::map<std::string, std::map<std::string, AccessoryPartConfig>>>> m_partConfig;

public:
    static AccessoryManager* get() {
        static AccessoryManager instance;
        return &instance;
    }

    std::string accessoriesRoot() {
        // The mod save directory is the canonical library. Imported folders are stored here,
        // so the same accessories work on Windows and Android and survive GDPS Switcher.
        return (Mod::get()->getSaveDir() / "Accessories").string();
    }

    std::string legacyAccessoriesRoot() {
        // Keep supporting the old PC layout next to GeometryDash.exe.
        return dirs::getGameDir().string() + PATH_SEP + "Accessories";
    }

    static std::string uniqueImportPath(std::string const& root, std::string name) {
        if (name.empty()) name = "Accessory";
        std::string candidate = root + PATH_SEP + name;
        if (!winfs::dirExists(candidate)) return candidate;
        for (int i = 2; i < 10000; ++i) {
            candidate = root + PATH_SEP + name + "_" + std::to_string(i);
            if (!winfs::dirExists(candidate)) return candidate;
        }
        return {};
    }

    bool importAccessoryFolder(std::string const& sourcePath, std::string& importedName, std::string& error) {
        ensureRootExists();
        if (!winfs::dirExists(sourcePath)) {
            error = "Selected item is not a folder.";
            return false;
        }
        if (!winfs::containsPngRecursive(sourcePath)) {
            error = "The selected folder does not contain any PNG files.";
            return false;
        }

        std::string name = winfs::baseName(sourcePath);
        std::string destination = uniqueImportPath(accessoriesRoot(), name);
        if (destination.empty()) {
            error = "Could not create a unique accessory folder.";
            return false;
        }
        if (!winfs::copyTree(sourcePath, destination)) {
            error = "Could not copy the accessory files.";
            return false;
        }
        importedName = winfs::baseName(destination);
        return true;
    }

    // Import an accessory packaged as a ZIP archive. Archives may either contain one
    // top-level accessory folder or the accessory files directly at their root.
    bool importAccessoryZip(std::string const& zipPath, std::string& importedName, std::string& error) {
        ensureRootExists();
        if (!winfs::fileExists(zipPath)) {
            error = "Selected ZIP file does not exist.";
            return false;
        }

        std::string name = winfs::baseName(zipPath);
        auto dot = name.find_last_of('.');
        if (dot != std::string::npos) name = name.substr(0, dot);
        if (name.empty()) name = "Accessory";

        std::string tempPath = uniqueImportPath(accessoriesRoot(), "__import_" + name);
        if (tempPath.empty() || !winfs::makeDirsRecursive(tempPath)) {
            error = "Could not create temporary import directory.";
            return false;
        }

        auto unzipResult = geode::utils::file::Unzip::intoDir(
            asp::fs::Path(zipPath), asp::fs::Path(tempPath)
        );
        if (!unzipResult.isOk()) {
            winfs::removeTree(tempPath);
            error = "Could not extract ZIP archive.";
            return false;
        }

        // Most accessory packs are wrapped in a single named folder. If so, use that
        // folder as the accessory root; otherwise use the archive root itself.
        std::string sourcePath = tempPath;
        auto subdirs = winfs::listSubdirs(tempPath);
        if (subdirs.size() == 1) {
            std::string nested = tempPath + PATH_SEP + subdirs.front();
            if (winfs::containsPngRecursive(nested)) sourcePath = nested;
        }

        if (!winfs::containsPngRecursive(sourcePath)) {
            winfs::removeTree(tempPath);
            error = "The ZIP archive does not contain any PNG files.";
            return false;
        }

        std::string destination = uniqueImportPath(accessoriesRoot(), name);
        if (destination.empty() || !winfs::copyTree(sourcePath, destination)) {
            winfs::removeTree(tempPath);
            error = "Could not copy the accessory from the ZIP archive.";
            return false;
        }

        winfs::removeTree(tempPath);
        importedName = winfs::baseName(destination);
        return true;
    }

    // Export one installed accessory folder as a portable ZIP archive.
    bool exportAccessoryZip(std::string const& folderName, std::string const& zipPath, std::string& error) {
        auto folderIt = std::find_if(m_folders.begin(), m_folders.end(), [&](AccessoryFolder const& folder) {
            return folder.name == folderName;
        });
        if (folderIt == m_folders.end() || !winfs::dirExists(folderIt->fullPath)) {
            error = "Accessory folder was not found.";
            return false;
        }

        auto zipResult = geode::utils::file::Zip::create(asp::fs::Path(zipPath));
        if (!zipResult.isOk()) {
            error = "Could not create ZIP file.";
            return false;
        }
        // Zip is move-only in Geode 6.1.0, so move it out of Result instead of copying.
        auto zip = std::move(zipResult).unwrap();
        auto addResult = zip.addAllFrom(asp::fs::Path(folderIt->fullPath));
        if (!addResult.isOk()) {
            error = "Could not add accessory files to ZIP.";
            return false;
        }
        return true;
    }

    std::string settingsPath() {
        return (Mod::get()->getSaveDir() / "accessories_settings.json").string();
    }

    void ensureRootExists() {
        if (!winfs::dirExists(accessoriesRoot())) {
            log::info("Accessories: root folder didn't exist yet, creating it at: {}", accessoriesRoot());
            winfs::makeDir(accessoriesRoot());
        }
    }

    static std::string lower(std::string s) {
        for (auto& c : s) c = (char)tolower((unsigned char)c);
        return s;
    }

    // Scans one folder (either a part-subfolder, or the accessory folder itself when there are
    // no part-subfolders) and classifies every .png inside it by suffix. Matches BOTH naming
    // conventions: "anything_p1.png" (prefixed) and plain "p1.png" (no prefix at all) — same for
    // p2 / line / glow / selfcolor. A .png that matches none of those is treated as the
    // self-colored base layer, so a single unlabeled image "just works" too.
    static AccessoryPartFiles scanOnePart(std::string const& name, std::string const& fullPath) {
        AccessoryPartFiles part;
        part.name = name;
        part.fullPath = fullPath;

        auto files = winfs::listFiles(fullPath);
        int pngCount = 0;

        for (auto const& fileName : files) {
            std::string lowerName = lower(fileName);
            if (lowerName.size() < 4 || lowerName.substr(lowerName.size() - 4) != ".png") continue;
            pngCount++;
            std::string base = lowerName.substr(0, lowerName.size() - 4); // strip ".png"
            std::string fullFilePath = fullPath + PATH_SEP + fileName;

            if (base == "p1" || endsWith(base, "_p1")) part.p1Path = fullFilePath;
            else if (base == "p2" || endsWith(base, "_p2")) part.p2Path = fullFilePath;
            else if (base == "line" || endsWith(base, "_line")) part.linePath = fullFilePath;
            else if (base == "glow" || endsWith(base, "_glow")) part.glowPath = fullFilePath;
            else if (base == "selfcolor" || endsWith(base, "_selfcolor")) part.selfColorPath = fullFilePath;
            else part.selfColorPath = fullFilePath; // unrecognized name -> treat as the base layer
        }

        if (pngCount == 0) {
            log::warn("Accessories: no .png files found in: {}", fullPath);
        } else {
            log::info("Accessories: part '{}' -> {} ({} png file(s): selfcolor={} p1={} p2={} line={} glow={})",
                name, fullPath, pngCount,
                part.hasSelfColor(), part.hasP1(), part.hasP2(), part.hasLine(), part.hasGlow());
        }

        return part;
    }

    // Scans Accessories/<folder>/<part>/*.png. If a folder has no part-subfolders at all, the
    // folder itself is scanned as a single implicit part (its PNGs sit directly inside it).
    void scanAccessories() {
        m_folders.clear();
        ensureRootExists();

        // Scan the stable imported library first, then the legacy PC folder.
        // If both contain an accessory with the same name, the imported copy wins.
        std::vector<std::string> roots;
        roots.push_back(accessoriesRoot());
        std::string legacy = legacyAccessoriesRoot();
        if (legacy != roots.front() && winfs::dirExists(legacy)) roots.push_back(legacy);

        std::vector<std::string> seenNames;
        for (auto const& root : roots) {
            auto topLevelFolders = winfs::listSubdirs(root);
            for (auto const& folderName : topLevelFolders) {
                if (std::find(seenNames.begin(), seenNames.end(), folderName) != seenNames.end()) continue;
                seenNames.push_back(folderName);

                AccessoryFolder folder;
                folder.name = folderName;
                folder.fullPath = root + PATH_SEP + folderName;

                auto partSubdirs = winfs::listSubdirs(folder.fullPath);
                if (partSubdirs.empty()) {
                    AccessoryPartFiles part = scanOnePart(folderName, folder.fullPath);
                    if (part.hasAnyFile()) folder.parts.push_back(part);
                } else {
                    for (auto const& partName : partSubdirs) {
                        AccessoryPartFiles part = scanOnePart(partName, folder.fullPath + PATH_SEP + partName);
                        if (part.hasAnyFile()) folder.parts.push_back(part);
                    }
                }

                for (auto& part : folder.parts) {
                    loadOrCreatePartFile(folder.name, part);
                }
                if (!folder.parts.empty()) m_folders.push_back(folder);
            }
        }

        if (m_folders.empty()) {
            log::warn("Accessories: no accessory folders found. Use the Add Folder button or put folders in Accessories/.");
        }
    }

    static bool endsWith(std::string const& s, std::string const& suffix) {
        if (suffix.size() > s.size()) return false;
        return s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
    }

    std::vector<AccessoryFolder>& folders() { return m_folders; }

    // ---------------------------------------------------------------------------------------
    //  Settings accessors
    // ---------------------------------------------------------------------------------------
    static std::string playerKey(int playerIndex) {
        return playerIndex == 2 ? "player2" : "player1";
    }

    bool isFolderVisible(int playerIndex, std::string const& mode, std::string const& folder) {
        auto& m = m_folderVisible[playerKey(playerIndex)][mode];
        auto it = m.find(folder);
        if (it == m.end()) return false;
        return it->second;
    }

    void setFolderVisible(int playerIndex, std::string const& mode, std::string const& folder, bool visible) {
        m_folderVisible[playerKey(playerIndex)][mode][folder] = visible;
    }

    AccessoryPartConfig& partConfig(int playerIndex, std::string const& mode, std::string const& folder, std::string const& part) {
        return m_partConfig[playerKey(playerIndex)][mode][folder][part];
    }

    // ---------------------------------------------------------------------------------------
    //  Persistence
    // ---------------------------------------------------------------------------------------
    // Folder-visibility (a per-folder ON/OFF master switch) stays in the mod's own central
    // settings file — it's not naturally "owned" by any single accessory file. Everything else
    // per PART — enabled, x, y, scale, rotation, front — instead lives in a small JSON file
    // sitting right next to that part's own PNGs (see loadOrCreatePartFile/savePartFile below),
    // so an accessory folder is fully self-contained: copy it to another install and its saved
    // position/scale/etc. comes with it.
    void load() {
        std::string path = settingsPath();
        std::ifstream f(path, std::ios::binary);
        if (!f.is_open()) return;
        std::ostringstream ss;
        ss << f.rdbuf();
        auto root = tjson::parse(ss.str());
        if (root.type != tjson::Value::Type::Object) return;

        for (auto const& [pKey, pVal] : root.obj) {
            if (pVal.type != tjson::Value::Type::Object) continue;
            for (auto const& [modeKey, modeVal] : pVal.obj) {
                if (modeVal.type != tjson::Value::Type::Object) continue;
                for (auto const& [folderName, folderVal] : modeVal.obj) {
                    bool visible = false;
                    if (folderVal.type == tjson::Value::Type::Bool) {
                        visible = folderVal.bl; // current schema: folder name -> bool directly
                    } else if (folderVal.has("visible")) {
                        visible = folderVal.obj.at("visible").asBool(false); // older file, still readable
                    }
                    m_folderVisible[pKey][modeKey][folderName] = visible;
                }
            }
        }
    }

    void save() {
        tjson::Value root = tjson::Value::makeObject();
        for (auto const& [pKey, modes] : m_folderVisible) {
            for (auto const& [modeKey, folders] : modes) {
                for (auto const& [folderName, visible] : folders) {
                    root[pKey][modeKey][folderName] = tjson::Value::makeBool(visible);
                }
            }
        }
        std::ofstream f(settingsPath(), std::ios::binary | std::ios::trunc);
        if (f.is_open()) f << tjson::dump(root);

        // Also flush every part's own file (cheap — these are tiny, and this only runs when the
        // user actually changes something in the editor, not every frame).
        for (auto& folder : m_folders) {
            for (auto& part : folder.parts) {
                savePartFile(folder.name, part);
            }
        }
    }

    std::string partConfigFilePath(AccessoryPartFiles const& part) const {
        return part.fullPath + PATH_SEP + "accessory.json";
    }

    // Reads <part folder>/accessory.json into m_partConfig for every player/mode it defines. If
    // the file doesn't exist yet, creates an empty one immediately, so it's visible on disk
    // right away rather than only appearing after the first edit.
    void loadOrCreatePartFile(std::string const& folderName, AccessoryPartFiles const& part) {
        std::string path = partConfigFilePath(part);

        if (!winfs::fileExists(path)) {
            std::ofstream f(path, std::ios::binary | std::ios::trunc);
            if (f.is_open()) f << "{}";
            return;
        }

        std::ifstream f(path, std::ios::binary);
        if (!f.is_open()) return;
        std::ostringstream ss;
        ss << f.rdbuf();
        auto root = tjson::parse(ss.str());
        if (root.type != tjson::Value::Type::Object) return;

        for (auto const& [pKey, pVal] : root.obj) {
            if (pVal.type != tjson::Value::Type::Object) continue;
            for (auto const& [modeKey, cfgVal] : pVal.obj) {
                if (cfgVal.type != tjson::Value::Type::Object) continue;
                AccessoryPartConfig cfg;
                cfg.enabled = cfgVal.has("enabled") ? cfgVal.obj.at("enabled").asBool(false) : false;
                cfg.x = cfgVal.has("x") ? (float)cfgVal.obj.at("x").asNumber(0.0) : 0.f;
                cfg.y = cfgVal.has("y") ? (float)cfgVal.obj.at("y").asNumber(0.0) : 0.f;
                cfg.scale = cfgVal.has("scale") ? (float)cfgVal.obj.at("scale").asNumber(1.0) : 1.f;
                cfg.rotation = cfgVal.has("rotation") ? (float)cfgVal.obj.at("rotation").asNumber(0.0) : 0.f;
                cfg.front = cfgVal.has("front") ? cfgVal.obj.at("front").asBool(true) : true;
                cfg.lockRotation = cfgVal.has("lockRotation") ? cfgVal.obj.at("lockRotation").asBool(false) : false;
                m_partConfig[pKey][modeKey][folderName][part.name] = cfg;
            }
        }
    }

    // Writes <part folder>/accessory.json from whatever is currently in m_partConfig for this
    // folder+part, across every player/mode combination that has ever been touched.
    void savePartFile(std::string const& folderName, AccessoryPartFiles const& part) {
        tjson::Value root = tjson::Value::makeObject();
        for (auto const& [pKey, modes] : m_partConfig) {
            for (auto const& [modeKey, folders] : modes) {
                auto fIt = folders.find(folderName);
                if (fIt == folders.end()) continue;
                auto pIt = fIt->second.find(part.name);
                if (pIt == fIt->second.end()) continue;
                auto const& cfg = pIt->second;
                auto& cfgObj = root[pKey][modeKey];
                cfgObj["enabled"] = tjson::Value::makeBool(cfg.enabled);
                cfgObj["x"] = tjson::Value::makeNumber(cfg.x);
                cfgObj["y"] = tjson::Value::makeNumber(cfg.y);
                cfgObj["scale"] = tjson::Value::makeNumber(cfg.scale);
                cfgObj["rotation"] = tjson::Value::makeNumber(cfg.rotation);
                cfgObj["front"] = tjson::Value::makeBool(cfg.front);
                cfgObj["lockRotation"] = tjson::Value::makeBool(cfg.lockRotation);
            }
        }
        std::ofstream f(partConfigFilePath(part), std::ios::binary | std::ios::trunc);
        if (f.is_open()) f << tjson::dump(root);
    }
};
