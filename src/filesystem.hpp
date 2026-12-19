#pragma once

// Platform-specific directory scanning and accessory file operations.

// =============================================================================================
//  Platform-specific directory scanning and accessory file operations.
// =============================================================================================
// Path separator differs per platform: Windows paths use backslashes, Android/POSIX use forward
// slashes. Every place in this file that joins path segments uses this instead of a literal.
#if defined(GEODE_IS_WINDOWS)
static const char* const PATH_SEP = "\\";
#else
static const char* const PATH_SEP = "/";
#endif

namespace winfs {

#if defined(GEODE_IS_WINDOWS)

    inline bool dirExists(std::string const& path) {
        DWORD attr = GetFileAttributesA(path.c_str());
        return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY);
    }

    inline bool fileExists(std::string const& path) {
        DWORD attr = GetFileAttributesA(path.c_str());
        return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY);
    }

    inline void makeDir(std::string const& path) {
        CreateDirectoryA(path.c_str(), nullptr);
    }

    // Returns the names (not full paths) of subdirectories directly inside `path`.
    inline std::vector<std::string> listSubdirs(std::string const& path) {
        std::vector<std::string> out;
        std::string pattern = path + "\\*";
        WIN32_FIND_DATAA data;
        HANDLE h = FindFirstFileA(pattern.c_str(), &data);
        if (h == INVALID_HANDLE_VALUE) return out;
        do {
            std::string name = data.cFileName;
            if (name == "." || name == "..") continue;
            if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                out.push_back(name);
            }
        } while (FindNextFileA(h, &data));
        FindClose(h);
        return out;
    }

    // Returns the file names (not full paths) directly inside `path`.
    inline std::vector<std::string> listFiles(std::string const& path) {
        std::vector<std::string> out;
        std::string pattern = path + "\\*";
        WIN32_FIND_DATAA data;
        HANDLE h = FindFirstFileA(pattern.c_str(), &data);
        if (h == INVALID_HANDLE_VALUE) return out;
        do {
            std::string name = data.cFileName;
            if (name == "." || name == "..") continue;
            if (!(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                out.push_back(name);
            }
        } while (FindNextFileA(h, &data));
        FindClose(h);
        return out;
    }

#else // Android and other POSIX platforms use dirent.h and sys/stat.h.

    inline bool dirExists(std::string const& path) {
        struct stat st{};
        if (stat(path.c_str(), &st) != 0) return false;
        return S_ISDIR(st.st_mode);
    }

    inline bool fileExists(std::string const& path) {
        struct stat st{};
        if (stat(path.c_str(), &st) != 0) return false;
        return S_ISREG(st.st_mode);
    }

    inline void makeDir(std::string const& path) {
        mkdir(path.c_str(), 0755);
    }

    inline std::vector<std::string> listSubdirs(std::string const& path) {
        std::vector<std::string> out;
        DIR* dir = opendir(path.c_str());
        if (!dir) return out;
        struct dirent* entry;
        while ((entry = readdir(dir)) != nullptr) {
            std::string name = entry->d_name;
            if (name == "." || name == "..") continue;
            std::string full = path + "/" + name;
            struct stat st{};
            if (stat(full.c_str(), &st) == 0 && S_ISDIR(st.st_mode)) {
                out.push_back(name);
            }
        }
        closedir(dir);
        return out;
    }

    inline std::vector<std::string> listFiles(std::string const& path) {
        std::vector<std::string> out;
        DIR* dir = opendir(path.c_str());
        if (!dir) return out;
        struct dirent* entry;
        while ((entry = readdir(dir)) != nullptr) {
            std::string name = entry->d_name;
            if (name == "." || name == "..") continue;
            std::string full = path + "/" + name;
            struct stat st{};
            if (stat(full.c_str(), &st) == 0 && S_ISREG(st.st_mode)) {
                out.push_back(name);
            }
        }
        closedir(dir);
        return out;
    }

#endif
    // Portable recursive copy helpers used by the in-game "Add Folder" importer.
    // We intentionally copy into the mod save directory so imported accessories survive
    // GDPS Switcher changes and do not depend on Android's game-directory permissions.
    inline bool makeDirsRecursive(std::string const& path) {
        if (path.empty() || dirExists(path)) return true;
        auto pos = path.find_last_of("/\\");
        if (pos != std::string::npos) {
            std::string parent = path.substr(0, pos);
            if (!parent.empty() && !dirExists(parent) && !makeDirsRecursive(parent)) return false;
        }
#if defined(GEODE_IS_WINDOWS)
        return CreateDirectoryA(path.c_str(), nullptr) || dirExists(path);
#else
        return mkdir(path.c_str(), 0755) == 0 || dirExists(path);
#endif
    }

    inline bool copyFile(std::string const& src, std::string const& dst) {
        std::ifstream in(src, std::ios::binary);
        if (!in) return false;
        auto slash = dst.find_last_of("/\\");
        if (slash != std::string::npos && !makeDirsRecursive(dst.substr(0, slash))) return false;
        std::ofstream out(dst, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        out << in.rdbuf();
        return in.good() || in.eof();
    }

    inline bool copyTree(std::string const& src, std::string const& dst) {
        if (!dirExists(src)) return false;
        if (!makeDirsRecursive(dst)) return false;
        for (auto const& fileName : listFiles(src)) {
            if (!copyFile(src + PATH_SEP + fileName, dst + PATH_SEP + fileName)) return false;
        }
        for (auto const& dirName : listSubdirs(src)) {
            if (!copyTree(src + PATH_SEP + dirName, dst + PATH_SEP + dirName)) return false;
        }
        return true;
    }

    // Remove a temporary directory recursively after ZIP import.
    inline bool removeTree(std::string const& path) {
        if (!dirExists(path)) return true;
        for (auto const& fileName : listFiles(path)) {
            std::string full = path + PATH_SEP + fileName;
#if defined(GEODE_IS_WINDOWS)
            if (!DeleteFileA(full.c_str())) return false;
#else
            if (std::remove(full.c_str()) != 0) return false;
#endif
        }
        for (auto const& dirName : listSubdirs(path)) {
            if (!removeTree(path + PATH_SEP + dirName)) return false;
        }
#if defined(GEODE_IS_WINDOWS)
        return RemoveDirectoryA(path.c_str()) != 0;
#else
        return rmdir(path.c_str()) == 0;
#endif
    }

    inline bool containsPngRecursive(std::string const& path) {
        for (auto const& fileName : listFiles(path)) {
            std::string n = fileName;
            std::transform(n.begin(), n.end(), n.begin(), [](unsigned char c) { return (char)std::tolower(c); });
            if (n.size() >= 4 && n.substr(n.size() - 4) == ".png") return true;
        }
        for (auto const& dirName : listSubdirs(path)) {
            if (containsPngRecursive(path + PATH_SEP + dirName)) return true;
        }
        return false;
    }

    inline std::string baseName(std::string const& path) {
        if (path.empty()) return "Accessory";
        size_t end = path.size();
        while (end > 0 && (path[end - 1] == '/' || path[end - 1] == '\\')) --end;
        size_t pos = path.find_last_of("/\\", end == 0 ? 0 : end - 1);
        if (pos == std::string::npos) return path.substr(0, end);
        return path.substr(pos + 1, end - pos - 1);
    }

}

