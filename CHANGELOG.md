# Changelog

Format based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/).

## [Unreleased]

### Added
- `docgen <file>...` opens a `.docgenset` file or adds text files as sections.
- Tests for the main window: opening files, the save prompt and Clear All.
- Closing the window, Quit and Clear All now offer to save unsaved changes.
- Tests for saving and loading document titles, content that looks like
  `.docgenset` tags, and malformed headline levels.
- User guide, file format reference and development guide in `doc/`.

### Changed
- The preview shows how the exported Markdown file will look, including lists,
  tables, links and images. It is larger, resizable and keeps its scroll position.
- The window is larger by default, with the preview to the right of the sections.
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
- Scripts in imported text no longer run in the preview.
- Exporting to AsciiDoc or Markdown no longer drops the document title from the
  saved set, or overwrites an existing set without asking.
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
