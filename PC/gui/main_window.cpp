/**
 * @file main_window.cpp
 * @brief Implementación de la ventana principal.
 */
#include "main_window.h"

#include <algorithm>
#include <cstring>

#include <opencv2/imgproc.hpp>

#include "juyadocscancore/core.h"
#include "i18n.h"
#include "resources.h"
#include "version.h"

namespace juyadocscan::gui {

namespace {

constexpr int kPreviewMin = 1200; ///< Lado mayor mínimo de la vista previa (px).
constexpr int kPreviewMax = 1600; ///< Lado mayor máximo de la vista previa (px).
constexpr int kThumb = 96;        ///< Lado mayor de las miniaturas (px).

/// Resultado de leer una imagen (del hilo de carga a la interfaz).
struct LoadResult
{
    MainWindow* window;
    std::string path;
    cv::Mat preview;
    Quad quad;
    std::string error;
    bool last;
};

/// Avance del guardado.
struct SaveProgress
{
    GtkWidget* bar;
    std::size_t done;
    std::size_t total;
};

/// Resultado del guardado.
struct SaveResult
{
    MainWindow* window;
    std::string requested;
    std::string written;
    std::string error;
};

std::string fileName(const std::string& utf8Path)
{
    gchar* base = g_path_get_basename(utf8Path.c_str());
    std::string s = base;
    g_free(base);
    return s;
}

/// Mensaje traducido de un error del núcleo.
std::string errorText(const Error& e)
{
    return std::string(tr(errorKey(e.code()))) + "\n\n" + e.what();
}

/// Convierte una imagen de OpenCV (BGR o gris) en GdkPixbuf.
GdkPixbuf* toPixbuf(const cv::Mat& img)
{
    cv::Mat rgb;
    cv::cvtColor(img, rgb, img.channels() == 1 ? cv::COLOR_GRAY2RGB : cv::COLOR_BGR2RGB);
    GdkPixbuf* pb = gdk_pixbuf_new(GDK_COLORSPACE_RGB, FALSE, 8, rgb.cols, rgb.rows);
    guchar* dst = gdk_pixbuf_get_pixels(pb);
    const int stride = gdk_pixbuf_get_rowstride(pb);
    for (int y = 0; y < rgb.rows; ++y)
        std::copy(rgb.ptr(y), rgb.ptr(y) + static_cast<std::ptrdiff_t>(rgb.cols) * 3,
                  dst + static_cast<std::ptrdiff_t>(y) * stride);
    return pb;
}

std::string confValue(const KeyValues& kv, const char* key, const std::string& def = {})
{
    const auto it = kv.find(key);
    return it == kv.end() || it->second.empty() ? def : it->second;
}

/// Extensiones de imagen que se pueden abrir.
const char* const kImagePatterns[] = {"*.jpg", "*.jpeg", "*.png", "*.webp", "*.tif", "*.tiff", "*.bmp",
                                      "*.JPG", "*.JPEG", "*.PNG", "*.WEBP", "*.TIF", "*.TIFF", "*.BMP"};

} // namespace

// ---------------------------------------------------------------------------------
// Construcción
// ---------------------------------------------------------------------------------

MainWindow::MainWindow(const KeyValues& appConf, Settings& settings) : conf_(appConf), settings_(settings)
{
    editor_ = std::make_unique<CornerEditor>();
    buildUi();
}

MainWindow::~MainWindow()
{
    joinWorkers();
}

void MainWindow::joinWorkers()
{
    cancel_ = true;
    if (loader_.joinable()) loader_.join();
    if (saver_.joinable()) saver_.join();
}

GtkWidget* MainWindow::menuItem(GtkWidget* menu, const char* key, void (*cb)(GtkMenuItem*, gpointer),
                                GtkAccelGroup* accel, guint accelKey, GdkModifierType mods)
{
    GtkWidget* item = gtk_menu_item_new_with_mnemonic(tr(key));
    g_signal_connect(item, "activate", G_CALLBACK(cb), this);
    if (accel != nullptr && accelKey != 0)
        gtk_widget_add_accelerator(item, "activate", accel, accelKey, mods, GTK_ACCEL_VISIBLE);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), item);
    return item;
}

GtkWidget* MainWindow::buildMenu(GtkAccelGroup* accel)
{
    GtkWidget* bar = gtk_menu_bar_new();
    auto submenu = [bar](const char* key) {
        GtkWidget* top = gtk_menu_item_new_with_mnemonic(tr(key));
        GtkWidget* menu = gtk_menu_new();
        gtk_menu_item_set_submenu(GTK_MENU_ITEM(top), menu);
        gtk_menu_shell_append(GTK_MENU_SHELL(bar), top);
        return menu;
    };
    auto sep = [](GtkWidget* menu) { gtk_menu_shell_append(GTK_MENU_SHELL(menu), gtk_separator_menu_item_new()); };

    GtkWidget* file = submenu("menu.file");
    menuItem(file, "action.open", [](GtkMenuItem*, gpointer s) { static_cast<MainWindow*>(s)->actionOpen(); },
             accel, GDK_KEY_o);
    docWidgets_.push_back(menuItem(
        file, "action.save", [](GtkMenuItem*, gpointer s) { static_cast<MainWindow*>(s)->actionSave(); }, accel,
        GDK_KEY_s));
    docWidgets_.push_back(menuItem(
        file, "action.discard", [](GtkMenuItem*, gpointer s) { static_cast<MainWindow*>(s)->actionDiscard(); },
        accel, GDK_KEY_w));
    sep(file);
    menuItem(file, "action.preferences",
             [](GtkMenuItem*, gpointer s) { static_cast<MainWindow*>(s)->actionPreferences(); });
    sep(file);
    menuItem(file, "action.quit", [](GtkMenuItem*, gpointer s) { static_cast<MainWindow*>(s)->actionQuit(); },
             accel, GDK_KEY_q);

    GtkWidget* page = submenu("menu.page");
    pageWidgets_.push_back(menuItem(
        page, "action.rotate_left", [](GtkMenuItem*, gpointer s) { static_cast<MainWindow*>(s)->actionRotate(-1); },
        accel, GDK_KEY_l));
    pageWidgets_.push_back(menuItem(
        page, "action.rotate_right", [](GtkMenuItem*, gpointer s) { static_cast<MainWindow*>(s)->actionRotate(1); },
        accel, GDK_KEY_r));
    sep(page);
    pageWidgets_.push_back(menuItem(
        page, "action.detect", [](GtkMenuItem*, gpointer s) { static_cast<MainWindow*>(s)->actionDetect(); }, accel,
        GDK_KEY_d));
    pageWidgets_.push_back(menuItem(
        page, "action.full", [](GtkMenuItem*, gpointer s) { static_cast<MainWindow*>(s)->actionFullImage(); },
        accel, GDK_KEY_f));
    pageWidgets_.push_back(menuItem(
        page, "action.filter_all", [](GtkMenuItem*, gpointer s) { static_cast<MainWindow*>(s)->actionFilterAll(); }));
    sep(page);
    pageWidgets_.push_back(menuItem(
        page, "action.move_up", [](GtkMenuItem*, gpointer s) { static_cast<MainWindow*>(s)->actionMove(-1); }, accel,
        GDK_KEY_Up, GDK_MOD1_MASK));
    pageWidgets_.push_back(menuItem(
        page, "action.move_down", [](GtkMenuItem*, gpointer s) { static_cast<MainWindow*>(s)->actionMove(1); },
        accel, GDK_KEY_Down, GDK_MOD1_MASK));
    pageWidgets_.push_back(menuItem(
        page, "action.remove", [](GtkMenuItem*, gpointer s) { static_cast<MainWindow*>(s)->actionRemove(); }, accel,
        GDK_KEY_Delete, static_cast<GdkModifierType>(0)));

    // Idioma: en el primer nivel del menú; el cambio es inmediato.
    GtkWidget* langMenu = submenu("menu.language");
    GSList* group = nullptr;
    std::vector<std::string> codes = {""};
    for (const auto& c : availableLanguages()) codes.push_back(c);
    for (const auto& code : codes) {
        GtkWidget* item = gtk_radio_menu_item_new_with_label(
            group, code.empty() ? tr("prefs.language.system") : tr("language." + code));
        group = gtk_radio_menu_item_get_group(GTK_RADIO_MENU_ITEM(item));
        if (code == settings_.language) gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(item), TRUE);
        g_object_set_data_full(G_OBJECT(item), "lang", g_strdup(code.c_str()), g_free);
        g_signal_connect(item, "toggled", G_CALLBACK(+[](GtkCheckMenuItem* it, gpointer s) {
                             auto* w = static_cast<MainWindow*>(s);
                             if (w->updating_ || !gtk_check_menu_item_get_active(it)) return;
                             w->setLanguage(static_cast<const char*>(g_object_get_data(G_OBJECT(it), "lang")));
                         }),
                         this);
        gtk_menu_shell_append(GTK_MENU_SHELL(langMenu), item);
    }

    GtkWidget* help = submenu("menu.help");
    if (!confValue(conf_, "sponsor_url").empty())
        menuItem(help, "action.support", [](GtkMenuItem*, gpointer s) { static_cast<MainWindow*>(s)->actionSupport(); });
    menuItem(help, "action.about", [](GtkMenuItem*, gpointer s) { static_cast<MainWindow*>(s)->actionAbout(); });
    return bar;
}

GtkWidget* MainWindow::buildToolbar()
{
    GtkWidget* tb = gtk_toolbar_new();
    gtk_toolbar_set_style(GTK_TOOLBAR(tb), GTK_TOOLBAR_BOTH_HORIZ);

    auto button = [this, tb](const char* icon, const char* key, const char* tipKey, GCallback cb, bool important) {
        GtkToolItem* b = gtk_tool_button_new(nullptr, tr(key));
        gtk_tool_button_set_icon_name(GTK_TOOL_BUTTON(b), icon);
        gtk_tool_item_set_is_important(b, important ? TRUE : FALSE);
        gtk_widget_set_tooltip_text(GTK_WIDGET(b), tr(tipKey));
        g_signal_connect(b, "clicked", cb, this);
        gtk_toolbar_insert(GTK_TOOLBAR(tb), b, -1);
        return GTK_WIDGET(b);
    };
    auto sep = [tb]() { gtk_toolbar_insert(GTK_TOOLBAR(tb), gtk_separator_tool_item_new(), -1); };
    auto widgetItem = [tb](GtkWidget* w) {
        GtkToolItem* item = gtk_tool_item_new();
        gtk_container_add(GTK_CONTAINER(item), w);
        gtk_toolbar_insert(GTK_TOOLBAR(tb), item, -1);
        return GTK_WIDGET(item);
    };

    button("document-open", "action.open.short", "action.open.tip",
           G_CALLBACK(+[](GtkToolButton*, gpointer s) { static_cast<MainWindow*>(s)->actionOpen(); }), true);
    docWidgets_.push_back(button("document-save", "action.save.short", "action.save.tip",
                                 G_CALLBACK(+[](GtkToolButton*, gpointer s) { static_cast<MainWindow*>(s)->actionSave(); }),
                                 true));
    sep();
    pageWidgets_.push_back(button("object-rotate-left", "action.rotate_left.short", "action.rotate_left",
                                  G_CALLBACK(+[](GtkToolButton*, gpointer s) { static_cast<MainWindow*>(s)->actionRotate(-1); }),
                                  false));
    pageWidgets_.push_back(button("object-rotate-right", "action.rotate_right.short", "action.rotate_right",
                                  G_CALLBACK(+[](GtkToolButton*, gpointer s) { static_cast<MainWindow*>(s)->actionRotate(1); }),
                                  false));
    pageWidgets_.push_back(button("zoom-fit-best", "action.detect.short", "action.detect",
                                  G_CALLBACK(+[](GtkToolButton*, gpointer s) { static_cast<MainWindow*>(s)->actionDetect(); }),
                                  false));
    pageWidgets_.push_back(button("view-fullscreen", "action.full.short", "action.full",
                                  G_CALLBACK(+[](GtkToolButton*, gpointer s) { static_cast<MainWindow*>(s)->actionFullImage(); }),
                                  false));
    sep();

    // Filtro de la página: la lista sale del registro del núcleo.
    filterCombo_ = gtk_combo_box_text_new();
    // Con ancho de rejilla > 0, GTK abre la lista completa debajo del selector en lugar de
    // sobre el elemento activo (que la cortaba contra el borde superior de la pantalla).
    gtk_combo_box_set_wrap_width(GTK_COMBO_BOX(filterCombo_), 1);
    for (const Filter* f : FilterRegistry::list())
        gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(filterCombo_), f->id(), tr(std::string("filter.") + f->id()));
    gtk_widget_set_tooltip_text(filterCombo_, tr("toolbar.filter.tip"));
    gtk_widget_set_valign(filterCombo_, GTK_ALIGN_CENTER);
    g_signal_connect(filterCombo_, "changed", G_CALLBACK(+[](GtkComboBox* c, gpointer s) {
                         auto* w = static_cast<MainWindow*>(s);
                         PageItem* p = w->current();
                         const gchar* id = gtk_combo_box_get_active_id(c);
                         if (w->updating_ || p == nullptr || id == nullptr) return;
                         p->edit.filterId = id;
                         w->settings_.filter = id; // las páginas nuevas usan el último filtro elegido
                         w->settings_.save();
                         w->refreshCurrent();
                         w->updateThumb(*p);
                     }),
                     this);
    pageWidgets_.push_back(widgetItem(filterCombo_));

    previewToggle_ = gtk_toggle_button_new_with_label(tr("toolbar.preview"));
    gtk_widget_set_tooltip_text(previewToggle_, tr("toolbar.preview.tip"));
    gtk_widget_set_valign(previewToggle_, GTK_ALIGN_CENTER);
    g_signal_connect(previewToggle_, "toggled",
                     G_CALLBACK(+[](GtkToggleButton*, gpointer s) { static_cast<MainWindow*>(s)->refreshCurrent(); }),
                     this);
    pageWidgets_.push_back(widgetItem(previewToggle_));

    GtkToolItem* spacer = gtk_separator_tool_item_new();
    gtk_separator_tool_item_set_draw(GTK_SEPARATOR_TOOL_ITEM(spacer), FALSE);
    gtk_tool_item_set_expand(spacer, TRUE);
    gtk_toolbar_insert(GTK_TOOLBAR(tb), spacer, -1);

    // Tamaño de página del documento (ajuste global).
    GtkWidget* box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_box_pack_start(GTK_BOX(box), gtk_label_new(tr("toolbar.page_size")), FALSE, FALSE, 0);
    pageCombo_ = gtk_combo_box_text_new();
    gtk_combo_box_set_wrap_width(GTK_COMBO_BOX(pageCombo_), 1);
    gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(pageCombo_), "a4", tr("page.a4"));
    gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(pageCombo_), "letter", tr("page.letter"));
    gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(pageCombo_), "auto", tr("page.auto"));
    gtk_widget_set_tooltip_text(pageCombo_, tr("page.auto.tip"));
    gtk_combo_box_set_active_id(GTK_COMBO_BOX(pageCombo_), settings_.pageSize.c_str());
    g_signal_connect(pageCombo_, "changed", G_CALLBACK(+[](GtkComboBox* c, gpointer s) {
                         auto* w = static_cast<MainWindow*>(s);
                         if (const gchar* id = gtk_combo_box_get_active_id(c)) {
                             w->settings_.pageSize = id;
                             w->settings_.save();
                         }
                     }),
                     this);
    gtk_box_pack_start(GTK_BOX(box), pageCombo_, FALSE, FALSE, 0);
    gtk_widget_set_valign(box, GTK_ALIGN_CENTER);
    widgetItem(box);
    return tb;
}

GtkWidget* MainWindow::buildWelcome()
{
    GtkWidget* box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
    gtk_widget_set_halign(box, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(box, GTK_ALIGN_CENTER);

    const std::string logo = confValue(conf_, "logo");
    if (!logo.empty()) {
        GdkPixbuf* pb = gdk_pixbuf_new_from_file_at_scale((dataDir() + "/" + logo).c_str(), 160, 160, TRUE, nullptr);
        if (pb != nullptr) {
            gtk_box_pack_start(GTK_BOX(box), gtk_image_new_from_pixbuf(pb), FALSE, FALSE, 0);
            g_object_unref(pb);
        }
    }
    GtkWidget* title = gtk_label_new(nullptr);
    gchar* markup = g_markup_printf_escaped("<span size='xx-large' weight='bold'>%s</span>",
                                            confValue(conf_, "title", JUYADOCSCAN_NAME).c_str());
    gtk_label_set_markup(GTK_LABEL(title), markup);
    g_free(markup);
    gtk_box_pack_start(GTK_BOX(box), title, FALSE, FALSE, 0);

    GtkWidget* msg = gtk_label_new(tr(confValue(conf_, "welcome", "welcome.message")));
    gtk_label_set_justify(GTK_LABEL(msg), GTK_JUSTIFY_CENTER);
    gtk_label_set_line_wrap(GTK_LABEL(msg), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(msg), 60);
    gtk_box_pack_start(GTK_BOX(box), msg, FALSE, FALSE, 0);

    GtkWidget* open = gtk_button_new_with_label(tr("action.open.button"));
    gtk_style_context_add_class(gtk_widget_get_style_context(open), "suggested-action");
    gtk_widget_set_halign(open, GTK_ALIGN_CENTER);
    g_signal_connect(open, "clicked",
                     G_CALLBACK(+[](GtkButton*, gpointer s) { static_cast<MainWindow*>(s)->actionOpen(); }), this);
    gtk_box_pack_start(GTK_BOX(box), open, FALSE, FALSE, 6);

    GtkWidget* hint = gtk_label_new(tr("welcome.drop"));
    gtk_style_context_add_class(gtk_widget_get_style_context(hint), "dim-label");
    gtk_box_pack_start(GTK_BOX(box), hint, FALSE, FALSE, 0);
    return box;
}

void MainWindow::buildUi()
{
    window_ = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(window_), confValue(conf_, "title", JUYADOCSCAN_NAME).c_str());
    gtk_window_set_default_size(GTK_WINDOW(window_), 1100, 760);

    editor_->onChanged([this]() {
        if (PageItem* p = current()) {
            p->edit.quad = editor_->quad();
            updateThumb(*p);
        }
    });

    // Arrastrar y soltar imágenes sobre la ventana.
    gtk_drag_dest_set(window_, GTK_DEST_DEFAULT_ALL, nullptr, 0, GDK_ACTION_COPY);
    gtk_drag_dest_add_uri_targets(window_);
    g_signal_connect(window_, "drag-data-received",
                     G_CALLBACK(+[](GtkWidget*, GdkDragContext*, gint, gint, GtkSelectionData* data, guint, guint,
                                    gpointer s) {
                         gchar** uris = gtk_selection_data_get_uris(data);
                         std::vector<std::string> files;
                         for (gchar** u = uris; u != nullptr && *u != nullptr; ++u) {
                             gchar* fn = g_filename_from_uri(*u, nullptr, nullptr);
                             if (fn == nullptr) continue;
                             gchar* utf8 = g_filename_to_utf8(fn, -1, nullptr, nullptr, nullptr);
                             if (utf8 != nullptr) files.emplace_back(utf8);
                             g_free(utf8);
                             g_free(fn);
                         }
                         g_strfreev(uris);
                         static_cast<MainWindow*>(s)->openFiles(files);
                     }),
                     this);

    g_signal_connect(window_, "delete-event", G_CALLBACK(+[](GtkWidget*, GdkEvent*, gpointer s) -> gboolean {
                         static_cast<MainWindow*>(s)->actionQuit();
                         return TRUE; // actionQuit decide si se cierra
                     }),
                     this);

    buildContent();
    gtk_stack_set_visible_child_name(GTK_STACK(stack_), "welcome");
    updateSensitivity();
}

void MainWindow::buildContent()
{
    accel_ = gtk_accel_group_new();
    gtk_window_add_accel_group(GTK_WINDOW(window_), accel_);

    GtkWidget* vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    content_ = vbox;
    gtk_container_add(GTK_CONTAINER(window_), vbox);
    gtk_box_pack_start(GTK_BOX(vbox), buildMenu(accel_), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), buildToolbar(), FALSE, FALSE, 0);

    stack_ = gtk_stack_new();
    gtk_stack_set_transition_type(GTK_STACK(stack_), GTK_STACK_TRANSITION_TYPE_CROSSFADE);
    gtk_stack_add_named(GTK_STACK(stack_), buildWelcome(), "welcome");

    // Zona de trabajo: lista de páginas a la izquierda, editor a la derecha.
    paned_ = gtk_paned_new(GTK_ORIENTATION_HORIZONTAL);
    GtkWidget* paned = paned_;
    GtkWidget* side = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    GtkWidget* scroll = gtk_scrolled_window_new(nullptr, nullptr);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    list_ = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(list_), GTK_SELECTION_BROWSE);
    g_signal_connect(list_, "row-selected", G_CALLBACK(+[](GtkListBox*, GtkListBoxRow* row, gpointer s) {
                         auto* w = static_cast<MainWindow*>(s);
                         if (w->updating_) return;
                         w->selectPage(row != nullptr ? gtk_list_box_row_get_index(row) : -1);
                     }),
                     this);
    gtk_container_add(GTK_CONTAINER(scroll), list_);
    gtk_box_pack_start(GTK_BOX(side), scroll, TRUE, TRUE, 0);

    GtkWidget* actions = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_container_set_border_width(GTK_CONTAINER(actions), 4);
    auto small = [this, actions](const char* icon, const char* tipKey, GCallback cb) {
        GtkWidget* b = gtk_button_new_from_icon_name(icon, GTK_ICON_SIZE_BUTTON);
        gtk_widget_set_tooltip_text(b, tr(tipKey));
        g_signal_connect(b, "clicked", cb, this);
        gtk_box_pack_start(GTK_BOX(actions), b, TRUE, TRUE, 0);
        pageWidgets_.push_back(b);
    };
    small("go-up", "action.move_up",
          G_CALLBACK(+[](GtkButton*, gpointer s) { static_cast<MainWindow*>(s)->actionMove(-1); }));
    small("go-down", "action.move_down",
          G_CALLBACK(+[](GtkButton*, gpointer s) { static_cast<MainWindow*>(s)->actionMove(1); }));
    small("list-remove", "action.remove",
          G_CALLBACK(+[](GtkButton*, gpointer s) { static_cast<MainWindow*>(s)->actionRemove(); }));
    gtk_box_pack_start(GTK_BOX(side), actions, FALSE, FALSE, 0);
    gtk_widget_set_size_request(side, 190, -1);

    gtk_paned_pack1(GTK_PANED(paned), side, FALSE, FALSE);
    gtk_paned_pack2(GTK_PANED(paned), editor_->widget(), TRUE, FALSE);
    gtk_stack_add_named(GTK_STACK(stack_), paned, "work");
    gtk_box_pack_start(GTK_BOX(vbox), stack_, TRUE, TRUE, 0);

    // Barra de estado.
    GtkWidget* statusBox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_container_set_border_width(GTK_CONTAINER(statusBox), 4);
    status_ = gtk_label_new(tr("status.ready"));
    gtk_label_set_xalign(GTK_LABEL(status_), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(status_), PANGO_ELLIPSIZE_MIDDLE);
    gtk_box_pack_start(GTK_BOX(statusBox), status_, TRUE, TRUE, 4);
    progress_ = gtk_progress_bar_new();
    gtk_widget_set_size_request(progress_, 220, -1);
    gtk_widget_set_valign(progress_, GTK_ALIGN_CENTER);
    gtk_widget_set_no_show_all(progress_, TRUE);
    gtk_box_pack_end(GTK_BOX(statusBox), progress_, FALSE, FALSE, 4);
    gtk_box_pack_end(GTK_BOX(vbox), statusBox, FALSE, FALSE, 0);

    gtk_widget_show_all(vbox);
}

void MainWindow::rebuildUi()
{
    // Se rehace toda la interfaz con los textos del idioma nuevo, conservando las páginas.
    const bool preview = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(previewToggle_));
    updating_ = true;
    gtk_container_remove(GTK_CONTAINER(paned_), editor_->widget()); // el editor sobrevive (tiene su referencia)
    // Primero los widgets (sueltan sus atajos) y después el grupo de atajos.
    gtk_widget_destroy(content_);
    gtk_window_remove_accel_group(GTK_WINDOW(window_), accel_);
    g_object_unref(accel_);
    pageWidgets_.clear();
    docWidgets_.clear();

    buildContent();
    for (auto& p : pages_) {
        createRow(*p);
        updateThumb(*p);
    }
    renumber();
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(previewToggle_), preview ? TRUE : FALSE);
    gtk_stack_set_visible_child_name(GTK_STACK(stack_), pages_.empty() ? "welcome" : "work");
    if (current() != nullptr)
        gtk_list_box_select_row(GTK_LIST_BOX(list_), GTK_LIST_BOX_ROW(pages_[static_cast<std::size_t>(current_)]->row));
    updating_ = false;
    refreshCurrent();
    updateSensitivity();
}

void MainWindow::setLanguage(const std::string& code)
{
    if (code == settings_.language) return;
    settings_.language = code;
    if (!settings_.save()) showError(tr("error.settings"));
    loadLanguage(dataDir() + "/lang", resolveLanguage(code, confValue(conf_, "default_language", "en")));
    // No se puede destruir el menú desde su propia señal: se rehace al quedar libre.
    g_idle_add(+[](gpointer s) -> gboolean {
        static_cast<MainWindow*>(s)->rebuildUi();
        return G_SOURCE_REMOVE;
    }, this);
}


void MainWindow::show() { gtk_widget_show(window_); }

// ---------------------------------------------------------------------------------
// Carga de imágenes
// ---------------------------------------------------------------------------------

void MainWindow::openFiles(const std::vector<std::string>& files)
{
    if (files.empty()) return;
    std::vector<std::string> sorted = files;
    // Orden natural por nombre ("foto2" antes que "foto10"), como en el explorador.
    std::sort(sorted.begin(), sorted.end(), [](const std::string& a, const std::string& b) {
        gchar* ka = g_utf8_collate_key_for_filename(a.c_str(), -1);
        gchar* kb = g_utf8_collate_key_for_filename(b.c_str(), -1);
        const bool less = std::strcmp(ka, kb) < 0;
        g_free(ka);
        g_free(kb);
        return less;
    });

    std::lock_guard<std::mutex> lock(queueMutex_);
    for (auto& f : sorted) queue_.push_back(std::move(f));
    setStatus(trf("status.loading", {std::to_string(queue_.size())}));
    if (!loaderRunning_) {
        if (loader_.joinable()) loader_.join(); // el anterior ya terminó
        loaderRunning_ = true;
        loader_ = std::thread([this]() { loaderLoop(); });
    }
}

void MainWindow::loaderLoop()
{
    for (;;) {
        std::string path;
        bool last = false;
        {
            std::lock_guard<std::mutex> lock(queueMutex_);
            if (queue_.empty() || cancel_) {
                loaderRunning_ = false;
                return;
            }
            path = queue_.front();
            queue_.pop_front();
            last = queue_.empty();
        }
        auto* r = new LoadResult{this, path, {}, Quad::full(), {}, last};
        try {
            r->preview = loadPreview(path, kPreviewMin, kPreviewMax);
            r->quad = detectDocument(r->preview);
        } catch (const Error& e) {
            r->error = errorText(e);
        } catch (const std::exception& e) {
            r->error = e.what();
        }
        g_idle_add(&MainWindow::onLoaded, r);
    }
}

gboolean MainWindow::onLoaded(gpointer data)
{
    std::unique_ptr<LoadResult> r(static_cast<LoadResult*>(data));
    MainWindow* w = r->window;
    if (!r->error.empty()) {
        w->showError(trf("error.open_file", {fileName(r->path)}) + "\n\n" + r->error);
    } else {
        PageItem item;
        item.path = r->path;
        item.preview = std::move(r->preview);
        item.edit.quad = r->quad;
        item.edit.filterId = FilterRegistry::find(w->settings_.filter) != nullptr ? w->settings_.filter
                                                                                   : FilterRegistry::defaultId();
        w->addPage(std::move(item));
    }
    if (r->last) w->setStatus(trf("status.pages", {std::to_string(w->pages_.size())}));
    return G_SOURCE_REMOVE;
}

// ---------------------------------------------------------------------------------
// Páginas
// ---------------------------------------------------------------------------------

PageItem* MainWindow::current()
{
    return current_ >= 0 && current_ < static_cast<int>(pages_.size()) ? pages_[static_cast<std::size_t>(current_)].get()
                                                                        : nullptr;
}

void MainWindow::addPage(PageItem item)
{
    auto p = std::make_unique<PageItem>(std::move(item));
    createRow(*p);
    updateThumb(*p);
    pages_.push_back(std::move(p));
    renumber();

    gtk_stack_set_visible_child_name(GTK_STACK(stack_), "work");
    if (current_ < 0) gtk_list_box_select_row(GTK_LIST_BOX(list_), GTK_LIST_BOX_ROW(pages_.back()->row));
    updateSensitivity();
}

void MainWindow::createRow(PageItem& p)
{
    GtkWidget* box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_container_set_border_width(GTK_CONTAINER(box), 6);
    p.thumb = gtk_image_new();
    gtk_widget_set_size_request(p.thumb, kThumb, kThumb);
    p.label = gtk_label_new(nullptr);
    gtk_label_set_xalign(GTK_LABEL(p.label), 0.0f);
    gtk_box_pack_start(GTK_BOX(box), p.thumb, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), p.label, TRUE, TRUE, 0);
    gtk_widget_set_tooltip_text(box, fileName(p.path).c_str());
    p.row = gtk_list_box_row_new();
    gtk_container_add(GTK_CONTAINER(p.row), box);
    gtk_widget_show_all(p.row);
    gtk_list_box_insert(GTK_LIST_BOX(list_), p.row, -1);
}

void MainWindow::renumber()
{
    for (std::size_t i = 0; i < pages_.size(); ++i)
        gtk_label_set_text(GTK_LABEL(pages_[i]->label), trf("page.number", {std::to_string(i + 1)}).c_str());
}

void MainWindow::updateThumb(PageItem& p)
{
    try {
        const cv::Mat t = renderPage(p.preview, p.edit, kThumb);
        GdkPixbuf* pb = toPixbuf(t);
        gtk_image_set_from_pixbuf(GTK_IMAGE(p.thumb), pb);
        g_object_unref(pb);
    } catch (const std::exception&) {
        gtk_image_set_from_icon_name(GTK_IMAGE(p.thumb), "image-missing", GTK_ICON_SIZE_DIALOG);
    }
}

void MainWindow::selectPage(int index)
{
    current_ = index;
    refreshCurrent();
    updateSensitivity();
}

void MainWindow::refreshCurrent()
{
    PageItem* p = current();
    if (p == nullptr) {
        editor_->clear();
        return;
    }
    updating_ = true;
    gtk_combo_box_set_active_id(GTK_COMBO_BOX(filterCombo_), p->edit.filterId.c_str());
    updating_ = false;

    editor_->setImage(p->preview);
    editor_->setQuad(p->edit.quad);
    if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(previewToggle_))) {
        try {
            editor_->setProcessed(renderPage(p->preview, p->edit, kPreviewMax));
        } catch (const Error& e) {
            editor_->setProcessed(cv::Mat());
            setStatus(tr(errorKey(e.code())));
        }
    } else {
        editor_->setProcessed(cv::Mat());
    }
}

void MainWindow::updateSensitivity()
{
    const bool hasPages = !pages_.empty() && !busy_;
    const bool hasPage = current() != nullptr && !busy_;
    for (GtkWidget* w : docWidgets_) gtk_widget_set_sensitive(w, hasPages);
    for (GtkWidget* w : pageWidgets_) gtk_widget_set_sensitive(w, hasPage);
    gtk_widget_set_sensitive(list_, !busy_);
    gtk_widget_set_sensitive(editor_->widget(), !busy_);
}

void MainWindow::clearAll()
{
    updating_ = true;
    for (auto& p : pages_) gtk_widget_destroy(p->row);
    pages_.clear();
    pages_.shrink_to_fit();
    current_ = -1;
    updating_ = false;
    editor_->clear();
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(previewToggle_), FALSE);
    gtk_stack_set_visible_child_name(GTK_STACK(stack_), "welcome");
    updateSensitivity();
}

// ---------------------------------------------------------------------------------
// Acciones
// ---------------------------------------------------------------------------------

void MainWindow::actionOpen()
{
    if (busy_) return;
    GtkFileChooserNative* dlg = gtk_file_chooser_native_new(tr("open.title"), GTK_WINDOW(window_),
                                                            GTK_FILE_CHOOSER_ACTION_OPEN, tr("button.open"),
                                                            tr("button.cancel"));
    GtkFileChooser* fc = GTK_FILE_CHOOSER(dlg);
    gtk_file_chooser_set_select_multiple(fc, TRUE);
    GtkFileFilter* images = gtk_file_filter_new();
    gtk_file_filter_set_name(images, tr("open.filter.images"));
    for (const char* pat : kImagePatterns) gtk_file_filter_add_pattern(images, pat);
    gtk_file_chooser_add_filter(fc, images);
    if (const gchar* pics = g_get_user_special_dir(G_USER_DIRECTORY_PICTURES))
        gtk_file_chooser_set_current_folder(fc, pics);

    std::vector<std::string> files;
    if (gtk_native_dialog_run(GTK_NATIVE_DIALOG(dlg)) == GTK_RESPONSE_ACCEPT) {
        GSList* list = gtk_file_chooser_get_filenames(fc);
        for (GSList* l = list; l != nullptr; l = l->next) {
            gchar* utf8 = g_filename_to_utf8(static_cast<gchar*>(l->data), -1, nullptr, nullptr, nullptr);
            if (utf8 != nullptr) files.emplace_back(utf8);
            g_free(utf8);
        }
        g_slist_free_full(list, g_free);
    }
    g_object_unref(dlg);
    openFiles(files);
}

void MainWindow::actionSave()
{
    if (busy_ || pages_.empty()) return;

    GtkFileChooserNative* dlg = gtk_file_chooser_native_new(tr("save.title"), GTK_WINDOW(window_),
                                                            GTK_FILE_CHOOSER_ACTION_SAVE, tr("button.save"),
                                                            tr("button.cancel"));
    GtkFileChooser* fc = GTK_FILE_CHOOSER(dlg);
    // Nunca se sobrescribe: si el nombre existe, el núcleo añade " (2)", " (3)"...
    gtk_file_chooser_set_do_overwrite_confirmation(fc, FALSE);
    GtkFileFilter* pdf = gtk_file_filter_new();
    gtk_file_filter_set_name(pdf, "PDF");
    gtk_file_filter_add_pattern(pdf, "*.pdf");
    gtk_file_filter_add_pattern(pdf, "*.PDF");
    gtk_file_chooser_add_filter(fc, pdf);
    if (const gchar* docs = g_get_user_special_dir(G_USER_DIRECTORY_DOCUMENTS))
        gtk_file_chooser_set_current_folder(fc, docs);
    gtk_file_chooser_set_current_name(fc, (timestampedName(tr("file.prefix")) + ".pdf").c_str());

    std::string target;
    if (gtk_native_dialog_run(GTK_NATIVE_DIALOG(dlg)) == GTK_RESPONSE_ACCEPT) {
        gchar* fn = gtk_file_chooser_get_filename(fc);
        gchar* utf8 = fn != nullptr ? g_filename_to_utf8(fn, -1, nullptr, nullptr, nullptr) : nullptr;
        if (utf8 != nullptr) target = utf8;
        g_free(utf8);
        g_free(fn);
    }
    g_object_unref(dlg);
    if (target.empty()) return;
    gchar* lower = g_utf8_strdown(target.c_str(), -1);
    if (!g_str_has_suffix(lower, ".pdf")) target += ".pdf";
    g_free(lower);

    std::vector<FileJob> jobs;
    for (const auto& p : pages_) jobs.push_back({p->path, p->edit});
    PdfOptions opt;
    opt.pageSize = pageSizeFromId(settings_.pageSize);
    opt.jpegQuality = settings_.jpegQuality;
    opt.dpi = settings_.dpi;
    opt.producer = std::string(JUYADOCSCAN_NAME) + " " + JUYADOCSCAN_VERSION;

    busy_ = true;
    updateSensitivity();
    gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(progress_), 0.0);
    gtk_widget_show(progress_);
    setStatus(tr("status.saving"));

    if (saver_.joinable()) saver_.join();
    GtkWidget* bar = progress_;
    saver_ = std::thread([this, jobs = std::move(jobs), opt, target, bar]() {
        auto* r = new SaveResult{this, target, {}, {}};
        try {
            PdfBuilder builder;
            const std::size_t total = jobs.size();
            addFilesParallel(builder, jobs, opt, [bar, total](std::size_t done) {
                g_idle_add(&MainWindow::onSaveProgress, new SaveProgress{bar, done, total});
            });
            r->written = writeNewFile(target, builder.build(opt));
        } catch (const Error& e) {
            r->error = errorText(e);
        } catch (const std::exception& e) {
            r->error = e.what();
        }
        g_idle_add(&MainWindow::onSaved, r);
    });
}

gboolean MainWindow::onSaveProgress(gpointer data)
{
    std::unique_ptr<SaveProgress> p(static_cast<SaveProgress*>(data));
    const double f = p->total == 0 ? 1.0 : static_cast<double>(p->done) / static_cast<double>(p->total);
    gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(p->bar), std::max(f, gtk_progress_bar_get_fraction(GTK_PROGRESS_BAR(p->bar))));
    return G_SOURCE_REMOVE;
}

gboolean MainWindow::onSaved(gpointer data)
{
    std::unique_ptr<SaveResult> r(static_cast<SaveResult*>(data));
    MainWindow* w = r->window;
    w->busy_ = false;
    gtk_widget_hide(w->progress_);
    if (!r->error.empty()) {
        w->updateSensitivity();
        w->setStatus(tr("status.save_failed"));
        w->showError(r->error);
        return G_SOURCE_REMOVE;
    }

    // Guardado: no se retiene nada del documento.
    w->clearAll();
    w->setStatus(trf("status.saved", {r->written}));

    std::string text = trf("saved.message", {r->written});
    if (r->written != r->requested) text += "\n\n" + trf("saved.renamed", {fileName(r->requested)});
    GtkWidget* dlg = gtk_message_dialog_new(GTK_WINDOW(w->window_), GTK_DIALOG_MODAL, GTK_MESSAGE_INFO,
                                            GTK_BUTTONS_NONE, "%s", text.c_str());
    gtk_dialog_add_button(GTK_DIALOG(dlg), tr("button.open_pdf"), 1);
    gtk_dialog_add_button(GTK_DIALOG(dlg), tr("button.close"), GTK_RESPONSE_CLOSE);
    gtk_dialog_set_default_response(GTK_DIALOG(dlg), GTK_RESPONSE_CLOSE);
    const int resp = gtk_dialog_run(GTK_DIALOG(dlg));
    gtk_widget_destroy(dlg);
    if (resp == 1) {
        gchar* fn = g_filename_from_utf8(r->written.c_str(), -1, nullptr, nullptr, nullptr);
        gchar* uri = fn != nullptr ? g_filename_to_uri(fn, nullptr, nullptr) : nullptr;
        if (uri != nullptr) gtk_show_uri_on_window(GTK_WINDOW(w->window_), uri, GDK_CURRENT_TIME, nullptr);
        g_free(uri);
        g_free(fn);
    }
    return G_SOURCE_REMOVE;
}

void MainWindow::actionDiscard()
{
    if (busy_ || pages_.empty()) return;
    if (!confirm(tr("confirm.discard"))) return;
    clearAll();
    setStatus(tr("status.discarded"));
}

void MainWindow::actionRotate(int quarterTurns)
{
    PageItem* p = current();
    if (p == nullptr || busy_) return;
    p->edit.quarterTurns = ((p->edit.quarterTurns + quarterTurns) % 4 + 4) % 4;
    updateThumb(*p);
    refreshCurrent();
}

void MainWindow::actionDetect()
{
    PageItem* p = current();
    if (p == nullptr || busy_) return;
    p->edit.quad = detectDocument(p->preview);
    updateThumb(*p);
    refreshCurrent();
}

void MainWindow::actionFullImage()
{
    PageItem* p = current();
    if (p == nullptr || busy_) return;
    p->edit.quad = Quad::full();
    updateThumb(*p);
    refreshCurrent();
}

void MainWindow::actionFilterAll()
{
    PageItem* cur = current();
    if (cur == nullptr || busy_) return;
    for (auto& p : pages_) {
        p->edit.filterId = cur->edit.filterId;
        updateThumb(*p);
    }
}

void MainWindow::actionMove(int delta)
{
    if (current() == nullptr || busy_) return;
    const int to = current_ + delta;
    if (to < 0 || to >= static_cast<int>(pages_.size())) return;
    updating_ = true;
    auto moving = std::move(pages_[static_cast<std::size_t>(current_)]);
    pages_.erase(pages_.begin() + current_);
    g_object_ref(moving->row);
    gtk_container_remove(GTK_CONTAINER(list_), moving->row);
    gtk_list_box_insert(GTK_LIST_BOX(list_), moving->row, to);
    g_object_unref(moving->row);
    pages_.insert(pages_.begin() + to, std::move(moving));
    current_ = to;
    gtk_list_box_select_row(GTK_LIST_BOX(list_), GTK_LIST_BOX_ROW(pages_[static_cast<std::size_t>(to)]->row));
    updating_ = false;
    renumber();
}

void MainWindow::actionRemove()
{
    if (current() == nullptr || busy_) return;
    updating_ = true;
    gtk_widget_destroy(pages_[static_cast<std::size_t>(current_)]->row);
    pages_.erase(pages_.begin() + current_);
    updating_ = false;
    if (pages_.empty()) {
        clearAll();
        return;
    }
    const int next = std::min(current_, static_cast<int>(pages_.size()) - 1);
    current_ = -1;
    gtk_list_box_select_row(GTK_LIST_BOX(list_), GTK_LIST_BOX_ROW(pages_[static_cast<std::size_t>(next)]->row));
    renumber();
}

void MainWindow::actionPreferences()
{
    GtkWidget* dlg = gtk_dialog_new_with_buttons(tr("prefs.title"), GTK_WINDOW(window_), GTK_DIALOG_MODAL,
                                                 tr("button.cancel"), GTK_RESPONSE_CANCEL, tr("button.ok"),
                                                 GTK_RESPONSE_OK, nullptr);
    GtkWidget* grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 10);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 12);
    gtk_container_set_border_width(GTK_CONTAINER(grid), 16);
    gtk_container_add(GTK_CONTAINER(gtk_dialog_get_content_area(GTK_DIALOG(dlg))), grid);

    auto label = [grid](const char* key, int row) {
        GtkWidget* l = gtk_label_new(tr(key));
        gtk_label_set_xalign(GTK_LABEL(l), 0.0f);
        gtk_grid_attach(GTK_GRID(grid), l, 0, row, 1, 1);
    };

    label("prefs.quality", 0);
    GtkWidget* quality = gtk_spin_button_new_with_range(30, 100, 5);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(quality), settings_.jpegQuality);
    gtk_widget_set_tooltip_text(quality, tr("prefs.quality.tip"));
    gtk_grid_attach(GTK_GRID(grid), quality, 1, 0, 1, 1);

    label("prefs.dpi", 1);
    GtkWidget* dpi = gtk_spin_button_new_with_range(100, 600, 50);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(dpi), settings_.dpi);
    gtk_widget_set_tooltip_text(dpi, tr("prefs.dpi.tip"));
    gtk_grid_attach(GTK_GRID(grid), dpi, 1, 1, 1, 1);

    gtk_widget_show_all(dlg);
    if (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_OK) {
        settings_.jpegQuality = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(quality));
        settings_.dpi = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(dpi));
        if (!settings_.save()) showError(tr("error.settings"));
    }
    gtk_widget_destroy(dlg);
}

void MainWindow::actionAbout()
{
    GtkWidget* dlg = gtk_about_dialog_new();
    GtkAboutDialog* about = GTK_ABOUT_DIALOG(dlg);
    gtk_window_set_transient_for(GTK_WINDOW(dlg), GTK_WINDOW(window_));
    gtk_about_dialog_set_program_name(about, confValue(conf_, "title", JUYADOCSCAN_NAME).c_str());
    gtk_about_dialog_set_version(about, JUYADOCSCAN_VERSION);
    // Textos de licencia de terceros: licenses/ junto al programa (paquete de Windows) o la
    // carpeta de documentación (instalación en Linux).
    std::string licenses = dataDir() + "/../../licenses";
    if (!g_file_test(licenses.c_str(), G_FILE_TEST_IS_DIR)) licenses = dataDir() + "/../doc/juyadocscan";
    gchar* licensesPath = g_canonicalize_filename(licenses.c_str(), nullptr);
    const std::string comments = std::string(tr("about.description")) + "\n\n" + tr("about.principles") + "\n\n" +
                                 JUYADOCSCAN_ORG + "\n" + tr("about.mission") + "\n\n" + tr("about.vision") +
                                 "\n\n" + tr("about.ijg") + "\n" + trf("about.licenses", {licensesPath});
    g_free(licensesPath);
    gtk_about_dialog_set_comments(about, comments.c_str());
    gtk_about_dialog_set_copyright(about, "Copyright \xC2\xA9 " JUYADOCSCAN_YEAR " " JUYADOCSCAN_AUTHOR " (" JUYADOCSCAN_ORG ")");
    gtk_about_dialog_set_license_type(about, GTK_LICENSE_MIT_X11);
    const std::string website = confValue(conf_, "website");
    if (!website.empty()) {
        gtk_about_dialog_set_website(about, website.c_str());
        gtk_about_dialog_set_website_label(about, website.c_str()); // la URL, no "Website" en inglés
    }
    const char* authors[] = {JUYADOCSCAN_AUTHOR, nullptr};
    gtk_about_dialog_set_authors(about, authors);
    const char* libraries[] = {"OpenCV (Apache 2.0)",
                               "qpdf (Apache 2.0)",
                               "libjpeg-turbo (IJG, BSD-3-Clause, zlib)",
                               "GTK 3, GLib, Cairo, Pango, GdkPixbuf (LGPL 2.1+)",
#ifdef _WIN32
                               "Adwaita icon theme (CC BY-SA 3.0 / LGPL 3)",
#endif
                               nullptr};
    gtk_about_dialog_add_credit_section(about, tr("about.libraries"), libraries);
    GdkPixbuf* logo = gdk_pixbuf_new_from_file_at_scale((dataDir() + "/" + confValue(conf_, "icon")).c_str(), 96, 96,
                                                        TRUE, nullptr);
    if (logo != nullptr) {
        gtk_about_dialog_set_logo(about, logo);
        g_object_unref(logo);
    }
    gtk_dialog_run(GTK_DIALOG(dlg));
    gtk_widget_destroy(dlg);
}

void MainWindow::actionSupport()
{
    const std::string url = confValue(conf_, "sponsor_url");
    GtkWidget* dlg = gtk_message_dialog_new(GTK_WINDOW(window_), GTK_DIALOG_MODAL, GTK_MESSAGE_OTHER,
                                            GTK_BUTTONS_NONE, "%s", tr("support.title"));
    gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(dlg), "%s", tr("support.text"));
    gtk_dialog_add_button(GTK_DIALOG(dlg), tr("button.close"), GTK_RESPONSE_CLOSE);
    gtk_dialog_add_button(GTK_DIALOG(dlg), tr("support.open"), 1);
    if (gtk_dialog_run(GTK_DIALOG(dlg)) == 1)
        gtk_show_uri_on_window(GTK_WINDOW(window_), url.c_str(), GDK_CURRENT_TIME, nullptr);
    gtk_widget_destroy(dlg);
}

void MainWindow::actionQuit()
{
    if (busy_) {
        showError(tr("error.busy"));
        return;
    }
    if (!pages_.empty() && !confirm(tr("confirm.quit"))) return;
    cancel_ = true;
    gtk_widget_hide(window_);
    gtk_main_quit();
}

// ---------------------------------------------------------------------------------
// Mensajes
// ---------------------------------------------------------------------------------

void MainWindow::setStatus(const std::string& text) { gtk_label_set_text(GTK_LABEL(status_), text.c_str()); }

void MainWindow::showError(const std::string& text)
{
    GtkWidget* dlg = gtk_message_dialog_new(GTK_WINDOW(window_), GTK_DIALOG_MODAL, GTK_MESSAGE_ERROR, GTK_BUTTONS_NONE,
                                            "%s", text.c_str());
    gtk_dialog_add_button(GTK_DIALOG(dlg), tr("button.close"), GTK_RESPONSE_CLOSE);
    gtk_dialog_run(GTK_DIALOG(dlg));
    gtk_widget_destroy(dlg);
}

bool MainWindow::confirm(const std::string& text)
{
    GtkWidget* dlg = gtk_message_dialog_new(GTK_WINDOW(window_), GTK_DIALOG_MODAL, GTK_MESSAGE_QUESTION,
                                            GTK_BUTTONS_NONE, "%s", text.c_str());
    gtk_dialog_add_button(GTK_DIALOG(dlg), tr("button.cancel"), GTK_RESPONSE_CANCEL);
    gtk_dialog_add_button(GTK_DIALOG(dlg), tr("button.yes"), GTK_RESPONSE_YES);
    gtk_dialog_set_default_response(GTK_DIALOG(dlg), GTK_RESPONSE_CANCEL);
    const bool yes = gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_YES;
    gtk_widget_destroy(dlg);
    return yes;
}

} // namespace juyadocscan::gui
