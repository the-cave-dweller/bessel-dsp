#include "Cards.h"
#include "Files.h"
#include "Json.h"
#include "Script.h"
#include "Settings.h"
#include <algorithm>
#include <cmath>

Cards::Cards(QObject* parent) : QObject(parent)
{
    app::Store& dsp = app::core().dsp;
    readScript();
    watches_.keys(dsp, {"convolver_sample_rate_files"}, [this] { Q_EMIT rateFilesChanged(); });
    watches_.keys(dsp, {"liveprog_file"}, [this] { readScript(); });
    watches_.topic(app::Topic::Files, [this] {
        if (app::core().folder() == "Liveprog")
            readScript();
    });
}

QVariantMap Cards::rateFiles() const
{
    QVariantMap out;
    for (const auto& entry : jdsp::parseRateMap(app::core().dsp.get("convolver_sample_rate_files")))
        out.insert(QString::number(entry.first), QString::fromStdString(entry.second));
    return out;
}

void Cards::setRateFile(int rate, const QString& file)
{
    app::Store& dsp = app::core().dsp;
    auto all = jdsp::parseRateMap(dsp.get("convolver_sample_rate_files"));
    if (file.isEmpty())
        all.erase(rate);
    else
        all[rate] = file.toStdString();
    Json json = Json::object();
    for (const auto& entry : all)
        json.set(std::to_string(entry.first), entry.second);
    dsp.set("convolver_sample_rate_files", json.dump());
}

bool Cards::goodImpulseSettings(const QString& text) const
{
    const std::string s = text.toStdString();
    const std::vector<double> v = jdsp::parseNumberList(s);
    return v.size() == 6 && std::count(s.begin(), s.end(), ';') == 5
           && std::all_of(v.begin(), v.end(), [](double x) { return x >= std::floor(x) && x <= std::floor(x); });
}

void Cards::readScript()
{
    const std::string file = app::core().dsp.get("liveprog_file"), name = file.substr(file.find_last_of('/') + 1);
    std::string code;
    const bool found = !name.empty() && files::read("Liveprog", name, code);
    script_ = {{"name", QString::fromStdString(name)}, {"found", found},
               {"parameters", found ? static_cast<int>(script::parse(code).params.size()) : 0}};
    Q_EMIT scriptChanged();
}
