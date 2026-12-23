#include "Theme.h"
#include <QGuiApplication>
#include <QStyleHints>
#include <QVariantMap>

namespace {

// "default": the blue that Material gives when it has no colour to start from.
const ui::Theme kDefault = {
    "default", "theme_default",
    {"#0b57d0", "#ffffff", "#d3e3fd", "#041e49", "#d3e3fd", "#041e49", "#fafafc", "#1b1b1f", "#fdfdff", "#1b1b1f", "#e1e3eb", "#44474f", "#74777f"},
    {"#a8c7fa", "#062e6f", "#0842a0", "#d3e3fd", "#1f3d6e", "#d3e3fd", "#1b1b1f", "#e3e2e6", "#1b1b1f", "#e3e2e6", "#44474f", "#c4c6d0", "#8e9099"}};

QColor mix(const QColor& a, const QColor& b, float share)
{
    return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * share, a.greenF() + (b.greenF() - a.greenF()) * share,
                            a.blueF() + (b.blueF() - a.blueF()) * share);
}

} // namespace

Theme::Theme(QObject* parent) : QObject(parent)
{
    refresh();
    watches_.keys(app::core().app, {"theme", "theme_mode", "pure_black"}, [this] { refresh(); });
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, &Theme::refresh);
}

void Theme::refresh()
{
    const app::Store& prefs = app::core().app;
    const std::string mode = prefs.get("theme_mode"), name = prefs.get("theme");
    dark_ = mode == "dark" || (mode != "light" && QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark);
    const ui::Theme* theme = &kDefault;
    for (const ui::Theme& candidate : ui::kThemes)
        if (name == candidate.id)
            theme = &candidate;
    const ui::Palette& p = dark_ ? theme->dark : theme->light;
    const bool black = dark_ && prefs.flag("pure_black");
    primary_ = QColor(p.primary);
    onPrimary_ = QColor(p.onPrimary);
    primaryContainer_ = QColor(p.primaryContainer);
    onPrimaryContainer_ = QColor(p.onPrimaryContainer);
    secondaryContainer_ = QColor(p.secondaryContainer);
    onSecondaryContainer_ = QColor(p.onSecondaryContainer);
    background_ = black ? QColor("#000000") : QColor(p.background);
    onBackground_ = QColor(p.onBackground);
    surface_ = black ? QColor("#000000") : QColor(p.surface);
    onSurface_ = QColor(p.onSurface);
    surfaceVariant_ = QColor(p.surfaceVariant);
    onSurfaceVariant_ = QColor(p.onSurfaceVariant);
    outline_ = QColor(p.outline);
    card_ = mix(surface_, primary_, black ? 0.10f : 0.06f);
    raised_ = mix(surface_, primary_, 0.11f);
    // Without a theme the button has the full colour, as the accent of a system would.
    fab_ = theme == &kDefault ? primary_ : primaryContainer_;
    onFab_ = theme == &kDefault ? onPrimary_ : onPrimaryContainer_;
    Q_EMIT changed();
}

QVariantList Theme::all() const
{
    QVariantList out;
    auto add = [this, &out](const ui::Theme& theme) {
        out.append(QVariantMap{{"id", theme.id}, {"title", theme.title}, {"primary", QColor((dark_ ? theme.dark : theme.light).primary)}});
    };
    add(kDefault);
    for (const ui::Theme& theme : ui::kThemes)
        add(theme);
    return out;
}
