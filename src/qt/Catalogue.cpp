#include "Catalogue.h"
#include "Core.h"
#include "Eq.h"
#include <QNetworkReply>
#include <QRegularExpression>
#include <algorithm>

namespace {

const int kMostResults = 100;

struct Entry {
    autoeq::Headphone headphone;
    QString key; // the name in lower case
};

// Empty until it is downloaded; kept while the program runs.
std::vector<Entry>& all()
{
    static std::vector<Entry> entries;
    return entries;
}

} // namespace

Catalogue::Catalogue(QObject* parent) : QObject(parent) {}

void Catalogue::set(const QString& state)
{
    state_ = state;
    if (state != QLatin1String("results")) {
        results_.clear();
        partial_ = false;
    }
    Q_EMIT changed();
}

void Catalogue::load()
{
    set(QStringLiteral("loading"));
    if (loading_)
        return;
    loading_ = true;
    download_.get(autoeq::indexAddress(), [this](const std::string& body, const QString& error) {
        loading_ = false;
        if (all().empty())
            for (const autoeq::Headphone& headphone : autoeq::readIndex(body))
                all().push_back({headphone, QString::fromStdString(headphone.name).toLower()});
        if (state_ != QLatin1String("loading"))
            return; // the page is gone, or there is nothing to look for now
        error_ = error;
        if (all().empty())
            set(QStringLiteral("failed"));
        else
            search(wanted_);
    });
}

void Catalogue::search(const QString& text)
{
    static const QRegularExpression blank(QStringLiteral("\\s+"));
    wanted_ = text;
    const QStringList words = text.toLower().split(blank, Qt::SkipEmptyParts);
    qsizetype letters = 0;
    for (const QString& word : words)
        letters += word.size();
    if (letters < 2) {
        set(QStringLiteral("hint"));
        return;
    }
    if (all().empty()) {
        load();
        return;
    }
    results_.clear();
    partial_ = false;
    for (const Entry& entry : all()) {
        if (!std::all_of(words.begin(), words.end(), [&entry](const QString& word) { return entry.key.contains(word); }))
            continue;
        if (results_.size() == kMostResults) {
            partial_ = true;
            break;
        }
        const autoeq::Headphone& h = entry.headphone;
        results_.append(QVariantMap{{"name", QString::fromStdString(h.name)}, {"by", QString::fromStdString(h.by)}, {"path", QString::fromStdString(h.path)}});
    }
    set(results_.isEmpty() ? QStringLiteral("none") : QStringLiteral("results"));
}

void Catalogue::done(bool good, const QString& text)
{
    picking_.clear();
    Q_EMIT pickingChanged();
    if (good)
        Q_EMIT picked(text);
    else
        Q_EMIT failed(text);
}

void Catalogue::pick(const QVariantMap& headphone, bool graphic)
{
    if (!picking_.isEmpty())
        return; // one at a time
    const autoeq::Headphone h{headphone.value("name").toString().toStdString(), headphone.value("path").toString().toStdString(),
                              headphone.value("by").toString().toStdString()};
    picking_ = headphone.value("path").toString();
    Q_EMIT pickingChanged();

    const std::string equalizer = autoeq::fileAddress(h, " GraphicEQ.txt");
    if (graphic) {
        reply_ = download_.get(equalizer, [this](const std::string& body, const QString& error) {
            const bool good = !eq::parseGraphic(body).empty();
            done(good, good ? QString::fromStdString(body) : error);
        });
        return;
    }
    reply_ = download_.get(autoeq::fileAddress(h, ".csv"), [this, h, equalizer](const std::string& body, const QString&) {
        if (autoeq::setHeadphones(app::core(), h.name, h.by, body)) {
            done(true, {});
            return;
        }
        // Part of the catalogue has only the equalization AutoEq worked out.
        reply_ = download_.get(equalizer, [this, h](const std::string& graphicText, const QString& error) {
            const bool good = autoeq::setHeadphonesFromEqualization(app::core(), h.name, h.by, graphicText);
            done(good, good ? QString() : error);
        });
    });
}

void Catalogue::leave()
{
    if (reply_) {
        reply_->setProperty("dropped", true);
        reply_->abort();
    }
    if (!picking_.isEmpty()) {
        picking_.clear();
        Q_EMIT pickingChanged();
    }
    wanted_.clear();
    set(QStringLiteral("hint"));
}
