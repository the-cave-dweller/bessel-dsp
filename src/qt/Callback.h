// Functions of QML kept by a bridge until there is an answer for them.
#pragma once
#include <QDebug>
#include <QJSEngine>
#include <QJSValue>
#include <QVariant>
#include <functional>

using Callback = std::function<void(const QVariant&)>;

inline QVariant callScript(QObject* bridge, const QJSValue& fn, const QVariant& argument)
{
    QJSEngine* engine = qjsEngine(bridge);
    if (!engine || !fn.isCallable())
        return {};
    const QJSValue result = fn.call({engine->toScriptValue(argument)});
    if (result.isError())
        qWarning().noquote() << result.property(QStringLiteral("fileName")).toString() + QLatin1Char(':')
                                    + result.property(QStringLiteral("lineNumber")).toString() + QLatin1String(": ") + result.toString();
    return result.toVariant();
}

// `bridge` is the object QML called; it outlives the callback.
inline Callback fromScript(QObject* bridge, const QJSValue& fn)
{
    if (!fn.isCallable())
        return {};
    return [bridge, fn](const QVariant& value) { callScript(bridge, fn, value); };
}
