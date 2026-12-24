#include "Liveprog.h"
#include "Files.h"
#include "I18n.h"
#include <QAbstractTextDocumentLayout>
#include <QCloseEvent>
#include <QCoreApplication>
#include <QPainter>
#include <QQmlEngine>
#include <QSet>
#include <QSyntaxHighlighter>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <algorithm>
#include <cmath>

namespace {

const char* const kFolder = "Liveprog";

QString t(const char* key) { return QString::fromUtf8(i18n::t(key)); }
std::string baseName(const std::string& file) { return file.substr(file.find_last_of('/') + 1); }

} // namespace

void liveprog::addTypes()
{
    static bool done = false;
    if (done)
        return;
    done = true;
    qmlRegisterType<ScriptParams>("BesselDSP.Liveprog", 1, 0, "ScriptParams");
    qmlRegisterType<ScriptEditor>("BesselDSP.Liveprog", 1, 0, "ScriptEditor");
    qmlRegisterType<LineNumbers>("BesselDSP.Liveprog", 1, 0, "LineNumbers");
}

// ------------------------------------------------------------- parameters
namespace {
enum Role { Text = Qt::UserRole, Value, Minimum, Maximum, Step, Digits, Choices };
}

ScriptParams::ScriptParams(QObject* parent) : QAbstractListModel(parent)
{
    file_ = baseName(app::core().dsp.get("liveprog_file"));
    found_ = !file_.empty() && files::read(kFolder, file_, code_);
    if (found_)
        info_ = script::parse(code_);
    // The engine compiles the script again on every write.
    soon_.setSingleShot(true);
    soon_.setInterval(80);
    connect(&soon_, &QTimer::timeout, this, [this] {
        if (write())
            app::core().filesChanged(kFolder);
    });
}

ScriptParams::~ScriptParams()
{
    // The last position may still be waiting. The rest of the window can be
    // going away too, so the others hear of it afterwards.
    if (write())
        QTimer::singleShot(0, QCoreApplication::instance(), [] { app::core().filesChanged(kFolder); });
}

int ScriptParams::rowCount(const QModelIndex& parent) const { return parent.isValid() ? 0 : count(); }

QHash<int, QByteArray> ScriptParams::roleNames() const
{
    return {{Text, "text"}, {Value, "value"}, {Minimum, "minimum"}, {Maximum, "maximum"}, {Step, "step"}, {Digits, "digits"}, {Choices, "choices"}};
}

QVariant ScriptParams::data(const QModelIndex& index, int role) const
{
    if (index.row() < 0 || index.row() >= count())
        return {};
    const script::Param& p = info_.params[static_cast<size_t>(index.row())];
    switch (role) {
    case Text: return QString::fromStdString(p.text);
    case Value: return p.value;
    case Minimum: return p.min;
    case Maximum: return p.max;
    case Step: return p.step;
    case Digits: return p.digits;
    case Choices: {
        QStringList all;
        for (const std::string& option : p.options)
            all << QString::fromStdString(option);
        return all;
    }
    default: return {};
    }
}

bool ScriptParams::setData(const QModelIndex& index, const QVariant& value, int role)
{
    bool number = false;
    const double v = value.toDouble(&number);
    return role == Value && number && index.row() >= 0 && index.row() < count() && put(static_cast<size_t>(index.row()), v);
}

bool ScriptParams::put(size_t at, double value)
{
    script::Param& p = info_.params[at];
    code_ = script::setValue(code_, p, value);
    p.value = value;
    dirty_ = true;
    if (!soon_.isActive())
        soon_.start();
    const QModelIndex row = index(static_cast<int>(at));
    Q_EMIT dataChanged(row, row, {Value});
    return true;
}

bool ScriptParams::restorable() const
{
    return std::any_of(info_.params.begin(), info_.params.end(), [](const script::Param& p) { return p.hasDefault; });
}

void ScriptParams::restore()
{
    for (size_t i = 0; i < info_.params.size(); i++)
        if (info_.params[i].hasDefault)
            put(i, info_.params[i].def);
}

bool ScriptParams::write()
{
    if (!dirty_)
        return false;
    dirty_ = false;
    std::string error;
    if (files::write(kFolder, file_, code_, true, &error))
        return true;
    Q_EMIT problem(QString::fromStdString(error));
    return false;
}

// ---------------------------------------------------------------- colours
namespace {

const QSet<QString>& keywords()
{
    static const QSet<QString> all = {
        "function", "local", "static", "instance", "globals", "global", "this", "loop", "while", "if", "else", "switch", "case",
        "for", "in", "do", "break", "continue", "true", "false", "not", "and", "or", "xor",
    };
    return all;
}

const QSet<QString>& functions()
{
    static const QSet<QString> all = {
        "sin", "cos", "tan", "sqrt", "asin", "acos", "atan", "atan2", "sinh", "cosh", "tanh", "asinh", "acosh", "atanh", "sinf",
        "cosf", "tanf", "asinf", "acosf", "atanf", "asinhf", "acoshf", "coshf", "sinhf", "sqrtf", "tanhf", "atanhf", "logf",
        "log10f", "expf", "roundf", "floorf", "ceilf", "log", "log10", "hypot", "pow", "exp", "abs", "sqr", "min", "max", "sign",
        "rand", "round", "floor", "ceil", "expint", "expintFast", "invsqrt", "invsqrtFast", "circshift", "convolve_c", "maxVec",
        "minVec", "meanVec", "medianVec", "fft", "ifft", "fft_real", "ifft_real", "fft_permute", "fft_ipermute", "memcpy",
        "memset", "sleep", "time", "time_precise", "strlen", "base64_encode", "base64_encodeF2F", "base64_decode",
        "base64_decodeF2F", "strcmp", "match", "matchi", "stricmp", "strncmp", "strnicmp", "printf", "sprintf",
        "resetStringContainers", "importFLTFromStr", "arburgCheckMemoryRequirement", "arburgTrainModel", "arburgPredictBackward",
        "arburgPredictForward", "stftCheckMemoryRequirement", "stftInit", "stftGetWindowPower", "stftForward", "stftBackward",
        "InitPinkNoise", "GeneratePinkNoise", "InitPolyphaseFilterbank", "PolyphaseFilterbankChangeWarpingFactor",
        "PolyphaseFilterbankGetPhaseCorrector", "PolyphaseFilterbankGetDecimationFactor", "PolyphaseFilterbankAnalysisMono",
        "PolyphaseFilterbankSynthesisMono", "PolyphaseFilterbankAnalysisStereo", "PolyphaseFilterbankSynthesisStereo", "FIRInit",
        "FIRProcess", "IIRInit", "IIRProcess", "fractionalDelayLineInit", "fractionalDelayLineClear",
        "fractionalDelayLineSetDelay", "fractionalDelayLineProcess", "linspace", "rank", "det", "transpose", "cholesky",
        "inv_chol", "inv", "pinv_svd", "pinv_fast", "mldivide", "mrdivide", "quadprog", "lsqlin", "firls", "eqnerror", "unwrap",
        "zp2sos", "tf2sos", "roots", "cplxpair", "IIRBandSplitterInit", "IIRBandSplitterClearState", "IIRBandSplitterProcess",
        "Conv1DInit", "Conv1DProcess", "Conv1DFree", "decodeFLACFromFile", "decodeFLACFromMemory", "decodeWavFromFile",
        "decodeWavFromMemory", "writeWavToFile", "writeWavToBase64String", "peakFinder", "listSystemVariable",
        "vectorizeAssignScalar", "vectorizeAdd", "vectorizeMinus", "vectorizeMultiply", "vectorizeDivide", "lerpAt",
    };
    return all;
}

const QSet<QString>& variables()
{
    static const QSet<QString> all = {"srate", "spl0", "spl1"};
    return all;
}

enum Look { Plain = -1, Keyword, Function, Number, Comment, String, Variable, Good, Bad, Looks };

QColor colourOf(int look, bool dark)
{
    static const char* const colours[Looks][2] = {
        {"#c2185b", "#ff6188"}, {"#00697a", "#78dce8"}, {"#6a3fb5", "#ab9df2"}, {"#6b686e", "#959298"},
        {"#855c00", "#ffd866"}, {"#38761d", "#9ccc6b"}, {"#38761d", "#9ccc6b"}, {"#b3261e", "#ff8aa5"},
    };
    return QColor(QLatin1String(colours[look][dark ? 1 : 0]));
}

bool digit(QChar c) { return c >= QLatin1Char('0') && c <= QLatin1Char('9'); }
bool letter(QChar c) { return (c >= QLatin1Char('a') && c <= QLatin1Char('z')) || (c >= QLatin1Char('A') && c <= QLatin1Char('Z')); }
bool wordly(QChar c) { return letter(c) || digit(c) || c == QLatin1Char('_'); }
bool hexadecimal(QChar c) { return digit(c) || (c.toLower() >= QLatin1Char('a') && c.toLower() <= QLatin1Char('f')); }

template <class Is> qsizetype skip(const QString& s, qsizetype i, Is is)
{
    while (i < s.size() && is(s[i]))
        i++;
    return i;
}

} // namespace

// Works line by line: a key pressed colours its line again, and those under
// it only when a comment opens or closes.
class Colours : public QSyntaxHighlighter {
public:
    Colours(QTextDocument* document, bool dark) : QSyntaxHighlighter(document), dark_(dark) {}

    void setDark(bool dark)
    {
        dark_ = dark;
        rehighlight();
    }

protected:
    // How the line before ended.
    enum State { Code = 0, InComment, InString };

    void highlightBlock(const QString& s) override
    {
        setCurrentBlockState(Code);
        qsizetype at = 0;
        if (previousBlockState() == InComment)
            at = comment(s, 0, 0);
        else if (previousBlockState() == InString)
            at = string(s, 0, 0);
        while (at < s.size())
            at = token(s, at);
    }

private:
    void paint(qsizetype from, qsizetype to, Look look)
    {
        if (look != Plain && to > from)
            setFormat(static_cast<int>(from), static_cast<int>(to - from), colourOf(look, dark_));
    }

    qsizetype comment(const QString& s, qsizetype from, qsizetype inside)
    {
        const qsizetype end = s.indexOf(QLatin1String("*/"), inside);
        if (end < 0)
            setCurrentBlockState(InComment);
        const qsizetype to = end < 0 ? s.size() : end + 2;
        paint(from, to, Comment);
        return to;
    }

    qsizetype string(const QString& s, qsizetype from, qsizetype i)
    {
        while (i < s.size() && s[i] != QLatin1Char('"')) {
            if (s[i] == QLatin1Char('\\')) {
                if (i + 1 == s.size())
                    setCurrentBlockState(InString); // it goes on in the next line
                i++;
            }
            i++;
        }
        const qsizetype to = std::min(s.size(), i + 1);
        paint(from, to, String);
        return to;
    }

    // Colours one token and says where it ends.
    qsizetype token(const QString& s, qsizetype at)
    {
        const QChar c = s[at], next = at + 1 < s.size() ? s[at + 1] : QChar();
        qsizetype end = at + 1;
        Look look = Plain;
        if (c == QLatin1Char('/') && next == QLatin1Char('/')) {
            look = Comment;
            end = s.size();
        } else if (c == QLatin1Char('/') && next == QLatin1Char('*')) {
            return comment(s, at, at + 2);
        } else if (c == QLatin1Char('"')) {
            return string(s, at, at + 1);
        } else if (c == QLatin1Char('@') && at == 0 && wordly(next)) {
            look = Keyword;
            end = skip(s, at + 1, wordly);
        } else if (c == QLatin1Char('$') && wordly(next)) {
            look = Number;
            end = skip(s, at + 1, wordly);
        } else if (digit(c) || (c == QLatin1Char('.') && digit(next))) {
            look = Number;
            end = number(s, at);
        } else if (letter(c) || c == QLatin1Char('_')) {
            end = skip(s, at, [](QChar x) { return wordly(x) || x == QLatin1Char('.'); });
            const QString word = s.mid(at, end - at);
            look = keywords().contains(word) ? Keyword : functions().contains(word) ? Function : variables().contains(word) ? Variable : Plain;
        }
        paint(at, end, look);
        return end;
    }

    static qsizetype number(const QString& s, qsizetype at)
    {
        if (s[at] == QLatin1Char('0') && at + 2 < s.size() && s[at + 1].toLower() == QLatin1Char('x') && hexadecimal(s[at + 2]))
            return skip(s, at + 2, hexadecimal);
        qsizetype i = skip(s, at, digit);
        if (i < s.size() && s[i] == QLatin1Char('.'))
            i = skip(s, i + 1, digit);
        if (i < s.size() && s[i].toLower() == QLatin1Char('e')) {
            const qsizetype power = i + 1 < s.size() && (s[i + 1] == QLatin1Char('+') || s[i + 1] == QLatin1Char('-')) ? i + 2 : i + 1;
            if (power < s.size() && digit(s[power]))
                i = skip(s, power, digit);
        }
        return i;
    }

    bool dark_;
};

// ----------------------------------------------------------------- editor
ScriptEditor::ScriptEditor(QObject* parent) : QObject(parent)
{
    // A script may print thousands of lines in a moment.
    soon_.setSingleShot(true);
    soon_.setInterval(30);
    connect(&soon_, &QTimer::timeout, this, &ScriptEditor::print);
    watches_.topic(app::Topic::Engine, [this] { heard(); });
}

ScriptEditor::~ScriptEditor() = default;

bool ScriptEditor::open(const QString& file, QQuickTextDocument* code, QQuickTextDocument* output)
{
    file_ = file.toStdString();
    std::string bytes;
    if (!files::read(kFolder, file_, bytes) || bytes.find('\0') != std::string::npos)
        return false;
    latin_ = !g_utf8_validate(bytes.data(), static_cast<gssize>(bytes.size()), nullptr);
    QString shown = latin_ ? QString::fromLatin1(bytes) : QString::fromUtf8(bytes);
    shown.replace(QLatin1String("\r\n"), QLatin1String("\n"));

    code_ = code->textDocument();
    output_ = output->textDocument();
    output_->setUndoRedoEnabled(false);
    // Or every key would draw the whole script again, and not what is on
    // screen. Qt turns it on by itself only when it is given a long text.
    if (auto* area = qobject_cast<QQuickItem*>(code->parent()))
        area->setFlag(QQuickItem::ItemObservesViewport);
    code_->setPlainText(shown); // it cannot be undone
    code_->setModified(false);
    saved_ = text();
    colours_ = new Colours(code_, dark_);
    lines_ = code_->blockCount();
    Q_EMIT linesChanged();
    connect(code_, &QTextDocument::blockCountChanged, this, [this](int lines) {
        lines_ = lines;
        Q_EMIT linesChanged();
    });
    connect(code_, &QTextDocument::contentsChanged, this, &ScriptEditor::lookForChanges);
    return true;
}

// toPlainText() would turn the no-break spaces into plain ones.
QString ScriptEditor::text() const
{
    QString all = code_->toRawText();
    return all.replace(QChar::ParagraphSeparator, QLatin1Char('\n'));
}

// Runs on every key: the whole text is compared only when it can be equal.
void ScriptEditor::lookForChanges()
{
    const bool now = code_->isModified() && (code_->characterCount() - 1 != saved_.size() || text() != saved_);
    if (now == changed_)
        return;
    changed_ = now;
    Q_EMIT changedChanged();
}

bool ScriptEditor::save()
{
    if (!code_)
        return false;
    const QString now = text();
    // A character that does not exist in Latin-1 turns the file into UTF-8.
    if (latin_ && std::any_of(now.begin(), now.end(), [](QChar c) { return c.unicode() > 0xff; }))
        latin_ = false;
    std::string error;
    if (!files::write(kFolder, file_, (latin_ ? now.toLatin1() : now.toUtf8()).toStdString(), true, &error)) {
        Q_EMIT problem(QString::fromStdString(error));
        return false;
    }
    saved_ = now;
    code_->setModified(false);
    lookForChanges();
    app::core().filesChanged(kFolder);
    return true;
}

void ScriptEditor::launch()
{
    app::Store& dsp = app::core().dsp;
    if (!dsp.flag("liveprog_enable")) {
        dsp.set("liveprog_enable", true);
        Q_EMIT enabled();
    }
    dsp.set("liveprog_file", std::string(kFolder) + "/" + file_);
    app::core().rerunScript();
    say(t("editor_script_launched"), Plain);
}

void ScriptEditor::setDark(bool dark)
{
    if (dark == dark_)
        return;
    dark_ = dark;
    Q_EMIT darkChanged();
    if (colours_)
        colours_->setDark(dark);
    if (!output_)
        return;
    for (QTextBlock block = output_->begin(); block.isValid(); block = block.next()) {
        if (block.userState() < 0)
            continue;
        QTextCursor cursor(block);
        cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        QTextCharFormat format;
        format.setForeground(colourOf(block.userState(), dark));
        cursor.mergeCharFormat(format);
    }
}

// ----------------------------------------------------------------- output
void ScriptEditor::heard()
{
    const jdsp::Event& e = app::core().event();
    const QString said = QString::fromUtf8(e.text);
    if (e.kind == jdsp::EventKind::LiveprogOutput) {
        say(said.endsWith(QLatin1Char('\n')) ? said.chopped(1) : said, Plain);
    } else if (e.kind == jdsp::EventKind::LiveprogResult && baseName(e.file) == file_) {
        const bool good = e.code > 0;
        say(!said.isEmpty() ? said : t(good ? "success" : "message_liveprog_compile_fail"), good ? Good : Bad);
    }
}

namespace {
const int kKept = 500; // lines of the output
}

void ScriptEditor::say(const QString& text, int look)
{
    for (const QString& line : text.split(QLatin1Char('\n')))
        waiting_.append({line, look});
    if (waiting_.size() > 2 * kKept)
        waiting_.remove(0, waiting_.size() - kKept);
    if (!soon_.isActive())
        soon_.start();
}

void ScriptEditor::print()
{
    if (!output_)
        return;
    QTextCursor end(output_);
    end.beginEditBlock();
    end.movePosition(QTextCursor::End);
    for (const Line& line : std::as_const(waiting_)) {
        if (!output_->isEmpty())
            end.insertBlock();
        QTextCharFormat format;
        if (line.look != Plain)
            format.setForeground(colourOf(line.look, dark_));
        end.insertText(line.text, format);
        end.block().setUserState(line.look);
    }
    end.endEditBlock();
    waiting_.clear();

    const int extra = output_->blockCount() - kKept;
    qreal gone = 0;
    if (extra > 0) {
        const QTextBlock first = output_->findBlockByNumber(extra);
        gone = output_->documentLayout()->blockBoundingRect(first).top() - output_->documentLayout()->blockBoundingRect(output_->begin()).top();
        QTextCursor old(output_);
        old.setPosition(first.position(), QTextCursor::KeepAnchor);
        old.removeSelectedText();
    }
    if (gone > 0)
        Q_EMIT dropped(gone);
    Q_EMIT said();
}

void ScriptEditor::clearOutput()
{
    waiting_.clear();
    if (output_)
        output_->clear();
}

// ---------------------------------------------------------- closed window
void ScriptEditor::guard(QObject* window)
{
    window_ = window;
    if (window)
        window->installEventFilter(this);
}

void ScriptEditor::letGo()
{
    if (window_)
        window_->removeEventFilter(this);
    window_ = nullptr;
}

bool ScriptEditor::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() != QEvent::Close || watched != window_ || !changed_)
        return QObject::eventFilter(watched, event);
    event->ignore();
    Q_EMIT closing();
    return true;
}

// ------------------------------------------------------- find and replace
QPoint ScriptEditor::placeOf(int position) const
{
    if (!code_)
        return {1, 1};
    const QTextBlock block = code_->findBlock(position);
    return {position - block.position() + 1, block.blockNumber() + 1};
}

QPoint ScriptEditor::find(const QString& word, bool forward, int start, int end) const
{
    if (!code_ || word.isEmpty())
        return {-1, 0};
    const QTextDocument::FindFlags flags = forward ? QTextDocument::FindFlags() : QTextDocument::FindBackward;
    QTextCursor found = code_->find(word, forward ? end : start, flags);
    if (found.isNull())
        found = code_->find(word, forward ? 0 : code_->characterCount() - 1, flags);
    return found.isNull() ? QPoint(-1, 0) : QPoint(found.selectionStart(), found.selectionEnd() - found.selectionStart());
}

int ScriptEditor::replace(const QString& word, const QString& with, int start, int end)
{
    if (!code_ || word.isEmpty() || start == end)
        return -1;
    const QTextCursor match = code_->find(word, start);
    if (match.isNull() || match.selectionStart() != start || match.selectionEnd() != end)
        return -1;
    QTextCursor cursor(match);
    cursor.insertText(with);
    return cursor.position();
}

bool ScriptEditor::replaceAll(const QString& word, const QString& with)
{
    if (!code_ || word.isEmpty())
        return false;
    QTextCursor match = code_->find(word, 0);
    if (match.isNull())
        return false;
    QTextCursor all(code_);
    all.beginEditBlock(); // one step to undo
    while (!match.isNull()) {
        match.insertText(with);
        match = code_->find(word, match);
    }
    all.endEditBlock();
    return true;
}

// ----------------------------------------------------------- line numbers
LineNumbers::LineNumbers(QQuickItem* parent) : QQuickPaintedItem(parent)
{
    connect(this, &LineNumbers::changed, this, [this] { update(); });
}

void LineNumbers::paint(QPainter* painter)
{
    QTextDocument* document = document_ ? document_->textDocument() : nullptr;
    if (!document)
        return;
    QAbstractTextDocumentLayout* layout = document->documentLayout();
    painter->setFont(font_);
    painter->setPen(color_);
    // The first line that reaches into the item.
    int low = 0, high = document->blockCount() - 1;
    while (low < high) {
        const int middle = (low + high) / 2;
        if (layout->blockBoundingRect(document->findBlockByNumber(middle)).bottom() + inset_ - scrolled_ <= 0)
            low = middle + 1;
        else
            high = middle;
    }
    for (QTextBlock block = document->findBlockByNumber(low); block.isValid(); block = block.next()) {
        const QRectF at = layout->blockBoundingRect(block);
        const qreal y = at.top() + inset_ - scrolled_;
        if (y > height())
            break;
        painter->drawText(QRectF(0, y, width() - 10, at.height()), Qt::AlignRight | Qt::AlignTop, QString::number(block.blockNumber() + 1));
    }
}
