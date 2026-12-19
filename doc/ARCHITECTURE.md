# DocGen Architecture Documentation

## Overview
DocGen is a GTK3 application that combines text files into one document. Users
arrange sections in an outline, see the Markdown export in a live preview, save their
work as a `.docgenset` file, and export to Markdown or AsciiDoc.

The document is kept apart from the user interface: `Document` knows nothing about
GTK, and the widgets only show it.

## Visual UML Diagram

See `doc/images/architecture.puml` for the latest PlantUML diagram. Render it with PlantUML to view the relationships, notes, and grouping visually.

![Architecture Diagram](images/architecture.png)

## Class Structure & Relationships

### Document
- Holds the title and the ordered list of `Section` values (name, headline, level,
  type and text)
- Moves sections together with their subsections
- Reads and writes the `.docgenset` format, and exports to Markdown and AsciiDoc

### MainWindow
- Owns the `Document` and is the only class that changes it
- Creates the window, menus, section settings, preview and text editor
- Handles files, undo, and unsaved changes

### OutlineView
- Shows the sections as an indented list
- Reports selecting, double-clicks, dragging and keyboard commands to `MainWindow` through callbacks

### markdown_html
- Converts Markdown to HTML with MD4C and provides the preview page

### TextViewer
- Utility class for file I/O and existence checking

## How It Works at Runtime

### What happens on a change

```mermaid
flowchart LR
    U[User edits] --> M[MainWindow changes Document]
    M --> C[markChanged: keep undo step]
    C --> R[refresh]
    R --> O[Outline]
    R --> S[Title, section settings and text]
    R --> P[toMarkdown]
    P --> H[markdownToHtml]
    H --> W[Preview]
```

`refresh()` fills the whole window from the document. It sets `updating_` meanwhile,
so that filling a field does not count as an edit.

### Undo and unsaved changes
`Document::serialize()` returns the document as `.docgenset` text. `markChanged()`
compares it with the previous state and keeps the old one for undo, which parses that
text again. The set counts as unsaved while the current state differs from the last
saved one, so undoing every change clears the mark.

Typing without a pause of a second counts as one step. Undo selects the first section
that changed. `setBufferText()` replaces only the part of the text that differs, which
puts the cursor where the change was.

### Preview
The preview renders the same text that Markdown export writes. `markdownToHtml()`
converts it with the MD4C library in `lib/md4c/`. The page is loaded once, and each
change replaces its content, which keeps the scroll position. Scripts in section
text are blocked by the web view's settings and by the page's content policy.

To scroll to a section, `scrollPreviewTo()` renders everything before it and counts the
resulting elements. The export needs no extra markers this way.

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
│   ├── document.h          # Document and Section
│   ├── outline_view.h      # OutlineView class interface
│   ├── text_viewer.h       # TextViewer class interface
│   └── markdown_html.h     # Markdown rendering for the preview
├── app/src/
│   ├── main.cpp            # Starts the application, opens files from the command line
│   ├── main_window.cpp     # MainWindow implementation
│   ├── document.cpp        # Outline moves, file format, export
│   ├── outline_view.cpp    # OutlineView implementation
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
