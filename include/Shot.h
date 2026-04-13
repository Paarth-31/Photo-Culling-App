#pragma once
#include<string>
#include "Tag.h"

// Single Responsibility: pure data holder for one photo entry.
// Invariant: filename is set at construction and never mutated.
// Note: filenames containing commas will corrupt the CSV output — the
// CsvSessionStore escapes none. Acceptable for typical camera-generated
// filenames (DSC_0001.jpg); document the limitation rather than over-engineer.

struct Shot{
    std::string filename; // e.g. DSC_0042.jpg — set once, never changed
    Tag tag = Tag::Untagged;
    std::string timestamp; //ISO-8601 string, populated when tagged
    // Default-constructed Shot is intentionally invalid (empty filename).
    // Only the scanner should construct Shots.
    Shot() = default;

    explicit Shot(std::string filename, Tag tag=Tag::Untagged, std::string timestamp="")
    :filename(std::move(filename))
    , tag(tag)
    , timestamp(std::move(timestamp))
    {}

    [[nodiscard]] bool isTagged() const {return tag!=Tag::Untagged;}
};