#include <filesystem>
#include <iostream>
#include <string>

// Concrete implementations — only main.cpp (the Composition Root) sees these.
// All other modules depend solely on interfaces.
#include "include/FilesystemImageScanner.h"
#include "include/CsvSessionStore.h"
#include "include/CsvReportExporter.h"
#include "include/CullingSession.h"
#include "include/TerminalUI.h"

// -----------------------------------------------------------------------
// Composition Root — the only place that knows about concrete types.
//
// Responsibilities:
//   1. Parse CLI arguments
//   2. Construct concrete dependencies
//   3. Inject them into CullingSession via interfaces (DI)
//   4. Delegate all behaviour to CullingSession + TerminalUI
//   5. No business logic here
// -----------------------------------------------------------------------

namespace {
    void printUsage(const char* prog) {
        std::cout
            << "\nUsage: " << prog << " <photo_directory>\n\n"
            << "  Keyboard controls:\n"
            << "    K  — Keep\n"
            << "    R  — Reject\n"
            << "    M  — Maybe\n"
            << "    S  — Skip (untagged, move on)\n"
            << "    U  — Undo last decision\n"
            << "    Q  — Quit and export report\n\n"
            << "  Session state is auto-saved after every keypress.\n"
            << "  You can quit and resume at any time.\n\n";
    }

    // Derive a stable session filename from the target directory.
    // Strips any trailing path separator so "photos/" and "photos" 
    // both produce "photos_session.csv".
    std::string deriveSessionFile(const std::string& directory) {
        namespace fs = std::filesystem;
        fs::path p(directory);
        // Remove trailing separator if present
        if (p.filename().empty()) p = p.parent_path();
        return p.filename().string() + "_session.csv";
    }
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printUsage(argv[0]);
        return 1;
    }

    const std::string directory   = argv[1];
    const std::string sessionFile = deriveSessionFile(directory);

    // ------------------------------------------------------------------
    // Construct and wire dependencies
    // ------------------------------------------------------------------
    FilesystemImageScanner scanner;
    CsvSessionStore        store(sessionFile);
    CsvReportExporter      exporter;
    TerminalUI             ui;

    CullingSession session(directory, scanner, store, exporter);

    // ------------------------------------------------------------------
    // Resume prompt — only if a previous session file exists on disk
    // ------------------------------------------------------------------
    bool resume = false;
    if (store.sessionExists()) {
        resume = ui.askResume();
    }

    if (!session.initialise(resume)) {
        ui.printError("No supported image files found in: " + directory);
        return 1;
    }

    // ------------------------------------------------------------------
    // Hand control to the UI — all interaction happens inside run()
    // ------------------------------------------------------------------
    ui.run(session);
    return 0;
}