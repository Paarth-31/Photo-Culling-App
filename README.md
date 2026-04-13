# Photo Culling Assistant

A keyboard-driven command-line tool for photographers to rapidly tag hundreds of images as **Keep**, **Reject**, or **Maybe** — with auto-saving, full undo, and a Lightroom-compatible CSV export. Built entirely in **C++17** with strict adherence to OOP and SOLID principles.

---

## Table of Contents

1. [What It Does](#what-it-does)
2. [Quick Start](#quick-start)
3. [Project Structure](#project-structure)
4. [Architecture Overview](#architecture-overview)
5. [File-by-File Breakdown](#file-by-file-breakdown)
6. [SOLID Principles Applied](#solid-principles-applied)
7. [OOP Concepts Used](#oop-concepts-used)
8. [C++ Language Features](#c-language-features)
9. [Design Decisions & Trade-offs](#design-decisions--trade-offs)
10. [Known Limitations](#known-limitations)
11. [How to Extend](#how-to-extend)

---

## What It Does

After a shoot, a photographer might have 800 photos to review. This tool lets you:

- Point it at a folder of images
- Press **K / R / M** for each photo — Keep, Reject, Maybe
- Press **U** at any time to undo the last decision
- Quit halfway, come back later — session is auto-saved after every single keypress
- At the end, export a CSV report ready for Lightroom import

```
  ╔══════════════════════════════════════╗
  ║       PHOTO CULLING ASSISTANT        ║
  ╚══════════════════════════════════════╝

  [████████████░░░░░░░░░░░░░░░░░░░░░░░░] 2/6

  Photo 3 of 6
  DSC_0003.nef

  Tally  Keep: 2  Reject: 0  Maybe: 0  Untagged: 4

  ────────────────────────────────────────

  [K] Keep      [R] Reject    [M] Maybe
  [S] Skip      [U] Undo (available)      [Q] Quit & Export

  Decision:
```

---

## Quick Start

### Requirements

- C++17 compiler: `g++ 7+` or `clang++ 5+`
- CMake 3.16+ (optional — can also compile directly)

### Compile directly

```bash
g++ -std=c++17 -Wall -Wextra -o photo_cull main.cpp
```

### Build with CMake

```bash
mkdir build && cd build
cmake ..
cmake --build .
```

### Run

```bash
./photo_cull /path/to/your/photos
```

### Keyboard Controls

| Key | Action                              |
|-----|-------------------------------------|
| K   | Tag current photo as **Keep**       |
| R   | Tag current photo as **Reject**     |
| M   | Tag current photo as **Maybe**      |
| S   | Skip (leave untagged, move on)      |
| U   | Undo the last tag decision          |
| Q   | Quit and export the report          |

### Output Files

| File                        | Purpose                                           |
|-----------------------------|---------------------------------------------------|
| `<dirname>_session.csv`     | Auto-saved session state — resume any time        |
| `cull_report.csv` (default) | Final export — Lightroom-compatible decision list |

---

## Project Structure

```
photo_culling/
├── main.cpp                        ← Composition Root: wires dependencies, zero logic
├── CMakeLists.txt
└── include/
    │
    │── Data layer ──────────────────────────────────────────────
    ├── Tag.h                       ← enum class Tag + parse/stringify utilities
    ├── Shot.h                      ← pure data struct: filename, tag, timestamp
    │
    │── Interfaces (abstractions) ───────────────────────────────
    ├── IImageScanner.h             ← contract: scan a directory → list of filenames
    ├── ISessionStore.h             ← contract: save/load session state
    ├── IReportExporter.h           ← contract: export final report to a file
    │
    │── Concrete implementations ────────────────────────────────
    ├── FilesystemImageScanner.h    ← scans directory using std::filesystem (C++17)
    ├── CsvSessionStore.h           ← persists session as CSV with atomic writes
    ├── CsvReportExporter.h         ← exports final Lightroom-compatible CSV
    │
    │── Business logic ──────────────────────────────────────────
    ├── CullingSession.h            ← session lifecycle: tagging, undo, stats, export
    ├── UndoStack.h                 ← generic bounded undo history (std::deque)
    ├── DateTime.h                  ← ISO-8601 timestamp utility (namespace, no state)
    │
    └── Presentation ────────────────────────────────────────────
        └── TerminalUI.h            ← all display + keyboard input logic
```

---

## Architecture Overview

The design follows a strict layered architecture with **dependency injection** at the core:

```
┌──────────────────────────────────────────────────────────┐
│  main.cpp  (Composition Root)                            │
│  Constructs all concrete types, injects via interfaces   │
└──────┬───────────────────────────────────────────────────┘
       │ injects
       ▼
┌─────────────────────┐       ┌──────────────────────┐
│   CullingSession    │◄──────│    TerminalUI         │
│  (business logic)   │       │  (presentation)       │
└──┬──────┬───────┬───┘       └──────────────────────┘
   │      │       │
   │      │       └── IReportExporter ◄── CsvReportExporter
   │      └────────── ISessionStore   ◄── CsvSessionStore
   └───────────────── IImageScanner   ◄── FilesystemImageScanner
```

**Key principle:** `CullingSession` never imports any concrete type — it only knows about
the three interfaces. `main.cpp` is the only file that knows which concrete class implements
which interface. This is the **Composition Root** pattern.

---

## File-by-File Breakdown

### `Tag.h` — The tag enumeration

```cpp
enum class Tag { Untagged, Keep, Reject, Maybe };
```

Uses `enum class` (scoped enum) instead of a plain `enum` so that:
- `Tag::Keep` cannot be compared to an `int` without a cast
- No name collision with identifiers named `Keep` or `Reject`
- Every `switch` statement on `Tag` that omits a case gets a compiler warning

Two free functions live alongside the enum:
- `tagToString(Tag)` — serialises to CSV string. Has **no `default:` case** — if a new
  `Tag` value is ever added without updating this function, the compiler will warn.
- `charToTag(char)` — maps keyboard input to a Tag. Returns `Tag::Untagged` for 
  unrecognised input; callers handle that case.

---

### `Shot.h` — The data record

```cpp
struct Shot {
    std::string filename;
    Tag         tag       = Tag::Untagged;
    std::string timestamp;
    [[nodiscard]] bool isTagged() const;
};
```

A plain aggregate struct — intentionally not a class with private members because it has
no invariants to protect; it is a transparent data holder. The `[[nodiscard]]` attribute on
`isTagged()` ensures the compiler warns if the return value is ignored.

---

### `IImageScanner.h`, `ISessionStore.h`, `IReportExporter.h` — The interfaces

Three pure abstract base classes, each with a single method group:

```cpp
class IImageScanner  { virtual std::vector<std::string> scan(...)   = 0; };
class ISessionStore  { virtual bool save(...) = 0; virtual bool load(...) = 0; ... };
class IReportExporter{ virtual bool exportReport(...) = 0; ... };
```

All have a virtual destructor — essential whenever deleting through a base pointer.
These interfaces are the boundary between the business logic and all I/O concerns.

---

### `FilesystemImageScanner.h` — Directory scanner

Implements `IImageScanner`. Uses `std::filesystem::directory_iterator` (C++17) to walk
a directory. The known image extensions are stored in a `static const std::unordered_set`
for O(1) lookup. The lambda passed to `std::transform` uses `unsigned char` casting to
avoid undefined behaviour from passing `char` (which may be signed) to `::tolower`.
Wraps the iteration in a `try/catch` for `fs::filesystem_error` — unreadable directories
return an empty vector rather than crashing.

---

### `CsvSessionStore.h` — Session persistence

Implements `ISessionStore`. Two important implementation choices:

**Atomic writes:** Instead of truncating the session file and writing directly (which
leaves the file corrupt if the process is killed mid-write), it writes to a `.tmp` file
first, then renames it over the real session file. `std::filesystem::rename` is atomic
on POSIX systems — the session file is never in a partially-written state.

**O(n) resume:** When loading, it builds an `std::unordered_map<filename → index>` from
the shots vector first. Each CSV row then maps to its shot in O(1). The naive approach
(scanning the shots vector per row) would be O(n²), which matters for large shoots.

---

### `CsvReportExporter.h` — Final report export

Implements `IReportExporter`. Exports a header row followed by one row per shot in
Lightroom-compatible format:

```
Filename,Decision,Tagged At
DSC_0001.jpg,KEEP,2024-03-15T14:32:10
DSC_0002.jpg,REJECT,2024-03-15T14:32:11
```

Kept deliberately simple — it is closed for modification but open for extension: a
`JsonReportExporter` or `HtmlReportExporter` can be added without touching this file.

---

### `UndoStack.h` — Generic bounded undo history

```cpp
template<typename T>
class UndoStack { ... };
```

A templated class that stores undo snapshots up to a configurable depth (default: 50).
Internally uses `std::deque` rather than `std::stack` so that dropping the oldest entry
when the depth limit is reached is O(1) (`pop_front`) rather than the O(n) double-reversal
that a stack-based solution would require.

`pop()` returns `std::optional<T>` — callers must explicitly handle the "nothing to undo"
case rather than receiving an undefined value from an empty container.

---

### `DateTime.h` — Timestamp utility

A `namespace` (not a class) containing a single free function `now()` that returns the
current local time as an ISO-8601 string. Using a namespace signals that this is a
stateless utility — there is no object to construct, no inheritance, no virtual dispatch.
The platform-specific `localtime_s` / `localtime_r` branching is isolated here behind
a single clean call site.

---

### `CullingSession.h` — Core business logic

The heart of the application. Owns the shot list and drives state transitions:

- `initialise()` — scans images, optionally overlays a saved session, then uses
  `std::find_if` to advance the cursor to the first untagged image (replacing a
  fragile manual loop with a standard algorithm)
- `tagCurrent()` — records an undo snapshot *before* applying the tag, then saves
- `undo()` — pops the most recent snapshot, restores the shot, and always clears the
  timestamp when reverting to `Tag::Untagged`
- `computeStats()` — returns a `Stats` struct whose `tagged()` method is a computed
  function (keep + reject + maybe) rather than a separately maintained counter — avoiding
  a class of sync bugs
- All query methods are `[[nodiscard]]` — the compiler warns if a caller ignores the return

---

### `TerminalUI.h` — Presentation layer

Owns all `std::cout` output and `std::cin` input. `CullingSession` has no knowledge of
how it is displayed. Key details:

- ANSI colour codes are `inline constexpr const char*` — evaluated at compile time, zero
  runtime allocation, no writable global state
- `printCompletionScreen` takes a `const CullingSession&` (not non-const) because
  `exportReport` is a `const` method — const-correctness propagates correctly
- The progress bar uses UTF-8 byte sequences (`\xe2\x96\x88` = █, `\xe2\x96\x91` = ░)
  written as raw bytes, ensuring portability across compilers that handle Unicode literals
  inconsistently
- `handleInput()` dispatches on `line[0]` rather than `line` — safe because `line.empty()`
  is checked first

---

### `main.cpp` — Composition Root

The only file that `#include`s concrete types. Its responsibilities are strictly:

1. Parse `argv` and validate the directory argument
2. Derive the session filename safely (handles trailing path separators)
3. Construct the three concrete dependencies
4. Inject them into `CullingSession`
5. Delegate the resume prompt and the entire session to `TerminalUI`

There is no business logic in `main.cpp`.

---

## SOLID Principles Applied

### S — Single Responsibility Principle

Every class has exactly one reason to change:

| Class / File              | One Responsibility                            | Changes if...                              |
|---------------------------|-----------------------------------------------|--------------------------------------------|
| `Tag.h`                   | Define tag values and convert them to/from strings | Tag values or their string representations change |
| `Shot.h`                  | Hold data for one photo entry                 | The data model of a photo changes          |
| `FilesystemImageScanner`  | Find image files in a directory               | File discovery logic changes               |
| `CsvSessionStore`         | Persist and restore session state as CSV      | Storage format or file strategy changes    |
| `CsvReportExporter`       | Write the final export file                   | Export format changes                      |
| `UndoStack`               | Manage a bounded history of snapshots         | Undo depth or eviction policy changes      |
| `DateTime`                | Produce ISO-8601 timestamps                   | Timestamp format changes                   |
| `CullingSession`          | Manage the session lifecycle and state        | Culling workflow rules change              |
| `TerminalUI`              | Display the UI and read keyboard input        | How the app looks or how input is read changes |
| `main.cpp`                | Wire dependencies and start the app           | The startup sequence or CLI arguments change |

Notice that `CsvSessionStore` and `CsvReportExporter` are two separate classes even though
both write CSV files. They have **different reasons to change**: the session format is an
implementation detail (could become binary), while the report format is a user-facing
contract (must stay Lightroom-compatible). Merging them would violate SRP.

---

### O — Open/Closed Principle

The system is open for extension and closed for modification. Adding new capabilities
requires adding new classes, not editing existing ones:

**Add a new export format (e.g. JSON):**

```cpp
class JsonReportExporter : public IReportExporter {
public:
    bool exportReport(const std::vector<Shot>& shots,
                      const std::string& outputPath) const override {
        // JSON serialisation...
    }
    std::string formatName() const override { return "JSON"; }
};
```

Swap it in `main.cpp`. `CullingSession`, `TerminalUI`, and all other classes are untouched.

**Add a new storage backend (e.g. SQLite):**

```cpp
class SqliteSessionStore : public ISessionStore {
    bool save(const std::vector<Shot>& shots) const override { ... }
    bool load(std::vector<Shot>& shots) const override { ... }
    bool sessionExists() const override { ... }
};
```

Again — only `main.cpp` changes.

**Add a new scanner (e.g. recursive, or filtering by date):**

```cpp
class RecursiveImageScanner : public IImageScanner {
    std::vector<std::string> scan(const std::string& directory) const override { ... }
};
```

---

### L — Liskov Substitution Principle

Every concrete class can be substituted for its interface without breaking the program:

- `FilesystemImageScanner` can be swapped for a `MockImageScanner` (returning a fixed
  list) in tests — `CullingSession` behaves identically.
- `CsvSessionStore` can be swapped for an `InMemorySessionStore` in tests — no disk I/O,
  same behaviour from `CullingSession`'s perspective.
- `CsvReportExporter` can be swapped for a `NullReportExporter` (discards output) —
  `CullingSession` does not crash or change behaviour.

The interfaces are designed so implementations do not need to throw "not implemented"
exceptions — every method is genuinely implementable by any reasonable concrete type.

---

### I — Interface Segregation Principle

Three small, focused interfaces instead of one large one:

```
IImageScanner   →  scan()                           (1 method)
ISessionStore   →  save(), load(), sessionExists()  (3 methods)
IReportExporter →  exportReport(), formatName()     (2 methods)
```

`CullingSession` depends on all three. But a hypothetical read-only session viewer would
only need `ISessionStore` (and only its `load()` method). A batch report regenerator would
only need `IReportExporter`. No class is forced to depend on methods it does not use.

Contrast this with a single fat interface:

```cpp
// Violation — a class implementing this must implement ALL methods
// even if it only needs one capability:
class IAllTheThings {
    virtual std::vector<std::string> scan(...) = 0;
    virtual bool save(...)         = 0;
    virtual bool load(...)         = 0;
    virtual bool sessionExists()   = 0;
    virtual bool exportReport(...) = 0;
    virtual std::string formatName() = 0;
};
```

---

### D — Dependency Inversion Principle

High-level modules do not depend on low-level modules. Both depend on abstractions.

**High-level:** `CullingSession` (business rules)  
**Low-level:** `FilesystemImageScanner`, `CsvSessionStore`, `CsvReportExporter` (I/O)

`CullingSession` never `#include`s any of the concrete classes:

```cpp
// CullingSession.h — only sees interfaces, never concrete types
#include "IImageScanner.h"
#include "ISessionStore.h"
#include "IReportExporter.h"
```

`main.cpp` is the only file that `#include`s concrete types — it is the **Composition Root**,
the single place where abstractions are bound to implementations. This means:

- The business logic is completely decoupled from I/O
- Unit tests can inject mock implementations without touching any production code
- Switching from CSV to SQLite means editing only `main.cpp`

---

## OOP Concepts Used

### Inheritance and polymorphism

```
IImageScanner    ◄──  FilesystemImageScanner
ISessionStore    ◄──  CsvSessionStore
IReportExporter  ◄──  CsvReportExporter
```

Runtime polymorphism via virtual dispatch. All interfaces declare a virtual destructor
to ensure correct cleanup when deleting through a base pointer.

### Abstract base classes (pure interfaces)

All three `I*` classes have only pure virtual methods (`= 0`) and a virtual destructor.
They define a contract with no implementation — concrete subclasses provide all behaviour.

### Encapsulation

`CullingSession` keeps its shot list, current index, and undo stack private. External
code can only interact through the public API — it cannot directly mutate the shot list
or bypass the undo recording. Similarly, `UndoStack`'s internal deque is private.

### const-correctness

All query/read-only methods are marked `const`. This is enforced throughout:
- `CullingSession::computeStats()` — `const`
- `CullingSession::currentShot()` — returns `const Shot&`
- `CsvSessionStore::save()` — `const` (the store itself is not mutated by saving)
- `TerminalUI::printStats()`, `printError()`, `printSuccess()` — all `const`

### Templates

`UndoStack<T>` is a generic class. The undo stack stores `std::pair<size_t, Tag>` in
this project, but the data structure is completely reusable for any snapshot type —
no coupling to `Tag` or `Shot` whatsoever.

### RAII (Resource Acquisition Is Initialisation)

`std::ofstream`, `std::ifstream`, and `std::filesystem::directory_iterator` all manage
resources in their destructors. No manual `close()` calls needed — files are closed
when the stream goes out of scope. This is standard RAII: resource lifetime is tied to
object lifetime.

---

## C++ Language Features

| Feature | Where Used | Why |
|---------|-----------|-----|
| `enum class` | `Tag.h` | Scoped, type-safe enumeration |
| `std::filesystem` (C++17) | `FilesystemImageScanner`, `CsvSessionStore` | Directory iteration, atomic rename |
| `std::optional<T>` | `UndoStack::pop()` | Expresses "maybe no value" without sentinel values |
| `std::unordered_map` | `CsvSessionStore::load()` | O(1) filename lookup during resume |
| `std::unordered_set` | `FilesystemImageScanner::scan()` | O(1) extension lookup |
| `std::deque` | `UndoStack` | O(1) push to back, O(1) pop from front |
| Structured bindings | `CullingSession::undo()` | `auto [index, tag] = *entry;` |
| `std::find_if` | `CullingSession::advanceToFirstUntagged()` | Standard algorithm over raw loop |
| `std::move` semantics | `Shot` constructor, `UndoStack::push()` | Avoid unnecessary copies of strings |
| `[[nodiscard]]` | `UndoStack::pop()`, `CullingSession` queries | Compiler warns on ignored return values |
| `inline constexpr` | `Color::` namespace | Compile-time string constants, no runtime cost |
| `explicit` constructor | `UndoStack`, `CsvSessionStore` | Prevents accidental implicit conversions |
| `= default` | `Shot` default constructor | Compiler-generated, consistent with rule of zero |
| Anonymous namespace | `main.cpp` | Internal linkage for `printUsage` — not visible outside TU |
| `std::error_code` | `CsvSessionStore::save()` | Non-throwing filesystem rename check |

---

## Design Decisions & Trade-offs

**Why header-only?**  
For a project of this size, header-only eliminates the need for a build system to
compile `.cpp` files separately. Every class fits comfortably in a single file. At larger
scale, separating declarations (`.h`) from definitions (`.cpp`) becomes worthwhile for
faster incremental compilation.

**Why not use `std::variant` for Tag?**  
`enum class` is the right tool here — `Tag` has no associated data per value. `std::variant`
would add complexity with no benefit.

**Why reference members in `CullingSession` (not `shared_ptr`)?**  
The session's lifetime is shorter than `main()`'s stack frame. Ownership is clear and
simple. Using `shared_ptr` would imply shared ownership where there is none.

**Why CSV for the session file, not binary?**  
Human-readable: a photographer can open `session.csv` in Excel and see exactly what has
been tagged. Binary would be faster to parse but opaque to debug.

**Why not `std::stack` for `UndoStack`?**  
`std::stack` adapts `std::deque` by default but does not expose `pop_front`. Trimming
the oldest element from a `std::stack` requires O(n) work. Using `std::deque` directly
gives O(1) `pop_front` for the bounded-depth eviction.

---

## Known Limitations

- **Filenames with commas** will corrupt the CSV session and report files. Camera-generated
  names (e.g. `DSC_0001.jpg`, `IMG_4872.CR2`) never contain commas, so this is acceptable
  for the target audience. A quoted-CSV writer would fix this.
- **No recursive scanning** — only the top-level directory is scanned. Subfolders are ignored.
- **ANSI colour codes** require a terminal that supports them. Redirecting output to a file
  will include raw escape sequences.
- **Windows compatibility** — the code compiles on Windows (MSVC C++17) but ANSI colour output
  requires either Windows Terminal or enabling `ENABLE_VIRTUAL_TERMINAL_PROCESSING` via the Win32 API.

---

## How to Extend

### Add a JSON exporter

1. Create `include/JsonReportExporter.h` implementing `IReportExporter`
2. In `main.cpp`, replace `CsvReportExporter exporter;` with `JsonReportExporter exporter;`
3. No other file changes

### Add recursive directory scanning

1. Create `include/RecursiveImageScanner.h` implementing `IImageScanner`
   — use `std::filesystem::recursive_directory_iterator`
2. Swap it in `main.cpp`
3. No other file changes

### Add unit tests

Mock implementations of the three interfaces:

```cpp
class MockImageScanner : public IImageScanner {
    std::vector<std::string> scan(const std::string&) const override {
        return {"photo1.jpg", "photo2.jpg", "photo3.jpg"};
    }
};

class MockSessionStore : public ISessionStore {
    bool save(const std::vector<Shot>&)   const override { return true; }
    bool load(std::vector<Shot>&)         const override { return false; }
    bool sessionExists()                  const override { return false; }
};

class MockReportExporter : public IReportExporter {
    bool exportReport(const std::vector<Shot>&, const std::string&) const override { return true; }
    std::string formatName() const override { return "Mock"; }
};
```

Then test `CullingSession` in complete isolation — no filesystem, no files.