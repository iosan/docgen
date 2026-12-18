#include "markdown_html.h"
#include "md4c-html.h"
#include <glib.h>

// GitHub shows quotes that start with a marker such as [!NOTE] as coloured boxes
static void renderAlerts(std::string& html) {
    const std::string quote = "<blockquote>\n";
    for (const char* name : {"Note", "Tip", "Important", "Warning", "Caution"}) {
        gchar* upper = g_ascii_strup(name, -1);
        const std::string marker = quote + "<p>[!" + upper + "]";
        g_free(upper);
        const std::string title = std::string("<blockquote class=\"alert ") + name +
                                  "\">\n<p class=\"alert-title\">" + name + "</p>\n";
        size_t pos = 0;
        while ((pos = html.find(marker, pos)) != std::string::npos) {
            const size_t after = pos + marker.size();
            const std::string end = "</p>\n";
            if (html.compare(after, 1, "\n") == 0) {
                // The text follows in the same paragraph
                html.replace(pos, marker.size() + 1, title + "<p>");
            } else if (html.compare(after, end.size(), end) == 0 &&
                       html.compare(after + end.size(), 13, "</blockquote>") != 0) {
                html.replace(pos, marker.size() + end.size(), title);
            }
            pos += quote.size();
        }
    }
}

std::string markdownToHtml(const std::string& markdown) {
    std::string html;
    md_html(markdown.data(), static_cast<MD_SIZE>(markdown.size()),
            [](const MD_CHAR* text, MD_SIZE size, void* output) {
                static_cast<std::string*>(output)->append(text, size);
            },
            &html, MD_DIALECT_GITHUB, 0);
    renderAlerts(html);
    return html;
}

std::string previewPage() {
    // The content policy blocks everything but styles and images
    return R"(<!DOCTYPE html>
<html>
<head>
<meta charset="UTF-8">
<meta http-equiv="Content-Security-Policy" content="default-src 'none'; img-src file: data: http: https:; style-src 'unsafe-inline'">
<base href="file:///">
<style>
body { font-family: sans-serif; font-size: 14px; line-height: 1.5; color: #1f2328; background: #fff; margin: 0; padding: 16px; overflow-wrap: break-word; }
body > * { scroll-margin-top: 16px; }
body > :first-child { margin-top: 0; }
h1, h2, h3, h4, h5, h6 { margin: 24px 0 16px; font-weight: 600; line-height: 1.25; }
h1 { font-size: 2em; padding-bottom: .3em; border-bottom: 1px solid #d1d9e0; }
h2 { font-size: 1.5em; padding-bottom: .3em; border-bottom: 1px solid #d1d9e0; }
h3 { font-size: 1.25em; }
h4 { font-size: 1em; }
p, blockquote, ul, ol, table, pre { margin: 0 0 16px; }
ul, ol { padding-left: 2em; }
.task-list-item { list-style: none; }
.task-list-item > p { display: inline; }
blockquote { padding: 0 1em; color: #59636e; border-left: .25em solid #d1d9e0; }
blockquote > :last-child { margin-bottom: 0; }
.alert { --alert: #0969da; padding: .5em 1em; color: inherit; border-color: var(--alert); }
.alert-title { color: var(--alert); font-weight: 500; }
.Tip { --alert: #1a7f37; }
.Important { --alert: #8250df; }
.Warning { --alert: #9a6700; }
.Caution { --alert: #cf222e; }
code { font-family: monospace; font-size: 85%; background: #eff1f3; padding: .2em .4em; border-radius: 6px; }
pre { padding: 16px; overflow: auto; line-height: 1.45; background: #f6f8fa; border-radius: 6px; }
pre code { padding: 0; background: none; }
table { display: block; overflow: auto; border-collapse: collapse; }
th, td { padding: 6px 13px; border: 1px solid #d1d9e0; }
img { max-width: 100%; }
hr { height: 1px; border: 0; background: #d1d9e0; margin: 24px 0; }
a { color: #0969da; }
</style>
</head>
<body></body>
</html>)";
}
