#include "Download.h"
#include <QDebug>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

QNetworkReply* Download::get(const std::string& address, Got done)
{
    if (!network_)
        network_ = std::make_unique<QNetworkAccessManager>();
    // The addresses come escaped, and some have what Qt would undo.
    QNetworkRequest request(QUrl::fromEncoded(QByteArray::fromStdString(address), QUrl::StrictMode));
    request.setTransferTimeout(20000);
    QNetworkReply* reply = network_->get(request);
    connect(reply, &QNetworkReply::finished, this, [reply, done = std::move(done)] {
        reply->deleteLater();
        if (reply->error() == QNetworkReply::OperationCanceledError && reply->property("dropped").toBool())
            return;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status != 0 && status != 200) {
            done({}, QStringLiteral("HTTP %1").arg(status));
            return;
        }
        if (reply->error() != QNetworkReply::NoError) {
            qInfo("download failed: %s", qPrintable(reply->errorString()));
            done({}, {});
            return;
        }
        done(reply->readAll().toStdString(), {});
    });
    return reply;
}
