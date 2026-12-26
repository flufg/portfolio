# LogInspector

![Generate 100,000 rows, filter for ERROR and timeout, and export the matches as JSON](demo.gif)

## Problem solved

Find a failed request in a large log or a subset of CSV records, then share just the matching rows. LogInspector runs locally on Linux and Windows and keeps the original row numbers visible while filtering.

## Features

- Drop one UTF-8 CSV or LOG file onto the window, use **Open File** (`Ctrl+O`), or select **Generate 100k Sample Rows**.
- Search with `Ctrl+F`. Toggle `.*` for regular expressions. Both modes ignore case. Select a severity or, for general CSV data, a search column.
- Check Total Rows, Filtered Matches and Parse Time. **Clear** restores all rows. `Esc` cancels a running job or clears the filter.
- Use **Export Filtered** to save UTF-8 CSV or a JSON array of objects with string values. Export preserves input order and excludes the UI row number.

For a quick demo, generate the sample, select **ERROR**, search for `timeout`, then export the results as JSON.

CSV input uses the first record as column headers and supports doubled quotes, commas and line breaks in quoted fields. The log reader understands entries such as `2025-01-21 10:02:03 [WARN] [Cache] Slow read` and timestamped comma-separated logs. Unmatched text lines remain searchable as messages. Data is kept in memory.

## Architecture highlights

- `src/model` holds the immutable dataset and a read-only `QAbstractTableModel`. A filtered view stores source row indices.
- `src/worker` runs parsing, generation, filtering and export in a worker thread. New queries supersede older requests. `QSaveFile` commits a complete export only after the final cancellation check.
- `src/ui` owns the single window, KPI labels, fixed-height table and severity delegate. The application embeds `styles.qss`.

## Build and run

Use a C++17 compiler, CMake 3.21+ and Qt 6.4+ with Widgets and Test. Point `CMAKE_PREFIX_PATH` at the matching Qt kit if CMake cannot locate it. Run these commands in this directory from a shell with the compiler and Qt tools on `PATH`.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --verbose
```

On Linux run `./build/LogInspector`. On Windows run `build\LogInspector.exe` for Ninja or MinGW, or `build\Release\LogInspector.exe` for Visual Studio. An optional first argument opens a file.

Tests run offscreen and exercise 100,000-row files, filtering, export, cancellation and window interactions. Pass `-DBUILD_TESTING=OFF` to the configure command for a Widgets-only build.
