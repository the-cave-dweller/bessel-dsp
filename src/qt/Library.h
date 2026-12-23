// `library`: what is done to the files of the effects and to the presets.
// FileList: the files of one folder, for a list of QML.
#pragma once
#include "Watch.h"
#include <QAbstractListModel>
#include <QObject>
#include <QStringList>

class Ui;

class Library : public QObject {
    Q_OBJECT
public:
    Library(Ui* ui, QObject* parent);

    // Each one asks what it needs and tells how it went.
    Q_INVOKABLE void rename(const QString& folder, const QString& file);
    Q_INVOKABLE void duplicate(const QString& folder, const QString& file);
    Q_INVOKABLE void remove(const QString& folder, const QString& file);
    Q_INVOKABLE void saveCopy(const QString& folder, const QString& file); // anywhere else
    Q_INVOKABLE void importFiles(const QString& folder);
    Q_INVOKABLE void openFolder(const QString& folder);

    Q_INVOKABLE void newPreset();
    Q_INVOKABLE bool loadPreset(const QString& file);
    Q_INVOKABLE void overwritePreset(const QString& file);
    Q_INVOKABLE void newScript(); // scriptMade() when there is one

Q_SIGNALS:
    // "DDC/a.vdc" has another name now; empty: it was deleted.
    void moved(const QString& from, const QString& to);
    void scriptMade(const QString& file);

private:
    void follow(const std::string& folder, const std::string& from, const std::string& to);

    Ui* ui_;
};

class FileList : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(QString folder MEMBER folder_ WRITE setFolder NOTIFY folderChanged)
    Q_PROPERTY(QString wanted MEMBER wanted_ WRITE setWanted NOTIFY wantedChanged) // part of the name
    Q_PROPERTY(bool none MEMBER none_ WRITE setNone NOTIFY noneChanged)            // a first row for "no file"
    Q_PROPERTY(int total READ total NOTIFY totalChanged)                          // files, whatever is wanted
    Q_PROPERTY(int count READ count NOTIFY countChanged)                          // rows shown
public:
    explicit FileList(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setFolder(const QString& folder);
    void setWanted(const QString& wanted);
    void setNone(bool none);
    int total() const { return static_cast<int>(names_.size()); }
    int count() const { return static_cast<int>(shown_.size()); }

Q_SIGNALS:
    void folderChanged();
    void wantedChanged();
    void noneChanged();
    void totalChanged();
    void countChanged();

private:
    void read();
    void show();

    QString folder_, wanted_;
    bool none_ = false;
    QStringList names_, shown_;
    Watches watches_;
};
