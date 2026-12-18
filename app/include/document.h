// =====================
// document.h
// =====================
// The document being edited: a title and an ordered list of sections.
// Independent of the user interface.
// =====================

#ifndef DOCUMENT_H
#define DOCUMENT_H

#include <string>
#include <vector>

struct Section {
    std::string name;           // File the text came from
    std::string headline;
    int level = 1;              // 1, 2 or 3
    std::string type = "text";  // "text", "quote" or "box"
    std::string content;

    bool operator==(const Section& other) const {
        return name == other.name && headline == other.headline && level == other.level &&
               type == other.type && content == other.content;
    }
};

class Document {
public:
    std::string title;
    std::vector<Section> sections;

    // ----- Outline -----
    // A section's subsections are the sections after it that have a deeper level.
    // Returns the index after the last of them.
    size_t subtreeEnd(size_t index) const;
    // Moves a section and its subsections in front of the section at `before`
    // (sections.size() for the end). Returns the section's new index.
    size_t moveSubtree(size_t index, size_t before);
    // Where moveSubtree() should put a section to move it one step up or down
    size_t stepTarget(size_t index, bool up) const;

    // ----- .docgenset Format -----
    std::string serialize() const;
    static Document parse(const std::string& text);
    bool saveToFile(const std::string& filepath) const;
    bool loadFromFile(const std::string& filepath);

    // ----- Export -----
    std::string toMarkdown() const { return toMarkdown(sections.size()); }
    std::string toMarkdown(size_t section_count) const; // Only the first sections
    std::string toAsciiDoc() const;
};

#endif // DOCUMENT_H
