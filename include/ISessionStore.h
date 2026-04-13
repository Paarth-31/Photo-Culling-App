#pragma once
#include <vector>
#include <string>
#include "Shot.h"

// Interface (ISP + DIP): any storage backend must implement this.
// Concrete classes: CsvSessionStore, CsvReportExporter — each has one job.
class ISessionStore {
public:
    virtual ~ISessionStore() = default;
    // Save full session state (called after every tag change)
    virtual bool save(const std::vector<Shot>& shots) const = 0;
    // Load previously saved session — returns false if none exists
    virtual bool load(std::vector<Shot>& shots) const = 0;
    // True if a saved session exists on disk
    virtual bool sessionExists() const = 0;
};