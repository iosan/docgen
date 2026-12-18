// =====================
// MainWindow.h
// =====================
// Main application window and UI controller.
// Handles menu, preview, and document title management.
// =====================

#ifndef MAIN_WINDOW_H
#define MAIN_WINDOW_H

#include <gtk/gtk.h>
#include <webkit2/webkit2.h>
#include <string>
#include <vector>
#include "document.h"
#include "outline_view.h"
#include "text_viewer.h"

class MainWindow {
public:
    // ----- Construction & Destruction -----
    MainWindow(GtkApplication* app);
    ~MainWindow();

    // ----- UI Control -----
    void show();
    GtkWindow* getWindow() const;
    std::string getDocumentTitle() const;
    bool hasUnsavedChanges() const { return has_unsaved_changes_; }

    // ----- File Operations -----
    // Opens .docgenset files as the current set and adds all others as sections
    void openFiles(const std::vector<std::string>& filepaths);
    void openFile(const std::string& filepath) { openFiles({filepath}); }

    // Saves to the current file, or asks for one. False if cancelled or failed
    bool save();
    bool saveAs();

    // ----- Undo -----
    void undo();
    void redo();

private:
    // ----- Window & Containers -----
    GtkWidget* window_;
    GtkWidget* main_vbox_;

    // ----- Components -----
    OutlineView outline_;
    TextViewer text_viewer_;
    GtkWidget* document_title_entry_;
    GtkWidget* section_bar_ = nullptr; // Settings of the selected section
    GtkWidget* headline_entry_ = nullptr;
    GtkWidget* level_combo_ = nullptr;
    GtkWidget* type_combo_ = nullptr;
    GtkWidget* pages_ = nullptr;     // Preview and text editor
    GtkWidget* text_view_ = nullptr; // Text of the selected section
    WebKitWebView* preview_web_view_;
    std::string preview_body_;      // HTML the preview should show
    std::string preview_base_uri_;  // Folder that relative image paths refer to
    bool preview_loaded_ = false;   // Page is ready for in-place updates

    // ----- UI Creation Methods -----
    void createMenuBar();
    void createUI();
    GtkWidget* createHint();
    GtkWidget* createSectionBar();
    GtkWidget* createPages();
    GtkWidget* createPreview();
    GtkWidget* createEditor();
    void updatePreview();
    void sendPreviewBody();
    void scrollPreviewTo(int index);

    // ----- Menu Callbacks (static for GTK compatibility) -----
    static void onNewSection(GtkMenuItem* item, gpointer user_data);
    static void onAddSection(GtkMenuItem* item, gpointer user_data);
    static void onSave(GtkMenuItem* item, gpointer user_data);
    static void onSaveAs(GtkMenuItem* item, gpointer user_data);
    static void onOpenSet(GtkMenuItem* item, gpointer user_data);
    static void onExportAsciiDoc(GtkMenuItem* item, gpointer user_data);
    static void onExportMarkdown(GtkMenuItem* item, gpointer user_data);
    static void onClearAll(GtkMenuItem* item, gpointer user_data);
    static void onQuit(GtkMenuItem* item, gpointer user_data);
    static void onAbout(GtkMenuItem* item, gpointer user_data);

    // ----- Helper Methods -----
    bool promptSaveIfNeeded(); // False if the user cancelled
    bool writeSet(const std::string& filepath);
    void exportDocument(const char* format, const std::string& extension, const std::string& content);
    void markChanged();
    void loadSet(const std::string& filepath);
    void addTextFiles(const std::vector<std::string>& filepaths);
    void addTextFile(const std::string& filepath); // Throws on failure
    void showError(const std::string& message);
    void updateTitle();

    // ----- Section Operations -----
    void selectSection(int index);
    void moveSection(size_t index, size_t before);
    void removeSection(int index);
    void newSection();
    void editText();

    void restoreState(const std::string& state);
    void resetHistory(); // The current state becomes the saved one
    void refresh(); // Shows the current document everywhere in the window

    // ----- State Tracking -----
    bool has_unsaved_changes_;
    std::string current_set_file_;
    Document document_;
    int selected_ = -1; // Index of the selected section, -1 if there are none
    bool updating_ = false; // The window is being filled, so widget changes are not edits

    // Each state is the document as .docgenset text
    std::string state_;
    std::string saved_state_;
    std::vector<std::string> undo_states_;
    std::vector<std::string> redo_states_;
    gint64 last_change_time_ = 0;

    GtkWidget* undo_item_ = nullptr;
    GtkWidget* redo_item_ = nullptr;
    GtkWidget* sections_stack_ = nullptr; // Shows a hint while there are no sections
};

#endif // MAIN_WINDOW_H
