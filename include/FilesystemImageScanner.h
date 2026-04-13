#pragma once
#include <algorithm>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <unordered_set>
#include <vector>
#include "IImageScanner.h"

// Single Responsibility: scans a directory for recognised image files.
// LSP: substitutable anywhere IImageScanner is expected.
//
// Returns an empty vector if:
//   - the path does not exist or is not a directory
//   - the directory contains no supported image files
//   - the directory is unreadable (permission error)
// Callers treat an empty result as a fatal condition.
class FilesystemImageScanner : public IImageScanner {
public:
    std::vector<std::string> scan(const std::string& directory) const override {
        namespace fs = std::filesystem;

        // unordered_set: O(1) average lookup vs O(log n) for std::set
        static const std::unordered_set<std::string> validExtensions {
            ".jpg", ".jpeg", ".png", ".bmp",
            ".tiff", ".tif", ".raw",
            ".cr2", ".cr3", ".nef", ".arw", ".dng"
        };

        std::vector<std::string> result;

        if (!fs::exists(directory) || !fs::is_directory(directory)) return result; // empty — bad path

        try {
            for (const auto& entry : fs::directory_iterator(directory)) {
                if (!entry.is_regular_file()) continue;

                std::string ext = entry.path().extension().string();
                // Normalise extension to lowercase for case-insensitive matching
                std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c){ return static_cast<char>(::tolower(c)); });

                if (validExtensions.count(ext)) result.push_back(entry.path().filename().string());
            }
        }
        catch (const fs::filesystem_error&) {return {};} // unreadable directory — return empty, let caller handle

        // Sort alphabetically for a stable, consistent cull order
        std::sort(result.begin(), result.end());
        return result;
    }
};