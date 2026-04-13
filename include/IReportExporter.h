#pragma once
#include <vector>
#include <string>
#include "Shot.h"

// Open/Closed Principle: add new export formats (JSON, HTML) without touching existing code — just implement this interface.
class IReportExporter {
public:
    virtual ~IReportExporter() = default;
    // Export the final tagged shot list to the given output path
    virtual bool exportReport(const std::vector<Shot>& shots, const std::string& outputPath) const = 0;
    // Human-readable description of the format (for UI messages)
    virtual std::string formatName() const = 0;
};