# User Guide

DocGen combines text files into one structured document. You add files as sections
or write new ones, give them headlines, put them in order, and export the result as
Markdown or AsciiDoc.

- [Start DocGen](#start-docgen)
- [The window](#the-window)
- [Create a document](#create-a-document)
- [Section types](#section-types)
- [Save and reopen your work](#save-and-reopen-your-work)
- [Undo and shortcuts](#undo-and-shortcuts)
- [Good to know](#good-to-know)

## Start DocGen

Build it first (see the [README](../README.md#quick-start)), then run this from
the project folder:

```bash
./build/docgen
```

You can also name files to open. A `.docgenset` file opens as a set, and any other
text file is added as a section:

```bash
./build/docgen examples/example_set1.docgenset
./build/docgen chapter1.txt chapter2.txt
```

DocGen opens one window. Starting it again brings that window to the front, and
any files you name open there.

To see a finished document, choose **File > Open Set...** and open
[`examples/example_set1.docgenset`](../examples/example_set1.docgenset).

## The window

![DocGen window with numbered areas](images/ui_overview.png)

| | Area | What it does |
|---|---|---|
| 1 | Menu bar | All commands. **+** adds files; the trash can clears everything. |
| 2 | Document title | The title at the top of the exported document. |
| 3 | Outline | Your sections in order, indented by level. Quotes and boxes are marked. |
| 4 | Preview and Edit Text | How the exported Markdown file will look, or the text of the selected section. Drag the left edge to resize this area. |
| 5 | Section settings | Headline, level and type of the selected section, and **Remove**. |

Click a section in the outline to change its settings and to see it in the preview.
Double-click it to edit its text.
Point at it to see which file it came from.

## Create a document

### 1. Add sections

Drop files from your file manager anywhere in the window, or click **Add Files...**
and pick one or more. Once you have sections, use **+** or **Edit > Add Files...**
to add more. Files must be plain text in UTF-8.

![Empty window with the Add Files button](images/empty_window.png)

To write a section yourself, choose **Edit > New Section** or press **Ctrl+N**. It
goes below the selected section and its subsections.

### 2. Set the title and headlines

Enter a title in the **Document title** field. If you leave it empty, the export
uses "Default title".

DocGen suggests a headline from each file name: `my_first-chapter.txt` becomes "My
first chapter". If a file starts with `#`, the headline stays empty, because the
text already brings its own Markdown heading.

To change a headline or its level, select the section and use the settings at the
bottom. The document title is the top heading, so section headlines start one level
below it:

| Level | Markdown | AsciiDoc |
|---|---|---|
| Document title | `# Title` | `= Title` |
| I | `## Headline` | `== Headline` |
| II | `### Headline` | `=== Headline` |
| III | `#### Headline` | `==== Headline` |

A section without a headline has no heading in the export. The outline shows its file
name in italics instead.

### 3. Put the sections in order

Drag sections in the outline. A blue line shows where the section will go.

![Dragging a section below another one](images/outline_drag.png)

A section takes its subsections along. These are the sections directly below it that
are indented further. You can also move the selected section with **Alt+Up** and
**Alt+Down**.

### 4. Edit the text

Double-click a section, or select it and click **Edit Text**. You can use Markdown,
for example `**bold**` or `* list item`. Click **Preview** to see the result.

![Editing the text of a section](images/edit_text.png)

Editing changes the text in your document only, not the file it came from.

### 5. Export

Choose **File > Export Markdown...** or **File > Export AsciiDoc...** and pick where
to put the file. If you have unsaved changes, DocGen first asks whether to save the
set. Choose **Don't Save** to export without saving.

To get HTML, PDF or Word, convert the exported file with a tool such as
[Pandoc](https://pandoc.org/) or [Asciidoctor](https://asciidoctor.org/).

## Section types

Select a section and choose its **Type** at the bottom of the window.

| Type | Use it for | Markdown | AsciiDoc |
|---|---|---|---|
| text | Normal text | Text as is | Text as is |
| quote | Quotations | Block quote (`>`) | Quote block (`____`) |
| box | Highlighted text | Note (`> [!NOTE]`) | Sidebar (`****`) |

GitHub and several other programs show a Markdown note as a coloured box titled
"Note". Programs that do not support notes show a block quote starting with
`[!NOTE]`. An empty box is left out of the Markdown export.

To show program code, use the type **text** and put a line with ```` ``` ```` before
and after the code.

## Save and reopen your work

A *set* holds your whole document: title, sections, text and order. **File > Save**
writes to the current file, and asks for a name the first time. **File > Save As...**
saves under another name. Keep the `.docgenset` extension, because DocGen uses it to
recognise sets.

A `*` at the start of the window title means you have unsaved changes. If you then
open another set, clear everything, export, quit or close the window, DocGen asks
what to do:

![Prompt asking whether to save changes](images/save_prompt.png)

- **Don't Save** continues without saving.
- **Cancel** returns to your document.
- **Save** saves first. Cancelling the file dialog also returns to your document.

Exported Markdown and AsciiDoc files cannot be opened in DocGen, so keep the set
if you want to make changes later.

## Undo and shortcuts

**Edit > Undo** takes back your last change, including added or removed sections and
**Clear All**. DocGen remembers the last 50 steps and starts over when you open a set.

![Edit menu](images/edit_menu.png)

| Shortcut | Command |
|---|---|
| Ctrl+O | Open Set |
| Ctrl+S | Save |
| Ctrl+Shift+S | Save As |
| Ctrl+E | Export Markdown |
| Ctrl+Z | Undo |
| Ctrl+Shift+Z | Redo |
| Ctrl+N | New Section |
| Ctrl+Q | Quit |
| Alt+Up, Alt+Down | Move the selected section |
| Delete | Remove the selected section |
| Enter | Edit the text of the selected section |

The last three work while the outline is active, so click a section first.

## Good to know

- **Text is copied when you add a file.** Later changes to the file do not reach
  the set, and your edits do not reach the file. To bring in a new version of a file,
  add it again and remove the old section.
- **The preview shows the Markdown export**, in a style similar to GitHub's. Other
  programs may use different fonts and colours, and AsciiDoc export can look
  different, for example for boxes.
- **Markdown in your files is kept**, so you can use lists, tables, links and
  images. Image paths are relative to the folder of the saved set, so export to the
  same folder to keep them working.
- **Links in the preview cannot be clicked**, and scripts in your text do not run.
  Images from the web are downloaded to show them.
