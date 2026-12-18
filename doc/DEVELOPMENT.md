# Development Guide

How to build, test and change DocGen. For the code structure, see
[ARCHITECTURE.md](ARCHITECTURE.md).

## Requirements

- A C++17 compiler, CMake 3.10 or later, and `pkg-config`
- GTK 3 and WebKit2GTK 4.1 development packages
- Git and network access for the first configure, which downloads GoogleTest
- Optional: `lcov` for coverage, `xvfb` for testing without a display

On Ubuntu, this script installs everything except Git and `xvfb`:

```bash
./resources/install_deps.sh
```

## Build and run

```bash
cmake -S . -B build
cmake --build build -j
./build/docgen
```

This is an optimised Release build. For debugging, add `-DCMAKE_BUILD_TYPE=Debug`
to the first command.

## Test

The tests create real GTK widgets, so they need a display:

```bash
ctest --test-dir build --output-on-failure
```

On a server or in a container, use a virtual display:

```bash
xvfb-run -a ctest --test-dir build --output-on-failure
```

To run some of the tests, filter by name:

```bash
./build/tests --gtest_filter='SectionManagerTest.SaveAndLoad*'
```

## Measure coverage

```bash
cmake -S . -B build/cov -DCMAKE_BUILD_TYPE=Coverage
cmake --build build/cov -j
cmake --build build/cov --target coverage
```

Open `build/cov/coverage/index.html` for the report. The total leaves
out `main.cpp`, because no test runs it. Pull requests should keep coverage above
70%; CI does not check this.

## Check the window by hand

The tests cover opening files, saving, undo, the save prompt and Clear All, but not
the file dialogs, exporting or dragging. After changing `MainWindow`, check at least:

1. Open `examples/example_set1.docgenset`, then quit. There is no save prompt.
2. Open it again, change a headline and quit. The prompt appears, and **Cancel**
   keeps the window open.
3. Choose **Save** in the prompt, then cancel the file dialog. The change is kept.
4. Export to Markdown. Without changes, the result matches
   `examples/example_set1.md`.
5. Run `./build/docgen examples/text1.txt` while DocGen is open. The file is added
   in the existing window.
6. Drop files from a file manager on the section list, the order bar and the preview.
7. Drag a section to the empty space at the end of the order bar, then undo it.

## Common changes

| To change | Look at |
|---|---|
| Menus, dialogs, unsaved-change handling | [`main_window.cpp`](../app/src/main_window.cpp) |
| Preview style and Markdown rendering | [`markdown_html.cpp`](../app/src/markdown_html.cpp) |
| Preview updates | `updatePreview()` in `main_window.cpp` |
| Export output | `generateMarkdown()` and `generateAsciiDoc()` in [`section_manager.cpp`](../app/src/section_manager.cpp) |
| File format | `saveToFile()` and `loadFromFile()` in `section_manager.cpp`, plus [FILE_FORMAT.md](FILE_FORMAT.md) |
| A section's controls | [`text_section.cpp`](../app/src/text_section.cpp) |

To add a section type, update the radio buttons and the type getter and setter in
`text_section.cpp`, then both export functions.

Anything that changes the document must call `notifyContentChanged()`. That marks
the set as unsaved and refreshes the preview.

## Submit a change

1. Work on a branch and add tests for changed behaviour.
2. Describe user-visible changes under "Unreleased" in the
   [changelog](../CHANGELOG.md), and update the guides in this folder.
3. Open a pull request against `master`. CI builds the project and runs the tests.
