// The scripts of Liveprog, as objects that the pages make for themselves:
// ScriptParams (what a script lets one change) and ScriptEditor, with the
// line numbers of its text.
#pragma once
#include "Script.h"
#include "Watch.h"
#include <QAbstractListModel>
#include <QPointer>
#include <QQuickPaintedItem>
#include <QQuickTextDocument>
#include <QStringList>
#include <QTimer>
#include <memory>

namespace liveprog {
void addTypes(); // import BesselDSP.Liveprog
}

// The parameters of the active script. Writing `value` changes the file.
class ScriptParams : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(QString file READ file CONSTANT)
    Q_PROPERTY(bool found READ found CONSTANT)
    Q_PROPERTY(QString description READ description CONSTANT)
    Q_PROPERTY(int count READ count CONSTANT)
    Q_PROPERTY(bool restorable READ restorable CONSTANT) // if some have a default value
public:
    explicit ScriptParams(QObject* parent = nullptr);
    ~ScriptParams() override;

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    bool setData(const QModelIndex& index, const QVariant& value, int role) override;
    QHash<int, QByteArray> roleNames() const override;

    QString file() const { return QString::fromStdString(file_); }
    bool found() const { return found_; }
    QString description() const { return QString::fromStdString(info_.description); }
    int count() const { return static_cast<int>(info_.params.size()); }
    bool restorable() const;
    Q_INVOKABLE void restore();

Q_SIGNALS:
    void problem(const QString& text);

private:
    bool put(size_t index, double value);
    bool write();

    std::string file_, code_;
    script::Info info_;
    bool found_ = false, dirty_ = false;
    QTimer soon_;
};

class Colours;

// A script being edited. The text lives in the text area of the page; this
// has all that would be slow or awkward in QML.
class ScriptEditor : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool changed READ changed NOTIFY changedChanged)
    Q_PROPERTY(int lines READ lines NOTIFY linesChanged)
    Q_PROPERTY(bool dark MEMBER dark_ WRITE setDark NOTIFY darkChanged)
public:
    explicit ScriptEditor(QObject* parent = nullptr);
    ~ScriptEditor() override;

    // The text of the file goes into `code`, what the script says into `output`.
    Q_INVOKABLE bool open(const QString& file, QQuickTextDocument* code, QQuickTextDocument* output);
    Q_INVOKABLE bool save();
    Q_INVOKABLE void launch(); // the file as it was saved
    Q_INVOKABLE void clearOutput();
    // Closing the window with changes asks first; closing() says it was tried.
    Q_INVOKABLE void guard(QObject* window);
    Q_INVOKABLE void letGo();

    Q_INVOKABLE QPoint placeOf(int position) const; // column and line, from 1
    // Start and length of the next match from a selection, round the end; x is -1 without one.
    Q_INVOKABLE QPoint find(const QString& word, bool forward, int start, int end) const;
    // Where the cursor goes after replacing the selection, -1 when it is not the word.
    Q_INVOKABLE int replace(const QString& word, const QString& with, int start, int end);
    Q_INVOKABLE bool replaceAll(const QString& word, const QString& with);

    bool changed() const { return changed_; }
    int lines() const { return lines_; }
    void setDark(bool dark);

Q_SIGNALS:
    void changedChanged();
    void linesChanged();
    void darkChanged();
    void said();
    void dropped(qreal height); // of the old lines that left the output
    void problem(const QString& text);
    void enabled(); // Liveprog was off
    void closing();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    struct Line {
        QString text;
        int look;
    };
    QString text() const;
    void lookForChanges();
    void heard();
    void say(const QString& line, int look);
    void print();

    std::string file_;
    QString saved_;
    bool latin_ = false; // how the file is encoded
    bool changed_ = false, dark_ = false;
    int lines_ = 1;
    QPointer<QTextDocument> code_, output_;
    QPointer<Colours> colours_;
    QPointer<QObject> window_;
    QList<Line> waiting_;
    QTimer soon_;
    Watches watches_;
};

// Only the lines on screen are painted.
class LineNumbers : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QQuickTextDocument* document MEMBER document_ NOTIFY changed)
    Q_PROPERTY(qreal scrolled MEMBER scrolled_ NOTIFY changed)
    Q_PROPERTY(qreal inset MEMBER inset_ NOTIFY changed)
    Q_PROPERTY(QFont font MEMBER font_ NOTIFY changed)
    Q_PROPERTY(QColor color MEMBER color_ NOTIFY changed)
public:
    explicit LineNumbers(QQuickItem* parent = nullptr);
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void changed();

private:
    QPointer<QQuickTextDocument> document_;
    qreal scrolled_ = 0, inset_ = 0;
    QFont font_;
    QColor color_;
};
