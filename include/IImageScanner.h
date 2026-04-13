#pragma once
#include <vector>
#include <string>

// Dependency Inversion: CullingSession depends on this interface, not on std::filesystem directly — making it easily testable/mockable.
class IImageScanner {
public:
    virtual ~IImageScanner() = default;

    // Returns sorted list of image filenames found in the given directory
    virtual std::vector<std::string> scan(const std::string& directory) const = 0;
};