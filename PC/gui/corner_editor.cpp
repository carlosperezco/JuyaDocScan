/**
 * @file corner_editor.cpp
 * @brief Dibujo y arrastre de las esquinas.
 */
#include "corner_editor.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include <opencv2/imgproc.hpp>

namespace juyadocscan::gui {

namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr double kMargin = 24.0;      ///< Margen alrededor de la imagen (px).
constexpr double kHandle = 9.0;       ///< Radio de cada esquina (px).
constexpr double kGrab = 28.0;        ///< Distancia máxima para agarrar una esquina (px).
constexpr double kLoupeRadius = 70.0; ///< Radio de la lupa (px).
constexpr double kLoupeZoom = 3.0;    ///< Aumento de la lupa respecto a la vista.
} // namespace

CornerEditor::CornerEditor()
{
    area_ = gtk_drawing_area_new();
    g_object_ref_sink(area_);
    gtk_widget_set_hexpand(area_, TRUE);
    gtk_widget_set_vexpand(area_, TRUE);
    gtk_widget_add_events(area_, GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK | GDK_POINTER_MOTION_MASK);
    g_signal_connect(area_, "draw", G_CALLBACK(onDraw), this);
    g_signal_connect(area_, "button-press-event", G_CALLBACK(onPress), this);
    g_signal_connect(area_, "motion-notify-event", G_CALLBACK(onMotion), this);
    g_signal_connect(area_, "button-release-event", G_CALLBACK(onRelease), this);
}

CornerEditor::~CornerEditor()
{
    clear();
    g_signal_handlers_disconnect_by_data(area_, this);
    g_object_unref(area_);
}

cairo_surface_t* CornerEditor::toSurface(const cv::Mat& img)
{
    if (img.empty()) return nullptr;
    // CAIRO_FORMAT_RGB24 guarda cada píxel en 32 bits con el orden B, G, R, X en
    // memoria (little-endian): es exactamente BGRA de OpenCV.
    cv::Mat bgra;
    cv::cvtColor(img, bgra, img.channels() == 1 ? cv::COLOR_GRAY2BGRA : cv::COLOR_BGR2BGRA);
    cairo_surface_t* s = cairo_image_surface_create(CAIRO_FORMAT_RGB24, bgra.cols, bgra.rows);
    cairo_surface_flush(s);
    unsigned char* dst = cairo_image_surface_get_data(s);
    const int stride = cairo_image_surface_get_stride(s);
    for (int y = 0; y < bgra.rows; ++y)
        std::memcpy(dst + static_cast<std::ptrdiff_t>(y) * stride, bgra.ptr(y), static_cast<std::size_t>(bgra.cols) * 4);
    cairo_surface_mark_dirty(s);
    return s;
}

void CornerEditor::setImage(const cv::Mat& img)
{
    if (photo_ != nullptr) cairo_surface_destroy(photo_);
    photo_ = toSurface(img);
    gtk_widget_queue_draw(area_);
}

void CornerEditor::setProcessed(const cv::Mat& img)
{
    if (processed_ != nullptr) cairo_surface_destroy(processed_);
    processed_ = toSurface(img);
    gtk_widget_queue_draw(area_);
}

void CornerEditor::clear()
{
    if (photo_ != nullptr) cairo_surface_destroy(photo_);
    if (processed_ != nullptr) cairo_surface_destroy(processed_);
    photo_ = nullptr;
    processed_ = nullptr;
    dragging_ = -1;
    gtk_widget_queue_draw(area_);
}

void CornerEditor::setQuad(const Quad& q)
{
    quad_ = q;
    gtk_widget_queue_draw(area_);
}

bool CornerEditor::layout(cairo_surface_t* s, double& scale, double& ox, double& oy) const
{
    if (s == nullptr) return false;
    const double w = gtk_widget_get_allocated_width(area_);
    const double h = gtk_widget_get_allocated_height(area_);
    const double iw = cairo_image_surface_get_width(s);
    const double ih = cairo_image_surface_get_height(s);
    if (w <= 2 * kMargin || h <= 2 * kMargin || iw <= 0 || ih <= 0) return false;
    scale = std::min((w - 2 * kMargin) / iw, (h - 2 * kMargin) / ih);
    ox = (w - iw * scale) / 2.0;
    oy = (h - ih * scale) / 2.0;
    return true;
}

gboolean CornerEditor::onDraw(GtkWidget*, cairo_t* cr, gpointer self)
{
    static_cast<CornerEditor*>(self)->draw(cr);
    return TRUE;
}

void CornerEditor::draw(cairo_t* cr)
{
    cairo_set_source_rgb(cr, 0.22, 0.22, 0.24);
    cairo_paint(cr);

    cairo_surface_t* s = processed_ != nullptr ? processed_ : photo_;
    double scale = 1.0;
    double ox = 0.0;
    double oy = 0.0;
    if (!layout(s, scale, ox, oy)) return;
    const double iw = cairo_image_surface_get_width(s) * scale;
    const double ih = cairo_image_surface_get_height(s) * scale;

    cairo_save(cr);
    cairo_translate(cr, ox, oy);
    cairo_scale(cr, scale, scale);
    cairo_set_source_surface(cr, s, 0, 0);
    cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_GOOD);
    cairo_paint(cr);
    cairo_restore(cr);

    if (processed_ != nullptr) return; // vista previa: sin esquinas

    // Oscurece lo que queda fuera del documento (relleno par-impar: rectángulo - cuadrilátero).
    cairo_new_path(cr);
    cairo_rectangle(cr, ox, oy, iw, ih);
    for (int i = 0; i < 4; ++i) {
        const auto& p = quad_.p[static_cast<std::size_t>(i)];
        const double x = ox + p.x * iw;
        const double y = oy + p.y * ih;
        if (i == 0) cairo_move_to(cr, x, y);
        else cairo_line_to(cr, x, y);
    }
    cairo_close_path(cr);
    cairo_set_fill_rule(cr, CAIRO_FILL_RULE_EVEN_ODD);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.45);
    cairo_fill_preserve(cr);
    cairo_new_path(cr);

    // Bordes del documento.
    for (int i = 0; i <= 4; ++i) {
        const auto& p = quad_.p[static_cast<std::size_t>(i % 4)];
        if (i == 0) cairo_move_to(cr, ox + p.x * iw, oy + p.y * ih);
        else cairo_line_to(cr, ox + p.x * iw, oy + p.y * ih);
    }
    cairo_set_line_width(cr, 2.0);
    cairo_set_source_rgb(cr, 0.13, 0.59, 0.95);
    cairo_stroke(cr);

    // Esquinas.
    for (int i = 0; i < 4; ++i) {
        const auto& p = quad_.p[static_cast<std::size_t>(i)];
        cairo_arc(cr, ox + p.x * iw, oy + p.y * ih, kHandle, 0, 2 * kPi);
        cairo_set_source_rgba(cr, 1, 1, 1, i == dragging_ ? 0.9 : 0.6);
        cairo_fill_preserve(cr);
        cairo_set_source_rgb(cr, 0.13, 0.59, 0.95);
        cairo_set_line_width(cr, 2.5);
        cairo_stroke(cr);
    }

    if (dragging_ >= 0) {
        const auto& p = quad_.p[static_cast<std::size_t>(dragging_)];
        drawLoupe(cr, ox + p.x * iw, oy + p.y * ih);
    }
}

void CornerEditor::drawLoupe(cairo_t* cr, double sx, double sy)
{
    double scale = 1.0;
    double ox = 0.0;
    double oy = 0.0;
    if (!layout(photo_, scale, ox, oy)) return;
    // La lupa se coloca en la esquina de la vista más alejada del punto que se mueve.
    const double w = gtk_widget_get_allocated_width(area_);
    const double h = gtk_widget_get_allocated_height(area_);
    const double cx = sx < w / 2 ? w - kLoupeRadius - 12 : kLoupeRadius + 12;
    const double cy = sy < h / 2 ? h - kLoupeRadius - 12 : kLoupeRadius + 12;

    cairo_save(cr);
    cairo_arc(cr, cx, cy, kLoupeRadius, 0, 2 * kPi);
    cairo_clip(cr);
    cairo_set_source_rgb(cr, 0.22, 0.22, 0.24);
    cairo_paint(cr);
    const double z = scale * kLoupeZoom;
    // Punto de la imagen bajo la esquina, en píxeles de la imagen.
    const double px = (sx - ox) / scale;
    const double py = (sy - oy) / scale;
    cairo_translate(cr, cx - px * z, cy - py * z);
    cairo_scale(cr, z, z);
    cairo_set_source_surface(cr, photo_, 0, 0);
    cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_GOOD);
    cairo_paint(cr);
    cairo_restore(cr);

    // Cruz y borde.
    cairo_set_source_rgb(cr, 0.13, 0.59, 0.95);
    cairo_set_line_width(cr, 1.5);
    cairo_move_to(cr, cx - 14, cy);
    cairo_line_to(cr, cx + 14, cy);
    cairo_move_to(cr, cx, cy - 14);
    cairo_line_to(cr, cx, cy + 14);
    cairo_stroke(cr);
    cairo_arc(cr, cx, cy, kLoupeRadius, 0, 2 * kPi);
    cairo_set_source_rgb(cr, 1, 1, 1);
    cairo_set_line_width(cr, 3);
    cairo_stroke(cr);
}

gboolean CornerEditor::onPress(GtkWidget*, GdkEventButton* ev, gpointer self)
{
    auto* e = static_cast<CornerEditor*>(self);
    if (ev->button != 1 || e->processed_ != nullptr) return FALSE;
    double scale = 1.0;
    double ox = 0.0;
    double oy = 0.0;
    if (!e->layout(e->photo_, scale, ox, oy)) return FALSE;
    const double iw = cairo_image_surface_get_width(e->photo_) * scale;
    const double ih = cairo_image_surface_get_height(e->photo_) * scale;
    double best = kGrab;
    e->dragging_ = -1;
    for (int i = 0; i < 4; ++i) {
        const auto& p = e->quad_.p[static_cast<std::size_t>(i)];
        const double d = std::hypot(ev->x - (ox + p.x * iw), ev->y - (oy + p.y * ih));
        if (d < best) { best = d; e->dragging_ = i; }
    }
    e->moved_ = false;
    gtk_widget_queue_draw(e->area_);
    return e->dragging_ >= 0;
}

gboolean CornerEditor::onMotion(GtkWidget*, GdkEventMotion* ev, gpointer self)
{
    auto* e = static_cast<CornerEditor*>(self);
    if (e->dragging_ < 0) return FALSE;
    double scale = 1.0;
    double ox = 0.0;
    double oy = 0.0;
    if (!e->layout(e->photo_, scale, ox, oy)) return FALSE;
    const double iw = cairo_image_surface_get_width(e->photo_) * scale;
    const double ih = cairo_image_surface_get_height(e->photo_) * scale;
    Quad q = e->quad_;
    auto& p = q.p[static_cast<std::size_t>(e->dragging_)];
    p.x = static_cast<float>((ev->x - ox) / iw);
    p.y = static_cast<float>((ev->y - oy) / ih);
    q.clamp();
    // Solo se acepta la posición si el documento sigue siendo un cuadrilátero válido.
    if (q.isValid()) {
        e->quad_ = q;
        e->moved_ = true;
    }
    gtk_widget_queue_draw(e->area_);
    return TRUE;
}

gboolean CornerEditor::onRelease(GtkWidget*, GdkEventButton* ev, gpointer self)
{
    auto* e = static_cast<CornerEditor*>(self);
    if (ev->button != 1 || e->dragging_ < 0) return FALSE;
    e->dragging_ = -1;
    gtk_widget_queue_draw(e->area_);
    if (e->moved_ && e->changed_) e->changed_();
    return TRUE;
}

} // namespace juyadocscan::gui
