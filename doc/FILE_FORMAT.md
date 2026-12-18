# The `.docgenset` File Format

A `.docgenset` file stores a complete DocGen document as plain text. You can read
it, compare versions, or generate it from a script. Use UTF-8 with `LF` line
endings.

## Example

```text
[DOCUMENT_TITLE:Trip Report]
[SECTION:intro.txt]
[HEADLINE:Introduction]
[LEVEL:1]
[TYPE:text]
We left early in the morning.
[END_SECTION]

[SECTION:review.txt]
[HEADLINE:What others said]
[LEVEL:2]
[TYPE:quote]
A remarkable journey.
[END_SECTION]

```

See [`example_set1.docgenset`](../examples/example_set1.docgenset) for a full file.

## Structure

The file starts with an optional document title, followed by sections in document
order. Each section has its tags, then its text, then `[END_SECTION]`.

| Tag | Meaning | If missing |
|---|---|---|
| `[DOCUMENT_TITLE:...]` | Document title, before the first section | No title |
| `[SECTION:...]` | Starts a section; holds the source file's name | Required |
| `[HEADLINE:...]` | Section headline, may be empty | Empty |
| `[LEVEL:...]` | Headline level: `1`, `2` or `3` | `2` |
| `[TYPE:...]` | `text`, `quote` or `box` | `text` |
| `[END_SECTION]` | Ends the section | Required |

## Reading rules

- A tag must start at the beginning of its line. Its value ends at the **last** `]`
  on the line, so `[HEADLINE:Using a[0]]` gives `Using a[0]`.
- The text begins after `[TYPE:...]`, or at the first line that is not a section
  tag. From there, only `[END_SECTION]` is special.
- The file name in `[SECTION:...]` is only a label. DocGen does not read that file.
- A section with an empty name, or without `[END_SECTION]`, is not loaded.
- Any other `[LEVEL:...]` value is read as `2`, and an unknown type as `text`.
- Lines between sections are ignored.

Always include `[TYPE:...]` in generated files. Without it, text that starts with
something like `[LEVEL:1]` would be read as a tag.

## Escaping

If a line of text is exactly `[END_SECTION]`, write it as `\[END_SECTION]`. DocGen
removes the backslash on load. If the line already starts with backslashes, add one
more.

| Text | In the file |
|---|---|
| `[END_SECTION]` | `\[END_SECTION]` |
| `\[END_SECTION]` | `\\[END_SECTION]` |

No other text needs escaping. DocGen versions before this rule was added show the
extra backslash; see the [changelog](../CHANGELOG.md).
