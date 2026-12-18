#include "main_window.h"
#include "markdown_html.h"
#include "text_section.h"
#include <cstring>
#include <iostream>
#include <fstream>
#include <sstream>
#include <stdexcept>

MainWindow::MainWindow(GtkApplication* app)
    : window_(nullptr), main_vbox_(nullptr), section_manager_(nullptr),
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
    // Apply CSS for modern styling
    GtkCssProvider* css_provider = gtk_css_provider_new();
    const gchar* css_data = 
        "window { background-color: #f5f5f5; }"
        "menuitem { "
        "  box-shadow: none; "
        "  -gtk-icon-shadow: none; "
        "}"
        "menuitem:hover { "
        "  box-shadow: none; "
        "}"
        ".section-container { "
        "  background-color: white; "
        "  border-radius: 8px; "
        "  box-shadow: 0 2px 4px rgba(0,0,0,0.1); "
        "  margin: 6px; "
        "  padding: 8px; "
        "}"
        ".order-frame { "
        "  background-color: #ffffff; "
        "  border-radius: 6px; "
        "  border: 1px solid #e0e0e0; "
        "}"
        ".order-button { "
        "  border-radius: 4px; "
        "  padding: 6px 12px; "
        "  margin: 4px; "
        "  min-height: 24px; "
        "  background: linear-gradient(to bottom, #f8f8f8, #e8e8e8); "
        "  border: 1px solid #c0c0c0; "
        "  transition: margin 120ms ease-out, background 100ms ease-out; "
        "}"
        ".order-button:hover { "
        "  background: linear-gradient(to bottom, #e8e8e8, #d8d8d8); "
        "}"
        ".drag-placeholder { "
        "  background: linear-gradient(90deg, "
        "    transparent, "
        "    rgba(74, 144, 226, 0.3) 20%, "
        "    rgba(74, 144, 226, 0.5) 50%, "
        "    rgba(74, 144, 226, 0.3) 80%, "
        "    transparent); "
        "  border: 2px dashed #4a90e2; "
        "  border-radius: 4px; "
        "  margin: 4px; "
        "  padding: 6px 60px; "
        "}"
        ".header-entry { "
        "  border-radius: 4px; "
        "  padding: 8px; "
        "  margin-bottom: 8px; "
        "}"
        "entry { "
        "  font-size: 0.85em; "
        "  padding: 4px 6px; "
        "  min-height: 24px; "
        "}"
        "frame > label { "
        "  font-size: 0.85em; "
        "}"
        "frame entry { "
        "  font-size: 0.85em; "
        "}"
        "radiobutton { "
        "  font-size: 0.8em; "
        "  padding: 2px; "
        "  min-height: 18px; "
        "}"
        "radiobutton label { "
        "  font-size: 0.8em; "
        "}"
        "textview { "
        "  border-radius: 4px; "
        "  padding: 4px; "
        "  font-family: monospace; "
        "  font-size: 0.85em; "
        "}";
    
    gtk_css_provider_load_from_data(css_provider, css_data, -1, NULL);
    gtk_style_context_add_provider_for_screen(gdk_screen_get_default(),
                                               GTK_STYLE_PROVIDER(css_provider),
                                               GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(css_provider);
    
    // Order box for draggable section labels with modern styling
    GtkWidget* order_frame = gtk_frame_new(NULL);
    gtk_widget_set_name(order_frame, "order-frame");
    GtkStyleContext* frame_context = gtk_widget_get_style_context(order_frame);
    gtk_style_context_add_class(frame_context, "order-frame");
    
    // Add label with padding
    GtkWidget* order_label_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    GtkWidget* order_title = gtk_label_new("Section Order");
    PangoAttrList* title_attrs = pango_attr_list_new();
    pango_attr_list_insert(title_attrs, pango_attr_weight_new(PANGO_WEIGHT_SEMIBOLD));
    pango_attr_list_insert(title_attrs, pango_attr_scale_new(0.9));
    gtk_label_set_attributes(GTK_LABEL(order_title), title_attrs);
    pango_attr_list_unref(title_attrs);
    gtk_widget_set_halign(order_title, GTK_ALIGN_START);
    gtk_widget_set_margin_start(order_title, 12);
    gtk_widget_set_margin_end(order_title, 12);
    gtk_widget_set_margin_top(order_title, 8);
    gtk_widget_set_margin_bottom(order_title, 4);
    gtk_box_pack_start(GTK_BOX(order_label_box), order_title, FALSE, FALSE, 0);
    
    GtkWidget* order_scrolled = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(order_scrolled),
                                   GTK_POLICY_AUTOMATIC,
                                   GTK_POLICY_NEVER);
    gtk_widget_set_size_request(order_scrolled, -1, 56);
    gtk_widget_set_name(order_scrolled, "order-scrolled");
    
    // Add watermark background to order scrolled window using embedded GResource
    GtkCssProvider* watermark_provider = gtk_css_provider_new();
    
    // Use resource:// URI to reference embedded image
    const gchar* css_with_watermark = 
        "#order-scrolled { "
        "  background-image: url('resource:///org/docgen/watermark_order.png'); "
        "  background-repeat: repeat-x; "
        "  background-position: left center; "
        "  background-size: auto; "
        "  background-color: rgba(255, 255, 255, 0.9); "
        "}"
        "#order-scrolled * { "
        "  background-color: transparent; "
        "}"
        "#order-scrolled viewport { "
        "  background: linear-gradient(rgba(128, 128, 128, 0.15), rgba(128, 128, 128, 0.15)); "
        "}";
    
    gtk_css_provider_load_from_data(watermark_provider,
        css_with_watermark,
        -1, NULL);
    GtkStyleContext* order_scrolled_context = gtk_widget_get_style_context(order_scrolled);
    gtk_style_context_add_provider(order_scrolled_context, 
                                    GTK_STYLE_PROVIDER(watermark_provider),
                                    GTK_STYLE_PROVIDER_PRIORITY_USER);
    g_object_unref(watermark_provider);
    
    GtkWidget* order_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_margin_start(order_box, 12);
    gtk_widget_set_margin_end(order_box, 12);
    gtk_widget_set_margin_top(order_box, 8);
    gtk_widget_set_margin_bottom(order_box, 8);
    gtk_container_add(GTK_CONTAINER(order_scrolled), order_box);
    gtk_box_pack_start(GTK_BOX(order_label_box), order_scrolled, TRUE, TRUE, 0);
    
    // Document title input box at bottom
    GtkWidget* title_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_set_margin_start(title_box, 12);
    gtk_widget_set_margin_end(title_box, 12);
    gtk_widget_set_margin_top(title_box, 8);
    gtk_widget_set_margin_bottom(title_box, 8);
    
    GtkWidget* title_label = gtk_label_new("Main Document Title:");
    gtk_widget_set_halign(title_label, GTK_ALIGN_START);
    gtk_box_pack_start(GTK_BOX(title_box), title_label, FALSE, FALSE, 0);
    
    document_title_entry_ = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(document_title_entry_), "Enter main document title...");
    gtk_widget_set_hexpand(document_title_entry_, TRUE);
    gtk_box_pack_start(GTK_BOX(title_box), document_title_entry_, TRUE, TRUE, 0);
    
    gtk_box_pack_end(GTK_BOX(order_label_box), title_box, FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(order_frame), order_label_box);
    gtk_widget_set_margin_start(order_frame, 12);
    gtk_widget_set_margin_end(order_frame, 6);
    gtk_widget_set_margin_top(order_frame, 12);
    gtk_widget_set_margin_bottom(order_frame, 8);
    
    // Left: section order and text sections. Right: preview. The divider is draggable.
    GtkWidget* editor_vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_box_pack_start(GTK_BOX(editor_vbox), order_frame, FALSE, FALSE, 0);
    
    GtkWidget* paned = gtk_paned_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_paned_pack1(GTK_PANED(paned), editor_vbox, TRUE, FALSE);
    gtk_paned_pack2(GTK_PANED(paned), createPreview(), TRUE, FALSE);
    gtk_paned_set_position(GTK_PANED(paned), 660);
    gtk_box_pack_start(GTK_BOX(main_vbox_), paned, TRUE, TRUE, 0);
    
    // Connect signal to update preview when document title changes
    g_signal_connect(document_title_entry_, "changed", G_CALLBACK(+[](GtkEntry*, gpointer data) {
        MainWindow* window = static_cast<MainWindow*>(data);
        window->markChanged();
    }), this);

    // Frame for text sections
    GtkWidget* text_sections_frame = gtk_frame_new(NULL);
    GtkStyleContext* sections_frame_context = gtk_widget_get_style_context(text_sections_frame);
    gtk_style_context_add_class(sections_frame_context, "order-frame");
    
    // Vertical box to hold title label and scrolled window
    GtkWidget* sections_vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    
    // Text Sections title label
    GtkWidget* sections_title = gtk_label_new("Text Sections");
    PangoAttrList* sections_title_attrs = pango_attr_list_new();
    pango_attr_list_insert(sections_title_attrs, pango_attr_weight_new(PANGO_WEIGHT_SEMIBOLD));
    pango_attr_list_insert(sections_title_attrs, pango_attr_scale_new(0.9));
    gtk_label_set_attributes(GTK_LABEL(sections_title), sections_title_attrs);
    pango_attr_list_unref(sections_title_attrs);
    gtk_widget_set_halign(sections_title, GTK_ALIGN_START);
    gtk_widget_set_margin_start(sections_title, 12);
    gtk_widget_set_margin_end(sections_title, 12);
    gtk_widget_set_margin_top(sections_title, 8);
    gtk_widget_set_margin_bottom(sections_title, 4);
    gtk_box_pack_start(GTK_BOX(sections_vbox), sections_title, FALSE, FALSE, 0);

    // Main scrolled window to contain all text views
    GtkWidget* main_scrolled = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(main_scrolled),
                                   GTK_POLICY_AUTOMATIC,
                                   GTK_POLICY_AUTOMATIC);
    gtk_widget_set_margin_start(main_scrolled, 12);
    gtk_widget_set_margin_end(main_scrolled, 12);
    gtk_widget_set_margin_bottom(main_scrolled, 8);
    
    // Hint shown while there are no sections
    GtkWidget* hint = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_set_valign(hint, GTK_ALIGN_CENTER);
    gtk_widget_set_halign(hint, GTK_ALIGN_CENTER);
    gtk_box_pack_start(GTK_BOX(hint), gtk_label_new("Drop text files here to start your document, or"),
                       FALSE, FALSE, 0);
    GtkWidget* hint_button = gtk_button_new_with_label("Add Files...");
    gtk_widget_set_halign(hint_button, GTK_ALIGN_CENTER);
    g_signal_connect_swapped(hint_button, "clicked", G_CALLBACK(+[](gpointer data) {
        onAddSection(nullptr, data);
    }), this);
    gtk_box_pack_start(GTK_BOX(hint), hint_button, FALSE, FALSE, 0);
    
    sections_stack_ = gtk_stack_new();
    gtk_stack_add_named(GTK_STACK(sections_stack_), hint, "hint");
    gtk_stack_add_named(GTK_STACK(sections_stack_), main_scrolled, "sections");
    gtk_widget_show_all(sections_stack_);
    gtk_box_pack_start(GTK_BOX(sections_vbox), sections_stack_, TRUE, TRUE, 0);
    
    // Container for all text views
    GtkWidget* text_container = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_container_add(GTK_CONTAINER(main_scrolled), text_container);
    
    gtk_container_add(GTK_CONTAINER(text_sections_frame), sections_vbox);
    gtk_widget_set_margin_start(text_sections_frame, 12);
    gtk_widget_set_margin_end(text_sections_frame, 6);
    gtk_widget_set_margin_bottom(text_sections_frame, 12);
    gtk_box_pack_start(GTK_BOX(editor_vbox), text_sections_frame, TRUE, TRUE, 0);

    // Create section manager
    section_manager_ = std::make_unique<SectionManager>(text_container, order_box);
    
    // Track unsaved changes and update preview when content changes
    section_manager_->setOnContentChangedCallback([this]() {
        markChanged();
    });
    
    // Files can be dropped anywhere in the window
    section_manager_->setOnFilesDroppedCallback([this](std::vector<std::string> filepaths) {
        openFiles(filepaths);
    });
    section_manager_->acceptFileDrops(window_);
}

GtkWidget* MainWindow::createPreview() {
    GtkWidget* frame = gtk_frame_new(NULL);
    gtk_style_context_add_class(gtk_widget_get_style_context(frame), "order-frame");
    gtk_widget_set_margin_start(frame, 6);
    gtk_widget_set_margin_end(frame, 12);
    gtk_widget_set_margin_top(frame, 12);
    gtk_widget_set_margin_bottom(frame, 12);
    gtk_widget_set_size_request(frame, 250, -1);
    
    GtkWidget* vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_container_add(GTK_CONTAINER(frame), vbox);
    
    GtkWidget* title = gtk_label_new("Preview");
    PangoAttrList* attrs = pango_attr_list_new();
    pango_attr_list_insert(attrs, pango_attr_weight_new(PANGO_WEIGHT_SEMIBOLD));
    pango_attr_list_insert(attrs, pango_attr_scale_new(0.9));
    gtk_label_set_attributes(GTK_LABEL(title), attrs);
    pango_attr_list_unref(attrs);
    gtk_widget_set_halign(title, GTK_ALIGN_START);
    gtk_widget_set_margin_start(title, 12);
    gtk_widget_set_margin_top(title, 8);
    gtk_widget_set_margin_bottom(title, 4);
    gtk_box_pack_start(GTK_BOX(vbox), title, FALSE, FALSE, 0);
    
    preview_web_view_ = WEBKIT_WEB_VIEW(webkit_web_view_new());
    // Never run scripts from imported text; sendPreviewBody() still can
    webkit_settings_set_enable_javascript_markup(webkit_web_view_get_settings(preview_web_view_), FALSE);
    gtk_drag_dest_unset(GTK_WIDGET(preview_web_view_));  // Let the window handle dropped files
    gtk_box_pack_start(GTK_BOX(vbox), GTK_WIDGET(preview_web_view_), TRUE, TRUE, 0);
    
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
    
    return frame;
}

void MainWindow::show() {
    gtk_widget_show_all(window_);
}

std::string MainWindow::getDocumentTitle() const {
    const char* text = gtk_entry_get_text(GTK_ENTRY(document_title_entry_));
    std::string title = text ? std::string(text) : "";
    return title.empty() ? "Default title" : title;
}

// Static callback implementations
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
    window->exportDocument("AsciiDoc", ".adoc", window->section_manager_->generateAsciiDoc(window->getDocumentTitle()));
}

void MainWindow::onExportMarkdown(GtkMenuItem* item, gpointer user_data) {
    (void)item;
    MainWindow* window = static_cast<MainWindow*>(user_data);
    window->exportDocument("Markdown", ".md", window->section_manager_->generateMarkdown(window->getDocumentTitle()));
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
    window->updating_ = true;
    window->section_manager_->clearAll();
    gtk_entry_set_text(GTK_ENTRY(window->document_title_entry_), "");
    window->updating_ = false;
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
    gtk_about_dialog_set_version(GTK_ABOUT_DIALOG(about_dialog), "1.0");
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
    // Save the title as entered, without the "Default title" fallback
    if (!section_manager_->saveToFile(filepath, gtk_entry_get_text(GTK_ENTRY(document_title_entry_)))) {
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
    updating_ = true;
    bool loaded = section_manager_->loadFromFile(filepath);
    if (loaded) {
        // Empty if the file has no title
        gtk_entry_set_text(GTK_ENTRY(document_title_entry_), section_manager_->getLoadedDocumentTitle().c_str());
    }
    updating_ = false;
    
    if (!loaded) {
        showError("Failed to load section set: " + filepath);
        return;
    }
    current_set_file_ = filepath;
    resetHistory();
}

void MainWindow::addTextFiles(const std::vector<std::string>& filepaths) {
    std::string errors;
    updating_ = true;
    for (const std::string& filepath : filepaths) {
        try {
            addTextFile(filepath);
        } catch (const std::exception& e) {
            errors += std::string(errors.empty() ? "" : "\n") + e.what();
        }
    }
    updating_ = false;
    last_change_time_ = 0;
    markChanged();  // One undo step for all files
    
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
    
    gchar* basename = g_path_get_basename(filepath.c_str());
    section_manager_->addSection(basename, content);
    // Text that starts with its own Markdown heading does not need another one
    if (content.empty() || content[0] != '#') {
        TextSection* section = section_manager_->getSectionAt(section_manager_->getSectionCount() - 1);
        section->setHeadline(headlineFromFilename(basename));
    }
    g_free(basename);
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

std::string MainWindow::currentState() const {
    return section_manager_->serialize(gtk_entry_get_text(GTK_ENTRY(document_title_entry_)));
}

void MainWindow::markChanged() {
    if (updating_) return;
    
    std::string new_state = currentState();
    if (new_state == state_) return;
    
    // Typing quickly counts as one undo step
    const gint64 now = g_get_monotonic_time();
    const bool continues_last_change = !undo_states_.empty() && redo_states_.empty() &&
                                       now - last_change_time_ < G_USEC_PER_SEC &&
                                       GTK_IS_ENTRY(gtk_window_get_focus(getWindow()));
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
    updating_ = true;
    section_manager_->deserialize(state);
    gtk_entry_set_text(GTK_ENTRY(document_title_entry_), section_manager_->getLoadedDocumentTitle().c_str());
    updating_ = false;
    state_ = state;
    last_change_time_ = 0;
    refresh();
}

void MainWindow::resetHistory() {
    undo_states_.clear();
    redo_states_.clear();
    last_change_time_ = 0;
    state_ = saved_state_ = currentState();
    refresh();
}

void MainWindow::refresh() {
    has_unsaved_changes_ = state_ != saved_state_;
    updateTitle();
    gtk_widget_set_sensitive(undo_item_, !undo_states_.empty());
    gtk_widget_set_sensitive(redo_item_, !redo_states_.empty());
    gtk_stack_set_visible_child_name(GTK_STACK(sections_stack_),
                                     section_manager_->getSectionCount() > 0 ? "sections" : "hint");
    updatePreview();
}

void MainWindow::updatePreview() {
    if (!preview_web_view_ || !section_manager_) {
        return;
    }
    
    // Show exactly what the Markdown export writes
    std::string body = markdownToHtml(section_manager_->generateMarkdown(getDocumentTitle()));
    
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

GtkWindow* MainWindow::getWindow() const {
    return GTK_WINDOW(window_);
}
