// =====================
// outline_view.h
// =====================
// List of the document's sections, indented by level. Shows the document and
// reports what the user wants to change; it does not change anything itself.
// =====================

#ifndef OUTLINE_VIEW_H
#define OUTLINE_VIEW_H

#include <gtk/gtk.h>
#include <functional>
#include <string>
#include <vector>
#include "document.h"

using FilesCallback = std::function<void(std::vector<std::string>)>;

// Passes files dropped from another program to the callback
void reportDroppedFiles(GtkSelectionData* selection_data, const FilesCallback& callback);

class OutlineView {
public:
    OutlineView();

    GtkWidget* getWidget() const { return scrolled_; }
    void update(const Document& document, int selected); // -1 for no selection

    std::function<void(int index)> on_select;
    std::function<void(int index)> on_activate; // Double-click or Enter
    std::function<void(size_t index, size_t before)> on_move; // See Document::moveSubtree()
    std::function<void(int index, bool up)> on_step;
    std::function<void(int index)> on_remove;
    FilesCallback on_files_dropped;

private:
    GtkWidget* scrolled_;
    GtkWidget* list_;
    bool updating_ = false;
    bool activate_on_release_ = false; // A double-click is in progress
    int dragged_index_ = -1;

    void addRow();
    void updateRow(GtkListBoxRow* row, const Section& section);
    int selectedIndex() const;

    // The gap at a height in the list, as the index of the section after it
    int gapAt(int y) const;
    void showGap(int gap);

    static void onDragBegin(GtkWidget* handle, GdkDragContext* context, gpointer user_data);
    static gboolean onDragMotion(GtkWidget* widget, GdkDragContext* context,
                                 gint x, gint y, guint time, gpointer user_data);
    static void onDragDataReceived(GtkWidget* widget, GdkDragContext* context, gint x, gint y,
                                   GtkSelectionData* selection_data, guint info, guint time, gpointer user_data);
    static gboolean onKeyPress(GtkWidget* widget, GdkEventKey* event, gpointer user_data);
};

#endif // OUTLINE_VIEW_H
