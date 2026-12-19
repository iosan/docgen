# Development Guide

How to build, test and change DocGen. For the code structure, see
[ARCHITECTURE.md](ARCHITECTURE.md).

## Requirements

- A C++17 compiler, Make, CMake 3.10 or later, and `pkg-config`
- GTK 3 and WebKit2GTK 4.1 development packages
- Git and network access for the first configure, which downloads GoogleTest
- Optional: `lcov` for coverage, `xvfb` for testing without a display

On Ubuntu, this installs everything except `xvfb`:

```bash
sudo apt-get install -y git make
make install-deps
```

## Build and run

```bash
make        # build
make run    # build and start; add ARGS="file.txt" to open files
```

`make help` lists all commands. The `Makefile` only calls CMake, so you can also use
CMake directly. For a debug build in its own folder:

```bash
cmake -S . -B build/debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build/debug -j
```

## Test

```bash
make test
```

The tests open real windows. Without a display, such as on a server or in a
container, `make test` uses a virtual one, which needs `xvfb`.

They use X11 where possible, also on a Wayland desktop. The drag tests need it and are
skipped without it.

To run some of the tests, filter by name:

```bash
./build/tests --gtest_filter='DocumentTest.*'
```

## Measure coverage

```bash
make coverage
```

Open `build/cov/coverage/index.html` for the report. The total leaves
out `main.cpp`, because no test runs it. Pull requests should keep coverage above
70%; CI does not check this.

## Check the window by hand

The tests cover the document, the outline, the section settings, text editing, saving,
exporting and undo. They also cover dragging in the outline, but not with a real mouse
or file manager. After changing the window, check at least:

1. Open `examples/example_set1.docgenset`, then quit. There is no save prompt.
2. Open it again, change a headline and quit. The prompt appears, and **Cancel**
   keeps the window open.
3. Start with an empty window, add a file and quit. Choose **Save**, then cancel the
   file dialog. The window stays open.
4. Export to Markdown. Without changes, the result matches
   `examples/example_set1.md`.
5. Run `./build/docgen examples/text1.txt` while DocGen is open. The file is added
   in the existing window.
6. Drop files from a file manager on the outline, the preview and the text editor.
7. Drag a section with subsections to the end of the outline, then undo it.

## Common changes

| To change | Look at |
|---|---|
| Menus, dialogs, unsaved-change handling | [`main_window.cpp`](../app/src/main_window.cpp) |
| Preview style and Markdown rendering | [`markdown_html.cpp`](../app/src/markdown_html.cpp) |
| Preview updates | `updatePreview()` in `main_window.cpp` |
| Export output | `toMarkdown()` and `toAsciiDoc()` in [`document.cpp`](../app/src/document.cpp) |
| File format | `serialize()` and `parse()` in `document.cpp`, plus [FILE_FORMAT.md](FILE_FORMAT.md) |
| Outline, dragging, outline keys | [`outline_view.cpp`](../app/src/outline_view.cpp) |
| Section settings | `createSectionBar()` in `main_window.cpp` |

To add a section type, add it to `createSectionBar()`, `parse()` and both export
functions.

Code that changes the document must call `markChanged()` in `MainWindow`. That adds
an undo step and updates the window.

## Set the version

1. Change the version in `project()` in [`CMakeLists.txt`](../CMakeLists.txt). The
   **About** dialog shows it.
2. In the [changelog](../CHANGELOG.md), add a heading with the version and date below
   "Unreleased".

## Submit a change

1. Work on a branch and add tests for changed behaviour.
2. Describe user-visible changes under "Unreleased" in the
   [changelog](../CHANGELOG.md), and update the guides in this folder.
3. Open a pull request against `master`. CI builds the project and runs the tests.
