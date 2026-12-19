#include "main_window.h"
#include "markdown_html.h"
#include <algorithm>
#include <cstring>
#include <iostream>
#include <fstream>
#include <stdexcept>

MainWindow::MainWindow(GtkApplication* app)
    : window_(nullptr), main_vbox_(nullptr),
      document_title_entry_(nullptr), preview_web_view_(nullptr),
      has_unsaved_changes_(false), current_set_file_("") {
    
    window_ = gtk_application_window_new(app);
    gtk_window_set_title(GTK_WINDOW(window_), "Doc Generator");
    gtk_window_set_default_size(GTK_WINDOW(window_), 1200, 750);
    
    // Set minimum window size
    GdkGeometry hints;
    hints.min_width = 800;
    hints.min_height = 400;
    gtk_window_set_geometry_hints(GTK_WINDOW(window_), NULL, &hints, GDK_HINT_MIN_SIZE);

    main_vbox_ = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_container_add(GTK_CONTAINER(window_), main_vbox_);

    createMenuBar();
    createUI();
    resetHistory();

    // Offer to save before the window is closed
    g_signal_connect(window_, "delete-event", G_CALLBACK(+[](GtkWidget*, GdkEvent*, gpointer data) -> gboolean {
        return !static_cast<MainWindow*>(data)->promptSaveIfNeeded();
    }), this);
}

MainWindow::~MainWindow() {
    // GTK handles widget cleanup
}

void MainWindow::updateTitle() {
    std::string title = has_unsaved_changes_ ? "*Doc Generator" : "Doc Generator";
    if (!current_set_file_.empty()) {
        // Extract just the filename from the path
        size_t last_slash = current_set_file_.find_last_of("/\\");
        std::string filename = (last_slash != std::string::npos) 
            ? current_set_file_.substr(last_slash + 1) 
            : current_set_file_;
        title += " [" + filename + "]";
    }
    gtk_window_set_title(GTK_WINDOW(window_), title.c_str());
}

void MainWindow::createMenuBar() {
    GtkWidget* menu_bar = gtk_menu_bar_new();
    gtk_box_pack_start(GTK_BOX(main_vbox_), menu_bar, FALSE, FALSE, 0);

    GtkAccelGroup* shortcuts = gtk_accel_group_new();
    gtk_window_add_accel_group(GTK_WINDOW(window_), shortcuts);
    g_object_unref(shortcuts);
    
    const GdkModifierType ctrl = GDK_CONTROL_MASK;
    const GdkModifierType ctrl_shift = (GdkModifierType)(GDK_CONTROL_MASK | GDK_SHIFT_MASK);

    auto add_menu = [menu_bar](const char* label) {
        GtkWidget* menu = gtk_menu_new();
        GtkWidget* item = gtk_menu_item_new_with_label(label);
        gtk_menu_item_set_submenu(GTK_MENU_ITEM(item), menu);
        gtk_menu_shell_append(GTK_MENU_SHELL(menu_bar), item);
        return menu;
    };
    auto add_item = [this, shortcuts](GtkWidget* menu, const char* label,
                                      void (*callback)(GtkMenuItem*, gpointer),
                                      guint key = 0, GdkModifierType modifiers = (GdkModifierType)0) {
        GtkWidget* item = gtk_menu_item_new_with_label(label);
        g_signal_connect(item, "activate", G_CALLBACK(callback), this);
        if (key) gtk_widget_add_accelerator(item, "activate", shortcuts, key, modifiers, GTK_ACCEL_VISIBLE);
        gtk_menu_shell_append(GTK_MENU_SHELL(menu), item);
        return item;
    };
    auto add_separator = [](GtkWidget* menu) {
        gtk_menu_shell_append(GTK_MENU_SHELL(menu), gtk_separator_menu_item_new());
    };

    // File menu
    GtkWidget* file_menu = add_menu("File");
    add_item(file_menu, "Open Set...", onOpenSet, GDK_KEY_o, ctrl);
    add_item(file_menu, "Save", onSave, GDK_KEY_s, ctrl);
    add_item(file_menu, "Save As...", onSaveAs, GDK_KEY_s, ctrl_shift);
    add_separator(file_menu);
    add_item(file_menu, "Export Markdown...", onExportMarkdown, GDK_KEY_e, ctrl);
    add_item(file_menu, "Export AsciiDoc...", onExportAsciiDoc);
    add_separator(file_menu);
    add_item(file_menu, "Quit", onQuit, GDK_KEY_q, ctrl);

    // Edit menu
    GtkWidget* edit_menu = add_menu("Edit");
    undo_item_ = add_item(edit_menu, "Undo", [](GtkMenuItem*, gpointer data) {
        static_cast<MainWindow*>(data)->undo();
    }, GDK_KEY_z, ctrl);
    redo_item_ = add_item(edit_menu, "Redo", [](GtkMenuItem*, gpointer data) {
        static_cast<MainWindow*>(data)->redo();
    }, GDK_KEY_z, ctrl_shift);
    add_separator(edit_menu);
    add_item(edit_menu, "New Section", onNewSection, GDK_KEY_n, ctrl);
    add_item(edit_menu, "Add Files...", onAddSection);
    add_separator(edit_menu);
    add_item(edit_menu, "Clear All", onClearAll);

    // About menu
    add_item(add_menu("About"), "About DocGen", onAbout);
    
    // Plus icon menu item (add text section)
    GtkWidget* add_icon_item = gtk_menu_item_new();
    GtkWidget* add_icon = gtk_image_new_from_icon_name("list-add", GTK_ICON_SIZE_MENU);
    gtk_container_add(GTK_CONTAINER(add_icon_item), add_icon);
    gtk_widget_set_tooltip_text(add_icon_item, "Add files");
    g_signal_connect(add_icon_item, "button-press-event", G_CALLBACK(+[](GtkWidget*, GdkEventButton*, gpointer data) -> gboolean {
        onAddSection(nullptr, data);
        return TRUE;
    }), this);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu_bar), add_icon_item);
    
    // Trash icon menu item (clear all)
    GtkWidget* clear_icon_item = gtk_menu_item_new();
    GtkWidget* clear_icon = gtk_image_new_from_icon_name("user-trash", GTK_ICON_SIZE_MENU);
    gtk_container_add(GTK_CONTAINER(clear_icon_item), clear_icon);
    gtk_widget_set_tooltip_text(clear_icon_item, "Clear all");
    g_signal_connect(clear_icon_item, "button-press-event", G_CALLBACK(+[](GtkWidget*, GdkEventButton*, gpointer data) -> gboolean {
        onClearAll(nullptr, data);
        return TRUE;
    }), this);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu_bar), clear_icon_item);
}

void MainWindow::createUI() {
    GtkCssProvider* css_provider = gtk_css_provider_new();
    const gchar* css_data =
        "window { background-color: #f5f5f5; }"
        ".panel { background-color: white; border: 1px solid #e0e0e0; border-radius: 6px; }"
        ".outline row { border-top: 2px solid transparent; border-bottom: 2px solid transparent; }"
        ".outline row.drop-above { border-top-color: #4a90e2; }"
        ".outline row.drop-below { border-bottom-color: #4a90e2; }";
    gtk_css_provider_load_from_data(css_provider, css_data, -1, NULL);
    gtk_style_context_add_provider_for_screen(gdk_screen_get_default(),
                                              GTK_STYLE_PROVIDER(css_provider),
                                              GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(css_provider);
    
    // Left: document title and outline
    GtkWidget* left = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_set_margin_start(left, 12);
    gtk_widget_set_margin_end(left, 6);
    gtk_widget_set_margin_top(left, 12);
    gtk_widget_set_size_request(left, 220, -1);
    
    document_title_entry_ = gtk_entry_new();
    gtk_widget_set_name(document_title_entry_, "document-title");
    g_object_set(document_title_entry_, "truncate-multiline", TRUE, NULL);
    gtk_entry_set_placeholder_text(GTK_ENTRY(document_title_entry_), "Document title");
    gtk_widget_set_tooltip_text(document_title_entry_, "Document title");
    gtk_box_pack_start(GTK_BOX(left), document_title_entry_, FALSE, FALSE, 0);
    g_signal_connect(document_title_entry_, "changed", G_CALLBACK(+[](GtkEntry* entry, gpointer data) {
        MainWindow* window = static_cast<MainWindow*>(data);
        if (window->updating_) return;
        window->document_.title = gtk_entry_get_text(entry);
        window->markChanged();
    }), this);
    
    sections_stack_ = gtk_stack_new();
    gtk_style_context_add_class(gtk_widget_get_style_context(sections_stack_), "panel");
    gtk_stack_add_named(GTK_STACK(sections_stack_), createHint(), "hint");
    gtk_stack_add_named(GTK_STACK(sections_stack_), outline_.getWidget(), "sections");
    gtk_widget_show_all(sections_stack_);
    gtk_box_pack_start(GTK_BOX(left), sections_stack_, TRUE, TRUE, 0);
    
    // Right: preview. The divider is draggable.
    GtkWidget* paned = gtk_paned_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_paned_pack1(GTK_PANED(paned), left, FALSE, FALSE);
    gtk_paned_pack2(GTK_PANED(paned), createPages(), TRUE, FALSE);
    gtk_paned_set_position(GTK_PANED(paned), 380);
    gtk_box_pack_start(GTK_BOX(main_vbox_), paned, TRUE, TRUE, 0);
    
    gtk_box_pack_start(GTK_BOX(main_vbox_), createSectionBar(), FALSE, FALSE, 0);
    
    outline_.on_select = [this](int index) {
        selectSection(index);
        scrollPreviewTo(index);
    };
    outline_.on_activate = [this](int) { editText(); };
    outline_.on_move = [this](size_t index, size_t before) { moveSection(index, before); };
    outline_.on_step = [this](int index, bool up) { moveSection(index, document_.stepTarget(index, up)); };
    outline_.on_remove = [this](int index) { removeSection(index); };
    outline_.on_files_dropped = [this](std::vector<std::string> filepaths) { openFiles(filepaths); };
    
    // Files can be dropped anywhere in the window
    GtkTargetEntry files = { (gchar*)"text/uri-list", 0, 0 };
    gtk_drag_dest_set(window_, GTK_DEST_DEFAULT_ALL, &files, 1, GDK_ACTION_COPY);
    g_signal_connect(window_, "drag-data-received", G_CALLBACK(+[](GtkWidget*, GdkDragContext*, gint, gint,
                     GtkSelectionData* selection_data, guint, guint, gpointer data) {
        reportDroppedFiles(selection_data, static_cast<MainWindow*>(data)->outline_.on_files_dropped);
    }), this);
}

// Shown in place of the outline while there are no sections
GtkWidget* MainWindow::createHint() {
    GtkWidget* hint = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_set_valign(hint, GTK_ALIGN_CENTER);
    gtk_widget_set_halign(hint, GTK_ALIGN_CENTER);
    
    GtkWidget* label = gtk_label_new("Drop text files here to start your document, or");
    gtk_label_set_line_wrap(GTK_LABEL(label), TRUE);
    gtk_label_set_justify(GTK_LABEL(label), GTK_JUSTIFY_CENTER);
    gtk_box_pack_start(GTK_BOX(hint), label, FALSE, FALSE, 0);
    
    GtkWidget* button = gtk_button_new_with_label("Add Files...");
    gtk_widget_set_halign(button, GTK_ALIGN_CENTER);
    g_signal_connect_swapped(button, "clicked", G_CALLBACK(+[](gpointer data) {
        onAddSection(nullptr, data);
    }), this);
    gtk_box_pack_start(GTK_BOX(hint), button, FALSE, FALSE, 0);
    // Otherwise the title field gets the focus, which hides its placeholder
    g_signal_connect(button, "map", G_CALLBACK(gtk_widget_grab_focus), NULL);
    return hint;
}

GtkWidget* MainWindow::createSectionBar() {
    section_bar_ = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_margin_start(section_bar_, 12);
    gtk_widget_set_margin_end(section_bar_, 12);
    gtk_widget_set_margin_top(section_bar_, 10);
    gtk_widget_set_margin_bottom(section_bar_, 12);
    
    auto add = [this](const char* label, GtkWidget* widget, const char* name, gboolean expand) {
        gtk_widget_set_name(widget, name);
        GtkWidget* caption = gtk_label_new(label);
        gtk_label_set_mnemonic_widget(GTK_LABEL(caption), widget);
        gtk_box_pack_start(GTK_BOX(section_bar_), caption, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(section_bar_), widget, expand, expand, 0);
    };
    
    headline_entry_ = gtk_entry_new();
    g_object_set(headline_entry_, "truncate-multiline", TRUE, NULL);
    gtk_entry_set_placeholder_text(GTK_ENTRY(headline_entry_), "No headline");
    add("Headline", headline_entry_, "headline", TRUE);
    g_signal_connect(headline_entry_, "changed", G_CALLBACK(+[](GtkEntry* entry, gpointer data) {
        MainWindow* window = static_cast<MainWindow*>(data);
        if (window->updating_ || window->selected_ < 0) return;
        window->document_.sections[window->selected_].headline = gtk_entry_get_text(entry);
        window->markChanged();
    }), this);
    
    level_combo_ = gtk_combo_box_text_new();
    for (const char* level : {"I", "II", "III"}) {
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(level_combo_), level);
    }
    add("Level", level_combo_, "level", FALSE);
    g_signal_connect(level_combo_, "changed", G_CALLBACK(+[](GtkComboBox* combo, gpointer data) {
        MainWindow* window = static_cast<MainWindow*>(data);
        if (window->updating_ || window->selected_ < 0) return;
        window->document_.sections[window->selected_].level = gtk_combo_box_get_active(combo) + 1;
        window->markChanged();
    }), this);
    
    type_combo_ = gtk_combo_box_text_new();
    gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(type_combo_), "text", "Text");
    gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(type_combo_), "quote", "Quote");
    gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(type_combo_), "box", "Box");
    add("Type", type_combo_, "type", FALSE);
    g_signal_connect(type_combo_, "changed", G_CALLBACK(+[](GtkComboBox* combo, gpointer data) {
        MainWindow* window = static_cast<MainWindow*>(data);
        if (window->updating_ || window->selected_ < 0) return;
        window->document_.sections[window->selected_].type = gtk_combo_box_get_active_id(combo);
        window->markChanged();
    }), this);
    
    GtkWidget* remove = gtk_button_new_with_label("Remove");
    gtk_widget_set_name(remove, "remove");
    gtk_widget_set_tooltip_text(remove, "Remove this section from the document");
    gtk_box_pack_start(GTK_BOX(section_bar_), remove, FALSE, FALSE, 0);
    g_signal_connect_swapped(remove, "clicked", G_CALLBACK(+[](gpointer data) {
        MainWindow* window = static_cast<MainWindow*>(data);
        if (window->selected_ >= 0) window->removeSection(window->selected_);
    }), this);
    
    return section_bar_;
}

static std::string bufferText(GtkTextBuffer* buffer) {
    GtkTextIter start, end;
    gtk_text_buffer_get_bounds(buffer, &start, &end);
    gchar* text = gtk_text_buffer_get_text(buffer, &start, &end, TRUE);
    std::string result = text;
    g_free(text);
    return result;
}

// Replaces only the part that differs, which keeps the cursor close to the change
static void setBufferText(GtkTextBuffer* buffer, const std::string& text) {
    const std::string old = bufferText(buffer);
    if (text == old) return;
    
    const size_t shorter = std::min(old.size(), text.size());
    size_t same_start = 0;
    while (same_start < shorter && old[same_start] == text[same_start]) ++same_start;
    size_t same_end = 0;
    while (same_end < shorter - same_start &&
           old[old.size() - 1 - same_end] == text[text.size() - 1 - same_end]) ++same_end;
    
    // Do not split characters that take several bytes
    auto inside_character = [](const std::string& s, size_t i) {
        return i < s.size() && (static_cast<unsigned char>(s[i]) & 0xC0) == 0x80;
    };
    while (same_start > 0 && (inside_character(old, same_start) || inside_character(text, same_start))) --same_start;
    while (same_end > 0 && inside_character(old, old.size() - same_end)) --same_end;
    
    const glong from = g_utf8_strlen(old.c_str(), static_cast<gssize>(same_start));
    const glong to = g_utf8_strlen(old.c_str(), static_cast<gssize>(old.size() - same_end));
    GtkTextIter start, end;
    gtk_text_buffer_get_iter_at_offset(buffer, &start, static_cast<gint>(from));
    gtk_text_buffer_get_iter_at_offset(buffer, &end, static_cast<gint>(to));
    gtk_text_buffer_delete(buffer, &start, &end);
    gtk_text_buffer_insert(buffer, &start, text.c_str() + same_start,
                           static_cast<gint>(text.size() - same_end - same_start));
    gtk_text_buffer_place_cursor(buffer, &start);
}

// The preview and the text editor share the same space
GtkWidget* MainWindow::createPages() {
    GtkWidget* frame = gtk_frame_new(NULL);
    gtk_style_context_add_class(gtk_widget_get_style_context(frame), "panel");
    gtk_widget_set_margin_start(frame, 6);
    gtk_widget_set_margin_end(frame, 12);
    gtk_widget_set_margin_top(frame, 12);
    gtk_widget_set_size_request(frame, 250, -1);
    
    GtkWidget* vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_container_add(GTK_CONTAINER(frame), vbox);
    
    pages_ = gtk_stack_new();
    gtk_stack_add_titled(GTK_STACK(pages_), createPreview(), "preview", "Preview");
    gtk_stack_add_titled(GTK_STACK(pages_), createEditor(), "text", "Edit Text");
    gtk_widget_show_all(pages_);
    g_signal_connect(pages_, "notify::visible-child", G_CALLBACK(+[](GObject* stack, GParamSpec*, gpointer data) {
        // After editing, show the edited section
        MainWindow* window = static_cast<MainWindow*>(data);
        if (g_strcmp0(gtk_stack_get_visible_child_name(GTK_STACK(stack)), "preview") == 0) {
            window->scrollPreviewTo(window->selected_);
        }
    }), this);
    
    GtkWidget* switcher = gtk_stack_switcher_new();
    gtk_stack_switcher_set_stack(GTK_STACK_SWITCHER(switcher), GTK_STACK(pages_));
    gtk_widget_set_halign(switcher, GTK_ALIGN_CENTER);
    gtk_widget_set_margin_top(switcher, 8);
    gtk_widget_set_margin_bottom(switcher, 8);
    gtk_box_pack_start(GTK_BOX(vbox), switcher, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), pages_, TRUE, TRUE, 0);
    return frame;
}

GtkWidget* MainWindow::createEditor() {
    text_view_ = gtk_text_view_new();
    gtk_widget_set_name(text_view_, "text");
    gtk_text_view_set_monospace(GTK_TEXT_VIEW(text_view_), TRUE);
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(text_view_), GTK_WRAP_WORD_CHAR);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(text_view_), 16);
    gtk_text_view_set_right_margin(GTK_TEXT_VIEW(text_view_), 16);
    gtk_text_view_set_top_margin(GTK_TEXT_VIEW(text_view_), 8);
    gtk_text_view_set_bottom_margin(GTK_TEXT_VIEW(text_view_), 8);
    gtk_drag_dest_unset(text_view_);  // Let the window handle dropped files
    
    g_signal_connect(gtk_text_view_get_buffer(GTK_TEXT_VIEW(text_view_)), "changed",
                     G_CALLBACK(+[](GtkTextBuffer* buffer, gpointer data) {
        MainWindow* window = static_cast<MainWindow*>(data);
        if (window->updating_ || window->selected_ < 0) return;
        window->document_.sections[window->selected_].content = bufferText(buffer);
        window->markChanged();
    }), this);
    
    GtkWidget* scrolled = gtk_scrolled_window_new(NULL, NULL);
    gtk_container_add(GTK_CONTAINER(scrolled), text_view_);
    return scrolled;
}

GtkWidget* MainWindow::createPreview() {
    preview_web_view_ = WEBKIT_WEB_VIEW(webkit_web_view_new());
    // Never run scripts from imported text; sendPreviewBody() still can
    webkit_settings_set_enable_javascript_markup(webkit_web_view_get_settings(preview_web_view_), FALSE);
    gtk_drag_dest_unset(GTK_WIDGET(preview_web_view_));  // Let the window handle dropped files
    
    g_signal_connect(preview_web_view_, "load-changed",
                     G_CALLBACK(+[](WebKitWebView*, WebKitLoadEvent event, gpointer data) {
        MainWindow* window = static_cast<MainWindow*>(data);
        if (event == WEBKIT_LOAD_FINISHED && !window->preview_loaded_) {
            window->preview_loaded_ = true;
            window->sendPreviewBody();  // It may have changed while loading
        }
    }), this);
    
    // Stay on the preview page when a link is clicked
    g_signal_connect(preview_web_view_, "decide-policy",
                     G_CALLBACK(+[](WebKitWebView*, WebKitPolicyDecision* decision,
                                    WebKitPolicyDecisionType type, gpointer data) -> gboolean {
        if (type == WEBKIT_POLICY_DECISION_TYPE_RESPONSE || !static_cast<MainWindow*>(data)->preview_loaded_) {
            return FALSE;
        }
        webkit_policy_decision_ignore(decision);
        return TRUE;
    }), this);
    
    // Loaded once; a file:// address lets it show local images
    webkit_web_view_load_html(preview_web_view_, previewPage().c_str(), "file:///");
    
    return GTK_WIDGET(preview_web_view_);
}

void MainWindow::show() {
    gtk_widget_show_all(window_);
}

std::string MainWindow::getDocumentTitle() const {
    return document_.title.empty() ? "Default title" : document_.title;
}

// Static callback implementations
void MainWindow::onNewSection(GtkMenuItem* item, gpointer user_data) {
    (void)item;
    static_cast<MainWindow*>(user_data)->newSection();
}

void MainWindow::onAddSection(GtkMenuItem* item, gpointer user_data) {
    (void)item;
    MainWindow* window = static_cast<MainWindow*>(user_data);
    
    GtkWidget* dialog = gtk_file_chooser_dialog_new("Add Files",
                                                     window->getWindow(),
                                                     GTK_FILE_CHOOSER_ACTION_OPEN,
                                                     "_Cancel", GTK_RESPONSE_CANCEL,
                                                     "_Add", GTK_RESPONSE_ACCEPT,
                                                     NULL);
    gtk_file_chooser_set_select_multiple(GTK_FILE_CHOOSER(dialog), TRUE);
    std::vector<std::string> filepaths;

    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
        GSList* filenames = gtk_file_chooser_get_filenames(GTK_FILE_CHOOSER(dialog));
        for (GSList* l = filenames; l != NULL; l = l->next) {
            filepaths.push_back(static_cast<char*>(l->data));
        }
        g_slist_free_full(filenames, g_free);
    }

    gtk_widget_destroy(dialog);
    window->openFiles(filepaths);
}

void MainWindow::onExportAsciiDoc(GtkMenuItem* item, gpointer user_data) {
    (void)item;
    MainWindow* window = static_cast<MainWindow*>(user_data);
    window->exportDocument("AsciiDoc", ".adoc", window->document_.toAsciiDoc());
}

void MainWindow::onExportMarkdown(GtkMenuItem* item, gpointer user_data) {
    (void)item;
    MainWindow* window = static_cast<MainWindow*>(user_data);
    window->exportDocument("Markdown", ".md", window->document_.toMarkdown());
}

void MainWindow::exportDocument(const char* format, const std::string& extension, const std::string& content) {
    if (!promptSaveIfNeeded()) {
        return; // User cancelled
    }
    
    GtkWidget* dialog = gtk_file_chooser_dialog_new((std::string("Export ") + format).c_str(),
                                                     getWindow(),
                                                     GTK_FILE_CHOOSER_ACTION_SAVE,
                                                     "_Cancel", GTK_RESPONSE_CANCEL,
                                                     "_Export", GTK_RESPONSE_ACCEPT,
                                                     NULL);
    GtkFileFilter* filter = gtk_file_filter_new();
    gtk_file_filter_set_name(filter, (std::string(format) + " files (*" + extension + ")").c_str());
    gtk_file_filter_add_pattern(filter, ("*" + extension).c_str());
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(dialog), filter);
    gtk_file_chooser_set_do_overwrite_confirmation(GTK_FILE_CHOOSER(dialog), TRUE);
    
    // Suggest the name and folder of the set
    std::string name = "document";
    if (!current_set_file_.empty()) {
        gchar* folder = g_path_get_dirname(current_set_file_.c_str());
        gchar* basename = g_path_get_basename(current_set_file_.c_str());
        gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(dialog), folder);
        name = basename;
        if (g_str_has_suffix(basename, ".docgenset")) name.resize(name.size() - strlen(".docgenset"));
        g_free(basename);
        g_free(folder);
    }
    gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(dialog), (name + extension).c_str());
    
    gchar* filename = NULL;
    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
        filename = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dialog));
    }
    gtk_widget_destroy(dialog);
    
    if (filename) {
        std::ofstream file(filename);
        file << content;
        file.close();
        if (file.fail()) {
            showError(std::string("Failed to create file: ") + filename);
        }
        g_free(filename);
    }
}

void MainWindow::onClearAll(GtkMenuItem* item, gpointer user_data) {
    (void)item;
    MainWindow* window = static_cast<MainWindow*>(user_data);
    if (!window->promptSaveIfNeeded()) {
        return; // User cancelled
    }
    window->current_set_file_ = "";
    window->saved_state_ = "";
    window->document_ = Document();
    window->selected_ = -1;
    window->markChanged();  // Can be undone
    window->refresh();
}

void MainWindow::onQuit(GtkMenuItem* item, gpointer user_data) {
    (void)item;
    MainWindow* window = static_cast<MainWindow*>(user_data);
    if (!window->promptSaveIfNeeded()) {
        return; // User cancelled
    }
    GtkApplication* app = gtk_window_get_application(window->getWindow());
    g_application_quit(G_APPLICATION(app));
}

void MainWindow::onAbout(GtkMenuItem* item, gpointer user_data) {
    (void)item;
    MainWindow* window = static_cast<MainWindow*>(user_data);
    
    GtkWidget* about_dialog = gtk_about_dialog_new();
    gtk_about_dialog_set_program_name(GTK_ABOUT_DIALOG(about_dialog), "Doc Generator");
    gtk_about_dialog_set_version(GTK_ABOUT_DIALOG(about_dialog), DOCGEN_VERSION);
    gtk_about_dialog_set_comments(GTK_ABOUT_DIALOG(about_dialog),
                                   "Combines text files into one structured document");
    gtk_window_set_transient_for(GTK_WINDOW(about_dialog), window->getWindow());
    gtk_dialog_run(GTK_DIALOG(about_dialog));
    gtk_widget_destroy(about_dialog);
}

void MainWindow::onSave(GtkMenuItem* item, gpointer user_data) {
    (void)item;
    static_cast<MainWindow*>(user_data)->save();
}

void MainWindow::onSaveAs(GtkMenuItem* item, gpointer user_data) {
    (void)item;
    static_cast<MainWindow*>(user_data)->saveAs();
}

bool MainWindow::save() {
    return current_set_file_.empty() ? saveAs() : writeSet(current_set_file_);
}

bool MainWindow::saveAs() {
    GtkWidget* dialog = gtk_file_chooser_dialog_new("Save Section Set",
                                                     getWindow(),
                                                     GTK_FILE_CHOOSER_ACTION_SAVE,
                                                     "_Cancel", GTK_RESPONSE_CANCEL,
                                                     "_Save", GTK_RESPONSE_ACCEPT,
                                                     NULL);
    
    gtk_file_chooser_set_do_overwrite_confirmation(GTK_FILE_CHOOSER(dialog), TRUE);
    
    // Set default filename if we have a current file
    if (!current_set_file_.empty()) {
        gtk_file_chooser_set_filename(GTK_FILE_CHOOSER(dialog), current_set_file_.c_str());
    } else {
        gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(dialog), "section_set.docgenset");
    }
    
    gchar* filename = NULL;
    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
        filename = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dialog));
    }
    gtk_widget_destroy(dialog);
    
    bool saved = filename && writeSet(filename);
    g_free(filename);
    return saved;
}

bool MainWindow::writeSet(const std::string& filepath) {
    if (!document_.saveToFile(filepath)) {
        showError("Failed to save section set: " + filepath);
        return false;
    }
    current_set_file_ = filepath;
    saved_state_ = state_;
    last_change_time_ = 0;  // Undo can return to the saved state
    refresh();
    return true;
}

void MainWindow::onOpenSet(GtkMenuItem* item, gpointer user_data) {
    (void)item;
    MainWindow* window = static_cast<MainWindow*>(user_data);
    
    // Prompt to save if there are unsaved changes
    if (!window->promptSaveIfNeeded()) {
        return; // User cancelled
    }
    
    GtkWidget* dialog = gtk_file_chooser_dialog_new("Open Section Set",
                                                     window->getWindow(),
                                                     GTK_FILE_CHOOSER_ACTION_OPEN,
                                                     "_Cancel", GTK_RESPONSE_CANCEL,
                                                     "_Open", GTK_RESPONSE_ACCEPT,
                                                     NULL);
    
    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
        gchar* filename = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dialog));
        window->loadSet(filename);
        g_free(filename);
    }
    
    gtk_widget_destroy(dialog);
}

static bool isSetFile(const std::string& filepath) {
    return g_str_has_suffix(filepath.c_str(), ".docgenset");
}

void MainWindow::openFiles(const std::vector<std::string>& filepaths) {
    std::vector<std::string> text_files;
    for (const std::string& filepath : filepaths) {
        if (!isSetFile(filepath)) {
            text_files.push_back(filepath);
        } else if (!g_file_test(filepath.c_str(), G_FILE_TEST_IS_REGULAR)) {
            showError("Not a file, or it does not exist: " + filepath);
        } else if (promptSaveIfNeeded()) {
            loadSet(filepath);
        } else {
            return; // User cancelled
        }
    }
    if (!text_files.empty()) addTextFiles(text_files);
}

void MainWindow::loadSet(const std::string& filepath) {
    if (!document_.loadFromFile(filepath)) {
        showError("Failed to load section set: " + filepath);
        return;
    }
    current_set_file_ = filepath;
    selected_ = document_.sections.empty() ? -1 : 0;
    resetHistory();
}

void MainWindow::addTextFiles(const std::vector<std::string>& filepaths) {
    const size_t first_new = document_.sections.size();
    std::string errors;
    for (const std::string& filepath : filepaths) {
        try {
            addTextFile(filepath);
        } catch (const std::exception& e) {
            errors += std::string(errors.empty() ? "" : "\n") + e.what();
        }
    }
    if (document_.sections.size() > first_new) {
        selected_ = static_cast<int>(first_new);
        last_change_time_ = 0;
        markChanged();  // One undo step for all files
        scrollPreviewTo(selected_);
    }
    if (!errors.empty()) showError(errors);
}

// "my_first-chapter.txt" becomes "My first chapter"
static std::string headlineFromFilename(const std::string& filename) {
    size_t dot = filename.find_last_of('.');
    std::string headline = (dot == std::string::npos || dot == 0) ? filename : filename.substr(0, dot);
    for (char& c : headline) {
        if (c == '_' || c == '-') c = ' ';
    }
    if (headline.empty() || !g_utf8_validate(headline.c_str(), -1, NULL)) return "";
    
    const gchar* rest = g_utf8_next_char(headline.c_str());
    gchar* first = g_utf8_strup(headline.c_str(), rest - headline.c_str());
    std::string result = std::string(first) + rest;
    g_free(first);
    return result;
}

void MainWindow::addTextFile(const std::string& filepath) {
    if (!g_file_test(filepath.c_str(), G_FILE_TEST_IS_REGULAR)) {
        throw std::runtime_error("Not a file, or it does not exist: " + filepath);
    }
    std::string content = text_viewer_.loadFile(filepath);
    // GTK text views only accept UTF-8 and would show nothing otherwise
    if (!g_utf8_validate(content.data(), content.size(), NULL)) {
        throw std::runtime_error("Not a UTF-8 text file: " + filepath);
    }
    
    Section section;
    gchar* basename = g_path_get_basename(filepath.c_str());
    section.name = basename;
    g_free(basename);
    section.content = content;
    // Text that starts with its own Markdown heading does not need another one
    if (content.empty() || content[0] != '#') {
        section.headline = headlineFromFilename(section.name);
    }
    document_.sections.push_back(section);
}

void MainWindow::showError(const std::string& message) {
    std::cerr << message << std::endl;
    GtkWidget* dialog = gtk_message_dialog_new(getWindow(),
                                               GTK_DIALOG_DESTROY_WITH_PARENT,
                                               GTK_MESSAGE_ERROR,
                                               GTK_BUTTONS_CLOSE,
                                               "%s", message.c_str());
    gtk_dialog_run(GTK_DIALOG(dialog));
    gtk_widget_destroy(dialog);
}

bool MainWindow::promptSaveIfNeeded() {
    if (!has_unsaved_changes_) {
        return true; // No unsaved changes, continue
    }
    
    GtkWidget* dialog = gtk_message_dialog_new(getWindow(),
                                               GTK_DIALOG_DESTROY_WITH_PARENT,
                                               GTK_MESSAGE_QUESTION,
                                               GTK_BUTTONS_NONE,
                                               "Save changes to the current set?");
    
    gtk_dialog_add_buttons(GTK_DIALOG(dialog),
                          "_Don't Save", GTK_RESPONSE_NO,
                          "_Cancel", GTK_RESPONSE_CANCEL,
                          "_Save", GTK_RESPONSE_YES,
                          NULL);
    
    gint response = gtk_dialog_run(GTK_DIALOG(dialog));
    gtk_widget_destroy(dialog);
    
    if (response == GTK_RESPONSE_YES) {
        // Cancelling or failing to save must not discard the changes
        return save();
    } else if (response == GTK_RESPONSE_NO) {
        // Don't save, continue
        return true;
    } else {
        // Cancel operation
        return false;
    }
}

// ----- Section Operations -----
void MainWindow::selectSection(int index) {
    selected_ = index;
    last_change_time_ = 0;  // Edits to different sections are separate undo steps
    refresh();
    
    // Show the text from the beginning
    GtkTextBuffer* buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(text_view_));
    GtkTextIter start;
    gtk_text_buffer_get_start_iter(buffer, &start);
    gtk_text_buffer_place_cursor(buffer, &start);
    gtk_text_view_scroll_to_mark(GTK_TEXT_VIEW(text_view_), gtk_text_buffer_get_insert(buffer), 0, FALSE, 0, 0);
}

void MainWindow::editText() {
    gtk_stack_set_visible_child_name(GTK_STACK(pages_), "text");
    gtk_widget_grab_focus(text_view_);
}

// Adds an empty section after the selected one and its subsections
void MainWindow::newSection() {
    Section section;
    section.name = "New section";
    size_t index = document_.sections.size();
    if (selected_ >= 0) {
        index = document_.subtreeEnd(static_cast<size_t>(selected_));
        section.level = document_.sections[selected_].level;
    }
    document_.sections.insert(document_.sections.begin() + static_cast<std::ptrdiff_t>(index), section);
    selected_ = static_cast<int>(index);
    last_change_time_ = 0;
    markChanged();
    last_change_time_ = 0;
    
    gtk_stack_set_visible_child_name(GTK_STACK(pages_), "text");
    gtk_widget_grab_focus(headline_entry_);
}

void MainWindow::moveSection(size_t index, size_t before) {
    selected_ = static_cast<int>(document_.moveSubtree(index, before));
    last_change_time_ = 0;
    markChanged();
    refresh();
    scrollPreviewTo(selected_);
}

void MainWindow::removeSection(int index) {
    document_.sections.erase(document_.sections.begin() + index);
    selected_ = std::min(index, static_cast<int>(document_.sections.size()) - 1);
    last_change_time_ = 0;
    markChanged();
}

void MainWindow::markChanged() {
    std::string new_state = document_.serialize();
    if (new_state == state_) return;
    
    // Typing quickly counts as one undo step
    const gint64 now = g_get_monotonic_time();
    GtkWidget* focus = gtk_window_get_focus(getWindow());
    const bool continues_last_change = !undo_states_.empty() && redo_states_.empty() &&
                                       now - last_change_time_ < G_USEC_PER_SEC &&
                                       (GTK_IS_ENTRY(focus) || GTK_IS_TEXT_VIEW(focus));
    if (!continues_last_change) {
        const size_t max_undo_steps = 50;
        if (undo_states_.size() == max_undo_steps) undo_states_.erase(undo_states_.begin());
        undo_states_.push_back(state_);
    }
    last_change_time_ = now;
    redo_states_.clear();
    state_ = new_state;
    refresh();
}

void MainWindow::undo() {
    if (undo_states_.empty()) return;
    redo_states_.push_back(state_);
    std::string state = undo_states_.back();
    undo_states_.pop_back();
    restoreState(state);
}

void MainWindow::redo() {
    if (redo_states_.empty()) return;
    undo_states_.push_back(state_);
    std::string state = redo_states_.back();
    redo_states_.pop_back();
    restoreState(state);
}

void MainWindow::restoreState(const std::string& state) {
    const std::vector<Section> old_sections = document_.sections;
    document_ = Document::parse(state);
    const std::vector<Section>& sections = document_.sections;
    
    // Select the first section that changed
    size_t changed = 0;
    while (changed < sections.size() && changed < old_sections.size() &&
           sections[changed] == old_sections[changed]) ++changed;
    const bool only_title_changed = changed == sections.size() && changed == old_sections.size();
    if (!only_title_changed) selected_ = static_cast<int>(changed);
    selected_ = std::min(selected_, static_cast<int>(sections.size()) - 1);
    state_ = state;
    last_change_time_ = 0;
    refresh();
    gtk_text_view_scroll_mark_onscreen(GTK_TEXT_VIEW(text_view_),
        gtk_text_buffer_get_insert(gtk_text_view_get_buffer(GTK_TEXT_VIEW(text_view_))));
}

void MainWindow::resetHistory() {
    undo_states_.clear();
    redo_states_.clear();
    last_change_time_ = 0;
    state_ = saved_state_ = document_.serialize();
    refresh();
}

void MainWindow::refresh() {
    has_unsaved_changes_ = state_ != saved_state_;
    updateTitle();
    gtk_widget_set_sensitive(undo_item_, !undo_states_.empty());
    gtk_widget_set_sensitive(redo_item_, !redo_states_.empty());
    
    updating_ = true;
    // Only set what differs, so that typing does not move the cursor
    auto set_text = [](GtkWidget* entry, const std::string& text) {
        if (text != gtk_entry_get_text(GTK_ENTRY(entry))) gtk_entry_set_text(GTK_ENTRY(entry), text.c_str());
    };
    set_text(document_title_entry_, document_.title);
    
    const Section section = selected_ < 0 ? Section() : document_.sections[selected_];
    set_text(headline_entry_, section.headline);
    gtk_combo_box_set_active(GTK_COMBO_BOX(level_combo_), section.level - 1);
    gtk_combo_box_set_active_id(GTK_COMBO_BOX(type_combo_), section.type.c_str());
    gtk_widget_set_sensitive(section_bar_, selected_ >= 0);
    setBufferText(gtk_text_view_get_buffer(GTK_TEXT_VIEW(text_view_)), section.content);
    gtk_widget_set_sensitive(text_view_, selected_ >= 0);
    
    outline_.update(document_, selected_);
    gtk_stack_set_visible_child_name(GTK_STACK(sections_stack_), document_.sections.empty() ? "hint" : "sections");
    updating_ = false;
    
    updatePreview();
}

void MainWindow::updatePreview() {
    // Show exactly what the Markdown export writes
    std::string body = markdownToHtml(document_.toMarkdown());
    
    // Relative image paths refer to the folder of the set
    std::string base_uri = "file:///";
    if (!current_set_file_.empty()) {
        gchar* folder = g_path_get_dirname(current_set_file_.c_str());
        gchar* uri = g_filename_to_uri(folder, NULL, NULL);
        if (uri) base_uri = std::string(uri) + "/";
        g_free(uri);
        g_free(folder);
    }
    
    if (body != preview_body_ || base_uri != preview_base_uri_) {
        preview_body_ = body;
        preview_base_uri_ = base_uri;
        if (preview_loaded_) sendPreviewBody();  // Otherwise sent once loaded
    }
}

// Replaces the content in place, which keeps the scroll position
void MainWindow::sendPreviewBody() {
    GVariantBuilder arguments;
    g_variant_builder_init(&arguments, G_VARIANT_TYPE_VARDICT);
    g_variant_builder_add(&arguments, "{sv}", "base", g_variant_new_string(preview_base_uri_.c_str()));
    g_variant_builder_add(&arguments, "{sv}", "html", g_variant_new_string(preview_body_.c_str()));
    webkit_web_view_call_async_javascript_function(preview_web_view_,
        "document.querySelector('base').href = base; document.body.innerHTML = html;", -1,
        g_variant_builder_end(&arguments), NULL, NULL, NULL, NULL, NULL);
}

void MainWindow::scrollPreviewTo(int index) {
    if (!preview_loaded_ || index < 0) return;
    
    // The section starts after everything that the sections before it produce
    const std::string before = markdownToHtml(document_.toMarkdown(static_cast<size_t>(index)));
    GVariantBuilder arguments;
    g_variant_builder_init(&arguments, G_VARIANT_TYPE_VARDICT);
    g_variant_builder_add(&arguments, "{sv}", "before", g_variant_new_string(before.c_str()));
    webkit_web_view_call_async_javascript_function(preview_web_view_,
        "const body = document.implementation.createHTMLDocument('').body;"
        "body.innerHTML = before;"
        "const start = document.body.children[body.childElementCount];"
        "if (start) start.scrollIntoView();", -1,
        g_variant_builder_end(&arguments), NULL, NULL, NULL, NULL, NULL);
}

GtkWindow* MainWindow::getWindow() const {
    return GTK_WINDOW(window_);
}
