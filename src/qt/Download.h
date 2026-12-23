// Small text files from the net. What is on its way is dropped with the object.
#pragma once
#include <QByteArray>
#include <QNetworkAccessManager>
#include <QString>
#include <functional>
#include <memory>
#include <string>

class QNetworkReply;

class Download : public QObject {
public:
    using QObject::QObject;

    // body is empty when it failed. error is the answer of the server
    // ("HTTP 404"), and empty when there was none: what Qt says then is only
    // in English, so it goes to the log.
    using Got = std::function<void(const std::string& body, const QString& error)>;
    QNetworkReply* get(const std::string& address, Got done);

private:
    std::unique_ptr<QNetworkAccessManager> network_; // made when first used
};
