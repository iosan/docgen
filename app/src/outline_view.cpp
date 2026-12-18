#include "outline_view.h"

enum DragTarget { TARGET_SECTION = 0, TARGET_FILES = 1 };

static GtkTargetEntry target_list[] = {
    { (gchar*)"DOCGEN_SECTION", GTK_TARGET_SAME_APP, TARGET_SECTION },
    { (gchar*)"text/uri-list", 0, TARGET_FILES }
};

void reportDroppedFiles(GtkSelectionData* selection_data, const FilesCallback& callback) {
    gchar** uris = gtk_selection_data_get_uris(selection_data);
    if (!uris) return;
    
    struct Drop { FilesCallback callback; std::vector<std::string> paths; };
    auto* drop = new Drop{callback, {}};
    for (gchar** uri = uris; *uri; ++uri) {
        gchar* path = g_filename_from_uri(*uri, NULL, NULL);
        if (path) drop->paths.push_back(path);
        g_free(path);
    }
    g_strfreev(uris);
    
    // Opening files may show a dialog, so let the drag finish first
    g_idle_add([](gpointer data) -> gboolean {
        auto* drop = static_cast<Drop*>(data);
        if (!drop->paths.empty()) drop->callback(drop->paths);
        delete drop;
        return G_SOURCE_REMOVE;
    }, drop);
}

OutlineView::OutlineView() {
    list_ = gtk_list_box_new();
    gtk_style_context_add_class(gtk_widget_get_style_context(list_), "outline");
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(list_), GTK_SELECTION_BROWSE);
    
    g_signal_connect(list_, "row-selected", G_CALLBACK(+[](GtkListBox*, GtkListBoxRow* row, gpointer data) {
        auto* view = static_cast<OutlineView*>(data);
        if (row && !view->updating_) view->on_select(gtk_list_box_row_get_index(row));
    }), this);
    gtk_list_box_set_activate_on_single_click(GTK_LIST_BOX(list_), FALSE);
    g_signal_connect(list_, "row-activated", G_CALLBACK(+[](GtkListBox*, GtkListBoxRow* row, gpointer data) {
        auto* view = static_cast<OutlineView*>(data);
        GdkEvent* event = gtk_get_current_event();
        // The list takes the focus when the button is released, so wait for that
        view->activate_on_release_ = event && event->type == GDK_BUTTON_PRESS;
        if (event) gdk_event_free(event);
        if (!view->activate_on_release_) view->on_activate(gtk_list_box_row_get_index(row));
    }), this);
    g_signal_connect(list_, "event-after", G_CALLBACK(+[](GtkWidget*, GdkEvent* event, gpointer data) {
        auto* view = static_cast<OutlineView*>(data);
        if (event->type != GDK_BUTTON_RELEASE || !view->activate_on_release_) return;
        view->activate_on_release_ = false;
        if (view->selectedIndex() >= 0) view->on_activate(view->selectedIndex());
    }), this);
    g_signal_connect(list_, "key-press-event", G_CALLBACK(onKeyPress), this);
    
    gtk_drag_dest_set(list_, (GtkDestDefaults)(GTK_DEST_DEFAULT_MOTION | GTK_DEST_DEFAULT_DROP),
                      target_list, 2, (GdkDragAction)(GDK_ACTION_MOVE | GDK_ACTION_COPY));
    g_signal_connect(list_, "drag-motion", G_CALLBACK(onDragMotion), this);
    g_signal_connect(list_, "drag-data-received", G_CALLBACK(onDragDataReceived), this);
    g_signal_connect(list_, "drag-leave", G_CALLBACK(+[](GtkWidget*, GdkDragContext*, guint, gpointer data) {
        static_cast<OutlineView*>(data)->showGap(-1);
    }), this);
    
    scrolled_ = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled_), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(scrolled_), list_);
}

// ----- Rows -----
void OutlineView::update(const Document& document, int selected) {
    updating_ = true;
    
    // Reuse rows, so that editing keeps the scroll position
    const int count = static_cast<int>(document.sections.size());
    while (GtkListBoxRow* extra = gtk_list_box_get_row_at_index(GTK_LIST_BOX(list_), count)) {
        gtk_widget_destroy(GTK_WIDGET(extra));
    }
    for (int i = 0; i < count; ++i) {
        if (!gtk_list_box_get_row_at_index(GTK_LIST_BOX(list_), i)) addRow();
        updateRow(gtk_list_box_get_row_at_index(GTK_LIST_BOX(list_), i), document.sections[i]);
    }
    
    GtkListBoxRow* row = selected < 0 ? NULL : gtk_list_box_get_row_at_index(GTK_LIST_BOX(list_), selected);
    if (row != gtk_list_box_get_selected_row(GTK_LIST_BOX(list_))) {
        const bool had_focus = gtk_container_get_focus_child(GTK_CONTAINER(list_)) != NULL;
        gtk_list_box_select_row(GTK_LIST_BOX(list_), row);
        if (row && had_focus) gtk_widget_grab_focus(GTK_WIDGET(row));
    }
    updating_ = false;
}

void OutlineView::addRow() {
    GtkWidget* row = gtk_list_box_row_new();
    GtkWidget* handle = gtk_event_box_new();
    GtkWidget* box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_margin_top(box, 8);
    gtk_widget_set_margin_bottom(box, 8);
    gtk_widget_set_margin_end(box, 8);
    
    GtkWidget* label = gtk_label_new(NULL);
    gtk_label_set_ellipsize(GTK_LABEL(label), PANGO_ELLIPSIZE_END);
    gtk_label_set_xalign(GTK_LABEL(label), 0);
    GtkWidget* type = gtk_label_new(NULL);
    gtk_style_context_add_class(gtk_widget_get_style_context(type), "dim-label");
    gtk_box_pack_start(GTK_BOX(box), label, TRUE, TRUE, 0);
    gtk_box_pack_end(GTK_BOX(box), type, FALSE, FALSE, 0);
    g_object_set_data(G_OBJECT(row), "box", box);
    g_object_set_data(G_OBJECT(row), "label", label);
    g_object_set_data(G_OBJECT(row), "type", type);
    
    gtk_drag_source_set(handle, GDK_BUTTON1_MASK, target_list, 1, GDK_ACTION_MOVE);
    g_signal_connect(handle, "drag-begin", G_CALLBACK(onDragBegin), this);
    g_signal_connect(handle, "drag-data-get", G_CALLBACK(+[](GtkWidget*, GdkDragContext*, GtkSelectionData* data,
                                                             guint, guint, gpointer) {
        // The section is known from drag-begin, but the drop needs some data
        gtk_selection_data_set(data, gtk_selection_data_get_target(data), 8, (const guchar*)"", 1);
    }), this);
    g_signal_connect(handle, "drag-end", G_CALLBACK(+[](GtkWidget*, GdkDragContext*, gpointer data) {
        static_cast<OutlineView*>(data)->dragged_index_ = -1;
    }), this);
    
    gtk_container_add(GTK_CONTAINER(handle), box);
    gtk_container_add(GTK_CONTAINER(row), handle);
    gtk_widget_show_all(row);
    gtk_list_box_insert(GTK_LIST_BOX(list_), row, -1);
}

void OutlineView::updateRow(GtkListBoxRow* row, const Section& section) {
    // Without a headline, show the file name in italics
    const char* format = section.headline.empty() ? "<i>%s</i>" : section.level == 1 ? "<b>%s</b>" : "%s";
    const std::string& text = section.headline.empty() ? section.name : section.headline;
    gchar* markup = g_markup_printf_escaped(format, text.c_str());
    gtk_label_set_markup(GTK_LABEL(g_object_get_data(G_OBJECT(row), "label")), markup);
    g_free(markup);
    
    gtk_label_set_text(GTK_LABEL(g_object_get_data(G_OBJECT(row), "type")),
                       section.type == "text" ? "" : section.type.c_str());
    gtk_widget_set_margin_start(GTK_WIDGET(g_object_get_data(G_OBJECT(row), "box")), 8 + 20 * (section.level - 1));
    gtk_widget_set_tooltip_text(GTK_WIDGET(row), section.name.c_str());
}

int OutlineView::selectedIndex() const {
    GtkListBoxRow* row = gtk_list_box_get_selected_row(GTK_LIST_BOX(list_));
    return row ? gtk_list_box_row_get_index(row) : -1;
}

// ----- Drag and Drop -----
int OutlineView::gapAt(int y) const {
    GtkListBoxRow* row = gtk_list_box_get_row_at_y(GTK_LIST_BOX(list_), y);
    if (!row) {
        GList* rows = gtk_container_get_children(GTK_CONTAINER(list_));
        int count = static_cast<int>(g_list_length(rows));
        g_list_free(rows);
        return count;
    }
    GtkAllocation allocation;
    gtk_widget_get_allocation(GTK_WIDGET(row), &allocation);
    const int index = gtk_list_box_row_get_index(row);
    return y < allocation.y + allocation.height / 2 ? index : index + 1;
}

// Draws a line in the gap; -1 removes it
void OutlineView::showGap(int gap) {
    GtkListBoxRow* row;
    for (int i = 0; (row = gtk_list_box_get_row_at_index(GTK_LIST_BOX(list_), i)); ++i) {
        GtkStyleContext* style = gtk_widget_get_style_context(GTK_WIDGET(row));
        const bool is_last = !gtk_list_box_get_row_at_index(GTK_LIST_BOX(list_), i + 1);
        if (i == gap) gtk_style_context_add_class(style, "drop-above");
        else gtk_style_context_remove_class(style, "drop-above");
        if (is_last && i + 1 == gap) gtk_style_context_add_class(style, "drop-below");
        else gtk_style_context_remove_class(style, "drop-below");
    }
}

void OutlineView::onDragBegin(GtkWidget* handle, GdkDragContext* context, gpointer user_data) {
    auto* view = static_cast<OutlineView*>(user_data);
    GtkWidget* row = gtk_widget_get_parent(handle);
    view->dragged_index_ = gtk_list_box_row_get_index(GTK_LIST_BOX_ROW(row));
    
    // Show the row under the pointer while dragging
    cairo_surface_t* surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32,
                                                          gtk_widget_get_allocated_width(row),
                                                          gtk_widget_get_allocated_height(row));
    cairo_t* cr = cairo_create(surface);
    cairo_set_source_rgba(cr, 1, 1, 1, 0.8);
    cairo_paint(cr);
    gtk_widget_draw(row, cr);
    cairo_destroy(cr);
    cairo_surface_set_device_offset(surface, 12, 12);  // Keep the drop line visible
    gtk_drag_set_icon_surface(context, surface);
    cairo_surface_destroy(surface);
}

gboolean OutlineView::onDragMotion(GtkWidget*, GdkDragContext* context, gint, gint y, guint time, gpointer user_data) {
    auto* view = static_cast<OutlineView*>(user_data);
    if (view->dragged_index_ < 0) {
        // Files from another program: copy, never move
        gdk_drag_status(context, GDK_ACTION_COPY, time);
        return TRUE;
    }
    
    // Scroll when the pointer is near the top or bottom edge
    GtkAdjustment* scroll = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(view->scrolled_));
    const double visible_y = y - gtk_adjustment_get_value(scroll);
    if (visible_y < 20) gtk_adjustment_set_value(scroll, gtk_adjustment_get_value(scroll) - 15);
    else if (visible_y > gtk_adjustment_get_page_size(scroll) - 20)
        gtk_adjustment_set_value(scroll, gtk_adjustment_get_value(scroll) + 15);
    
    view->showGap(view->gapAt(y));
    gdk_drag_status(context, GDK_ACTION_MOVE, time);
    return TRUE;
}

void OutlineView::onDragDataReceived(GtkWidget*, GdkDragContext*, gint, gint y,
                                     GtkSelectionData* selection_data, guint info, guint, gpointer user_data) {
    auto* view = static_cast<OutlineView*>(user_data);
    if (info == TARGET_FILES) {
        reportDroppedFiles(selection_data, view->on_files_dropped);
    } else if (view->dragged_index_ >= 0) {
        view->on_move(static_cast<size_t>(view->dragged_index_), static_cast<size_t>(view->gapAt(y)));
    }
}

// ----- Keyboard -----
gboolean OutlineView::onKeyPress(GtkWidget*, GdkEventKey* event, gpointer user_data) {
    auto* view = static_cast<OutlineView*>(user_data);
    const int selected = view->selectedIndex();
    if (selected < 0) return FALSE;
    
    const guint modifiers = event->state & gtk_accelerator_get_default_mod_mask();
    if (event->keyval == GDK_KEY_Delete && modifiers == 0) {
        view->on_remove(selected);
        return TRUE;
    }
    if ((event->keyval == GDK_KEY_Up || event->keyval == GDK_KEY_Down) && modifiers == GDK_MOD1_MASK) {
        view->on_step(selected, event->keyval == GDK_KEY_Up);
        return TRUE;
    }
    return FALSE;
}
