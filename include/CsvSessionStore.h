#pragma once
#include <fstream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>
#include <filesystem>
#include "ISessionStore.h"
#include "Shot.h"
#include "Tag.h"

// Single Responsibility: persists and restores session state as CSV.
// CSV format: filename,tag,timestamp  (header on row 1)
//
// Save strategy: write to a temp file first, then atomically rename over the
// real session file. This prevents a partially-written (corrupt) session if
// the process is killed mid-write.
class CsvSessionStore : public ISessionStore {
public:
    explicit CsvSessionStore(std::string sessionFilePath)
        : m_sessionFile(std::move(sessionFilePath))
        , m_tempFile(m_sessionFile + ".tmp")
    {}

    bool save(const std::vector<Shot>& shots) const override {
        // Write to .tmp first
        {
            std::ofstream file(m_tempFile, std::ios::trunc);
            if (!file.is_open()) return false;

            file << "filename,tag,timestamp\n";
            for (const auto& shot : shots) {
                file << shot.filename << ","
                     << tagToString(shot.tag) << ","
                     << shot.timestamp << "\n";
            }
            if (!file.good()) return false;
        } // file flushed & closed here

        // Atomic rename: if rename fails the .tmp file still holds the data
        std::error_code ec;
        std::filesystem::rename(m_tempFile, m_sessionFile, ec);
        return !ec;
    }

    bool load(std::vector<Shot>& shots) const override {
        std::ifstream file(m_sessionFile);
        if (!file.is_open()) return false;

        // Build an O(1) index: filename → position in shots vector
        std::unordered_map<std::string, std::size_t> index;
        index.reserve(shots.size());
        for (std::size_t i = 0; i < shots.size(); ++i) {
            index[shots[i].filename] = i;
        }

        std::string line;
        std::getline(file, line); // skip header row

        while (std::getline(file, line)) {
            if (line.empty()) continue;
            std::istringstream ss(line);
            std::string filename, tagStr, timestamp;

            if (!std::getline(ss, filename,  ',')) continue;
            if (!std::getline(ss, tagStr,    ',')) continue;
            if (!std::getline(ss, timestamp, ',')) timestamp = "";

            Tag tag = parseTag(tagStr);

            auto it = index.find(filename);
            if (it != index.end()) {
                shots[it->second].tag       = tag;
                shots[it->second].timestamp = timestamp;
            }
            // Unrecognised filename (file renamed/deleted) — silently skip
        }
        return true;
    }

    bool sessionExists() const override {
        return std::filesystem::exists(m_sessionFile);
    }

private:
    std::string m_sessionFile;
    std::string m_tempFile;

    // Centralised string→Tag mapping. Mirrors tagToString() in Tag.h.
    // Kept private here so callers never need to know the raw strings.
    static Tag parseTag(const std::string& s) {
        if (s == "KEEP")   return Tag::Keep;
        if (s == "REJECT") return Tag::Reject;
        if (s == "MAYBE")  return Tag::Maybe;
        return Tag::Untagged;
    }
};