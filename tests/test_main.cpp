#include <gtest/gtest.h>
#include "text_viewer.h"
#include "document.h"
#include "main_window.h"
#include "markdown_html.h"
#include <gtk/gtk.h>
#include <gdk/gdkx.h>
#include <glib/gstdio.h>
#include <unistd.h>
#include <fstream>
#include <cstdio>
#include <cstring>
#include <functional>

// Initialize GTK for testing
class GtkTestEnvironment : public ::testing::Environment {
public:
    void SetUp() override {
        int argc = 0;
        char** argv = nullptr;
        gdk_set_allowed_backends("x11,*");  // Prefer X11, see DragTest
        gtk_init(&argc, &argv);
    }
};

// TextViewer Tests
class TextViewerTest : public ::testing::Test {
protected:
    TextViewer viewer;
};

TEST_F(TextViewerTest, LoadValidFile) {
    // Create a temporary test file
    std::ofstream testFile("test_file.txt");
    testFile << "Hello, World!\nThis is a test file.";
    testFile.close();
    
    std::string content = viewer.loadFile("test_file.txt");
    EXPECT_EQ(content, "Hello, World!\nThis is a test file.");
    
    // Clean up
    std::remove("test_file.txt");
}

TEST_F(TextViewerTest, FileExists) {
    // Create a temporary test file
    std::ofstream testFile("test_exists.txt");
    testFile << "test";
    testFile.close();
    
    EXPECT_TRUE(viewer.fileExists("test_exists.txt"));
    EXPECT_FALSE(viewer.fileExists("non_existent_file.txt"));
    
    // Clean up
    std::remove("test_exists.txt");
}

TEST_F(TextViewerTest, LoadNonExistentFile) {
    EXPECT_THROW(viewer.loadFile("non_existent_file.txt"), std::runtime_error);
}

TEST_F(TextViewerTest, LoadEmptyFile) {
    // Create an empty test file
    std::ofstream testFile("empty_file.txt");
    testFile.close();
    
    std::string content = viewer.loadFile("empty_file.txt");
    EXPECT_EQ(content, "");
    
    // Clean up
    std::remove("empty_file.txt");
}

TEST_F(TextViewerTest, LoadFileWithUnicode) {
    std::ofstream testFile("test_unicode.txt");
    testFile << "Hello 世界\nΓεια σου κόσμε\nПривет мир";
    testFile.close();
    
    std::string content = viewer.loadFile("test_unicode.txt");
    EXPECT_TRUE(content.find("世界") != std::string::npos);
    EXPECT_TRUE(content.find("κόσμε") != std::string::npos);
    EXPECT_TRUE(content.find("мир") != std::string::npos);
    
    std::remove("test_unicode.txt");
}

// Document Tests
static Section makeSection(const std::string& headline, int level, const std::string& type = "text",
                           const std::string& content = "Content") {
    Section section;
    section.name = headline + ".txt";
    section.headline = headline;
    section.level = level;
    section.type = type;
    section.content = content;
    return section;
}

// Sections A, B, ... with the given levels
static Document makeOutline(const std::vector<int>& levels) {
    Document document;
    for (size_t i = 0; i < levels.size(); ++i) {
        document.sections.push_back(makeSection(std::string(1, static_cast<char>('A' + i)), levels[i]));
    }
    return document;
}

static std::string order(const Document& document) {
    std::string result;
    for (const Section& section : document.sections) result += section.headline;
    return result;
}

TEST(DocumentTest, SubtreeIncludesDeeperSections) {
    Document document = makeOutline({1, 2, 3, 2, 1});
    EXPECT_EQ(document.subtreeEnd(0), 4u);
    EXPECT_EQ(document.subtreeEnd(1), 3u);
    EXPECT_EQ(document.subtreeEnd(2), 3u);
    EXPECT_EQ(document.subtreeEnd(4), 5u);
}

TEST(DocumentTest, MoveTakesSubsectionsAlong) {
    Document document = makeOutline({1, 2, 3, 1, 2});
    EXPECT_EQ(document.moveSubtree(0, 5), 2u);
    EXPECT_EQ(order(document), "DEABC");
    EXPECT_EQ(document.moveSubtree(2, 0), 0u);
    EXPECT_EQ(order(document), "ABCDE");
    EXPECT_EQ(document.moveSubtree(1, 4), 2u);
    EXPECT_EQ(order(document), "ADBCE");
}

TEST(DocumentTest, MoveIntoItselfDoesNothing) {
    Document document = makeOutline({1, 2, 3, 1});
    for (size_t before : {0u, 1u, 2u, 3u}) {
        EXPECT_EQ(document.moveSubtree(0, before), 0u);
        EXPECT_EQ(order(document), "ABCD");
    }
}

TEST(DocumentTest, StepMovesOverSiblingsAndOutOfParents) {
    Document document = makeOutline({1, 2, 1, 2});
    EXPECT_EQ(document.stepTarget(0, true), 0u);   // Already first
    EXPECT_EQ(document.stepTarget(2, true), 0u);   // C over A and B
    EXPECT_EQ(document.stepTarget(0, false), 4u);  // A over C and D
    EXPECT_EQ(document.stepTarget(1, false), 3u);  // B into C
    EXPECT_EQ(document.stepTarget(3, true), 2u);   // D out of C
    EXPECT_EQ(document.moveSubtree(3, document.stepTarget(3, false)), 3u);  // Already last
}

TEST(DocumentTest, FileRoundTrip) {
    const std::string filename = "test_document.docgenset";
    Document document;
    document.title = "Title [draft] v2";
    document.sections.push_back(makeSection("First", 1, "quote", "Text\n\nwith \xE4\xB8\x96\xE7\x95\x8C\n"));
    document.sections.push_back(makeSection("", 3, "box", ""));
    document.sections.push_back(makeSection("Array a[0] and b[1]!", 2, "text",
        "[HEADLINE:x]\n[LEVEL:abc]\n[TYPE:box]\n[SECTION:y]\n[DOCUMENT_TITLE:z]\n"
        "[END_SECTION]\n\\[END_SECTION]\nlast\n"));
    ASSERT_TRUE(document.saveToFile(filename));
    
    Document loaded;
    ASSERT_TRUE(loaded.loadFromFile(filename));
    EXPECT_EQ(loaded.title, document.title);
    ASSERT_EQ(loaded.sections.size(), 3u);
    for (size_t i = 0; i < 3; ++i) {
        EXPECT_EQ(loaded.sections[i].name, document.sections[i].name);
        EXPECT_EQ(loaded.sections[i].headline, document.sections[i].headline);
        EXPECT_EQ(loaded.sections[i].level, document.sections[i].level);
        EXPECT_EQ(loaded.sections[i].type, document.sections[i].type);
        EXPECT_EQ(loaded.sections[i].content, document.sections[i].content);
    }
    std::remove(filename.c_str());
}

TEST(DocumentTest, EmptyDocumentRoundTrip) {
    EXPECT_EQ(Document().serialize(), "");
    EXPECT_TRUE(Document::parse("").sections.empty());
}

TEST(DocumentTest, MissingOrMalformedTagsUseDefaults) {
    Document document = Document::parse("ignored\n[SECTION:a.txt]\nText\n[END_SECTION]\n");
    ASSERT_EQ(document.sections.size(), 1u);
    EXPECT_EQ(document.sections[0].headline, "");
    EXPECT_EQ(document.sections[0].level, 2);
    EXPECT_EQ(document.sections[0].type, "text");
    EXPECT_EQ(document.sections[0].content, "Text");
    
    for (const std::string level : {"abc", "", "99999999999999", "7"}) {
        document = Document::parse("[SECTION:a]\n[LEVEL:" + level + "]\n[TYPE:unknown]\nc\n[END_SECTION]\n");
        ASSERT_EQ(document.sections.size(), 1u);
        EXPECT_EQ(document.sections[0].level, 2);
        EXPECT_EQ(document.sections[0].type, "text");
    }
    
    EXPECT_TRUE(Document::parse("[SECTION:a.txt]\nNo end").sections.empty());
    EXPECT_TRUE(Document::parse("[SECTION:]\nNo name\n[END_SECTION]\n").sections.empty());
}

TEST(DocumentTest, FileErrorsAreReported) {
    Document document = makeOutline({1});
    EXPECT_FALSE(document.saveToFile("/nonexistent_directory/file.docgenset"));
    EXPECT_FALSE(document.loadFromFile("does_not_exist.docgenset"));
    EXPECT_EQ(order(document), "A");  // Unchanged
}

TEST(DocumentTest, MarkdownExport) {
    Document document;
    document.title = "Doc";
    document.sections = {makeSection("One", 1), makeSection("Two", 2, "quote", "a\nb"),
                         makeSection("Three", 3, "box"), makeSection("", 1)};
    EXPECT_EQ(document.toMarkdown(),
              "# Doc\n\n## One\n\nContent\n\n### Two\n\n> a\n> b\n\n#### Three\n\n> [!NOTE]\n>\n> Content\n\nContent\n\n");
    EXPECT_EQ(document.toMarkdown(1), "# Doc\n\n## One\n\nContent\n\n");
    EXPECT_EQ(Document().toMarkdown(), "# Default title\n\n");
    
    document.sections = {makeSection("", 1, "box", "---\n\n**b**"), makeSection("Empty", 1, "box", " \n")};
    EXPECT_EQ(document.toMarkdown(), "# Doc\n\n> [!NOTE]\n>\n> ---\n> \n> **b**\n\n## Empty\n\n");
}

TEST(DocumentTest, AsciiDocExport) {
    Document document;
    document.title = "Doc";
    document.sections = {makeSection("One", 1), makeSection("Two", 2, "quote"),
                         makeSection("Three", 3, "box"), makeSection("", 1)};
    EXPECT_EQ(document.toAsciiDoc(),
              "= Doc\n\n== One\n\nContent\n\n=== Two\n\n[quote]\n____\nContent\n____\n\n"
              "==== Three\n\n****\nContent\n****\n\nContent\n\n");
}

// Markdown Preview Tests
TEST(MarkdownHtmlTest, RendersAlerts) {
    const std::string note = "<blockquote class=\"alert Note\">\n<p class=\"alert-title\">Note</p>\n";
    EXPECT_EQ(markdownToHtml("> [!NOTE]\n>\n> **b**\n"), note + "<p><strong>b</strong></p>\n</blockquote>\n");
    EXPECT_EQ(markdownToHtml("> [!NOTE]\n> text\n"), note + "<p>text</p>\n</blockquote>\n");
    EXPECT_NE(markdownToHtml("> [!TIP]\n> a\n\n> [!TIP]\n> b\n").rfind("alert Tip"), std::string::npos);
    // Like GitHub, leave these alone
    for (const char* plain : {"> [!NOTE]\n", "> [!NOTE] text\n", "> [!OTHER]\n> text\n", "[!NOTE]\ntext\n"}) {
        EXPECT_EQ(markdownToHtml(plain).find("alert"), std::string::npos) << plain;
    }
}

TEST(MarkdownHtmlTest, RendersGitHubMarkdown) {
    std::string html = markdownToHtml(
        "# Title\n\n- **bold** [link](https://example.com)\n\n"
        "| a | b |\n|---|---|\n| 1 | 2 |\n\n> quote\n\n```\n<tag>\n```\n");
    for (const char* expected : {"<h1>Title</h1>", "<li>", "<strong>bold</strong>",
                                 "<a href=\"https://example.com\">link</a>", "<table>",
                                 "<blockquote>", "&lt;tag&gt;"}) {
        EXPECT_NE(html.find(expected), std::string::npos) << expected;
    }
}

// MainWindow Tests
class MainWindowTest : public ::testing::Test {
protected:
    GtkApplication* app = nullptr;
    MainWindow* window = nullptr;
    gchar* folder = nullptr;
    gchar* original_folder = nullptr;
    int dialogs_answered = 0;
    std::string about_version;
    gint answer = GTK_RESPONSE_CANCEL;
    guint timer = 0;
    const std::string set_file = "test_window.docgenset";
    const std::string text_file = "test_window.txt";
    
    void SetUp() override {
        g_setenv("LIBGL_ALWAYS_SOFTWARE", "1", FALSE);
        // Own folder, so that tests can run in parallel
        original_folder = g_get_current_dir();
        folder = g_dir_make_tmp("docgen-test-XXXXXX", nullptr);
        ASSERT_EQ(g_chdir(folder), 0);
        app = gtk_application_new("com.docgen.test", G_APPLICATION_NON_UNIQUE);
        ASSERT_TRUE(g_application_register(G_APPLICATION(app), nullptr, nullptr));
        window = new MainWindow(app);
        
        std::ofstream(set_file) << "[DOCUMENT_TITLE:Set Title]\n[SECTION:a.txt]\n[HEADLINE:One]\n"
                                   "[LEVEL:1]\n[TYPE:quote]\nText\n[END_SECTION]\n";
        std::ofstream(text_file) << "Some text";
        
        // Dialogs block until answered, so answer them from a timer
        timer = g_timeout_add(20, [](gpointer data) -> gboolean {
            auto* self = static_cast<MainWindowTest*>(data);
            GList* toplevels = gtk_window_list_toplevels();
            for (GList* l = toplevels; l; l = l->next) {
                if (GTK_IS_FILE_CHOOSER_DIALOG(l->data) && gtk_widget_get_visible(GTK_WIDGET(l->data))) {
                    self->answerFileChooser(GTK_FILE_CHOOSER(l->data));
                    break;
                }
                if (GTK_IS_ABOUT_DIALOG(l->data) && gtk_widget_get_visible(GTK_WIDGET(l->data))) {
                    self->about_version = gtk_about_dialog_get_version(GTK_ABOUT_DIALOG(l->data));
                    gtk_dialog_response(GTK_DIALOG(l->data), GTK_RESPONSE_CLOSE);
                    break;
                }
                if (GTK_IS_MESSAGE_DIALOG(l->data) && gtk_widget_get_visible(GTK_WIDGET(l->data))) {
                    self->dialogs_answered++;
                    gtk_dialog_response(GTK_DIALOG(l->data), self->answer);
                    break;
                }
            }
            g_list_free(toplevels);
            return G_SOURCE_CONTINUE;
        }, this);
    }
    
    // ----- File choosers -----
    std::vector<std::string> chosen_files;  // Empty to cancel
    int choosers_answered = 0;
    int chooser_ticks = 0;
    
    void answerFileChooser(GtkFileChooser* chooser) {
        // Choosers load folders in the background: set the files, then wait a moment
        if (chooser_ticks++ == 0) {
            const bool saving = gtk_file_chooser_get_action(chooser) == GTK_FILE_CHOOSER_ACTION_SAVE;
            for (const std::string& file : chosen_files) {
                if (saving) {
                    gtk_file_chooser_set_current_folder(chooser, folder);
                    gtk_file_chooser_set_current_name(chooser, file.c_str());
                } else {
                    gtk_file_chooser_select_filename(chooser, (std::string(folder) + "/" + file).c_str());
                }
            }
        } else if (chooser_ticks > 25) {
            chooser_ticks = 0;
            choosers_answered++;
            gtk_dialog_response(GTK_DIALOG(chooser), chosen_files.empty() ? GTK_RESPONSE_CANCEL : GTK_RESPONSE_ACCEPT);
        }
    }
    
    // ----- Widgets -----
    struct WidgetSearch { std::function<bool(GtkWidget*)> matches; GtkWidget* found; };
    static void findWidget(GtkWidget* widget, gpointer data) {
        auto* search = static_cast<WidgetSearch*>(data);
        if (search->found) return;
        if (search->matches(widget)) search->found = widget;
        else if (GTK_IS_CONTAINER(widget)) gtk_container_forall(GTK_CONTAINER(widget), findWidget, data);
    }
    GtkWidget* find(const std::function<bool(GtkWidget*)>& matches) {
        WidgetSearch search{matches, nullptr};
        findWidget(GTK_WIDGET(window->getWindow()), &search);
        return search.found;
    }
    GtkWidget* named(const char* name) {
        return find([name](GtkWidget* widget) { return strcmp(gtk_widget_get_name(widget), name) == 0; });
    }
    GtkListBox* outline() {
        return GTK_LIST_BOX(find([](GtkWidget* widget) { return GTK_IS_LIST_BOX(widget); }));
    }
    std::string headline() { return gtk_entry_get_text(GTK_ENTRY(named("headline"))); }
    
    // Outline rows from top to bottom, such as "Alpha|Beta (quote)"
    std::string rows() {
        std::string result;
        GtkListBoxRow* row;
        for (int i = 0; (row = gtk_list_box_get_row_at_index(outline(), i)); ++i) {
            auto text = [row](const char* key) {
                return std::string(gtk_label_get_text(GTK_LABEL(g_object_get_data(G_OBJECT(row), key))));
            };
            if (i > 0) result += "|";
            result += text("label");
            if (!text("type").empty()) result += " (" + text("type") + ")";
        }
        return result;
    }
    GtkTextBuffer* textBuffer() { return gtk_text_view_get_buffer(GTK_TEXT_VIEW(named("text"))); }
    std::string text() {
        GtkTextIter start, end;
        gtk_text_buffer_get_bounds(textBuffer(), &start, &end);
        gchar* string = gtk_text_buffer_get_text(textBuffer(), &start, &end, TRUE);
        std::string result = string;
        g_free(string);
        return result;
    }
    void type(const char* string) { gtk_text_buffer_insert_at_cursor(textBuffer(), string, -1); }
    std::string page() {
        GtkWidget* stack = gtk_widget_get_ancestor(named("text"), GTK_TYPE_STACK);
        return gtk_stack_get_visible_child_name(GTK_STACK(stack));
    }
    void select(int index) {
        gtk_list_box_select_row(outline(), gtk_list_box_get_row_at_index(outline(), index));
    }
    void pressKey(guint key, guint modifiers = 0) {
        GdkEvent* event = gdk_event_new(GDK_KEY_PRESS);
        event->key.keyval = key;
        event->key.state = modifiers;
        gboolean handled = FALSE;
        g_signal_emit_by_name(outline(), "key-press-event", event, &handled);
        gdk_event_free(event);
        EXPECT_TRUE(handled);
    }
    void openOutline() {
        Document document;
        document.sections = {makeSection("Alpha", 1), makeSection("Beta", 2), makeSection("Gamma", 1)};
        ASSERT_TRUE(document.saveToFile(set_file));
        window->openFile(set_file);
        ASSERT_EQ(rows(), "Alpha|Beta|Gamma");
    }
    static void runMainLoop(int milliseconds) {
        bool done = false;
        g_timeout_add(milliseconds, [](gpointer data) -> gboolean {
            *static_cast<bool*>(data) = true;
            return G_SOURCE_REMOVE;
        }, &done);
        while (!done) g_main_context_iteration(nullptr, TRUE);
    }
    
    void TearDown() override {
        if (timer) g_source_remove(timer);
        if (window) gtk_widget_destroy(GTK_WIDGET(window->getWindow()));
        delete window;
        g_clear_object(&app);
        std::remove(set_file.c_str());
        std::remove(text_file.c_str());
        EXPECT_EQ(g_chdir(original_folder), 0);
        EXPECT_EQ(g_rmdir(folder), 0) << "Files left in " << folder;
        g_free(folder);
        g_free(original_folder);
    }
    
    std::string title() const { return gtk_window_get_title(window->getWindow()); }
    
    // True if the window would stay open
    bool closeBlocked() {
        gboolean handled = FALSE;
        GdkEvent* event = gdk_event_new(GDK_DELETE);
        g_signal_emit_by_name(window->getWindow(), "delete-event", event, &handled);
        gdk_event_free(event);
        return handled;
    }
    
    struct MenuSearch { const char* label; GtkWidget* found; };
    static void findMenuItem(GtkWidget* widget, gpointer data) {
        auto* search = static_cast<MenuSearch*>(data);
        if (GTK_IS_MENU_ITEM(widget)) {
            const gchar* label = gtk_menu_item_get_label(GTK_MENU_ITEM(widget));
            if (label && strcmp(label, search->label) == 0) search->found = widget;
            GtkWidget* submenu = gtk_menu_item_get_submenu(GTK_MENU_ITEM(widget));
            if (submenu) gtk_container_foreach(GTK_CONTAINER(submenu), findMenuItem, data);
        } else if (GTK_IS_CONTAINER(widget)) {
            gtk_container_foreach(GTK_CONTAINER(widget), findMenuItem, data);
        }
    }
    void chooseMenuItem(const char* label) {
        MenuSearch search{label, nullptr};
        findMenuItem(GTK_WIDGET(window->getWindow()), &search);
        ASSERT_NE(search.found, nullptr) << label;
        gtk_menu_item_activate(GTK_MENU_ITEM(search.found));
    }
};

TEST_F(MainWindowTest, OpenSetIsNotAnUnsavedChange) {
    window->openFile(set_file);
    EXPECT_EQ(window->getDocumentTitle(), "Set Title");
    EXPECT_EQ(title(), "Doc Generator [test_window.docgenset]");
    EXPECT_FALSE(window->hasUnsavedChanges());
    EXPECT_FALSE(closeBlocked());
    EXPECT_EQ(dialogs_answered, 0);
}

TEST_F(MainWindowTest, OpenTextFileAddsSection) {
    window->openFile(text_file);
    EXPECT_TRUE(window->hasUnsavedChanges());
    EXPECT_EQ(title(), "*Doc Generator");
    EXPECT_EQ(dialogs_answered, 0);
}

TEST_F(MainWindowTest, OpenInvalidFilesShowsError) {
    window->openFile("does_not_exist.txt");
    window->openFile(".");
    std::ofstream(text_file, std::ios::binary) << "\xff\xfe broken";
    window->openFile(text_file);
    EXPECT_EQ(dialogs_answered, 3);
    EXPECT_FALSE(window->hasUnsavedChanges());
}

TEST_F(MainWindowTest, CancelKeepsUnsavedChanges) {
    window->openFile(text_file);
    
    EXPECT_TRUE(closeBlocked());
    window->openFile(set_file);
    chooseMenuItem("Clear All");
    
    EXPECT_EQ(dialogs_answered, 3);
    EXPECT_TRUE(window->hasUnsavedChanges());
    EXPECT_EQ(window->getDocumentTitle(), "Default title");
}

TEST_F(MainWindowTest, DontSaveDiscardsChanges) {
    answer = GTK_RESPONSE_NO;
    window->openFile(text_file);
    EXPECT_FALSE(closeBlocked());
    
    window->openFile(set_file);
    EXPECT_EQ(window->getDocumentTitle(), "Set Title");
    EXPECT_FALSE(window->hasUnsavedChanges());
    
    window->openFile(text_file);
    chooseMenuItem("Clear All");
    EXPECT_EQ(dialogs_answered, 3);
    EXPECT_FALSE(window->hasUnsavedChanges());
    EXPECT_EQ(title(), "Doc Generator");
    EXPECT_EQ(window->getDocumentTitle(), "Default title");
}

TEST_F(MainWindowTest, SaveWritesToCurrentFileWithoutAsking) {
    window->openFile(set_file);
    window->openFile(text_file);
    EXPECT_EQ(title(), "*Doc Generator [test_window.docgenset]");
    
    chooseMenuItem("Save");
    EXPECT_EQ(dialogs_answered, 0);
    EXPECT_EQ(title(), "Doc Generator [test_window.docgenset]");
    
    std::string saved = TextViewer().loadFile(set_file);
    EXPECT_NE(saved.find("[DOCUMENT_TITLE:Set Title]"), std::string::npos);
    EXPECT_NE(saved.find("[SECTION:test_window.txt]\n[HEADLINE:Test window]"), std::string::npos);
}

TEST_F(MainWindowTest, UndoAndRedo) {
    window->openFile(set_file);
    window->undo();  // Opening a set cannot be undone
    EXPECT_EQ(window->getDocumentTitle(), "Set Title");
    
    window->openFiles({text_file, text_file});
    EXPECT_TRUE(window->hasUnsavedChanges());
    window->undo();  // Both files are one step, back to the saved state
    EXPECT_FALSE(window->hasUnsavedChanges());
    window->redo();
    EXPECT_TRUE(window->hasUnsavedChanges());
    window->undo();
    
    chooseMenuItem("Clear All");
    EXPECT_EQ(window->getDocumentTitle(), "Default title");
    EXPECT_FALSE(window->hasUnsavedChanges());
    window->undo();
    EXPECT_EQ(window->getDocumentTitle(), "Set Title");
    EXPECT_TRUE(window->hasUnsavedChanges());
    EXPECT_EQ(dialogs_answered, 0);
}

TEST_F(MainWindowTest, OpenSeveralFilesReportsErrorsOnce) {
    window->openFiles({"missing1.txt", text_file, "missing2.txt"});
    EXPECT_EQ(dialogs_answered, 1);
    EXPECT_TRUE(window->hasUnsavedChanges());
}

TEST_F(MainWindowTest, OutlineFollowsDocument) {
    EXPECT_FALSE(gtk_widget_is_sensitive(named("remove")));
    openOutline();
    EXPECT_EQ(headline(), "Alpha");
    
    select(1);
    EXPECT_EQ(headline(), "Beta");
    EXPECT_EQ(gtk_combo_box_get_active(GTK_COMBO_BOX(named("level"))), 1);
    EXPECT_STREQ(gtk_combo_box_get_active_id(GTK_COMBO_BOX(named("type"))), "text");
    EXPECT_FALSE(window->hasUnsavedChanges());  // Selecting is not a change
}

TEST_F(MainWindowTest, EditSelectedSection) {
    openOutline();
    select(1);
    gtk_entry_set_text(GTK_ENTRY(named("headline")), "Renamed <b>");
    gtk_combo_box_set_active_id(GTK_COMBO_BOX(named("type")), "quote");
    gtk_combo_box_set_active(GTK_COMBO_BOX(named("level")), 2);
    EXPECT_EQ(rows(), "Alpha|Renamed <b> (quote)|Gamma");
    
    gtk_entry_set_text(GTK_ENTRY(named("headline")), "");
    EXPECT_EQ(rows(), "Alpha|Beta.txt (quote)|Gamma");  // File name without a headline
    
    gtk_entry_set_text(GTK_ENTRY(named("document-title")), "New Title");
    EXPECT_EQ(window->getDocumentTitle(), "New Title");
    
    ASSERT_TRUE(window->save());
    Document saved;
    ASSERT_TRUE(saved.loadFromFile(set_file));
    EXPECT_EQ(saved.title, "New Title");
    EXPECT_EQ(saved.sections[1].type, "quote");
    EXPECT_EQ(saved.sections[1].level, 3);
}

TEST_F(MainWindowTest, MoveSectionsWithKeyboard) {
    openOutline();
    pressKey(GDK_KEY_Down, GDK_MOD1_MASK);
    EXPECT_EQ(rows(), "Gamma|Alpha|Beta");
    EXPECT_EQ(headline(), "Alpha");  // Stays selected
    pressKey(GDK_KEY_Up, GDK_MOD1_MASK);
    EXPECT_EQ(rows(), "Alpha|Beta|Gamma");
    EXPECT_FALSE(window->hasUnsavedChanges());
}

TEST_F(MainWindowTest, RemoveSectionsAndUndo) {
    openOutline();
    select(2);
    pressKey(GDK_KEY_Delete);
    EXPECT_EQ(rows(), "Alpha|Beta");
    EXPECT_EQ(headline(), "Beta");
    gtk_button_clicked(GTK_BUTTON(named("remove")));
    gtk_button_clicked(GTK_BUTTON(named("remove")));
    EXPECT_EQ(rows(), "");
    EXPECT_FALSE(gtk_widget_is_sensitive(named("remove")));
    
    window->undo();
    EXPECT_EQ(rows(), "Alpha");
    window->undo();
    window->undo();
    EXPECT_EQ(rows(), "Alpha|Beta|Gamma");
    EXPECT_FALSE(window->hasUnsavedChanges());
}

TEST_F(MainWindowTest, HeadlinesComeFromFileNames) {
    std::ofstream("my_first-chapter.md") << "Text";
    std::ofstream("own_heading.md") << "# Heading\n";
    window->openFiles({"my_first-chapter.md", "own_heading.md"});
    EXPECT_EQ(rows(), "My first chapter|own_heading.md");
    std::remove("my_first-chapter.md");
    std::remove("own_heading.md");
}

TEST_F(MainWindowTest, OpenAndAddWithFileChooser) {
    chosen_files = {set_file};
    chooseMenuItem("Open Set...");
    EXPECT_EQ(window->getDocumentTitle(), "Set Title");
    chosen_files = {text_file};
    chooseMenuItem("Add Files...");
    EXPECT_EQ(rows(), "One (quote)|Test window");
    
    chosen_files = {};
    chooseMenuItem("Add Files...");
    EXPECT_EQ(rows(), "One (quote)|Test window");
    EXPECT_EQ(choosers_answered, 3);
}

TEST_F(MainWindowTest, SaveAsAsksForFile) {
    window->openFile(text_file);
    EXPECT_FALSE(window->save());  // Chooser cancelled
    EXPECT_TRUE(window->hasUnsavedChanges());
    
    chosen_files = {"test_saved.docgenset"};
    EXPECT_TRUE(window->save());
    EXPECT_EQ(title(), "Doc Generator [test_saved.docgenset]");
    EXPECT_EQ(choosers_answered, 2);
    std::remove("test_saved.docgenset");
}

TEST_F(MainWindowTest, ExportWritesFiles) {
    window->openFile(set_file);
    chosen_files = {"test_export.md"};
    chooseMenuItem("Export Markdown...");
    chosen_files = {"test_export.adoc"};
    chooseMenuItem("Export AsciiDoc...");
    
    EXPECT_EQ(TextViewer().loadFile("test_export.md"), "# Set Title\n\n## One\n\n> Text\n\n");
    EXPECT_EQ(TextViewer().loadFile("test_export.adoc"),
              "= Set Title\n\n== One\n\n[quote]\n____\nText\n____\n\n");
    EXPECT_FALSE(window->hasUnsavedChanges());
    std::remove("test_export.md");
    std::remove("test_export.adoc");
}

TEST_F(MainWindowTest, ExportCanBeCancelled) {
    window->openFile(text_file);
    chooseMenuItem("Export Markdown...");  // Save prompt cancelled
    EXPECT_EQ(choosers_answered, 0);
    
    answer = GTK_RESPONSE_NO;
    chooseMenuItem("Export Markdown...");  // Chooser cancelled
    EXPECT_EQ(choosers_answered, 1);
    EXPECT_TRUE(window->hasUnsavedChanges());
}

TEST_F(MainWindowTest, EditTextAndUndo) {
    openOutline();
    EXPECT_EQ(text(), "Content");
    gtk_widget_grab_focus(named("text"));
    
    select(1);
    type("New ");  // The cursor starts at the beginning
    type("\xC3\xA4 ");
    EXPECT_EQ(text(), "New \xC3\xA4 Content");
    select(2);
    EXPECT_EQ(text(), "Content");
    type("Other ");
    
    ASSERT_TRUE(window->save());
    Document saved;
    ASSERT_TRUE(saved.loadFromFile(set_file));
    EXPECT_EQ(saved.sections[0].content, "Content");
    EXPECT_EQ(saved.sections[1].content, "New \xC3\xA4 Content");
    EXPECT_EQ(saved.sections[2].content, "Other Content");
    
    window->undo();
    EXPECT_EQ(text(), "Content");
    select(0);
    window->undo();  // Typing is one step, and undo shows where it happened
    EXPECT_EQ(headline(), "Beta");
    EXPECT_EQ(text(), "Content");
    window->redo();
    EXPECT_EQ(text(), "New \xC3\xA4 Content");
}

TEST_F(MainWindowTest, UndoHandlesSharedBytesOfDifferentCharacters) {
    openOutline();
    gtk_widget_grab_focus(named("text"));
    gtk_text_buffer_set_text(textBuffer(), "x\xC3\xA4y", -1);
    select(1);
    select(0);
    gtk_text_buffer_set_text(textBuffer(), "x\xC3\xB6y", -1);  // Same first byte
    window->undo();
    EXPECT_EQ(text(), "x\xC3\xA4y");
    select(1);
    select(0);
    gtk_text_buffer_set_text(textBuffer(), "x\xC4\xA4y", -1);  // Same last byte
    window->undo();
    EXPECT_EQ(text(), "x\xC3\xA4y");
}

TEST_F(MainWindowTest, EditedTextSurvivesUndoAndSave) {
    const std::string texts[] = {"", "\n", "Line\n", "Line\n\n", "\n\n\tLine  \n", "[END_SECTION]\n[SECTION]", "a\r\nb\r\n"};
    for (const std::string& edited : texts) {
        SCOPED_TRACE(edited);
        answer = GTK_RESPONSE_NO;
        openOutline();
        select(1);
        gtk_text_buffer_set_text(textBuffer(), edited.c_str(), -1);
        gtk_entry_set_text(GTK_ENTRY(named("headline")), "Changed");
        window->undo();
        EXPECT_EQ(text(), edited);
        
        ASSERT_TRUE(window->save());
        Document saved;
        ASSERT_TRUE(saved.loadFromFile(set_file));
        EXPECT_EQ(saved.sections[1].content, edited);
        EXPECT_EQ(saved.sections.size(), 3u);
    }
}

TEST_F(MainWindowTest, ActivatingSectionOpensEditor) {
    openOutline();
    EXPECT_EQ(page(), "preview");
    g_signal_emit_by_name(outline(), "row-activated", gtk_list_box_get_row_at_index(outline(), 1));
    EXPECT_EQ(page(), "text");
}

TEST_F(MainWindowTest, DoubleClickMovesFocusToEditor) {
    openOutline();
    window->show();  // Mouse events need a visible window
    runMainLoop(200);
    GtkWidget* row = GTK_WIDGET(gtk_list_box_get_row_at_index(outline(), 1));
    GtkAllocation allocation;
    gtk_widget_get_allocation(row, &allocation);
    const GdkEventType types[] = {GDK_BUTTON_PRESS, GDK_BUTTON_RELEASE, GDK_BUTTON_PRESS, GDK_BUTTON_RELEASE};
    guint32 time = 1000;
    for (GdkEventType type : types) {
        GdkEvent* event = gdk_event_new(type);
        event->button.window = GDK_WINDOW(g_object_ref(gtk_widget_get_window(GTK_WIDGET(outline()))));
        event->button.time = time += 50;
        event->button.button = 1;
        event->button.state = type == GDK_BUTTON_RELEASE ? GDK_BUTTON1_MASK : 0;
        event->button.x = allocation.x + 30;
        event->button.y = allocation.y + allocation.height / 2;
        gdk_event_set_device(event, gdk_seat_get_pointer(gdk_display_get_default_seat(gdk_display_get_default())));
        gtk_main_do_event(event);
        gdk_event_free(event);
    }
    EXPECT_EQ(headline(), "Beta");
    EXPECT_EQ(page(), "text");
    EXPECT_EQ(gtk_window_get_focus(window->getWindow()), named("text"));
}

// ----- Drag and drop -----
// GTK starts a drag without the mouse on X11 only. The tests then pass the movements
// and the drop to the outline themselves: real ones would go to the topmost window,
// which may belong to another test.
class DragTest : public MainWindowTest {
protected:
    GdkDragContext* drag = nullptr;
    
    void SetUp() override {
        MainWindowTest::SetUp();
        if (!GDK_IS_X11_DISPLAY(gdk_display_get_default())) GTEST_SKIP() << "Needs X11";
    }
    void TearDown() override {
        cancelDrag();
        MainWindowTest::TearDown();
    }
    
    void showOutline(int section_count) {
        Document document;
        for (int i = 0; i < section_count; ++i) {
            document.sections.push_back(makeSection(std::string(1, static_cast<char>('A' + i)), 1));
        }
        ASSERT_TRUE(document.saveToFile(set_file));
        window->openFile(set_file);
        window->show();
        runMainLoop(300);
    }
    GtkWidget* row(int index) { return GTK_WIDGET(gtk_list_box_get_row_at_index(outline(), index)); }
    // A height in the list; `part` is 0 at the top of the row and 1 at its bottom
    int rowY(int index, double part) {
        GtkAllocation allocation;
        gtk_widget_get_allocation(row(index), &allocation);
        return allocation.y + static_cast<int>(allocation.height * part);
    }
    // The drop line, such as "above 1", or "" if there is none
    std::string line() {
        std::string result;
        for (int i = 0; row(i); ++i) {
            GtkStyleContext* style = gtk_widget_get_style_context(row(i));
            if (gtk_style_context_has_class(style, "drop-above")) result += "above " + std::to_string(i);
            if (gtk_style_context_has_class(style, "drop-below")) result += "below " + std::to_string(i);
        }
        return result;
    }
    
    void startDrag(GtkWidget* source, const char* target, GdkDragAction action) {
        GtkTargetEntry entry = {const_cast<gchar*>(target), 0, 0};
        GtkTargetList* targets = gtk_target_list_new(&entry, 1);
        GdkEvent* event = gdk_event_new(GDK_BUTTON_PRESS);
        event->button.window = GDK_WINDOW(g_object_ref(gtk_widget_get_window(source)));
        event->button.button = 1;
        gdk_event_set_device(event, gdk_seat_get_pointer(gdk_display_get_default_seat(gdk_display_get_default())));
        // A drag needs the pointer, which a test running at the same time may be using
        for (int i = 0; i < 100 && !drag; ++i) {
            drag = gtk_drag_begin_with_coordinates(source, targets, action, 1, event, 5, 5);
            if (!drag) runMainLoop(100);
        }
        gdk_event_free(event);
        gtk_target_list_unref(targets);
        ASSERT_NE(drag, nullptr);
        g_object_ref(drag);
        // The outline can only answer a drag that is over a window
        gdk_drag_motion(drag, gtk_widget_get_window(GTK_WIDGET(window->getWindow())), GDK_DRAG_PROTO_ROOTWIN,
                        0, 0, action, action, GDK_CURRENT_TIME);
    }
    void startRowDrag(int index) {
        startDrag(gtk_bin_get_child(GTK_BIN(row(index))), "DOCGEN_SECTION", GDK_ACTION_MOVE);
    }
    void cancelDrag() {
        if (!drag) return;
        gtk_drag_cancel(drag);
        runMainLoop(100);
        g_clear_object(&drag);
    }
    
    // Returns what a drop would do
    GdkDragAction dragTo(int y) {
        gboolean handled = FALSE;
        g_signal_emit_by_name(outline(), "drag-motion", drag, 50, y, GDK_CURRENT_TIME, &handled);
        EXPECT_TRUE(handled);
        return gdk_drag_context_get_selected_action(drag);
    }
    void drop(int y, const char* target, guint info, const std::vector<std::string>& uris = {}) {
        // Only GTK can create selection data, so get it from a clipboard of our own
        const std::string name = "DOCGEN_TEST_" + std::to_string(getpid());
        GtkClipboard* clipboard = gtk_clipboard_get(gdk_atom_intern(name.c_str(), FALSE));
        GtkTargetEntry entry = {const_cast<gchar*>(target), 0, info};
        auto fill = [](GtkClipboard*, GtkSelectionData* data, guint, gpointer user_data) {
            std::vector<gchar*> list;
            for (const std::string& uri : *static_cast<const std::vector<std::string>*>(user_data)) {
                list.push_back(const_cast<gchar*>(uri.c_str()));
            }
            list.push_back(nullptr);
            if (!gtk_selection_data_set_uris(data, list.data())) {
                gtk_selection_data_set(data, gtk_selection_data_get_target(data), 8, (const guchar*)"", 1);
            }
        };
        gtk_clipboard_set_with_data(clipboard, &entry, 1, fill, [](GtkClipboard*, gpointer) {},
                                    const_cast<std::vector<std::string>*>(&uris));
        GtkSelectionData* data = gtk_clipboard_wait_for_contents(clipboard, gdk_atom_intern(target, FALSE));
        gtk_clipboard_clear(clipboard);
        ASSERT_NE(data, nullptr);
        
        g_signal_emit_by_name(outline(), "drag-leave", drag, GDK_CURRENT_TIME);  // GTK sends this first
        g_signal_emit_by_name(outline(), "drag-data-received", drag, 50, y, data, info, GDK_CURRENT_TIME);
        gtk_selection_data_free(data);
        
        // Dropped files are opened when the app is idle, so wait for something less urgent
        bool done = false;
        g_idle_add_full(G_PRIORITY_LOW, [](gpointer data) -> gboolean {
            *static_cast<bool*>(data) = true;
            return G_SOURCE_REMOVE;
        }, &done, nullptr);
        while (!done) g_main_context_iteration(nullptr, TRUE);
    }
    void dropSection(int y) { drop(y, "DOCGEN_SECTION", 0); }
};

TEST_F(DragTest, MovesSection) {
    showOutline(3);
    startRowDrag(0);
    EXPECT_EQ(dragTo(rowY(1, 0.25)), GDK_ACTION_MOVE);
    EXPECT_EQ(line(), "above 1");
    dragTo(rowY(1, 0.75));
    EXPECT_EQ(line(), "above 2");
    dragTo(rowY(2, 0.75));
    EXPECT_EQ(line(), "below 2");
    const int empty_area = rowY(2, 1) + 50;
    dragTo(empty_area);
    EXPECT_EQ(line(), "below 2");
    
    dropSection(empty_area);
    EXPECT_EQ(line(), "");
    EXPECT_EQ(rows(), "B|C|A");
    EXPECT_EQ(headline(), "A");
    window->undo();
    EXPECT_EQ(rows(), "A|B|C");
}

TEST_F(DragTest, DropsBetweenSections) {
    showOutline(3);
    startRowDrag(2);
    dropSection(rowY(0, 0.75));
    EXPECT_EQ(rows(), "A|C|B");
}

TEST_F(DragTest, CancelledDragMovesNothing) {
    showOutline(3);
    startRowDrag(2);
    cancelDrag();
    
    // The outline has forgotten the section, so this counts as a drag from elsewhere
    startDrag(GTK_WIDGET(window->getWindow()), "DOCGEN_SECTION", GDK_ACTION_COPY);
    EXPECT_EQ(dragTo(rowY(0, 0.25)), GDK_ACTION_COPY);
    EXPECT_EQ(line(), "");
    dropSection(rowY(0, 0.25));
    EXPECT_EQ(rows(), "A|B|C");
    EXPECT_FALSE(window->hasUnsavedChanges());
}

TEST_F(DragTest, ScrollsNearTheEdges) {
    showOutline(26);
    GtkAdjustment* scroll = gtk_scrolled_window_get_vadjustment(
        GTK_SCROLLED_WINDOW(gtk_widget_get_ancestor(GTK_WIDGET(outline()), GTK_TYPE_SCROLLED_WINDOW)));
    const int height = static_cast<int>(gtk_adjustment_get_page_size(scroll));
    ASSERT_GT(gtk_adjustment_get_upper(scroll), height + 30);
    startRowDrag(0);
    dragTo(height / 2);
    EXPECT_EQ(gtk_adjustment_get_value(scroll), 0);
    dragTo(height - 5);
    EXPECT_EQ(gtk_adjustment_get_value(scroll), 15);
    dragTo(15 + 5);
    EXPECT_EQ(gtk_adjustment_get_value(scroll), 0);
}

TEST_F(DragTest, DroppedFilesAreAdded) {
    showOutline(2);
    startDrag(GTK_WIDGET(window->getWindow()), "text/uri-list", GDK_ACTION_COPY);
    EXPECT_EQ(dragTo(rowY(0, 0.25)), GDK_ACTION_COPY);
    EXPECT_EQ(line(), "");  // Files are added at the end
    
    gchar* uri = g_filename_to_uri((std::string(folder) + "/" + text_file).c_str(), nullptr, nullptr);
    drop(rowY(0, 0.25), "text/uri-list", 1, {"https://example.com/not-a-file", uri});
    g_free(uri);
    EXPECT_EQ(rows(), "A|B|Test window");
    
    drop(rowY(0, 0.25), "text/uri-list", 1, {"https://example.com/not-a-file"});
    EXPECT_EQ(rows(), "A|B|Test window");
    EXPECT_EQ(dialogs_answered, 0);
}

TEST_F(MainWindowTest, OutlineIgnoresOtherKeys) {
    openOutline();
    gboolean handled = TRUE;
    GdkEvent* event = gdk_event_new(GDK_KEY_PRESS);
    event->key.keyval = GDK_KEY_Delete;
    event->key.state = GDK_CONTROL_MASK;
    g_signal_emit_by_name(outline(), "key-press-event", event, &handled);
    gdk_event_free(event);
    EXPECT_FALSE(handled);
    EXPECT_EQ(rows(), "Alpha|Beta|Gamma");
}

TEST_F(MainWindowTest, NewSection) {
    chooseMenuItem("New Section");
    EXPECT_EQ(rows(), "New section");
    EXPECT_EQ(page(), "text");
    EXPECT_TRUE(window->hasUnsavedChanges());
    
    answer = GTK_RESPONSE_NO;
    openOutline();
    select(0);
    chooseMenuItem("New Section");  // After the subsections
    gtk_entry_set_text(GTK_ENTRY(named("headline")), "Delta");
    EXPECT_EQ(rows(), "Alpha|Beta|Delta|Gamma");
    EXPECT_EQ(gtk_combo_box_get_active(GTK_COMBO_BOX(named("level"))), 0);
    EXPECT_EQ(text(), "");
    window->undo();
    EXPECT_EQ(rows(), "Alpha|Beta|New section|Gamma");
}

TEST_F(MainWindowTest, AboutShowsVersion) {
    chooseMenuItem("About DocGen");
    EXPECT_EQ(about_version, DOCGEN_VERSION);
}

// Runs the preview until it shows the document
TEST_F(MainWindowTest, PreviewShowsDocument) {
    openOutline();
    window->show();
    WebKitWebView* view = WEBKIT_WEB_VIEW(find([](GtkWidget* widget) { return WEBKIT_IS_WEB_VIEW(widget); }));
    std::string text;
    for (int i = 0; i < 50 && text.find("Gamma") == std::string::npos; ++i) {
        runMainLoop(100);
        bool done = false;
        struct Result { std::string* text; bool* done; } result{&text, &done};
        webkit_web_view_evaluate_javascript(view, "document.body.innerText", -1, nullptr, nullptr, nullptr,
            [](GObject* source, GAsyncResult* async, gpointer data) {
                auto* result = static_cast<Result*>(data);
                JSCValue* value = webkit_web_view_evaluate_javascript_finish(WEBKIT_WEB_VIEW(source), async, nullptr);
                if (value) {
                    gchar* string = jsc_value_to_string(value);
                    *result->text = string;
                    g_free(string);
                    g_object_unref(value);
                }
                *result->done = true;
            }, &result);
        while (!done) g_main_context_iteration(nullptr, TRUE);
    }
    EXPECT_NE(text.find("Default title"), std::string::npos);
    EXPECT_NE(text.find("Gamma"), std::string::npos);
    select(2);  // Scrolls the preview
    runMainLoop(100);
}

// Main function with GTK environment setup
int main(int argc, char **argv) {
    ::testing::InitGoogleTest(&argc, argv);
    ::testing::AddGlobalTestEnvironment(new GtkTestEnvironment);
    return RUN_ALL_TESTS();
}
