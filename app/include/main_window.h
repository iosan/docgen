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
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "section_manager.h"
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
    std::unique_ptr<SectionManager> section_manager_;
    TextViewer text_viewer_;
    GtkWidget* document_title_entry_;
    WebKitWebView* preview_web_view_;
    std::string preview_body_;      // HTML the preview should show
    std::string preview_base_uri_;  // Folder that relative image paths refer to
    bool preview_loaded_ = false;   // Page is ready for in-place updates

    // ----- UI Creation Methods -----
    void createMenuBar();
    void createUI();
    GtkWidget* createPreview();
    void updatePreview();
    void sendPreviewBody();

    // ----- Menu Callbacks (static for GTK compatibility) -----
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
    std::string currentState() const;
    void restoreState(const std::string& state);
    void resetHistory(); // The current state becomes the saved one
    void refresh(); // Brings title, preview, menus and hint up to date

    // ----- State Tracking -----
    bool has_unsaved_changes_;
    std::string current_set_file_;
    bool updating_ = false; // Ignore change notifications while applying several changes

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
