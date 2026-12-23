#include "Ui.h"
#include "I18n.h"
#include "Portal.h"
#include <QPointer>
#include <QQuickItem>
#include <QSaveFile>

namespace {

QString text(const char* key) { return QString::fromUtf8(i18n::t(key)); }

QVariantList listOf(const Ui::Options& options)
{
    QVariantList out;
    for (const Ui::Option& o : options)
        out.append(QVariantMap{{"value", o.value}, {"text", o.text}, {"detail", o.detail}});
    return out;
}

Callback texts(std::function<void(const QStringList&)> done)
{
    if (!done)
        return {};
    return [done = std::move(done)](const QVariant& v) { done(v.toStringList()); };
}

Callback one(Ui::TextFn done)
{
    if (!done)
        return {};
    return [done = std::move(done)](const QVariant& v) { done(v.toString()); };
}

} // namespace

void Ui::request(const QString& kind, const QVariantMap& spec, Pending pending)
{
    const int id = next_++;
    pending_[id] = std::move(pending);
    Q_EMIT show(id, kind, spec);
}

// The dialog of the shell if it has one, else the one of Qt.
void Ui::pickFiles(const QString& kind, const QVariantMap& spec, Pending pending)
{
    portal::Files what;
    what.save = kind == QLatin1String("saveFile");
    what.title = spec.value("title").toString();
    what.name = spec.value("name").toString();
    what.extensions = spec.value("extensions").toStringList();
    what.several = spec.value("several").toBool();
    const QPointer<Ui> self(this); // the window may be closed before the answer
    const Callback done = pending.done;
    portal::files(what, [self, done, save = what.save](const QStringList& paths) {
        if (self && done && !paths.isEmpty())
            done(save ? QVariant(paths.first()) : QVariant(paths));
    }, [self, kind, spec, pending = std::move(pending)] {
        if (self)
            self->request(kind, spec, pending);
    });
}

void Ui::answer(int id, const QVariant& value)
{
    auto it = pending_.find(id);
    if (it == pending_.end())
        return;
    // Out first: the function may ask something else.
    const Callback done = std::move(it->second.done);
    pending_.erase(it);
    if (done)
        done(value);
}

void Ui::dismissed(int id)
{
    auto it = pending_.find(id);
    if (it == pending_.end())
        return;
    if (it->second.tellDismissal)
        answer(id, QString());
    else
        pending_.erase(it);
}

QString Ui::check(int id, const QString& typed) const
{
    auto it = pending_.find(id);
    return it != pending_.end() && it->second.check ? it->second.check(typed) : QString();
}

void Ui::toast(const QString& message) { Q_EMIT toasted(message); }

void Ui::inform(const QString& title, const QString& body) { ask(title, body, {{"ok", text("x_ok"), 1}}, TextFn()); }

// ------------------------------------------------------------------- C++
void Ui::ask(const QString& title, const QString& body, const std::vector<Answer>& answers, TextFn done)
{
    QVariantList list;
    for (const Answer& a : answers)
        list.append(QVariantMap{{"id", a.id}, {"label", a.label}, {"suggested", a.look == 1}, {"destructive", a.look == 2}});
    request("ask", {{"title", title}, {"text", body}, {"answers", list}}, {one(std::move(done)), {}, true});
}

void Ui::confirm(const QString& title, const QString& body, Fn yes, const QString& action, bool destructive)
{
    ask(title, body, {{"cancel", text("x_cancel"), 0}, {"yes", action.isEmpty() ? text("x_ok") : action, destructive ? 2 : 1}},
        TextFn([yes = std::move(yes)](const QString& id) {
            if (id == QLatin1String("yes") && yes)
                yes();
        }));
}

void Ui::prompt(const QString& title, const QString& value, const QString& hint, Check check, TextFn done, bool multiline)
{
    request("prompt", {{"title", title}, {"value", value}, {"hint", hint}, {"multiline", multiline}}, {one(std::move(done)), std::move(check), false});
}

void Ui::choose(const QString& title, const Options& options, const QString& current, TextFn picked)
{
    request("choose", {{"title", title}, {"options", listOf(options)}, {"current", current}}, {one(std::move(picked)), {}, false});
}

void Ui::chooseMany(const QString& title, const Options& options, const QString& action, std::function<void(const QStringList&)> done)
{
    request("chooseMany", {{"title", title}, {"options", listOf(options)}, {"action", action}}, {texts(std::move(done)), {}, false});
}

void Ui::openFiles(const QString& title, const QStringList& extensions, bool several, std::function<void(const QStringList&)> done)
{
    pickFiles("openFiles", {{"title", title}, {"extensions", extensions}, {"several", several}}, {texts(std::move(done)), {}, false});
}

void Ui::saveFile(const QString& name, const QByteArray& data, std::function<void(bool)> done)
{
    pickFiles("saveFile", {{"name", name}},
            {[this, data, done = std::move(done)](const QVariant& path) {
                 QSaveFile file(path.toString());
                 file.setDirectWriteFallback(true); // a folder shared by the portal takes no temporary files
                 const bool ok = file.open(QIODevice::WriteOnly) && file.write(data) == data.size() && file.commit();
                 if (!ok)
                     inform(text("x_failed"), file.errorString()); // too long for a toast
                 if (done)
                     done(ok);
             },
             {}, false});
}

// ------------------------------------------------------------------- QML
void Ui::ask(const QString& title, const QString& body, const QVariantList& answers, const QJSValue& done)
{
    request("ask", {{"title", title}, {"text", body}, {"answers", answers}}, {fromScript(this, done), {}, true});
}

void Ui::confirm(const QString& title, const QString& body, const QJSValue& yes, const QVariantMap& options)
{
    confirm(title, body, Fn([this, yes] { callScript(this, yes, {}); }), options.value("action").toString(), options.value("destructive").toBool());
}

void Ui::prompt(const QString& title, const QString& value, const QJSValue& done, const QJSValue& options)
{
    Check check;
    const QJSValue script = options.property("check");
    if (script.isCallable())
        check = [this, script](const QString& typed) { return callScript(this, script, typed).toString(); };
    const QJSValue hint = options.property("hint");
    request("prompt",
            {{"title", title}, {"value", value}, {"hint", hint.isString() ? hint.toString() : QString()},
             {"multiline", options.property("multiline").toBool()}},
            {fromScript(this, done), std::move(check), false});
}

void Ui::choose(const QString& title, const QVariantList& options, const QString& current, const QJSValue& picked)
{
    request("choose", {{"title", title}, {"options", options}, {"current", current}}, {fromScript(this, picked), {}, false});
}

void Ui::chooseMany(const QString& title, const QVariantList& options, const QString& action, const QJSValue& done)
{
    request("chooseMany", {{"title", title}, {"options", options}, {"action", action}}, {fromScript(this, done), {}, false});
}

void Ui::menu(QQuickItem* anchor, const QJSValue& items)
{
    QVariantList shown;
    const int count = items.property("length").toInt();
    for (int i = 0; i < count; i++) {
        const QJSValue item = items.property(static_cast<quint32>(i));
        shown.append(QVariantMap{{"text", item.property("text").toString()},
                                 {"icon", item.hasProperty("icon") ? item.property("icon").toString() : QString()}});
    }
    request("menu", {{"anchor", QVariant::fromValue(anchor)}, {"items", shown}},
            {[this, items](const QVariant& index) { callScript(this, items.property(index.toUInt()).property("run"), {}); }, {}, false});
}

void Ui::openFiles(const QString& title, const QStringList& extensions, bool several, const QJSValue& done)
{
    pickFiles("openFiles", {{"title", title}, {"extensions", extensions}, {"several", several}}, {fromScript(this, done), {}, false});
}

void Ui::saveFile(const QString& name, const QJSValue& done) { pickFiles("saveFile", {{"name", name}}, {fromScript(this, done), {}, false}); }
