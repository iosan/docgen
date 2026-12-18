#include "document.h"
#include <algorithm>
#include <fstream>
#include <sstream>

// ----- Outline -----
size_t Document::subtreeEnd(size_t index) const {
    size_t end = index + 1;
    while (end < sections.size() && sections[end].level > sections[index].level) ++end;
    return end;
}

size_t Document::moveSubtree(size_t index, size_t before) {
    const size_t end = subtreeEnd(index);
    if (before >= index && before <= end) return index;  // Already there
    
    auto at = [this](size_t i) { return sections.begin() + static_cast<std::ptrdiff_t>(i); };
    if (before < index) {
        std::rotate(at(before), at(index), at(end));
        return before;
    }
    std::rotate(at(index), at(end), at(before));
    return before - (end - index);
}

size_t Document::stepTarget(size_t index, bool up) const {
    const int level = sections[index].level;
    if (up) {
        // Over the previous section and its subsections, or out of the parent
        size_t target = index;
        while (target > 0) {
            --target;
            if (sections[target].level <= level) break;
        }
        return target;
    }
    const size_t next = subtreeEnd(index);
    if (next == sections.size()) return index;
    // Into the next section if it is a parent, otherwise over it
    return sections[next].level < level ? next + 1 : subtreeEnd(next);
}

// ----- .docgenset Format -----
static const std::string END_SECTION_TAG = "[END_SECTION]";

// True for "[END_SECTION]" preceded by any number of backslashes. Such content
// lines get one extra backslash on save, which is removed again on load.
static bool isEndTagWithEscapes(const std::string& line) {
    size_t start = line.find_first_not_of('\\');
    return start != std::string::npos && line.compare(start, std::string::npos, END_SECTION_TAG) == 0;
}

static std::string escapeContent(const std::string& content) {
    std::string result;
    size_t pos = 0;
    while (true) {
        size_t newline = content.find('\n', pos);
        std::string line = content.substr(pos, newline == std::string::npos ? newline : newline - pos);
        if (isEndTagWithEscapes(line)) result += '\\';
        result += line;
        if (newline == std::string::npos) return result;
        result += '\n';
        pos = newline + 1;
    }
}

// Tag values occupy a single line
static std::string singleLine(std::string value) {
    std::replace_if(value.begin(), value.end(), [](char c) { return c == '\n' || c == '\r'; }, ' ');
    return value;
}

// Parses "[NAME:value]"; the value may itself contain ']'
static bool parseTag(const std::string& line, const std::string& name, std::string& value) {
    std::string prefix = "[" + name + ":";
    if (line.compare(0, prefix.size(), prefix) != 0) return false;
    size_t end = line.rfind(']');
    if (end == std::string::npos) end = line.size();
    value = line.substr(prefix.size(), end - prefix.size());
    return true;
}

static int parseLevel(const std::string& value) {
    if (value == "1") return 1;
    if (value == "3") return 3;
    return 2;
}

std::string Document::serialize() const {
    std::string text;
    if (!title.empty()) text += "[DOCUMENT_TITLE:" + singleLine(title) + "]\n";
    for (const Section& section : sections) {
        text += "[SECTION:" + singleLine(section.name) + "]\n";
        text += "[HEADLINE:" + singleLine(section.headline) + "]\n";
        text += "[LEVEL:" + std::to_string(section.level) + "]\n";
        text += "[TYPE:" + section.type + "]\n";
        text += escapeContent(section.content) + "\n";
        text += END_SECTION_TAG + "\n\n";
    }
    return text;
}

Document Document::parse(const std::string& text) {
    Document document;
    Section section;
    bool in_section = false;
    bool in_content = false;  // Past the section's tags: only the end tag is special
    
    std::istringstream stream(text);
    std::string line;
    std::string value;
    while (std::getline(stream, line)) {
        if (!in_section) {
            if (parseTag(line, "DOCUMENT_TITLE", value)) {
                document.title = value;
            } else if (parseTag(line, "SECTION", value)) {
                section = Section();
                section.name = value;
                section.level = 2;
                in_section = true;
                in_content = false;
            }
        } else if (!in_content && parseTag(line, "HEADLINE", value)) {
            section.headline = value;
        } else if (!in_content && parseTag(line, "LEVEL", value)) {
            section.level = parseLevel(value);
        } else if (!in_content && parseTag(line, "TYPE", value)) {
            if (value == "quote" || value == "box") section.type = value;
            in_content = true;  // TYPE is always the last tag
        } else if (line == END_SECTION_TAG) {
            if (!section.content.empty()) section.content.pop_back();  // Newline added on save
            if (!section.name.empty()) document.sections.push_back(section);
            in_section = false;
        } else {
            in_content = true;
            section.content += (isEndTagWithEscapes(line) ? line.substr(1) : line) + "\n";
        }
    }
    return document;
}

bool Document::saveToFile(const std::string& filepath) const {
    std::ofstream file(filepath);
    file << serialize();
    file.close();
    return !file.fail();
}

bool Document::loadFromFile(const std::string& filepath) {
    std::ifstream file(filepath);
    if (!file.is_open()) return false;
    std::ostringstream text;
    text << file.rdbuf();
    *this = parse(text.str());
    return true;
}

// ----- Export -----
static std::string titleOrDefault(const std::string& title) {
    return title.empty() ? "Default title" : title;
}

static std::string quoteLines(const std::string& text) {
    std::istringstream stream(text);
    std::string result, line;
    while (std::getline(stream, line)) result += "> " + line + "\n";
    return result;
}

std::string Document::toMarkdown(size_t section_count) const {
    std::string result = "# " + titleOrDefault(title) + "\n\n";
    for (size_t i = 0; i < section_count && i < sections.size(); ++i) {
        const Section& section = sections[i];
        if (!section.headline.empty()) {
            result += std::string(section.level + 1, '#') + " " + section.headline + "\n\n";
        }
        if (section.type == "quote") {
            result += quoteLines(section.content) + "\n";
        } else if (section.type == "box") {
            // A GitHub note. The empty line keeps text such as "---" from turning the
            // marker into a heading. Without any text, the marker itself would show.
            if (section.content.find_first_not_of(" \t\r\n") != std::string::npos) {
                result += "> [!NOTE]\n>\n" + quoteLines(section.content) + "\n";
            }
        } else {
            result += section.content + "\n\n";
        }
    }
    return result;
}

std::string Document::toAsciiDoc() const {
    std::string result = "= " + titleOrDefault(title) + "\n\n";
    for (const Section& section : sections) {
        if (!section.headline.empty()) {
            result += std::string(section.level + 1, '=') + " " + section.headline + "\n\n";
        }
        if (section.type == "quote") {
            result += "[quote]\n____\n" + section.content + "\n____\n\n";
        } else if (section.type == "box") {
            result += "****\n" + section.content + "\n****\n\n";
        } else {
            result += section.content + "\n\n";
        }
    }
    return result;
}
