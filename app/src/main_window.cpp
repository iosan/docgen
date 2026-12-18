#include "main_window.h"
#include "markdown_html.h"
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

    // Offer to save before the window is closed
    g_signal_connect(window_, "delete-event", G_CALLBACK(+[](GtkWidget*, GdkEvent*, gpointer data) -> gboolean {
        return !static_cast<MainWindow*>(data)->promptSaveIfNeeded();
    }), this);
}

MainWindow::~MainWindow() {
    // GTK handles widget cleanup
}

void MainWindow::updateTitle() {
    std::string title = "Doc Generator";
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

    // File menu
    GtkWidget* file_menu = gtk_menu_new();
    GtkWidget* file_item = gtk_menu_item_new_with_label("File");
    gtk_menu_item_set_submenu(GTK_MENU_ITEM(file_item), file_menu);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu_bar), file_item);

    GtkWidget* save_set_item = gtk_menu_item_new_with_label("Save Set...");
    g_signal_connect(save_set_item, "activate", G_CALLBACK(onSaveSet), this);
    gtk_menu_shell_append(GTK_MENU_SHELL(file_menu), save_set_item);

    GtkWidget* open_set_item = gtk_menu_item_new_with_label("Open Set...");
    g_signal_connect(open_set_item, "activate", G_CALLBACK(onOpenSet), this);
    gtk_menu_shell_append(GTK_MENU_SHELL(file_menu), open_set_item);

    gtk_menu_shell_append(GTK_MENU_SHELL(file_menu), gtk_separator_menu_item_new());

    GtkWidget* quit_item = gtk_menu_item_new_with_label("Quit");
    g_signal_connect(quit_item, "activate", G_CALLBACK(onQuit), this);
    gtk_menu_shell_append(GTK_MENU_SHELL(file_menu), quit_item);

    // Edit menu
    GtkWidget* edit_menu = gtk_menu_new();
    GtkWidget* edit_item = gtk_menu_item_new_with_label("Edit");
    gtk_menu_item_set_submenu(GTK_MENU_ITEM(edit_item), edit_menu);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu_bar), edit_item);

    GtkWidget* add_item = gtk_menu_item_new_with_label("Add Text Section");
    g_signal_connect(add_item, "activate", G_CALLBACK(onAddSection), this);
    gtk_menu_shell_append(GTK_MENU_SHELL(edit_menu), add_item);

    gtk_menu_shell_append(GTK_MENU_SHELL(edit_menu), gtk_separator_menu_item_new());

    GtkWidget* create_doc_item = gtk_menu_item_new_with_label("Create AsciiDoc...");
    g_signal_connect(create_doc_item, "activate", G_CALLBACK(onCreateDoc), this);
    gtk_menu_shell_append(GTK_MENU_SHELL(edit_menu), create_doc_item);

    GtkWidget* create_md_item = gtk_menu_item_new_with_label("Create Markdown...");
    g_signal_connect(create_md_item, "activate", G_CALLBACK(onCreateMarkdown), this);
    gtk_menu_shell_append(GTK_MENU_SHELL(edit_menu), create_md_item);

    gtk_menu_shell_append(GTK_MENU_SHELL(edit_menu), gtk_separator_menu_item_new());

    GtkWidget* clear_item = gtk_menu_item_new_with_label("Clear All");
    g_signal_connect(clear_item, "activate", G_CALLBACK(onClearAll), this);
    gtk_menu_shell_append(GTK_MENU_SHELL(edit_menu), clear_item);

    // About menu
    GtkWidget* about_menu = gtk_menu_new();
    GtkWidget* about_menu_item = gtk_menu_item_new_with_label("About");
    gtk_menu_item_set_submenu(GTK_MENU_ITEM(about_menu_item), about_menu);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu_bar), about_menu_item);

    GtkWidget* about_item = gtk_menu_item_new_with_label("About Text Viewer");
    g_signal_connect(about_item, "activate", G_CALLBACK(onAbout), this);
    gtk_menu_shell_append(GTK_MENU_SHELL(about_menu), about_item);
    
    // Plus icon menu item (add text section)
    GtkWidget* add_icon_item = gtk_menu_item_new();
    GtkWidget* add_icon = gtk_image_new_from_icon_name("list-add", GTK_ICON_SIZE_MENU);
    gtk_container_add(GTK_CONTAINER(add_icon_item), add_icon);
    g_signal_connect(add_icon_item, "button-press-event", G_CALLBACK(+[](GtkWidget*, GdkEventButton*, gpointer data) -> gboolean {
        onAddSection(nullptr, data);
        return TRUE;
    }), this);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu_bar), add_icon_item);
    
    // Trash icon menu item (clear all)
    GtkWidget* clear_icon_item = gtk_menu_item_new();
    GtkWidget* clear_icon = gtk_image_new_from_icon_name("user-trash", GTK_ICON_SIZE_MENU);
    gtk_container_add(GTK_CONTAINER(clear_icon_item), clear_icon);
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
    gtk_box_pack_start(GTK_BOX(sections_vbox), main_scrolled, TRUE, TRUE, 0);
    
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
    
    GtkWidget* dialog = gtk_file_chooser_dialog_new("Add Text File",
                                                     window->getWindow(),
                                                     GTK_FILE_CHOOSER_ACTION_OPEN,
                                                     "_Cancel", GTK_RESPONSE_CANCEL,
                                                     "_Add", GTK_RESPONSE_ACCEPT,
                                                     NULL);

    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
        char* filename = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dialog));
        window->addTextFile(filename);
        g_free(filename);
    }

    gtk_widget_destroy(dialog);
}

void MainWindow::onCreateDoc(GtkMenuItem* item, gpointer user_data) {
    (void)item;
    MainWindow* window = static_cast<MainWindow*>(user_data);
    
    // First, ensure the set is saved
    if (window->current_set_file_.empty() || window->has_unsaved_changes_) {
        if (!window->saveSet()) return;
    }
    
    // Now create the AsciiDoc file
    GtkWidget* doc_dialog = gtk_file_chooser_dialog_new("Create AsciiDoc",
                                                         window->getWindow(),
                                                         GTK_FILE_CHOOSER_ACTION_SAVE,
                                                         "_Cancel", GTK_RESPONSE_CANCEL,
                                                         "_Save", GTK_RESPONSE_ACCEPT,
                                                         NULL);
    
    // Add file filter for .adoc files
    GtkFileFilter* filter = gtk_file_filter_new();
    gtk_file_filter_set_name(filter, "AsciiDoc files (*.adoc)");
    gtk_file_filter_add_pattern(filter, "*.adoc");
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(doc_dialog), filter);
    
    gtk_file_chooser_set_do_overwrite_confirmation(GTK_FILE_CHOOSER(doc_dialog), TRUE);
    
    // Set default filename based on set filename, replacing .docgenset with .adoc
    if (!window->current_set_file_.empty()) {
        // Extract directory and filename
        size_t last_slash = window->current_set_file_.find_last_of("/\\");
        std::string directory;
        std::string filename;
        
        if (last_slash != std::string::npos) {
            directory = window->current_set_file_.substr(0, last_slash);
            filename = window->current_set_file_.substr(last_slash + 1);
        } else {
            filename = window->current_set_file_;
        }
        
        // Replace .docgenset extension with .adoc, or add .adoc if not present
        if (filename.length() >= 10 && 
            filename.substr(filename.length() - 10) == ".docgenset") {
            filename = filename.substr(0, filename.length() - 10) + ".adoc";
        } else if (filename.length() < 5 || 
                   filename.substr(filename.length() - 5) != ".adoc") {
            // Only append .adoc if it doesn't already have it
            filename += ".adoc";
        }
        
        // Set directory if we have one
        if (!directory.empty()) {
            gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(doc_dialog), directory.c_str());
        }
        gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(doc_dialog), filename.c_str());
    } else {
        gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(doc_dialog), "document.adoc");
    }
    
    gint doc_response = gtk_dialog_run(GTK_DIALOG(doc_dialog));
    gchar* doc_filename = NULL;
    
    if (doc_response == GTK_RESPONSE_ACCEPT) {
        doc_filename = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(doc_dialog));
    }
    
    // Destroy dialog immediately after getting response
    gtk_widget_destroy(doc_dialog);
    
    if (doc_response == GTK_RESPONSE_ACCEPT && doc_filename) {
        // Get document title from input box
        std::string doc_title = window->getDocumentTitle();
        
        // Generate AsciiDoc content
        std::string asciidoc_content = window->section_manager_->generateAsciiDoc(doc_title);
        
        // Write to file
        std::ofstream doc_file(doc_filename);
        if (doc_file.is_open()) {
            doc_file << asciidoc_content;
            doc_file.close();
        } else {
            GtkWidget* error_dialog = gtk_message_dialog_new(window->getWindow(),
                                                             GTK_DIALOG_DESTROY_WITH_PARENT,
                                                             GTK_MESSAGE_ERROR,
                                                             GTK_BUTTONS_OK,
                                                             "Failed to create AsciiDoc file.");
            gtk_dialog_run(GTK_DIALOG(error_dialog));
            gtk_widget_destroy(error_dialog);
        }
        
        g_free(doc_filename);
    }
}

void MainWindow::onCreateMarkdown(GtkMenuItem* item, gpointer user_data) {
    (void)item;
    MainWindow* window = static_cast<MainWindow*>(user_data);
    
    // First, ensure the set is saved
    if (window->current_set_file_.empty() || window->has_unsaved_changes_) {
        if (!window->saveSet()) return;
    }
    
    // Now create the Markdown file
    GtkWidget* doc_dialog = gtk_file_chooser_dialog_new("Create Markdown",
                                                         window->getWindow(),
                                                         GTK_FILE_CHOOSER_ACTION_SAVE,
                                                         "_Cancel", GTK_RESPONSE_CANCEL,
                                                         "_Save", GTK_RESPONSE_ACCEPT,
                                                         NULL);
    
    // Add file filter for .md files
    GtkFileFilter* filter = gtk_file_filter_new();
    gtk_file_filter_set_name(filter, "Markdown files (*.md)");
    gtk_file_filter_add_pattern(filter, "*.md");
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(doc_dialog), filter);
    
    gtk_file_chooser_set_do_overwrite_confirmation(GTK_FILE_CHOOSER(doc_dialog), TRUE);
    
    // Set default filename based on set filename, replacing .docgenset with .md
    if (!window->current_set_file_.empty()) {
        // Extract directory and filename
        size_t last_slash = window->current_set_file_.find_last_of("/\\");
        std::string directory;
        std::string filename;
        
        if (last_slash != std::string::npos) {
            directory = window->current_set_file_.substr(0, last_slash);
            filename = window->current_set_file_.substr(last_slash + 1);
        } else {
            filename = window->current_set_file_;
        }
        
        // Replace .docgenset extension with .md, or add .md if not present
        if (filename.length() >= 10 && 
            filename.substr(filename.length() - 10) == ".docgenset") {
            filename = filename.substr(0, filename.length() - 10) + ".md";
        } else if (filename.length() < 3 || 
                   filename.substr(filename.length() - 3) != ".md") {
            // Only append .md if it doesn't already have it
            filename += ".md";
        }
        
        // Set directory if we have one
        if (!directory.empty()) {
            gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(doc_dialog), directory.c_str());
        }
        gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(doc_dialog), filename.c_str());
    } else {
        gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(doc_dialog), "document.md");
    }
    
    gint doc_response = gtk_dialog_run(GTK_DIALOG(doc_dialog));
    gchar* doc_filename = NULL;
    
    if (doc_response == GTK_RESPONSE_ACCEPT) {
        doc_filename = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(doc_dialog));
    }
    
    // Destroy dialog immediately after getting response
    gtk_widget_destroy(doc_dialog);
    
    if (doc_response == GTK_RESPONSE_ACCEPT && doc_filename) {
        // Get document title from input box
        std::string doc_title = window->getDocumentTitle();
        
        // Generate Markdown content
        std::string markdown_content = window->section_manager_->generateMarkdown(doc_title);
        
        // Write to file
        std::ofstream doc_file(doc_filename);
        if (doc_file.is_open()) {
            doc_file << markdown_content;
            doc_file.close();
        } else {
            GtkWidget* error_dialog = gtk_message_dialog_new(window->getWindow(),
                                                             GTK_DIALOG_DESTROY_WITH_PARENT,
                                                             GTK_MESSAGE_ERROR,
                                                             GTK_BUTTONS_OK,
                                                             "Failed to create Markdown file.");
            gtk_dialog_run(GTK_DIALOG(error_dialog));
            gtk_widget_destroy(error_dialog);
        }
        
        g_free(doc_filename);
    }
}

void MainWindow::onClearAll(GtkMenuItem* item, gpointer user_data) {
    (void)item;
    MainWindow* window = static_cast<MainWindow*>(user_data);
    if (!window->promptSaveIfNeeded()) {
        return; // User cancelled
    }
    window->section_manager_->clearAll();
    // Clear the document title field
    gtk_entry_set_text(GTK_ENTRY(window->document_title_entry_), "");
    window->has_unsaved_changes_ = false;
    window->current_set_file_ = "";
    window->updateTitle();
    window->updatePreview();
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
                                   "A simple text file viewer with drag-and-drop section ordering");
    gtk_window_set_transient_for(GTK_WINDOW(about_dialog), window->getWindow());
    gtk_dialog_run(GTK_DIALOG(about_dialog));
    gtk_widget_destroy(about_dialog);
}

void MainWindow::onSaveSet(GtkMenuItem* item, gpointer user_data) {
    (void)item;
    static_cast<MainWindow*>(user_data)->saveSet();
}

bool MainWindow::saveSet() {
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
    
    if (!filename) {
        return false; // User cancelled
    }
    
    // Save the title as entered, without the "Default title" fallback
    bool saved = section_manager_->saveToFile(filename, gtk_entry_get_text(GTK_ENTRY(document_title_entry_)));
    if (saved) {
        current_set_file_ = filename;
        has_unsaved_changes_ = false;
        updateTitle();
        updatePreview();  // Relative image paths depend on the set's folder
    } else {
        GtkWidget* error_dialog = gtk_message_dialog_new(getWindow(),
                                                         GTK_DIALOG_DESTROY_WITH_PARENT,
                                                         GTK_MESSAGE_ERROR,
                                                         GTK_BUTTONS_OK,
                                                         "Failed to save section set to file.");
        gtk_dialog_run(GTK_DIALOG(error_dialog));
        gtk_widget_destroy(error_dialog);
    }
    
    g_free(filename);
    return saved;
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

void MainWindow::openFile(const std::string& filepath) {
    const std::string extension = ".docgenset";
    bool is_set = filepath.size() >= extension.size() &&
                  filepath.compare(filepath.size() - extension.size(), extension.size(), extension) == 0;
    
    if (!g_file_test(filepath.c_str(), G_FILE_TEST_IS_REGULAR)) {
        showError("Not a file, or it does not exist: " + filepath);
    } else if (!is_set) {
        addTextFile(filepath);
    } else if (promptSaveIfNeeded()) {
        loadSet(filepath);
    }
}

void MainWindow::loadSet(const std::string& filepath) {
    if (!section_manager_->loadFromFile(filepath)) {
        showError("Failed to load section set from file.");
        return;
    }
    current_set_file_ = filepath;
    updateTitle();
    // Load document title from the loaded file (empty if it has none)
    gtk_entry_set_text(GTK_ENTRY(document_title_entry_), section_manager_->getLoadedDocumentTitle().c_str());
    // Loading fires change callbacks, so reset this last
    has_unsaved_changes_ = false;
    updatePreview();
}

void MainWindow::addTextFile(const std::string& filepath) {
    try {
        std::string content = text_viewer_.loadFile(filepath);
        // GTK text views only accept UTF-8 and would show nothing otherwise
        if (!g_utf8_validate(content.data(), content.size(), NULL)) {
            throw std::runtime_error("Not a UTF-8 text file: " + filepath);
        }
        gchar* basename = g_path_get_basename(filepath.c_str());
        section_manager_->addSection(basename, content);
        g_free(basename);
    } catch (const std::exception& e) {
        showError(std::string("Error loading file: ") + e.what());
    }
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
        return saveSet();
    } else if (response == GTK_RESPONSE_NO) {
        // Don't save, continue
        return true;
    } else {
        // Cancel operation
        return false;
    }
}

void MainWindow::markChanged() {
    has_unsaved_changes_ = true;
    updatePreview();
}

void MainWindow::updatePreview() {
    if (!preview_web_view_ || !section_manager_) {
        return;
    }
    
    // Show exactly what "Create Markdown" would export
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
