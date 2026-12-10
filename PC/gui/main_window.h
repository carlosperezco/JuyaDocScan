/**
 * @file main_window.h
 * @brief Ventana principal: lista de páginas, editor de esquinas, menús y guardado.
 *
 * La ventana solo organiza la interfaz y llama al núcleo (juyadocscancore) para todo el
 * procesado. Las imágenes se mantienen en memoria solo reducidas (vista previa); al
 * guardar se vuelven a leer los originales a resolución completa. Tras guardar o
 * descartar, todo se libera.
 */
#ifndef JUYADOCSCAN_GUI_MAIN_WINDOW_H
#define JUYADOCSCAN_GUI_MAIN_WINDOW_H

#include <atomic>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <gtk/gtk.h>
#include <opencv2/core.hpp>

#include "corner_editor.h"
#include "juyadocscancore/image.h"
#include "keyvalue.h"
#include "settings.h"

namespace juyadocscan::gui {

/// Una página abierta.
struct PageItem
{
    std::string path;     ///< Imagen original (UTF-8).
    cv::Mat preview;      ///< Copia reducida para mostrar y editar.
    PageEdit edit;        ///< Esquinas, giro y filtro.
    GtkWidget* row = nullptr;   ///< Fila en la lista de páginas.
    GtkWidget* thumb = nullptr; ///< Miniatura de la fila.
    GtkWidget* label = nullptr; ///< Texto "Página N".
};

/// Ventana principal de la aplicación.
class MainWindow
{
  public:
    MainWindow(const KeyValues& appConf, Settings& settings);
    ~MainWindow();
    MainWindow(const MainWindow&) = delete;
    MainWindow& operator=(const MainWindow&) = delete;

    /// Muestra la ventana.
    void show();

    /// Abre imágenes (en segundo plano: la ventana sigue respondiendo).
    void openFiles(const std::vector<std::string>& files);

  private:
    // Construcción.
    void buildUi();       ///< Ventana y señales (una sola vez).
    void buildContent();  ///< Menús, barras y paneles (se rehace al cambiar de idioma).
    void rebuildUi();
    void setLanguage(const std::string& code);
    void createRow(PageItem& p);
    GtkWidget* buildMenu(GtkAccelGroup* accel);
    GtkWidget* buildToolbar();
    GtkWidget* buildWelcome();
    GtkWidget* menuItem(GtkWidget* menu, const char* key, void (*cb)(GtkMenuItem*, gpointer),
                        GtkAccelGroup* accel = nullptr, guint accelKey = 0,
                        GdkModifierType mods = GDK_CONTROL_MASK);

    // Páginas.
    void addPage(PageItem item);
    void selectPage(int index);
    void refreshCurrent();
    void updateThumb(PageItem& p);
    void renumber();
    void updateSensitivity();
    void clearAll();
    PageItem* current();

    // Acciones.
    void actionOpen();
    void actionSave();
    void actionDiscard();
    void actionRotate(int quarterTurns);
    void actionDetect();
    void actionFullImage();
    void actionMove(int delta);
    void actionRemove();
    void actionFilterAll();
    void actionPreferences();
    void actionAbout();
    void actionSupport();
    void actionQuit();

    // Mensajes.
    void setStatus(const std::string& text);
    void showError(const std::string& text);
    bool confirm(const std::string& text);

    // Hilos de trabajo.
    void joinWorkers();
    void loaderLoop();
    static gboolean onLoaded(gpointer data);
    static gboolean onSaveProgress(gpointer data);
    static gboolean onSaved(gpointer data);

    const KeyValues& conf_;
    Settings& settings_;
    GtkWidget* window_ = nullptr;
    GtkWidget* content_ = nullptr;
    GtkWidget* paned_ = nullptr;
    GtkAccelGroup* accel_ = nullptr;
    GtkWidget* stack_ = nullptr;
    GtkWidget* list_ = nullptr;
    GtkWidget* filterCombo_ = nullptr;
    GtkWidget* pageCombo_ = nullptr;
    GtkWidget* previewToggle_ = nullptr;
    GtkWidget* status_ = nullptr;
    GtkWidget* progress_ = nullptr;
    std::vector<GtkWidget*> pageWidgets_; ///< Se activan solo si hay una página elegida.
    std::vector<GtkWidget*> docWidgets_;  ///< Se activan solo si hay páginas.
    std::unique_ptr<CornerEditor> editor_;
    std::vector<std::unique_ptr<PageItem>> pages_;
    int current_ = -1;
    bool updating_ = false; ///< Evita reacciones mientras se rellenan controles.
    bool busy_ = false;     ///< Guardando: la edición queda bloqueada.

    std::thread loader_;              ///< Lee las imágenes de la cola.
    std::mutex queueMutex_;
    std::deque<std::string> queue_;   ///< Imágenes pendientes de leer.
    bool loaderRunning_ = false;      ///< Protegido por queueMutex_.
    std::thread saver_;               ///< Genera y guarda el PDF.
    std::atomic<bool> cancel_{false}; ///< Pide a los hilos que terminen (al cerrar).
};

} // namespace juyadocscan::gui

#endif
