// The response curves, drawn as the mobile app draws them: grid, a line
// with a gradient under it and, when it can be edited, a knob in each band.
#pragma once
#include <functional>
#include <gtk/gtk.h>
#include <vector>

namespace ui {

class Surface {
public:
    struct Spec {
        double min = -12, max = 12, grid = 3;
        double low = 20, high = 20000; // Hz, the ends of the axis
        double step = 0.1;
        int digits = 1;
        int height = 220;
        bool knobs = false;
    };

    // The object belongs to its widget and goes away with it.
    static Surface* create(const Spec& spec);
    GtkWidget* widget() const { return area_; }

    // The frequencies where the curve is drawn.
    const std::vector<double>& at() const { return at_; }
    // Bands (or nodes) and the curve at at().
    void set(const std::vector<double>& freqs, const std::vector<double>& gains, const std::vector<double>& response);
    void setResponse(const std::vector<double>& response);
    void setRange(double min, double max, double grid);
    // Range that shows every value, in steps of the grid.
    void fit(const std::vector<double>& values, double least);
    // A knob moved: band and its new gain, already snapped.
    std::function<void(int, double)> onchange;

private:
    explicit Surface(const Spec& spec);
    double x(double freq) const;
    double y(double db) const;
    int nearest(double px) const;
    void put(int band, double gain);
    void interact();
    static void draw(GtkDrawingArea*, cairo_t* cr, int width, int height, gpointer self);

    Spec spec_;
    GtkWidget* area_ = nullptr;
    std::vector<double> at_, freqs_, gains_, response_;
    double width_ = 1, height_ = 1;
    int selected_ = 0, held_ = -1;
};

} // namespace ui
