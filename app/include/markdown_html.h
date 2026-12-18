// =====================
// markdown_html.h
// =====================
// Renders Markdown as HTML for the preview.
// =====================

#ifndef MARKDOWN_HTML_H
#define MARKDOWN_HTML_H

#include <string>

// Converts GitHub-flavored Markdown to an HTML fragment
std::string markdownToHtml(const std::string& markdown);

// Empty, styled page that the preview fills with such fragments
std::string previewPage();

#endif // MARKDOWN_HTML_H
