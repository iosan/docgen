# Changelog

Format based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/).

## [Unreleased]

### Fixed
- The install instructions for Ubuntu include Git and Make, which a minimal system lacks.

## [0.9.1] - 2026-12-19

### Added
- The text of a section can be edited in the **Edit Text** tab next to the preview.
  Double-clicking a section opens it.
- **New Section** (Ctrl+N) adds an empty section to write in.
- An outline shows all sections indented by level. Dragging a section takes its
  subsections along, and selecting one scrolls the preview to it.
- Alt+Up and Alt+Down move the selected section, Delete removes it.
- A `Makefile` with commands to build, run, test and measure coverage.
- Undo and Redo, including for Clear All.
- Keyboard shortcuts for opening, saving, exporting, undo and quitting.
- Add several files at once, or drop them anywhere in the window.
- New sections get a headline based on the file name.
- A hint in the empty window, and a `*` in the title for unsaved changes.
- `docgen <file>...` opens a `.docgenset` file or adds text files as sections.
- Tests for the main window: opening files, the save prompt and Clear All.
- Closing the window, Quit and Clear All now offer to save unsaved changes.
- Tests for saving and loading document titles, content that looks like
  `.docgenset` tags, and malformed headline levels.
- User guide, file format reference and development guide in `doc/`.
- A `LICENSE` file with the MIT license that the README already named.

### Changed
- Markdown export writes boxes as GitHub notes (`> [!NOTE]`) instead of code blocks,
  so long lines wrap and formatting works. Boxes that hold program code need
  ```` ``` ```` lines around it to keep its line breaks.
- Undo and Redo select the section that changed.
- The outline replaces the section order bar and the section cards. Headline, level
  and type of the selected section are set at the bottom of the window.
- AsciiDoc export leaves out the heading of sections without a headline, like
  Markdown export, instead of writing the file name.
- Save writes to the current file without asking; Save As picks another one.
- Exports moved to the File menu and no longer require saving the set first.
- The preview shows how the exported Markdown file will look, including lists,
  tables, links and images. It is larger, resizable and keeps its scroll position.
- The window is larger by default.
- `.docgenset`: content lines reading `[END_SECTION]` are saved with a leading
  backslash. Existing files still load, but older versions of DocGen will show
  the extra backslash.
- Launching DocGen while it is already running brings up the existing window.
- CI now fails when tests fail.
- The preview uses software rendering, which avoids MESA warnings on systems
  without a usable GPU driver.
- Files that are not valid UTF-8 are rejected with an error instead of being
  added as an empty section.

### Fixed
- The About dialog shows the version of the build instead of always "1.0".
- Scripts in imported text no longer run in the preview.
- Saving as part of an export no longer drops the document title, or overwrites a
  different set without asking.
- Edits to headlines, levels, types and the document title, as well as deleting
  and reordering sections, now count as unsaved changes.
- Choosing "Save" and then cancelling the file dialog no longer discards changes.
- Titles, headlines and file names containing `]` are no longer cut short on load.
- Section content that looks like `.docgenset` tags is preserved on load.
- A malformed `[LEVEL:]` value no longer crashes the app; level II is used.
- Launching DocGen a second time no longer risks a crash.
- Errors while writing a set are now reported.
- Opening a set without a title no longer keeps the previous document's title.
- Clear All resets the file name shown in the title bar.
- `install_deps.sh` is now executable and no longer fails on the nonexistent
  `genhtml` package.
- The coverage report works with lcov 2.4 (Ubuntu 26.04).
