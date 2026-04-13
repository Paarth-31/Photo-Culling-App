#pragma once
#include <iostream>
#include <string>
#include "CullingSession.h"
#include "Tag.h"

// ANSI escape codes — constexpr: zero runtime cost, purely compile-time strings.
// Grouped in a namespace to avoid polluting the global scope.
namespace Color {
    inline constexpr const char* RESET  = "\033[0m";
    inline constexpr const char* BOLD   = "\033[1m";
    inline constexpr const char* DIM    = "\033[2m";
    inline constexpr const char* GREEN  = "\033[32m";
    inline constexpr const char* RED    = "\033[31m";
    inline constexpr const char* YELLOW = "\033[33m";
    inline constexpr const char* CYAN   = "\033[36m";
}

// Single Responsibility: all terminal rendering and keyboard input.
// CullingSession knows nothing about how it is presented — this class
// owns the entire human-facing layer.
class TerminalUI {
public:
    // Main loop: drives the session until all photos are tagged or user quits.
    void run(CullingSession& session) {
        clearScreen();
        printBanner();

        if (session.isComplete()) {
            printAlreadyComplete(session);
            return;
        }

        bool running = true;
        while (running && !session.isComplete()) {
            printShotScreen(session);
            running = handleInput(session);
        }

        if (session.isComplete()) {
            printCompletionScreen(session);
        }
    }

    // Prompt the user to resume or restart an existing session.
    // Returns true to resume, false to restart from scratch.
    bool askResume() {
        std::cout << Color::CYAN << Color::BOLD
                  << "  A previous session was found.\n" << Color::RESET
                  << "  Resume where you left off? [Y/n]: ";
        std::string input;
        std::getline(std::cin, input);
        return input.empty() || input[0] == 'y' || input[0] == 'Y';
    }

    void printError(const std::string& msg) const {
        std::cout << Color::RED << "\n  Error: " << msg << Color::RESET << "\n";
    }

    void printSuccess(const std::string& msg) const {
        std::cout << Color::GREEN << "\n  " << msg << Color::RESET << "\n";
    }

private:
    // ------------------------------------------------------------------
    // Rendering helpers
    // ------------------------------------------------------------------

    void clearScreen() const {
        std::cout << "\033[2J\033[H";
    }

    void printBanner() const {
        std::cout << Color::CYAN << Color::BOLD
            << "\n"
            << "  ╔══════════════════════════════════════╗\n"
            << "  ║       PHOTO CULLING ASSISTANT        ║\n"
            << "  ╚══════════════════════════════════════╝\n"
            << Color::RESET << "\n";
    }

    void printProgressBar(std::size_t current, std::size_t total) const {
        constexpr int barWidth = 36;
        const float progress = (total == 0)
                               ? 1.0f
                               : static_cast<float>(current) / static_cast<float>(total);
        const int filled = static_cast<int>(progress * barWidth);

        std::cout << "  [" << Color::GREEN;
        for (int i = 0; i < filled; ++i)         std::cout << "\xe2\x96\x88"; // █
        std::cout << Color::DIM;
        for (int i = filled; i < barWidth; ++i)  std::cout << "\xe2\x96\x91"; // ░
        std::cout << Color::RESET << "] " << current << "/" << total << "\n";
    }

    void printShotScreen(const CullingSession& session) const {
        clearScreen();
        printBanner();

        const auto& shot  = session.currentShot();
        const auto  stats = session.computeStats();
        const auto  idx   = session.currentIndex();
        const auto  total = session.totalShots();

        printProgressBar(idx, total);
        std::cout << "\n";

        std::cout << Color::BOLD << "  Photo " << (idx + 1) << " of " << total
                  << Color::RESET << "\n";
        std::cout << Color::CYAN << "  " << shot.filename << Color::RESET << "\n\n";

        // Live tally
        std::cout << Color::DIM    << "  Tally  ";
        std::cout << Color::GREEN  << "Keep: "    << stats.keep     << "  ";
        std::cout << Color::RED    << "Reject: "  << stats.reject   << "  ";
        std::cout << Color::YELLOW << "Maybe: "   << stats.maybe    << "  ";
        std::cout << Color::DIM    << "Untagged: "<< stats.untagged;
        std::cout << Color::RESET  << "\n\n";

        std::cout << Color::DIM << "  ────────────────────────────────────────\n"
                  << Color::RESET << "\n";

        std::cout << Color::GREEN  << "  [K]" << Color::RESET << " Keep      ";
        std::cout << Color::RED    << "[R]"   << Color::RESET << " Reject    ";
        std::cout << Color::YELLOW << "[M]"   << Color::RESET << " Maybe\n";
        std::cout << Color::DIM    << "  [S] Skip      [U] Undo";
        if (session.canUndo()) {
            std::cout << " (" << Color::CYAN << "available" << Color::RESET << Color::DIM << ")";
        }
        std::cout << "      [Q] Quit & Export\n" << Color::RESET;
        std::cout << "\n  Decision: ";
    }

    void printAlreadyComplete(const CullingSession& session) const {
        std::cout << Color::GREEN << Color::BOLD
                  << "  All photos are already tagged!\n\n" << Color::RESET;
        printStats(session);
    }

    void printCompletionScreen(const CullingSession& session) {
        clearScreen();
        printBanner();
        std::cout << Color::GREEN << Color::BOLD
                  << "  All photos tagged! Great work.\n\n" << Color::RESET;
        printStats(session);
        doExport(session);
    }

    void printStats(const CullingSession& session) const {
        const auto s = session.computeStats();
        std::cout << Color::BOLD << "  Final Results\n"  << Color::RESET;
        std::cout << Color::DIM  << "  ─────────────────────\n" << Color::RESET;
        std::cout << "  Total photos   : " << s.total       << "\n";
        std::cout << Color::GREEN  << "  Keep           : " << s.keep     << Color::RESET << "\n";
        std::cout << Color::RED    << "  Reject         : " << s.reject   << Color::RESET << "\n";
        std::cout << Color::YELLOW << "  Maybe          : " << s.maybe    << Color::RESET << "\n";
        std::cout << Color::DIM    << "  Untagged       : " << s.untagged << Color::RESET << "\n\n";
    }

    // ------------------------------------------------------------------
    // Input handling
    // ------------------------------------------------------------------

    // Reads one line, dispatches on the first character.
    // Returns false to signal the session loop should stop.
    bool handleInput(CullingSession& session) {
        std::string line;
        if (!std::getline(std::cin, line)) return false;
        if (line.empty()) return true;

        switch (line[0]) {
            case 'k': case 'K':
                session.tagCurrent(Tag::Keep);
                printTagFeedback("KEEP",   Color::GREEN);
                break;
            case 'r': case 'R':
                session.tagCurrent(Tag::Reject);
                printTagFeedback("REJECT", Color::RED);
                break;
            case 'm': case 'M':
                session.tagCurrent(Tag::Maybe);
                printTagFeedback("MAYBE",  Color::YELLOW);
                break;
            case 's': case 'S':
                session.skipCurrent();
                break;
            case 'u': case 'U':
                if (session.canUndo()) {
                    session.undo();
                    std::cout << Color::CYAN << "  Undone.\n" << Color::RESET;
                } else {
                    std::cout << Color::DIM << "  Nothing to undo.\n" << Color::RESET;
                }
                break;
            case 'q': case 'Q':
                return false;
            default:
                std::cout << Color::DIM
                          << "  Unknown key. Use K / R / M / S / U / Q.\n"
                          << Color::RESET;
                break;
        }
        return true;
    }

    void printTagFeedback(const std::string& label, const char* color) const {
        std::cout << color << Color::BOLD << "  \xe2\x86\x92 " << label << Color::RESET << "\n";
    }

    void doExport(const CullingSession& session) {
        std::cout << "  Export report to [cull_report.csv]: ";
        std::string path;
        std::getline(std::cin, path);
        if (path.empty()) path = "cull_report.csv";

        if (session.exportReport(path)) {
            printSuccess("Report saved to: " + path);
        } else {
            printError("Could not write report to: " + path);
        }
    }
};