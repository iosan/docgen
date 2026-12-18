# User Guide

DocGen combines existing text files into one structured document. You add files
as sections, give them headlines, put them in order, and export the result as
Markdown or AsciiDoc.

- [Start DocGen](#start-docgen)
- [The window](#the-window)
- [Create a document](#create-a-document)
- [Section types](#section-types)
- [Save and reopen your work](#save-and-reopen-your-work)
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
| 1 | Menu bar | All commands. **+** adds a text file; the trash can clears everything. |
| 2 | Section Order | One button per section. Drag to reorder, and pick the section type. |
| 3 | Main Document Title | The title at the top of the exported document. |
| 4 | Preview | How the exported Markdown file will look. Drag its left edge to resize it. |
| 5 | File name and **−** | The file the section came from. **−** removes the section. |
| 6 | Headline | The section's headline and its level: I, II or III. |
| 7 | Section text | The imported text (read-only). |

## Create a document

### 1. Add text files

Choose **Edit > Add Text Section**, or click **+**, and pick a file. Repeat for
each file. Files must be plain text in UTF-8.

![Edit menu](images/edit_menu.png)

### 2. Set the title and headlines

Enter a title under **Main Document Title**. If you leave it empty, the export
uses "Default title".

Give each section a headline and choose its level. The document title is the top
heading, so section headlines start one level below it:

| Level | Markdown | AsciiDoc |
|---|---|---|
| Document title | `# Title` | `= Title` |
| I | `## Headline` | `== Headline` |
| II | `### Headline` | `=== Headline` |
| III | `#### Headline` | `==== Headline` |

If a section has no headline, Markdown export leaves the heading out. AsciiDoc
export writes the file name as a line of normal text instead.

### 3. Put the sections in order

Drag the buttons under **Section Order**, dropping one onto the left or right
half of another. The section you are dragging is faded.

![Dragging a section to the front](images/section_order_drag.png)

Each section moves on its own: moving a level I section does not move the level
II sections that follow it.

### 4. Export

Choose **Edit > Create Markdown...** or **Edit > Create AsciiDoc...**. If you have
unsaved changes, DocGen asks you to save the set first, then asks where to put the
exported file.

To get HTML, PDF or Word, convert the exported file with a tool such as
[Pandoc](https://pandoc.org/) or [Asciidoctor](https://asciidoctor.org/).

## Section types

The type is set on the section's button under **Section Order**.

| Type | Use it for | Markdown | AsciiDoc |
|---|---|---|---|
| text | Normal text | Text as is | Text as is |
| quote | Quotations | Block quote (`>`) | Quote block (`____`) |
| box | Highlighted text | Code block (```` ``` ````) | Sidebar (`****`) |

Markdown has no boxes, so a code block stands in for one. Formatting inside it,
such as bold text, is shown literally.

## Save and reopen your work

A *set* holds your whole document: title, sections, text and order. Use
**File > Save Set...** and **File > Open Set...**. Type the `.docgenset` extension
yourself if you change the suggested name, as DocGen does not add it.

If you have unsaved changes when you open another set, clear everything, quit or
close the window, DocGen asks what to do:

![Prompt asking whether to save changes](images/save_prompt.png)

- **Don't Save** discards the changes.
- **Cancel** returns to your document.
- **Save** saves first. Cancelling the file dialog also returns to your document.

Exported Markdown and AsciiDoc files cannot be opened in DocGen, so keep the set
if you want to make changes later.

## Good to know

- **Text is copied when you add a file.** Later changes to the file do not reach
  the set. To update a section, remove it and add the file again.
- **There is no undo.** Removing a section with **−** happens immediately.
- **The preview shows the Markdown export**, in a style similar to GitHub's. Other
  programs may use different fonts and colours, and AsciiDoc export can look
  different, for example for boxes.
- **Markdown in your files is kept**, so you can use lists, tables, links and
  images. Image paths are relative to the folder of the saved set, so export to the
  same folder to keep them working.
- **Links in the preview cannot be clicked**, and scripts in your text do not run.
  Images from the web are downloaded to show them.
