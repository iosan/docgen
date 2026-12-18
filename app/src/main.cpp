#include <gtk/gtk.h>
#include "main_window.h"

// External reference to compiled GResource
extern "C" {
    extern GResource* docgen_get_resource(void);
}

static void activate(GtkApplication* app, gpointer user_data) {
    (void)user_data;
    
    // Launching the app again re-activates this instance: reuse its window
    auto* existing = static_cast<MainWindow*>(g_object_get_data(G_OBJECT(app), "main_window"));
    if (existing) {
        gtk_window_present(existing->getWindow());
        return;
    }
    
    MainWindow* main_window = new MainWindow(app);
    main_window->show();
    
    // Store pointer for cleanup
    g_object_set_data_full(G_OBJECT(app), "main_window", main_window,
                          [](gpointer data) { delete static_cast<MainWindow*>(data); });
}

// Files given on the command line, also when DocGen is already running
static void openFiles(GtkApplication* app, GFile** files, gint n_files, const gchar* hint, gpointer user_data) {
    (void)hint;
    activate(app, user_data);
    
    auto* main_window = static_cast<MainWindow*>(g_object_get_data(G_OBJECT(app), "main_window"));
    std::vector<std::string> paths;
    for (gint i = 0; i < n_files; ++i) {
        gchar* path = g_file_get_path(files[i]);
        if (path) paths.push_back(path);
        g_free(path);
    }
    main_window->openFiles(paths);
}

int main(int argc, char** argv) {
    // The preview is a small static page, so software rendering is enough. It
    // avoids MESA warnings on systems without a usable GPU driver (e.g. VMs).
    // Set LIBGL_ALWAYS_SOFTWARE=0 to override.
    g_setenv("LIBGL_ALWAYS_SOFTWARE", "1", FALSE);
    
    // Register embedded resources
    GResource* resource = docgen_get_resource();
    g_resources_register(resource);
    
    GtkApplication* app = gtk_application_new("com.docgen.textviewer", G_APPLICATION_HANDLES_OPEN);
    g_signal_connect(app, "activate", G_CALLBACK(activate), NULL);
    g_signal_connect(app, "open", G_CALLBACK(openFiles), NULL);
    
    int status = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);
    
    // Unregister resources
    g_resources_unregister(resource);
    
    return status;
}
