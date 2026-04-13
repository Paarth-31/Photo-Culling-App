#pragma once
#include <fstream>
#include <iomanip>
#include <string>
#include <vector>
#include "IReportExporter.h"
#include "Shot.h"
#include "Tag.h"

// Single Responsibility: exports the final cull report as CSV.
// OCP: new formats (JSON, HTML) → new class, this one unchanged.
class CsvReportExporter : public IReportExporter {
public:
    bool exportReport(const std::vector<Shot>& shots, const std::string& outputPath) const override {
        std::ofstream file(outputPath, std::ios::trunc);
        if (!file.is_open()) return false;
        // Header — compatible with Lightroom import CSV expectations
        file << "Filename,Decision,Tagged At\n";

        for (const auto& shot : shots) {
            file << shot.filename << "," << tagToString(shot.tag) << "," << shot.timestamp << "\n";
        }
        return file.good();
    }
    std::string formatName() const override { return "CSV (Lightroom-compatible)"; }
};