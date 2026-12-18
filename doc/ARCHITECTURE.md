# DocGen Architecture Documentation

## Overview
DocGen is a GTK3-based document management application with a clean, object-oriented design following modern C++ best practices. It provides section management with customizable headlines and levels, drag-and-drop reordering, set persistence with metadata, individual section deletion, and AsciiDoc/Markdown export with proper heading hierarchy and live HTML preview.

## Visual UML Diagram

See `doc/images/architecture.puml` for the latest PlantUML diagram. Render it with PlantUML to view the relationships, notes, and grouping visually.

![Architecture Diagram](images/architecture.png)

## Class Structure & Relationships

### MainWindow
- Manages the GTK application window and menu system
- Contains a `SectionManager` and a `TextViewer`
- Handles document title, preview (WebKitWebView), and menu actions
- Coordinates save/load, export, and UI updates

### SectionManager
- Manages a vector of `TextSection` objects
- Handles drag-and-drop reordering, set persistence, and document generation
- Notifies MainWindow of content changes

### TextSection
- Represents an individual section with header, headline, content, and type
- Manages its own GTK widgets and UI logic
- Notifies SectionManager on changes (headline, type, etc.)

### TextViewer
- Utility class for file I/O and existence checking

### Relationships
- `main` creates `MainWindow`
- `MainWindow` contains `SectionManager` and `TextViewer`
- `SectionManager` manages multiple `TextSection` objects
- `TextSection` notifies `SectionManager` on changes
- All UI classes use GTK3 widgets; preview uses WebKit2GTK

## How It Works at Runtime

### Where the data lives
There is no separate document model: the GTK widgets hold the data. Each
`TextSection` keeps its headline, level, type and text in its own widgets. The
section order is the order of the widgets in the window, so `sections_` in
`SectionManager` stays in the order sections were added.

### What happens on a change

```mermaid
flowchart LR
    A[Edit headline, level or type] --> N[SectionManager notifies]
    B[Add, delete or reorder] --> N
    N --> M[MainWindow::markChanged]
    T[Edit document title] --> M
    M --> D[Mark set as unsaved]
    M --> P[generateMarkdown]
    P --> H[markdownToHtml]
    H --> W[Show in preview]
```

Changes that belong together, such as adding several files, set `updating_` so that
they count as one.

### Undo and unsaved changes
`SectionManager::serialize()` returns the document as `.docgenset` text.
`markChanged()` compares it with the previous state and keeps the old one for undo.
Undo loads that text again. The set counts as unsaved while the current state
differs from the last saved one, so undoing every change clears the mark.

### Preview
The preview renders the same text that Markdown export writes. `markdownToHtml()`
converts it with the MD4C library in `lib/md4c/`. The page is loaded once, and each
change replaces its content, which keeps the scroll position. Scripts in section
text are blocked by the web view's settings and by the page's content policy.

### Saving
`MainWindow::save()` writes to the current file, or calls `saveAs()` if there is
none. Both return `false` if the user cancels or writing fails, and callers then
stop. `promptSaveIfNeeded()` runs before open, clear, export, quit and window close.

### Single window
`GtkApplication` allows one running instance. Starting DocGen again activates the
first one, which brings its existing window to the front.

Files named on the command line reach that instance through the application's
`open` signal. `MainWindow::openFiles()` then loads a `.docgenset` file as the
current set and adds any other file as a section. Dropped files take the same path.

## File Structure

```
docgen/
├── app/include/
│   ├── main_window.h       # MainWindow class interface
│   ├── text_section.h      # TextSection class interface
│   ├── section_manager.h   # SectionManager class interface
│   ├── text_viewer.h       # TextViewer class interface
│   └── markdown_html.h     # Markdown rendering for the preview
├── app/src/
│   ├── main_window.cpp     # MainWindow implementation
│   ├── text_section.cpp    # TextSection implementation
│   ├── section_manager.cpp # SectionManager implementation
│   ├── text_viewer.cpp     # TextViewer implementation
│   └── markdown_html.cpp   # Markdown rendering and preview style
├── lib/md4c/               # Third-party Markdown parser
├── doc/images/
│   ├── architecture.puml   # PlantUML diagram
│   └── architecture.png    # Rendered diagram
```

## How to Update the Diagram
- Edit `doc/images/architecture.puml` to change the UML structure
- Render with PlantUML to generate `architecture.png`
- Update this documentation if class relationships change

---

For details on each class, see the grouped and commented header files in `app/include/`.
See also the [Development Guide](DEVELOPMENT.md) and the [file format](FILE_FORMAT.md).
