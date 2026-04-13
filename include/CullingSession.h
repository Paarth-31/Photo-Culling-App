#pragma once
#include <algorithm>
#include <string>
#include <utility>
#include <vector>
#include "IImageScanner.h"
#include "IReportExporter.h"
#include "ISessionStore.h"
#include "Shot.h"
#include "Tag.h"
#include "UndoStack.h"
#include "DateTime.h"

// Single Responsibility: manages the full lifecycle of one culling session.
// Dependency Inversion: accepts interface references — never touches filesystem
// or I/O streams directly.
class CullingSession {
public:
    using UndoEntry = std::pair<std::size_t, Tag>; // (shotIndex, previousTag)

    CullingSession(std::string      directory,
                   IImageScanner&   scanner,
                   ISessionStore&   store,
                   IReportExporter& exporter)
        : m_directory(std::move(directory))
        , m_scanner(scanner)
        , m_store(store)
        , m_exporter(exporter)
        , m_currentIndex(0)
    {}

    // ---------------------------------------------------------------
    // Initialisation
    // ---------------------------------------------------------------

    // Scan the directory for images. If resumeIfExists is true and a session
    // file is found, overlay saved tags and jump to the first untagged image.
    // Returns false if no images are found — treat as fatal in the caller.
    bool initialise(bool resumeIfExists) {
        auto filenames = m_scanner.scan(m_directory);
        if (filenames.empty()) return false;

        m_shots.clear();
        m_shots.reserve(filenames.size());
        for (auto& f : filenames) m_shots.emplace_back(std::move(f));

        if (resumeIfExists && m_store.sessionExists()) {
            m_store.load(m_shots); // overlays saved tags onto the freshly scanned list
            advanceToFirstUntagged();
        }
        return true;
    }

    // ---------------------------------------------------------------
    // Navigation queries
    // ---------------------------------------------------------------

    [[nodiscard]] bool        isComplete()    const { return m_currentIndex >= m_shots.size(); }
    [[nodiscard]] std::size_t currentIndex()  const { return m_currentIndex; }
    [[nodiscard]] std::size_t totalShots()    const { return m_shots.size(); }

    [[nodiscard]] const Shot& currentShot() const { return m_shots.at(m_currentIndex); }
    [[nodiscard]] const std::vector<Shot>& shots() const { return m_shots; }

    // ---------------------------------------------------------------
    // Tagging
    // ---------------------------------------------------------------

    // Tag the current shot, record an undo snapshot, advance the index,
    // and auto-save. Returns false if the session is already complete.
    bool tagCurrent(Tag tag) {
        if (isComplete()) return false;

        m_undo.push({ m_currentIndex, m_shots[m_currentIndex].tag }); // snapshot before change

        m_shots[m_currentIndex].tag       = tag;
        m_shots[m_currentIndex].timestamp = DateTime::now();
        ++m_currentIndex;

        m_store.save(m_shots);
        return true;
    }

    // Advance past the current shot without tagging it (leaves as Untagged).
    bool skipCurrent() {
        if (isComplete()) return false;
        ++m_currentIndex;
        return true;
    }

    // ---------------------------------------------------------------
    // Undo
    // ---------------------------------------------------------------

    [[nodiscard]] bool canUndo() const { return !m_undo.empty(); }

    // Restore the most recently tagged shot to its previous state and
    // move the cursor back to that shot.
    bool undo() {
        auto entry = m_undo.pop();
        if (!entry) return false;

        auto [index, previousTag] = *entry;
        m_shots[index].tag = previousTag;
        // Always clear timestamp when reverting to Untagged
        m_shots[index].timestamp = (previousTag == Tag::Untagged)
                                    ? ""
                                    : m_shots[index].timestamp;
        m_currentIndex = index;
        m_store.save(m_shots);
        return true;
    }

    // ---------------------------------------------------------------
    // Export
    // ---------------------------------------------------------------

    bool exportReport(const std::string& outputPath) const {
        return m_exporter.exportReport(m_shots, outputPath);
    }

    // ---------------------------------------------------------------
    // Statistics
    // ---------------------------------------------------------------

    struct Stats {
        std::size_t total    = 0;
        std::size_t keep     = 0;
        std::size_t reject   = 0;
        std::size_t maybe    = 0;
        std::size_t untagged = 0;
        // Derived: tagged = keep + reject + maybe (no separate counter needed)
        [[nodiscard]] std::size_t tagged() const { return keep + reject + maybe; }
    };

    [[nodiscard]] Stats computeStats() const {
        Stats s;
        s.total = m_shots.size();
        for (const auto& shot : m_shots) {
            switch (shot.tag) {
                case Tag::Keep:     ++s.keep;     break;
                case Tag::Reject:   ++s.reject;   break;
                case Tag::Maybe:    ++s.maybe;    break;
                case Tag::Untagged: ++s.untagged; break;
            }
        }
        return s;
    }

private:
    // Set m_currentIndex to the first untagged shot, or shots.size() if all tagged.
    void advanceToFirstUntagged() {
        auto it = std::find_if(m_shots.begin(), m_shots.end(),
                               [](const Shot& s){ return !s.isTagged(); });
        m_currentIndex = static_cast<std::size_t>(std::distance(m_shots.begin(), it));
    }

    std::string          m_directory;
    IImageScanner&       m_scanner;
    ISessionStore&       m_store;
    IReportExporter&     m_exporter;
    std::vector<Shot>    m_shots;
    std::size_t          m_currentIndex;
    UndoStack<UndoEntry> m_undo;
};