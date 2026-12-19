#include "../src/render/ColorFilter.hpp"

#include <gtk/gtk.h>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <memory>
#include <string>
#include <string_view>

namespace {

using Nighthawk::ColorFilter;
using Nighthawk::Profiles::GetProfile;
using Nighthawk::ReadingMode;

constexpr auto appId = "app.nighthawkpdfreader.Nighthawk";

struct Viewer {
    GtkWindow* window{};
    GtkScrolledWindow* scroll{};
    GtkPicture* picture{};
    GtkLabel* status{};
    GtkEntry* pageEntry{};
    GtkWidget* previous{};
    GtkWidget* next{};
    GtkDropDown* modes{};
    GCancellable* pending{};
    std::string path;
    int page{1};
    int pageCount{};
    double zoom{1.0};
    double scrollDistance{};

    ~Viewer() {
        if (pending) {
            g_cancellable_cancel(pending);
            g_object_unref(pending);
        }
    }
};

struct RenderRequest {
    GWeakRef window{};
    std::string path;
    int page;
    int pageCount;
    int resolution;
    ReadingMode mode;

    explicit RenderRequest(const Viewer& viewer)
        : path(viewer.path), page(viewer.page), pageCount(viewer.pageCount),
          resolution(static_cast<int>(1600 * viewer.zoom)),
          mode(static_cast<ReadingMode>(gtk_drop_down_get_selected(viewer.modes))) {
        g_weak_ref_init(&window, viewer.window);
    }

    ~RenderRequest() { g_weak_ref_clear(&window); }
};

using Bytes = std::unique_ptr<GBytes, decltype(&g_bytes_unref)>;

Bytes RunCommand(const char* const* args, GCancellable* cancel, GError** error) {
    auto* launcher = g_subprocess_launcher_new(static_cast<GSubprocessFlags>(
        G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_PIPE));
    g_subprocess_launcher_setenv(launcher, "LC_ALL", "C", TRUE);
    auto* process = g_subprocess_launcher_spawnv(launcher, args, error);
    g_object_unref(launcher);
    if (!process) return {nullptr, g_bytes_unref};

    GBytes* stdoutBytes = nullptr;
    GBytes* stderrBytes = nullptr;
    if (!g_subprocess_communicate(process, nullptr, cancel, &stdoutBytes, &stderrBytes, error)) {
        g_subprocess_force_exit(process);
    } else if (!g_subprocess_get_successful(process)) {
        gsize size = 0;
        const auto* message = static_cast<const char*>(g_bytes_get_data(stderrBytes, &size));
        g_set_error(error, G_IO_ERROR, G_IO_ERROR_FAILED, "%s could not read the PDF.%s%.*s",
                    args[0], size ? "\n" : "", static_cast<int>(std::min<gsize>(size, 700)),
                    size ? message : "");
        g_clear_pointer(&stdoutBytes, g_bytes_unref);
    }

    g_clear_pointer(&stderrBytes, g_bytes_unref);
    g_object_unref(process);
    return {stdoutBytes, g_bytes_unref};
}

int ReadPageCount(const std::string& path, GCancellable* cancel, GError** error) {
    const char* args[] = {"pdfinfo", path.c_str(), nullptr};
    auto output = RunCommand(args, cancel, error);
    if (!output) return 0;

    gsize size = 0;
    const auto* data = static_cast<const char*>(g_bytes_get_data(output.get(), &size));
    if (size) {
        std::string_view fields(data, size);
        while (!fields.empty()) {
            const auto end = fields.find('\n');
            auto line = fields.substr(0, end);
            if (line.starts_with("Pages:")) {
                line.remove_prefix(6);
                const auto begin = line.find_first_not_of(" \t");
                if (begin != std::string_view::npos) {
                    int count = 0;
                    const auto result = std::from_chars(line.data() + begin, line.data() + line.size(), count);
                    if (result.ec == std::errc{} && count > 0) return count;
                }
                break;
            }
            if (end == std::string_view::npos) break;
            fields.remove_prefix(end + 1);
        }
    }
    g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA, "The PDF has no readable pages.");
    return 0;
}

bool ApplyMode(GdkPixbuf* image, ReadingMode mode, GCancellable* cancel) {
    if (mode == ReadingMode::Original) return true;
    const auto* profile = GetProfile(mode);
    const int width = gdk_pixbuf_get_width(image);
    const int height = gdk_pixbuf_get_height(image);
    const int stride = gdk_pixbuf_get_rowstride(image);
    const int channels = gdk_pixbuf_get_n_channels(image);
    auto* pixels = gdk_pixbuf_get_pixels(image);
    const auto toByte = [](float value) {
        return static_cast<guchar>(std::clamp(value, 0.0f, 1.0f) * 255.0f + 0.5f);
    };
    for (int y = 0; y < height; ++y) {
        if (g_cancellable_is_cancelled(cancel)) return false;
        auto* pixel = pixels + y * stride;
        for (int x = 0; x < width; ++x, pixel += channels) {
            const auto color = ColorFilter::ApplyBioMode(
                {pixel[0] / 255.0f, pixel[1] / 255.0f, pixel[2] / 255.0f, 1.0f}, profile, mode);
            pixel[0] = toByte(color.r);
            pixel[1] = toByte(color.g);
            pixel[2] = toByte(color.b);
        }
    }
    return true;
}

void RenderInWorker(GTask* task, gpointer, gpointer data, GCancellable* cancel) {
    auto& request = *static_cast<RenderRequest*>(data);
    GError* error = nullptr;
    if (!request.pageCount) {
        request.pageCount = ReadPageCount(request.path, cancel, &error);
        if (error) {
            g_task_return_error(task, error);
            return;
        }
    }
    const auto page = std::to_string(request.page);
    const auto resolution = std::to_string(request.resolution);
    const char* args[] = {"pdftoppm", "-f", page.c_str(), "-l", page.c_str(), "-scale-to",
                          resolution.c_str(), "-singlefile", "-png", request.path.c_str(), nullptr};
    auto png = RunCommand(args, cancel, &error);
    if (!png) {
        g_task_return_error(task, error);
        return;
    }

    auto* stream = g_memory_input_stream_new_from_bytes(png.get());
    auto* image = gdk_pixbuf_new_from_stream(stream, cancel, &error);
    g_object_unref(stream);
    if (!image) {
        g_task_return_error(task, error);
        return;
    }

    if (!ApplyMode(image, request.mode, cancel)) {
        g_object_unref(image);
        g_task_return_new_error(task, G_IO_ERROR, G_IO_ERROR_CANCELLED, "Render cancelled.");
        return;
    }
    g_task_return_pointer(task, image, g_object_unref);
}

void UpdateControls(const Viewer& viewer) {
    gtk_widget_set_sensitive(viewer.previous, viewer.pageCount > 0 && viewer.page > 1);
    gtk_widget_set_sensitive(viewer.next, viewer.page < viewer.pageCount);
    gtk_widget_set_sensitive(GTK_WIDGET(viewer.pageEntry), viewer.pageCount > 0);
    gtk_editable_set_text(GTK_EDITABLE(viewer.pageEntry),
                          viewer.pageCount ? std::to_string(viewer.page).c_str() : "");
}

void RenderFinished(GObject*, GAsyncResult* result, gpointer) {
    auto* task = G_TASK(result);
    auto& request = *static_cast<RenderRequest*>(g_task_get_task_data(task));
    auto* window = g_weak_ref_get(&request.window);
    if (!window) return;
    auto& viewer = *static_cast<Viewer*>(g_object_get_data(G_OBJECT(window), "viewer"));
    if (viewer.pending != g_task_get_cancellable(task)) {
        g_object_unref(window);
        return;
    }

    g_clear_object(&viewer.pending);
    GError* error = nullptr;
    auto* image = static_cast<GdkPixbuf*>(g_task_propagate_pointer(task, &error));
    if (image) {
        viewer.pageCount = request.pageCount;
        auto* pixels = gdk_pixbuf_read_pixel_bytes(image);
        const auto format = gdk_pixbuf_get_has_alpha(image) ? GDK_MEMORY_R8G8B8A8 : GDK_MEMORY_R8G8B8;
        auto* texture = gdk_memory_texture_new(gdk_pixbuf_get_width(image), gdk_pixbuf_get_height(image),
                                               format, pixels, gdk_pixbuf_get_rowstride(image));
        g_bytes_unref(pixels);
        const int width = std::max(1, gtk_widget_get_width(GTK_WIDGET(viewer.scroll)) - 28);
        const int height = std::max(1, gtk_widget_get_height(GTK_WIDGET(viewer.scroll)) - 28);
        const double fit = std::min(static_cast<double>(width) / gdk_pixbuf_get_width(image),
                                    static_cast<double>(height) / gdk_pixbuf_get_height(image));
        gtk_widget_set_size_request(GTK_WIDGET(viewer.picture),
            viewer.zoom > 1 ? static_cast<int>(gdk_pixbuf_get_width(image) * fit * viewer.zoom) : -1,
            viewer.zoom > 1 ? static_cast<int>(gdk_pixbuf_get_height(image) * fit * viewer.zoom) : -1);
        gtk_picture_set_paintable(viewer.picture, GDK_PAINTABLE(texture));
        g_object_unref(texture);
        g_object_unref(image);
        const auto status = "Page " + std::to_string(viewer.page) + " of " + std::to_string(viewer.pageCount)
                          + (viewer.zoom == 1 ? "  ·  Fit page" : "  ·  " + std::to_string(std::lround(100 * viewer.zoom)) + "%");
        gtk_label_set_text(viewer.status, status.c_str());
    } else {
        gtk_picture_set_paintable(viewer.picture, nullptr);
        auto* message = g_utf8_make_valid(error->message, -1);
        gtk_label_set_text(viewer.status, message);
        g_free(message);
        g_error_free(error);
    }
    UpdateControls(viewer);
    g_object_unref(window);
}

void RequestRender(Viewer& viewer) {
    if (viewer.path.empty()) return;
    if (viewer.pending) {
        g_cancellable_cancel(viewer.pending);
        g_clear_object(&viewer.pending);
    }
    viewer.pending = g_cancellable_new();
    auto* task = g_task_new(nullptr, viewer.pending, RenderFinished, nullptr);
    g_task_set_task_data(task, new RenderRequest(viewer),
                         [](gpointer data) { delete static_cast<RenderRequest*>(data); });
    gtk_label_set_text(viewer.status, "Rendering page…");
    UpdateControls(viewer);
    g_task_run_in_thread(task, RenderInWorker);
    g_object_unref(task);
}

void OpenFile(Viewer& viewer, GFile* file) {
    auto* path = g_file_get_path(file);
    if (!path || !g_file_test(path, G_FILE_TEST_IS_REGULAR)) {
        g_free(path);
        gtk_label_set_text(viewer.status, "Choose a local PDF file.");
        return;
    }

    viewer.path = path;
    auto* filename = g_filename_display_basename(path);
    const auto title = std::string(filename) + " — Nighthawk PDF Reader";
    gtk_window_set_title(viewer.window, title.c_str());
    g_free(filename);
    g_free(path);
    viewer.page = 1;
    viewer.pageCount = 0;
    viewer.zoom = 1;
    viewer.scrollDistance = 0;
    gtk_picture_set_paintable(viewer.picture, nullptr);
    RequestRender(viewer);
}

void SelectFile(Viewer& viewer) {
    auto* dialog = gtk_file_dialog_new();
    gtk_file_dialog_set_title(dialog, "Open PDF");
    auto* filter = gtk_file_filter_new();
    gtk_file_filter_set_name(filter, "PDF documents");
    gtk_file_filter_add_mime_type(filter, "application/pdf");
    gtk_file_filter_add_suffix(filter, "pdf");
    auto* filters = g_list_store_new(GTK_TYPE_FILE_FILTER);
    g_list_store_append(filters, filter);
    gtk_file_dialog_set_filters(dialog, G_LIST_MODEL(filters));
    gtk_file_dialog_set_default_filter(dialog, filter);
    g_object_unref(filters);
    g_object_unref(filter);

    auto* window = new GWeakRef{};
    g_weak_ref_init(window, viewer.window);
    gtk_file_dialog_open(dialog, viewer.window, nullptr,
        +[](GObject* source, GAsyncResult* result, gpointer data) {
            auto* ref = static_cast<GWeakRef*>(data);
            auto* window = g_weak_ref_get(ref);
            g_weak_ref_clear(ref);
            delete ref;
            auto* file = gtk_file_dialog_open_finish(GTK_FILE_DIALOG(source), result, nullptr);
            if (window && file) {
                OpenFile(*static_cast<Viewer*>(g_object_get_data(G_OBJECT(window), "viewer")), file);
            }
            g_clear_object(&file);
            g_clear_object(&window);
        }, window);
    g_object_unref(dialog);
}

void GoToPage(Viewer& viewer, int page) {
    if (!viewer.pageCount || page < 1 || page > viewer.pageCount || viewer.page == page) {
        UpdateControls(viewer);
        return;
    }
    viewer.page = page;
    gtk_adjustment_set_value(gtk_scrolled_window_get_vadjustment(viewer.scroll), 0);
    RequestRender(viewer);
}

void SetZoom(Viewer& viewer, double zoom) {
    if (!viewer.pageCount) return;
    const double next = std::clamp(zoom, 1.0, 2.5);
    if (next == viewer.zoom) return;
    viewer.zoom = next;
    RequestRender(viewer);
}

void ShowShortcuts(Viewer& viewer) {
    auto* dialog = gtk_alert_dialog_new("Keyboard shortcuts");
    gtk_alert_dialog_set_detail(dialog,
        "Ctrl+O   Open a PDF\n"
        "Left / Page Up   Previous page\n"
        "Right / Page Down / Space   Next page\n"
        "Home / End   First or last page\n"
        "Ctrl++ / Ctrl+−   Zoom in or out\n"
        "Ctrl+0   Fit page\n"
        "Two-finger scroll   Turn pages in fit view or pan when zoomed");
    gtk_alert_dialog_show(dialog, viewer.window);
    g_object_unref(dialog);
}

gboolean OnKey(GtkEventControllerKey*, guint key, guint, GdkModifierType state, gpointer data) {
    auto& viewer = *static_cast<Viewer*>(data);
    if (key == GDK_KEY_F1) {
        ShowShortcuts(viewer);
        return TRUE;
    }

    if ((state & GDK_CONTROL_MASK) && !(state & GDK_ALT_MASK)) {
        switch (key) {
            case GDK_KEY_o: case GDK_KEY_O: SelectFile(viewer); return TRUE;
            case GDK_KEY_plus: case GDK_KEY_equal: case GDK_KEY_KP_Add: SetZoom(viewer, viewer.zoom * 1.25); return TRUE;
            case GDK_KEY_minus: case GDK_KEY_KP_Subtract: SetZoom(viewer, viewer.zoom / 1.25); return TRUE;
            case GDK_KEY_0: case GDK_KEY_KP_0: SetZoom(viewer, 1); return TRUE;
            default: return FALSE;
        }
    }

    auto* focus = gtk_window_get_focus(viewer.window);
    if (state & (GDK_ALT_MASK | GDK_SUPER_MASK) ||
        (focus && (focus == GTK_WIDGET(viewer.pageEntry) ||
                   gtk_widget_is_ancestor(focus, GTK_WIDGET(viewer.pageEntry)) ||
                   gtk_widget_is_ancestor(focus, GTK_WIDGET(viewer.modes))))) return FALSE;

    switch (key) {
        case GDK_KEY_Left: case GDK_KEY_Page_Up: GoToPage(viewer, viewer.page - 1); break;
        case GDK_KEY_Right: case GDK_KEY_Page_Down: GoToPage(viewer, viewer.page + 1); break;
        case GDK_KEY_space:
            if (focus && GTK_IS_BUTTON(focus)) return FALSE;
            GoToPage(viewer, viewer.page + ((state & GDK_SHIFT_MASK) ? -1 : 1));
            break;
        case GDK_KEY_Home: GoToPage(viewer, 1); break;
        case GDK_KEY_End: GoToPage(viewer, viewer.pageCount); break;
        default: return FALSE;
    }
    return TRUE;
}

gboolean OnScroll(GtkEventControllerScroll* controller, double, double dy, gpointer data) {
    auto& viewer = *static_cast<Viewer*>(data);
    if (!viewer.pageCount || viewer.zoom > 1 || dy == 0) return FALSE;
    if (gtk_event_controller_scroll_get_unit(controller) == GDK_SCROLL_UNIT_WHEEL) {
        GoToPage(viewer, viewer.page + (dy > 0 ? 1 : -1));
    } else {
        if (viewer.scrollDistance * dy < 0) viewer.scrollDistance = 0;
        viewer.scrollDistance += dy;
        if (std::abs(viewer.scrollDistance) >= 70) {
            GoToPage(viewer, viewer.page + (viewer.scrollDistance > 0 ? 1 : -1));
            viewer.scrollDistance = 0;
        }
    }
    return TRUE;
}

GtkWidget* AddButton(GtkBox* toolbar, const char* label, const char* tip,
                     GCallback callback, Viewer* viewer) {
    auto* button = gtk_button_new_with_label(label);
    gtk_widget_set_tooltip_text(button, tip);
    gtk_box_append(toolbar, button);
    g_signal_connect(button, "clicked", callback, viewer);
    return button;
}

Viewer& CreateWindow(GtkApplication* app) {
    auto* viewer = new Viewer;
    viewer->window = GTK_WINDOW(gtk_application_window_new(app));
    g_object_set_data_full(G_OBJECT(viewer->window), "viewer", viewer,
                           [](gpointer data) { delete static_cast<Viewer*>(data); });
    gtk_window_set_default_size(viewer->window, 1060, 850);
    gtk_window_set_title(viewer->window, "Nighthawk PDF Reader");
    gtk_window_set_icon_name(viewer->window, appId);

    auto* layout = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 0));
    gtk_window_set_child(viewer->window, GTK_WIDGET(layout));
    auto* toolbar = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6));
    gtk_widget_add_css_class(GTK_WIDGET(toolbar), "toolbar");
    gtk_box_append(layout, GTK_WIDGET(toolbar));

    AddButton(toolbar, "Open PDF", "Open a local PDF (Ctrl+O)", G_CALLBACK(+[](GtkButton*, gpointer data) {
        SelectFile(*static_cast<Viewer*>(data));
    }), viewer);
    viewer->previous = AddButton(toolbar, "‹", "Previous page (Left or Page Up)", G_CALLBACK(+[](GtkButton*, gpointer data) {
        auto& viewer = *static_cast<Viewer*>(data);
        GoToPage(viewer, viewer.page - 1);
    }), viewer);
    viewer->pageEntry = GTK_ENTRY(gtk_entry_new());
    gtk_editable_set_width_chars(GTK_EDITABLE(viewer->pageEntry), 5);
    gtk_entry_set_input_purpose(viewer->pageEntry, GTK_INPUT_PURPOSE_DIGITS);
    gtk_widget_set_tooltip_text(GTK_WIDGET(viewer->pageEntry), "Page number. Press Enter to jump.");
    gtk_box_append(toolbar, GTK_WIDGET(viewer->pageEntry));
    g_signal_connect(viewer->pageEntry, "activate", G_CALLBACK(+[](GtkEntry* entry, gpointer data) {
        auto& viewer = *static_cast<Viewer*>(data);
        const std::string_view text = gtk_editable_get_text(GTK_EDITABLE(entry));
        int page = 0;
        auto result = std::from_chars(text.data(), text.data() + text.size(), page);
        if (result.ec == std::errc{} && result.ptr == text.data() + text.size()) GoToPage(viewer, page);
        else UpdateControls(viewer);
    }), viewer);
    viewer->next = AddButton(toolbar, "›", "Next page (Right or Page Down)", G_CALLBACK(+[](GtkButton*, gpointer data) {
        auto& viewer = *static_cast<Viewer*>(data);
        GoToPage(viewer, viewer.page + 1);
    }), viewer);
    AddButton(toolbar, "−", "Zoom out (Ctrl+−)", G_CALLBACK(+[](GtkButton*, gpointer data) {
        auto& viewer = *static_cast<Viewer*>(data);
        SetZoom(viewer, viewer.zoom / 1.25);
    }), viewer);
    AddButton(toolbar, "Fit", "Fit page (Ctrl+0)", G_CALLBACK(+[](GtkButton*, gpointer data) {
        SetZoom(*static_cast<Viewer*>(data), 1);
    }), viewer);
    AddButton(toolbar, "+", "Zoom in (Ctrl++)", G_CALLBACK(+[](GtkButton*, gpointer data) {
        auto& viewer = *static_cast<Viewer*>(data);
        SetZoom(viewer, viewer.zoom * 1.25);
    }), viewer);

    auto* labels = gtk_string_list_new(nullptr);
    for (unsigned i = 0; i < static_cast<unsigned>(ReadingMode::COUNT); ++i) {
        const std::wstring_view name = GetProfile(static_cast<ReadingMode>(i))->name;
        const std::string label(name.begin(), name.end());
        gtk_string_list_append(labels, label.c_str());
    }
    viewer->modes = GTK_DROP_DOWN(gtk_drop_down_new(G_LIST_MODEL(labels), nullptr));
    gtk_drop_down_set_selected(viewer->modes, static_cast<unsigned>(ReadingMode::Original));
    gtk_widget_set_tooltip_text(GTK_WIDGET(viewer->modes), "PDF reading mode");
    gtk_box_append(toolbar, GTK_WIDGET(viewer->modes));
    g_signal_connect(viewer->modes, "notify::selected", G_CALLBACK(+[](GObject*, GParamSpec*, gpointer data) {
        RequestRender(*static_cast<Viewer*>(data));
    }), viewer);
    AddButton(toolbar, "Shortcuts", "Show keyboard shortcuts (F1)", G_CALLBACK(+[](GtkButton*, gpointer data) {
        ShowShortcuts(*static_cast<Viewer*>(data));
    }), viewer);

    viewer->scroll = GTK_SCROLLED_WINDOW(gtk_scrolled_window_new());
    gtk_widget_set_vexpand(GTK_WIDGET(viewer->scroll), TRUE);
    gtk_widget_add_css_class(GTK_WIDGET(viewer->scroll), "nighthawk-canvas");
    gtk_box_append(layout, GTK_WIDGET(viewer->scroll));
    viewer->picture = GTK_PICTURE(gtk_picture_new());
    gtk_picture_set_can_shrink(viewer->picture, TRUE);
    gtk_picture_set_content_fit(viewer->picture, GTK_CONTENT_FIT_CONTAIN);
    for (auto setter : {gtk_widget_set_margin_top, gtk_widget_set_margin_bottom,
                        gtk_widget_set_margin_start, gtk_widget_set_margin_end}) {
        setter(GTK_WIDGET(viewer->picture), 12);
    }
    gtk_scrolled_window_set_child(viewer->scroll, GTK_WIDGET(viewer->picture));

    viewer->status = GTK_LABEL(gtk_label_new("Open a local PDF to start reading."));
    gtk_label_set_wrap(viewer->status, TRUE);
    gtk_label_set_xalign(viewer->status, 0);
    gtk_widget_add_css_class(GTK_WIDGET(viewer->status), "nighthawk-status");
    gtk_box_append(layout, GTK_WIDGET(viewer->status));

    auto* keys = gtk_event_controller_key_new();
    gtk_event_controller_set_propagation_phase(keys, GTK_PHASE_CAPTURE);
    g_signal_connect(keys, "key-pressed", G_CALLBACK(OnKey), viewer);
    gtk_widget_add_controller(GTK_WIDGET(viewer->window), keys);
    auto* scroll = gtk_event_controller_scroll_new(GTK_EVENT_CONTROLLER_SCROLL_VERTICAL);
    gtk_event_controller_set_propagation_phase(scroll, GTK_PHASE_CAPTURE);
    g_signal_connect(scroll, "scroll", G_CALLBACK(OnScroll), viewer);
    g_signal_connect(scroll, "scroll-begin", G_CALLBACK(+[](GtkEventControllerScroll*, gpointer data) {
        static_cast<Viewer*>(data)->scrollDistance = 0;
    }), viewer);
    gtk_widget_add_controller(GTK_WIDGET(viewer->scroll), scroll);
    UpdateControls(*viewer);
    return *viewer;
}

} // namespace

int main(int argc, char** argv) {
    auto* app = gtk_application_new(appId, G_APPLICATION_HANDLES_OPEN);
    g_signal_connect(app, "startup", G_CALLBACK(+[](GApplication*, gpointer) {
        auto* settings = gtk_settings_get_default();
        g_object_set(settings, "gtk-application-prefer-dark-theme", TRUE, nullptr);
        auto* css = gtk_css_provider_new();
        gtk_css_provider_load_from_string(css,
            ".toolbar { padding: 8px; }"
            ".nighthawk-canvas { background: #1b1b20; }"
            ".nighthawk-status { padding: 6px 10px; }");
        gtk_style_context_add_provider_for_display(gdk_display_get_default(), GTK_STYLE_PROVIDER(css),
                                                   GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
        g_object_unref(css);
    }), nullptr);
    g_signal_connect(app, "activate", G_CALLBACK(+[](GtkApplication* app, gpointer) {
        auto* window = gtk_application_get_active_window(app);
        gtk_window_present(window ? window : CreateWindow(app).window);
    }), nullptr);
    g_signal_connect(app, "open", G_CALLBACK(+[](GtkApplication* app, GFile** files, int count, const char*, gpointer) {
        for (int i = 0; i < count; ++i) {
            auto& viewer = CreateWindow(app);
            gtk_window_present(viewer.window);
            OpenFile(viewer, files[i]);
        }
    }), nullptr);
    const auto result = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);
    return result;
}
