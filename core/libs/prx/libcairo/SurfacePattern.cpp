#include "prx/libcairo/include/SurfacePattern.hpp"
#include "prx/libc/include/General.hpp"

#include <CairoBackend.h>

namespace {

cairo_t* Backend(CairoContext* context) {
    return reinterpret_cast<cairo_t*>(context);
}

cairo_pattern_t* Backend(CairoPattern* pattern) {
    return reinterpret_cast<cairo_pattern_t*>(pattern);
}

}

extern "C" {

CairoPattern* APS5_VABI cairo_pattern_create_for_surface(CairoSurface* surface) {
    return reinterpret_cast<CairoPattern*>(aps5_cairo_pattern_create_for_surface(reinterpret_cast<cairo_surface_t*>(surface)));
}

CairoPattern* APS5_VABI cairo_pattern_create_linear(double x0, double y0, double x1, double y1) {
    return reinterpret_cast<CairoPattern*>(aps5_cairo_pattern_create_linear(x0, y0, x1, y1));
}

CairoPattern* APS5_VABI cairo_pattern_create_radial(double cx0, double cy0, double radius0, double cx1, double cy1, double radius1) {
    return reinterpret_cast<CairoPattern*>(aps5_cairo_pattern_create_radial(cx0, cy0, radius0, cx1, cy1, radius1));
}

void APS5_VABI cairo_pattern_add_color_stop_rgba(CairoPattern* pattern, double offset, double red, double green, double blue, double alpha) {
    if (!pattern) NotImplemented_nid_no_patch(__func__);
    aps5_cairo_pattern_add_color_stop_rgba(Backend(pattern), offset, red, green, blue, alpha);
}

CairoPattern* APS5_VABI cairo_pattern_reference(CairoPattern* pattern) {
    return reinterpret_cast<CairoPattern*>(aps5_cairo_pattern_reference(Backend(pattern)));
}

void APS5_VABI cairo_pattern_destroy(CairoPattern* pattern) {
    aps5_cairo_pattern_destroy(Backend(pattern));
}

void APS5_VABI cairo_pattern_set_extend(CairoPattern* pattern, int extend) {
    if (!pattern) NotImplemented_nid_no_patch(__func__);
    aps5_cairo_pattern_set_extend(Backend(pattern), static_cast<cairo_extend_t>(extend));
}

void APS5_VABI cairo_pattern_set_matrix(CairoPattern* pattern, const CairoMatrix* matrix) {
    if (!pattern || !matrix) NotImplemented_nid_no_patch(__func__);
    cairo_matrix_t native{};
    static_assert(sizeof(native) == sizeof(*matrix));
    if (!GuestCopyIn_nid_no_patch(&native, matrix, sizeof(native))) NotImplemented_nid_no_patch(__func__);
    aps5_cairo_pattern_set_matrix(Backend(pattern), &native);
}

void APS5_VABI cairo_pattern_set_filter(CairoPattern* pattern, int filter) {
    if (!pattern) NotImplemented_nid_no_patch(__func__);
    aps5_cairo_pattern_set_filter(Backend(pattern), static_cast<cairo_filter_t>(filter));
}

void APS5_VABI cairo_set_source(CairoContext* context, CairoPattern* source) {
    aps5_cairo_set_source(Backend(context), Backend(source));
}

void APS5_VABI cairo_mask(CairoContext* context, CairoPattern* pattern) {
    aps5_cairo_mask(Backend(context), Backend(pattern));
}

}
