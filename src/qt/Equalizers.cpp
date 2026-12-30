#include "Equalizers.h"
#include "Core.h"
#include "Eq.h"
#include "I18n.h"
#include "Ui.h"
#include <QFile>
#include <algorithm>
#include <cmath>

namespace {

struct Bands {
    std::vector<double> freqs, gains;
};

Bands readBands(const std::string& key)
{
    const size_t count = key == "eq_bands" ? 15 : 7;
    const app::Store& dsp = app::core().dsp;
    Bands b;
    if (!eq::parseBands(dsp.get(key), count, b.freqs, b.gains))
        eq::parseBands(dsp.fallback(key), count, b.freqs, b.gains);
    return b;
}

std::vector<eq::Band> bandsOf(const QVariantList& list)
{
    std::vector<eq::Band> bands;
    for (const QVariant& v : list) {
        const QVariantMap m = v.toMap();
        bands.push_back({m.value("freq").toDouble(), m.value("gain").toDouble(), m.value("q").toDouble(), m.value("type").toInt()});
    }
    return bands;
}

QVariantList listOf(const std::vector<eq::Band>& bands)
{
    QVariantList list;
    for (const eq::Band& b : bands)
        list.append(QVariantMap{{"freq", b.freq}, {"gain", b.gain}, {"q", b.q}, {"type", b.type}});
    return list;
}

} // namespace

QVariantList Equalizers::presets() const
{
    QVariantList list;
    for (const auto& preset : eq::presets())
        list.append(QVariantMap{{"title", QString::fromLatin1(preset.first)}, {"gains", QVariantList(preset.second.begin(), preset.second.end())}});
    return list;
}

int Equalizers::presetOf(const QString& bands) const
{
    std::vector<double> freqs, gains;
    if (!eq::parseBands(bands.toStdString(), 15, freqs, gains))
        return -1;
    const auto& all = eq::presets();
    for (size_t i = 0; i < all.size(); i++)
        if (std::equal(gains.begin(), gains.end(), all[i].second.begin(), all[i].second.end(),
                       [](double a, double b) { return std::abs(a - b) < 0.051; }))
            return static_cast<int>(i);
    return -1;
}

void Equalizers::setGain(const QString& key, int band, double gain)
{
    Bands b = readBands(key.toStdString());
    if (band < 0 || band >= static_cast<int>(b.gains.size()))
        return;
    b.gains[static_cast<size_t>(band)] = gain;
    app::core().dsp.set(key.toStdString(), eq::formatBands(b.freqs, b.gains));
}

void Equalizers::setGains(const QString& key, const QVariantList& gains)
{
    Bands b = readBands(key.toStdString());
    for (size_t i = 0; i < b.gains.size(); i++)
        b.gains[i] = gains.value(static_cast<qsizetype>(i), 0.0).toDouble();
    app::core().dsp.set(key.toStdString(), eq::formatBands(b.freqs, b.gains));
}

QVariantList Equalizers::parseGraphic(const QString& text) const
{
    QVariantList list;
    for (const eq::Node& n : eq::parseGraphic(text.toStdString()))
        list.append(QVariantMap{{"freq", std::max(n.freq, 1.0)}, {"gain", n.gain}}); // the axis is logarithmic
    return list;
}

QString Equalizers::formatGraphic(const QVariantList& nodes) const
{
    std::vector<eq::Node> out;
    for (const QVariant& v : nodes) {
        const QVariantMap m = v.toMap();
        out.push_back({m.value("freq").toDouble(), m.value("gain").toDouble()});
    }
    return QString::fromStdString(eq::formatGraphic(out));
}

QVariantList Equalizers::parseParametric(const QString& text) const { return listOf(eq::parseParametric(text.toStdString())); }
QString Equalizers::formatParametric(const QVariantList& bands) const { return QString::fromStdString(eq::formatParametric(bandsOf(bands))); }

QString Equalizers::toApo(const QVariantList& bands, double preamp) const { return QString::fromStdString(eq::toApo(bandsOf(bands), preamp)); }

QVariantMap Equalizers::fromApo(const QString& text) const
{
    const eq::Apo r = eq::fromApo(text.toStdString());
    const bool good = text.trimmed().isEmpty() || !r.bands.empty() || text.contains(QLatin1String("preamp"), Qt::CaseInsensitive);
    return {{"bands", listOf(r.bands)}, {"preamp", r.preamp}, {"skipped", r.skipped}, {"converted",r.converted},
        {"disabled",r.disabled},{"commands",r.commands},{"hasPreamp",r.hasPreamp},{"good", good}};
}

QVariantMap Equalizers::readApo(const QString& path) const
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {{"error", QString::fromUtf8(i18n::t("x_failed"))}};
    QByteArray data = file.readAll();
    if (data.startsWith("\xEF\xBB\xBF")) // the mark Windows editors put first
        data.remove(0, 3);
    QVariantMap read = fromApo(QString::fromUtf8(data));
    if (read.value("bands").toList().isEmpty() && !read.value("hasPreamp").toBool())
        read.insert("error", QString::fromUtf8(i18n::t("peq_import_error")));
    return read;
}

void Equalizers::exportApo(const QVariantList& bands, double preamp)
{
    Ui* ui = ui_;
    ui_->saveFile(QStringLiteral("BesselDSP PEQ.txt"), toApo(bands, preamp).toUtf8(), [ui](bool saved) {
        if (saved)
            ui->toast(QString::fromUtf8(i18n::t("peq_export_success")));
    });
}
