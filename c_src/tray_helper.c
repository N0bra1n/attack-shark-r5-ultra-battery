#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/file.h>
#include <unistd.h>

typedef int (*fn_gtk_init_check)(int *argc, char ***argv);
typedef int (*fn_gtk_events_pending)(void);
typedef int (*fn_gtk_main_iteration_do)(int blocking);
typedef void *(*fn_gtk_menu_new)(void);
typedef void *(*fn_gtk_menu_item_new_with_label)(const char *label);
typedef void (*fn_gtk_menu_item_set_label)(void *item, const char *label);
typedef void *(*fn_gtk_separator_menu_item_new)(void);
typedef void (*fn_gtk_menu_shell_append)(void *menu_shell, void *child);
typedef void (*fn_gtk_widget_set_sensitive)(void *widget, int sensitive);
typedef void (*fn_gtk_widget_show_all)(void *widget);

typedef unsigned long (*fn_g_signal_connect_data)(
    void *instance,
    const char *detailed_signal,
    void (*c_handler)(void *, void *),
    void *data,
    void *destroy_data,
    int connect_flags
);
typedef void (*fn_g_object_unref)(void *object);

typedef void *(*fn_app_indicator_new)(const char *id, const char *icon_name, int category);
typedef void (*fn_app_indicator_set_status)(void *self, int status);
typedef void (*fn_app_indicator_set_title)(void *self, const char *title);
typedef void (*fn_app_indicator_set_menu)(void *self, void *menu);
typedef void (*fn_app_indicator_set_icon_full)(void *self, const char *icon_name, const char *icon_desc);
typedef void (*fn_app_indicator_set_icon_theme_path)(void *self, const char *icon_theme_path);
typedef void (*fn_app_indicator_set_label)(void *self, const char *label, const char *guide);

typedef void *(*fn_cairo_image_surface_create)(int format, int width, int height);
typedef void *(*fn_cairo_create)(void *target);
typedef void (*fn_cairo_destroy)(void *cr);
typedef void (*fn_cairo_surface_destroy)(void *surface);
typedef int (*fn_cairo_surface_write_to_png)(void *surface, const char *filename);

typedef void *(*fn_rsvg_handle_new_from_data)(const uint8_t *data, size_t data_len, void **error);
typedef int (*fn_rsvg_handle_render_cairo)(void *handle, void *cr);

enum {
    R5_APP_INDICATOR_CATEGORY_HARDWARE = 3,
    R5_APP_INDICATOR_STATUS_PASSIVE = 0,
    R5_APP_INDICATOR_STATUS_ACTIVE = 1,
    R5_CAIRO_FORMAT_ARGB32 = 0
};

static void *g_lib_gtk = NULL;
static void *g_lib_gobj = NULL;
static void *g_lib_ind = NULL;
static void *g_lib_cairo = NULL;
static void *g_lib_rsvg = NULL;

static fn_gtk_init_check p_gtk_init_check = NULL;
static fn_gtk_events_pending p_gtk_events_pending = NULL;
static fn_gtk_main_iteration_do p_gtk_main_iteration_do = NULL;
static fn_gtk_menu_new p_gtk_menu_new = NULL;
static fn_gtk_menu_item_new_with_label p_gtk_menu_item_new_with_label = NULL;
static fn_gtk_menu_item_set_label p_gtk_menu_item_set_label = NULL;
static fn_gtk_separator_menu_item_new p_gtk_separator_menu_item_new = NULL;
static fn_gtk_menu_shell_append p_gtk_menu_shell_append = NULL;
static fn_gtk_widget_set_sensitive p_gtk_widget_set_sensitive = NULL;
static fn_gtk_widget_show_all p_gtk_widget_show_all = NULL;

static fn_g_signal_connect_data p_g_signal_connect_data = NULL;
static fn_g_object_unref p_g_object_unref = NULL;

static fn_app_indicator_new p_app_indicator_new = NULL;
static fn_app_indicator_set_status p_app_indicator_set_status = NULL;
static fn_app_indicator_set_title p_app_indicator_set_title = NULL;
static fn_app_indicator_set_menu p_app_indicator_set_menu = NULL;
static fn_app_indicator_set_icon_full p_app_indicator_set_icon_full = NULL;
static fn_app_indicator_set_icon_theme_path p_app_indicator_set_icon_theme_path = NULL;
static fn_app_indicator_set_label p_app_indicator_set_label = NULL;

static fn_cairo_image_surface_create p_cairo_image_surface_create = NULL;
static fn_cairo_create p_cairo_create = NULL;
static fn_cairo_destroy p_cairo_destroy = NULL;
static fn_cairo_surface_destroy p_cairo_surface_destroy = NULL;
static fn_cairo_surface_write_to_png p_cairo_surface_write_to_png = NULL;

static fn_rsvg_handle_new_from_data p_rsvg_handle_new_from_data = NULL;
static fn_rsvg_handle_render_cairo p_rsvg_handle_render_cairo = NULL;

static void *g_ind = NULL;
static void *g_menu = NULL;
static void *g_status_item = NULL;
static int g_running = 0;
static int g_refresh_requested = 0;
static int g_lock_fd = -1;

/*
 * Acquire a non-blocking exclusive lock so only one tray instance runs per user.
 * Returns:
 *   0 if lock acquired
 *   1 if another instance is already running
 *  -1 on unexpected error
 */
int32_t r5_tray_acquire_lock(void) {
    if (g_lock_fd >= 0) {
        return 0;
    }
    const char *runtime_dir = getenv("XDG_RUNTIME_DIR");
    char path[512];
    if (runtime_dir && runtime_dir[0] != '\0') {
        snprintf(path, sizeof(path), "%s/r5-battery-tray.lock", runtime_dir);
    } else {
        snprintf(path, sizeof(path), "/tmp/r5-battery-tray.lock");
    }

    int fd = open(path, O_CREAT | O_RDWR, 0600);
    if (fd < 0) {
        return -1;
    }
    if (flock(fd, LOCK_EX | LOCK_NB) < 0) {
        int err = errno;
        close(fd);
        if (err == EWOULDBLOCK || err == EAGAIN) {
            return 1;
        }
        return -1;
    }
    g_lock_fd = fd;
    return 0;
}

static void on_refresh_activate(void *item, void *user_data) {
    (void)item;
    (void)user_data;
    g_refresh_requested = 1;
}

static void on_quit_activate(void *item, void *user_data) {
    (void)item;
    (void)user_data;
    if (g_lock_fd >= 0) {
        flock(g_lock_fd, LOCK_UN);
        close(g_lock_fd);
        g_lock_fd = -1;
    }
    g_running = 0;
}

static int load_tray_libs(void) {
    g_lib_gtk = dlopen("libgtk-3.so.0", RTLD_LAZY | RTLD_GLOBAL);
    if (!g_lib_gtk) {
        return -2;
    }

    g_lib_gobj = dlopen("libgobject-2.0.so.0", RTLD_LAZY | RTLD_GLOBAL);
    if (!g_lib_gobj) {
        return -2;
    }

    g_lib_ind = dlopen("libayatana-appindicator3.so.1", RTLD_LAZY);
    if (!g_lib_ind) {
        g_lib_ind = dlopen("libappindicator3.so.1", RTLD_LAZY);
    }
    if (!g_lib_ind) {
        return -3;
    }

    p_gtk_init_check = (fn_gtk_init_check)dlsym(g_lib_gtk, "gtk_init_check");
    p_gtk_events_pending = (fn_gtk_events_pending)dlsym(g_lib_gtk, "gtk_events_pending");
    p_gtk_main_iteration_do = (fn_gtk_main_iteration_do)dlsym(g_lib_gtk, "gtk_main_iteration_do");
    p_gtk_menu_new = (fn_gtk_menu_new)dlsym(g_lib_gtk, "gtk_menu_new");
    p_gtk_menu_item_new_with_label = (fn_gtk_menu_item_new_with_label)dlsym(g_lib_gtk, "gtk_menu_item_new_with_label");
    p_gtk_menu_item_set_label = (fn_gtk_menu_item_set_label)dlsym(g_lib_gtk, "gtk_menu_item_set_label");
    p_gtk_separator_menu_item_new = (fn_gtk_separator_menu_item_new)dlsym(g_lib_gtk, "gtk_separator_menu_item_new");
    p_gtk_menu_shell_append = (fn_gtk_menu_shell_append)dlsym(g_lib_gtk, "gtk_menu_shell_append");
    p_gtk_widget_set_sensitive = (fn_gtk_widget_set_sensitive)dlsym(g_lib_gtk, "gtk_widget_set_sensitive");
    p_gtk_widget_show_all = (fn_gtk_widget_show_all)dlsym(g_lib_gtk, "gtk_widget_show_all");

    p_g_signal_connect_data = (fn_g_signal_connect_data)dlsym(g_lib_gobj, "g_signal_connect_data");
    p_g_object_unref = (fn_g_object_unref)dlsym(g_lib_gobj, "g_object_unref");

    p_app_indicator_new = (fn_app_indicator_new)dlsym(g_lib_ind, "app_indicator_new");
    p_app_indicator_set_status = (fn_app_indicator_set_status)dlsym(g_lib_ind, "app_indicator_set_status");
    p_app_indicator_set_title = (fn_app_indicator_set_title)dlsym(g_lib_ind, "app_indicator_set_title");
    p_app_indicator_set_menu = (fn_app_indicator_set_menu)dlsym(g_lib_ind, "app_indicator_set_menu");
    p_app_indicator_set_icon_full = (fn_app_indicator_set_icon_full)dlsym(g_lib_ind, "app_indicator_set_icon_full");
    p_app_indicator_set_icon_theme_path = (fn_app_indicator_set_icon_theme_path)dlsym(g_lib_ind, "app_indicator_set_icon_theme_path");
    p_app_indicator_set_label = (fn_app_indicator_set_label)dlsym(g_lib_ind, "app_indicator_set_label");

    if (!p_gtk_init_check || !p_gtk_events_pending || !p_gtk_main_iteration_do ||
        !p_gtk_menu_new || !p_gtk_menu_item_new_with_label || !p_gtk_menu_item_set_label ||
        !p_gtk_separator_menu_item_new || !p_gtk_menu_shell_append ||
        !p_gtk_widget_set_sensitive || !p_gtk_widget_show_all ||
        !p_g_signal_connect_data || !p_g_object_unref ||
        !p_app_indicator_new || !p_app_indicator_set_status ||
        !p_app_indicator_set_menu || !p_app_indicator_set_icon_full) {
        return -4;
    }

    // Optional SVG -> PNG rasterizer (Cairo + librsvg)
    g_lib_cairo = dlopen("libcairo.so.2", RTLD_LAZY);
    g_lib_rsvg = dlopen("librsvg-2.so.2", RTLD_LAZY);
    if (g_lib_cairo && g_lib_rsvg) {
        p_cairo_image_surface_create = (fn_cairo_image_surface_create)dlsym(g_lib_cairo, "cairo_image_surface_create");
        p_cairo_create = (fn_cairo_create)dlsym(g_lib_cairo, "cairo_create");
        p_cairo_destroy = (fn_cairo_destroy)dlsym(g_lib_cairo, "cairo_destroy");
        p_cairo_surface_destroy = (fn_cairo_surface_destroy)dlsym(g_lib_cairo, "cairo_surface_destroy");
        p_cairo_surface_write_to_png = (fn_cairo_surface_write_to_png)dlsym(g_lib_cairo, "cairo_surface_write_to_png");
        p_rsvg_handle_new_from_data = (fn_rsvg_handle_new_from_data)dlsym(g_lib_rsvg, "rsvg_handle_new_from_data");
        p_rsvg_handle_render_cairo = (fn_rsvg_handle_render_cairo)dlsym(g_lib_rsvg, "rsvg_handle_render_cairo");
    }

    return 0;
}

int32_t r5_tray_init(const char *icon_theme_dir) {
    int rc = load_tray_libs();
    if (rc != 0) {
        return rc;
    }

    int argc = 0;
    char **argv = NULL;
    if (!p_gtk_init_check(&argc, &argv)) {
        return -1;
    }

    g_ind = p_app_indicator_new(
        "attack-shark-r5-ultra-battery",
        "battery-missing-symbolic",
        R5_APP_INDICATOR_CATEGORY_HARDWARE
    );
    if (!g_ind) {
        return -4;
    }

    if (icon_theme_dir && p_app_indicator_set_icon_theme_path) {
        p_app_indicator_set_icon_theme_path(g_ind, icon_theme_dir);
    }

    p_app_indicator_set_status(g_ind, R5_APP_INDICATOR_STATUS_ACTIVE);
    if (p_app_indicator_set_title) {
        p_app_indicator_set_title(g_ind, "Attack Shark R5 Ultra");
    }

    g_menu = p_gtk_menu_new();

    g_status_item = p_gtk_menu_item_new_with_label("Attack Shark R5 Ultra: Checking...");
    p_gtk_widget_set_sensitive(g_status_item, 0);
    p_gtk_menu_shell_append(g_menu, g_status_item);

    p_gtk_menu_shell_append(g_menu, p_gtk_separator_menu_item_new());

    void *refresh_item = p_gtk_menu_item_new_with_label("Refresh Now");
    p_g_signal_connect_data(refresh_item, "activate", on_refresh_activate, NULL, NULL, 0);
    p_gtk_menu_shell_append(g_menu, refresh_item);

    void *quit_item = p_gtk_menu_item_new_with_label("Quit");
    p_g_signal_connect_data(quit_item, "activate", on_quit_activate, NULL, NULL, 0);
    p_gtk_menu_shell_append(g_menu, quit_item);

    p_gtk_widget_show_all(g_menu);
    p_app_indicator_set_menu(g_ind, g_menu);

    g_running = 1;
    g_refresh_requested = 1;
    return 0;
}

int32_t r5_tray_render_svg_to_png(const uint8_t *svg_data, uint32_t svg_len, const char *png_path) {
    if (!svg_data || svg_len == 0 || !png_path) {
        return -1;
    }
    if (!p_cairo_image_surface_create || !p_cairo_create || !p_cairo_destroy ||
        !p_cairo_surface_destroy || !p_cairo_surface_write_to_png ||
        !p_rsvg_handle_new_from_data || !p_rsvg_handle_render_cairo) {
        return -2;
    }

    void *handle = p_rsvg_handle_new_from_data(svg_data, (size_t)svg_len, NULL);
    if (!handle) {
        return -3;
    }

    void *surface = p_cairo_image_surface_create(R5_CAIRO_FORMAT_ARGB32, 64, 64);
    void *cr = p_cairo_create(surface);
    int ok = p_rsvg_handle_render_cairo(handle, cr);
    int write_status = p_cairo_surface_write_to_png(surface, png_path);

    p_cairo_destroy(cr);
    p_cairo_surface_destroy(surface);
    if (p_g_object_unref) {
        p_g_object_unref(handle);
    }

    return (ok && write_status == 0) ? 0 : -4;
}

int32_t r5_tray_pump(void) {
    if (!p_gtk_events_pending || !p_gtk_main_iteration_do) {
        return 0;
    }
    while (p_gtk_events_pending()) {
        p_gtk_main_iteration_do(0);
    }
    return g_running;
}

int32_t r5_tray_take_refresh(void) {
    int32_t r = g_refresh_requested;
    g_refresh_requested = 0;
    return r;
}

void r5_tray_update(const char *icon_name, const char *label, const char *status_text) {
    if (!g_ind) {
        return;
    }
    if (icon_name && p_app_indicator_set_icon_full) {
        p_app_indicator_set_icon_full(g_ind, icon_name, status_text ? status_text : "Mouse Battery");
    }
    if (status_text && p_app_indicator_set_title) {
        p_app_indicator_set_title(g_ind, status_text);
    }
    if (label && p_app_indicator_set_label) {
        p_app_indicator_set_label(g_ind, label, "100%");
    }
    if (g_status_item && status_text && p_gtk_menu_item_set_label) {
        p_gtk_menu_item_set_label(g_status_item, status_text);
    }
}

void r5_tray_shutdown(void) {
    if (g_ind) {
        if (p_app_indicator_set_status) {
            p_app_indicator_set_status(g_ind, R5_APP_INDICATOR_STATUS_PASSIVE);
        }
        if (p_g_object_unref) {
            p_g_object_unref(g_ind);
        }
        g_ind = NULL;
    }
    if (g_lock_fd >= 0) {
        flock(g_lock_fd, LOCK_UN);
        close(g_lock_fd);
        g_lock_fd = -1;
    }
    g_running = 0;
}
