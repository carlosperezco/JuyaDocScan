/**
 * @file corner_editor.h
 * @brief Vista de la foto con las cuatro esquinas que el usuario arrastra.
 *
 * Solo dibuja y recoge el ratón: las esquinas se guardan normalizadas (0..1) y el
 * procesado lo hace el núcleo.
 */
#ifndef JUYADOCSCAN_GUI_CORNER_EDITOR_H
#define JUYADOCSCAN_GUI_CORNER_EDITOR_H

#include <functional>

#include <gtk/gtk.h>
#include <opencv2/core.hpp>

#include "juyadocscancore/geometry.h"

namespace juyadocscan::gui {

/// Editor de esquinas sobre un GtkDrawingArea.
class CornerEditor
{
  public:
    CornerEditor();
    ~CornerEditor();
    CornerEditor(const CornerEditor&) = delete;
    CornerEditor& operator=(const CornerEditor&) = delete;

    /// Widget para insertar en la ventana.
    GtkWidget* widget() const { return area_; }

    /// Imagen original reducida (BGR o gris) sobre la que se colocan las esquinas.
    void setImage(const cv::Mat& img);

    /// Muestra una página ya procesada en lugar de la foto (sin esquinas). Vacía = foto.
    void setProcessed(const cv::Mat& img);

    /// Quita la imagen (vista vacía).
    void clear();

    /// Esquinas actuales.
    const Quad& quad() const { return quad_; }

    /// Cambia las esquinas sin avisar.
    void setQuad(const Quad& q);

    /// Se llama al soltar una esquina que se ha movido.
    void onChanged(std::function<void()> cb) { changed_ = std::move(cb); }

  private:
    static gboolean onDraw(GtkWidget*, cairo_t* cr, gpointer self);
    static gboolean onPress(GtkWidget*, GdkEventButton* ev, gpointer self);
    static gboolean onMotion(GtkWidget*, GdkEventMotion* ev, gpointer self);
    static gboolean onRelease(GtkWidget*, GdkEventButton* ev, gpointer self);

    void draw(cairo_t* cr);
    void drawLoupe(cairo_t* cr, double sx, double sy);
    /// Calcula escala y desplazamiento para que la imagen quepa con margen.
    bool layout(cairo_surface_t* s, double& scale, double& ox, double& oy) const;
    static cairo_surface_t* toSurface(const cv::Mat& img);

    GtkWidget* area_ = nullptr;
    cairo_surface_t* photo_ = nullptr;
    cairo_surface_t* processed_ = nullptr;
    Quad quad_;
    int dragging_ = -1;
    bool moved_ = false;
    std::function<void()> changed_;
};

} // namespace juyadocscan::gui

#endif
