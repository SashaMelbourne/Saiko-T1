// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "deepseekprovider.h"
#include "../model.h"
#include <QtCore/QRegularExpression>
#include <QtCore/QSet>
#include <QtCore/QSignalBlocker>
#include <QtCore/QStringList>
#include <QtCore/QVariantList>
#include <QtCore/QVariantMap>
#include <QtGui/QPainter>
#include <QtGui/QTextDocument>
#include <QtWidgets/QFrame>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QPlainTextEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QScrollBar>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <algorithm>
#include <functional>

// Focus's native DeepSeek integration is deliberately local to the Qt UI.
// This header has no web bridge, no QML/JS surface, and no credential code:
// DeepSeekProvider is compiled by build reference from the shared Spotlight
// source and owns the fixed endpoint, TLS checks and the key file.
namespace DeepSeekFocus {

// Mirrors the question half of saikot1/search/ui/AgentPolicy.js. The row is
// only ever an explicit choice; evaluating this predicate sends nothing.
inline bool isQuestionLike(const QString &raw)
{
    if (!raw.isValidUtf16())
        return false;
    const QString text = raw.trimmed().toLower().simplified();
    if (text.isEmpty())
        return false;
    static const QRegularExpression allowed(
        QStringLiteral(R"(\A[a-zа-яё][a-zа-яё0-9 ,’'\-]*\??\z)"));
    static const QRegularExpression edgeApostrophe(
        QStringLiteral(R"((?:^|[^a-zа-яё])[-'’]|[-'’](?:[^a-zа-яё]|$))"));
    if (!allowed.match(text).hasMatch() || edgeApostrophe.match(text).hasMatch())
        return false;
    const QString bare = text.endsWith(u'?') ? text.left(text.size() - 1) : text;
    const QStringList words = bare.split(QRegularExpression(QStringLiteral("[ ,]+")),
                                         Qt::SkipEmptyParts);
    if (words.size() < 2)
        return false;
    static const QSet<QString> localVerbs = {
        QStringLiteral("sudo"), QStringLiteral("doas"), QStringLiteral("env"),
        QStringLiteral("cd"), QStringLiteral("ls"), QStringLiteral("cat"),
        QStringLiteral("cp"), QStringLiteral("mv"), QStringLiteral("rm"),
        QStringLiteral("mkdir"), QStringLiteral("touch"), QStringLiteral("find"),
        QStringLiteral("grep"), QStringLiteral("rg"), QStringLiteral("git"),
        QStringLiteral("curl"), QStringLiteral("ssh"), QStringLiteral("wget"),
        QStringLiteral("man"), QStringLiteral("chmod"), QStringLiteral("chown"),
        QStringLiteral("dnf"), QStringLiteral("pacman"), QStringLiteral("apt"),
        QStringLiteral("flatpak"), QStringLiteral("systemctl"), QStringLiteral("journalctl"),
        QStringLiteral("nmcli"), QStringLiteral("docker"), QStringLiteral("podman"),
        QStringLiteral("bash"), QStringLiteral("sh"), QStringLiteral("zsh"),
        QStringLiteral("fish"), QStringLiteral("shell"), QStringLiteral("echo"),
        QStringLiteral("node"), QStringLiteral("npm"), QStringLiteral("pip"),
        QStringLiteral("cargo"), QStringLiteral("make"), QStringLiteral("kill"),
        QStringLiteral("pkill"), QStringLiteral("ping"), QStringLiteral("xdg-open"),
        QStringLiteral("dolphin"), QStringLiteral("konsole"), QStringLiteral("firefox"),
        QStringLiteral("kate"), QStringLiteral("open"), QStringLiteral("run"),
        QStringLiteral("launch"), QStringLiteral("search"), QStringLiteral("show"),
        QStringLiteral("reboot"), QStringLiteral("shutdown"), QStringLiteral("poweroff"),
        QStringLiteral("restart"), QStringLiteral("открой"), QStringLiteral("открыть"),
        QStringLiteral("покажи"), QStringLiteral("найди"), QStringLiteral("найти"),
        QStringLiteral("запусти"), QStringLiteral("запустить"), QStringLiteral("выключи"),
        QStringLiteral("выключить"), QStringLiteral("включи"), QStringLiteral("перезагрузи"),
        QStringLiteral("перезагрузить"), QStringLiteral("закрой")
    };
    const QString first = words.first();
    static const QRegularExpression python(QStringLiteral(R"(^python\d*$)"));
    if (localVerbs.contains(first) || python.match(first).hasMatch())
        return false;
    auto plausible = [](const QString &word) {
        static const QRegularExpression digits(QStringLiteral(R"(^\d+$)"));
        static const QRegularExpression technical(QStringLiteral(
            R"(^(kde|vpn|ssh|dns|tcp|http|https|html|css|pdf|ssd|hdd|usb|gpu|cpu|qt|ии|пк|цп|впн)$)"));
        static const QRegularExpression mixed(QStringLiteral(R"([a-zа-яё]\d[a-zа-яё])"));
        static const QRegularExpression latin(QStringLiteral(R"([a-z])"));
        static const QRegularExpression cyrillic(QStringLiteral(R"([а-яё])"));
        static const QRegularExpression keys(QStringLiteral(
            R"((.)\1\1|(..)\2\2|asdf|qwer|zxcv|hjkl|фыва|йцук|ячсм|олдж|^(abc|qwe|qaz|asd|zxc|йцу|фыв|ячс)$)"));
        static const QRegularExpression vowel(QStringLiteral(R"([aeiouyаеёиоуыэюя])"));
        if (digits.match(word).hasMatch() || technical.match(word).hasMatch())
            return true;
        if (mixed.match(word).hasMatch() ||
            (cyrillic.match(word).hasMatch() && latin.match(word).hasMatch()))
            return false;
        if (keys.match(word).hasMatch())
            return false;
        return word.size() < 3 || vowel.match(word).hasMatch();
    };
    for (const auto &word : words)
        if (!plausible(word))
            return false;
    const bool allSame = std::all_of(words.cbegin() + 1, words.cend(),
                                     [&](const QString &word) { return word == first; });
    if (allSame)
        return false;
    static const QRegularExpression questionWord(QStringLiteral(
        R"(^(как|почему|зачем|когда|где|куда|откуда|кто|что|сколько|какой|какая|какие|какое|чем|how|why|when|where|who|what|which|whose|(what|who|where|when|how|why)['’]s)$)"));
    const bool questionWordMatch = questionWord.match(first).hasMatch();
    static const QStringList auxiliaryPrefixes = {
        QStringLiteral("можно ли"), QStringLiteral("есть ли"), QStringLiteral("нужно ли"),
        QStringLiteral("стоит ли"), QStringLiteral("правда ли"), QStringLiteral("can i"),
        QStringLiteral("can you"), QStringLiteral("could you"), QStringLiteral("do i"),
        QStringLiteral("does it"), QStringLiteral("is it"), QStringLiteral("are there")
    };
    bool auxiliary = false;
    for (const auto &prefix : auxiliaryPrefixes) {
        if (text.startsWith(prefix + u' ')) {
            auxiliary = true;
            break;
        }
    }
    const bool marked = text.endsWith(u'?');
    if (first == QStringLiteral("which") && words.size() == 2 && !marked)
        return false;
    if (!(questionWordMatch || auxiliary || marked))
        return false;
    const bool stem = first == QStringLiteral("как") && words.size() > 1 &&
        (words.at(1) == QStringLiteral("открыть") ||
         words.at(1) == QStringLiteral("работает") ||
         words.at(1) == QStringLiteral("настроить"));
    auto contentWord = [](const QString &word) {
        static const QRegularExpression shortTechnical(QStringLiteral(R"(^(ии|пк|цп|qt)$)"));
        if (shortTechnical.match(word).hasMatch())
            return true;
        if (word.size() < 3)
            return false;
        static const QRegularExpression letter(QStringLiteral(R"([a-zа-яё])"));
        static const QRegularExpression filler(QStringLiteral(
            R"(^(the|are|does|can|could|would|такое|такой|такая|такие)$)"));
        return letter.match(word).hasMatch() && !filler.match(word).hasMatch();
    };
    const int start = (auxiliary || stem) ? 2 : 1;
    for (int i = start; i < words.size(); ++i)
        if (contentWord(words.at(i)))
            return true;
    return false;
}

inline QString normalizeError(const QString &code)
{
    static const QSet<QString> known = {
        QStringLiteral("auth"), QStringLiteral("busy"), QStringLiteral("limit"),
        QStringLiteral("offline"), QStringLiteral("empty")
    };
    return known.contains(code) ? code : QStringLiteral("unavailable");
}

inline QString errorText(const QString &code)
{
    if (code == QStringLiteral("auth"))
        return QStringLiteral("Нужен доступ к DeepSeek API.");
    if (code == QStringLiteral("offline"))
        return QStringLiteral("Нет соединения с DeepSeek.");
    if (code == QStringLiteral("limit"))
        return QStringLiteral("Достигнут лимит запросов DeepSeek.");
    if (code == QStringLiteral("busy"))
        return QStringLiteral("DeepSeek занят. Попробуйте позже.");
    if (code == QStringLiteral("empty"))
        return QStringLiteral("DeepSeek не вернул текст.");
    return QStringLiteral("DeepSeek недоступен. Проверьте ключ или попробуйте позже.");
}

enum class Status { Idle, Streaming, Completed, Failed, Stopped };

// The conversation state per answer tab. Only completed, non-empty pairs
// enter historyPayload(); partial, stopped, failed and old request IDs never
// become context for a later request. No page, history, file or clipboard
// field exists in this struct.
struct Chat {
    QList<QPair<QString, QString>> history;
    QString prompt;
    QString answer;
    QString draft;
    QString error;
    QString requestId;
    Status status = Status::Idle;

    bool busy() const { return status == Status::Streaming; }
    bool complete() const
    {
        return status == Status::Completed && !prompt.trimmed().isEmpty()
            && !answer.trimmed().isEmpty();
    }
    bool canRetry() const
    {
        return (status == Status::Failed || status == Status::Stopped)
            && !prompt.trimmed().isEmpty();
    }
    void reset() { *this = Chat{}; }
    void archiveComplete()
    {
        if (complete())
            history.append({prompt, answer});
    }
    bool begin(const QString &nextPrompt, const QString &id)
    {
        const QString clean = nextPrompt.trimmed();
        if (busy() || clean.isEmpty() || id.isEmpty())
            return false;
        archiveComplete();
        prompt = clean;
        answer.clear();
        error.clear();
        requestId = id;
        status = Status::Streaming;
        return true;
    }
    bool prepareRetry(const QString &id)
    {
        if (busy() || !canRetry() || id.isEmpty())
            return false;
        answer.clear();
        error.clear();
        requestId = id;
        status = Status::Streaming;
        return true;
    }
    bool acceptChunk(const QString &id, const QString &text)
    {
        if (status != Status::Streaming || id.isEmpty() || requestId != id || text.isEmpty())
            return false;
        answer.append(text);
        return true;
    }
    bool acceptCompleted(const QString &id)
    {
        if (status != Status::Streaming || id.isEmpty() || requestId != id)
            return false;
        requestId.clear();
        if (answer.trimmed().isEmpty()) {
            status = Status::Failed;
            error = QStringLiteral("empty");
            return false;
        }
        status = Status::Completed;
        return true;
    }
    bool acceptFailed(const QString &id, const QString &code)
    {
        if (status != Status::Streaming || id.isEmpty() || requestId != id)
            return false;
        requestId.clear();
        status = Status::Failed;
        error = normalizeError(code);
        return true;
    }
    bool stop()
    {
        if (status != Status::Streaming)
            return false;
        requestId.clear();
        status = Status::Stopped;
        error.clear();
        return true;
    }
    QVariantList historyPayload() const
    {
        QList<QPair<QString, QString>> kept;
        int bytes = 0;
        const int maxPairs = DeepSeekProvider::kMaxHistoryMessages / 2;
        for (int i = history.size() - 1; i >= 0 && kept.size() < maxPairs; --i) {
            const auto &pair = history.at(i);
            if (pair.first.trimmed().isEmpty() || pair.second.trimmed().isEmpty())
                continue;
            const int userBytes = pair.first.toUtf8().size();
            const int answerBytes = pair.second.toUtf8().size();
            if (userBytes > DeepSeekProvider::kMaxMessageBytes ||
                answerBytes > DeepSeekProvider::kMaxMessageBytes ||
                bytes + userBytes + answerBytes > DeepSeekProvider::kMaxHistoryBytes)
                break;
            kept.prepend(pair);
            bytes += userBytes + answerBytes;
        }
        QVariantList out;
        for (const auto &pair : kept) {
            out.append(QVariantMap{{QStringLiteral("role"), QStringLiteral("user")},
                                   {QStringLiteral("content"), pair.first}});
            out.append(QVariantMap{{QStringLiteral("role"), QStringLiteral("assistant")},
                                   {QStringLiteral("content"), pair.second}});
        }
        return out;
    }
    QString transcript() const
    {
        QStringList parts;
        for (const auto &pair : history)
            parts << QStringLiteral("Вы\n") + pair.first
                  << QStringLiteral("DeepSeek\n") + pair.second;
        if (!prompt.isEmpty()) {
            parts << QStringLiteral("Вы\n") + prompt;
            if (!answer.isEmpty())
                parts << QStringLiteral("DeepSeek\n") + answer;
        }
        return parts.join(QStringLiteral("\n\n"));
    }
    QString statusText() const
    {
        if (status == Status::Streaming)
            return answer.isEmpty() ? QStringLiteral("Ожидаем ответ…")
                                    : QStringLiteral("DeepSeek отвечает…");
        if (status == Status::Completed)
            return QStringLiteral("Ответ готов.");
        if (status == Status::Stopped)
            return QStringLiteral("Запрос остановлен.");
        if (status == Status::Failed)
            return errorText(error);
        return QStringLiteral("DeepSeek");
    }
};

inline QString cssColor(const QColor &c)
{
    return QStringLiteral("rgba(%1,%2,%3,%4)")
        .arg(c.red()).arg(c.green()).arg(c.blue()).arg(c.alpha());
}

inline QColor over(const QColor &bottom, QColor top)
{
    const qreal a = top.alphaF();
    return QColor::fromRgbF(
        top.redF() * a + bottom.redF() * (1. - a),
        top.greenF() * a + bottom.greenF() * (1. - a),
        top.blueF() * a + bottom.blueF() * (1. - a), 1.);
}

// Native Qt controls only. The transcript is QPlainTextEdit with
// setPlainText(): tags are displayed literally, never parsed as HTML or JS.
class Panel final : public QWidget {
    Theme &t;
    QLabel title{this};
    bool busyState = false;
    bool canRetryState = false;

    void refreshButtons()
    {
        send.setEnabled(!busyState && !prompt.text().trimmed().isEmpty());
        stop.setEnabled(busyState);
        retry.setVisible(canRetryState && !busyState);
        retry.setEnabled(canRetryState && !busyState);
    }

  public:
    QPlainTextEdit transcript{this};
    QLineEdit prompt{this};
    QLabel status{this};
    QPushButton send{this}, stop{this}, retry{this};
    bool composing = false;
    std::function<void()> sendAction, stopAction, retryAction;
    std::function<void(const QString &)> draftChanged;

    Panel(QWidget *parent, Theme &theme) : QWidget(parent), t(theme)
    {
        setObjectName(QStringLiteral("deepSeekPanel"));
        setAutoFillBackground(false);
        setFocusPolicy(Qt::StrongFocus);
        title.setObjectName(QStringLiteral("deepSeekTitle"));
        title.setText(QStringLiteral("DeepSeek"));
        transcript.setObjectName(QStringLiteral("deepSeekTranscript"));
        transcript.setReadOnly(true);
        transcript.setFrameShape(QFrame::NoFrame);
        transcript.setLineWrapMode(QPlainTextEdit::WidgetWidth);
        transcript.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        transcript.setFocusPolicy(Qt::ClickFocus);
        transcript.setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
        transcript.setAccessibleName(QStringLiteral("Ответ DeepSeek"));
        transcript.document()->setDocumentMargin(0);
        status.setObjectName(QStringLiteral("deepSeekStatus"));
        status.setWordWrap(true);
        status.setAccessibleName(QStringLiteral("Состояние DeepSeek"));
        prompt.setObjectName(QStringLiteral("deepSeekPrompt"));
        prompt.setPlaceholderText(QStringLiteral("Задайте вопрос…"));
        prompt.setAccessibleName(QStringLiteral("Сообщение DeepSeek"));
        prompt.setAccessibleDescription(QStringLiteral(
            "Enter отправляет сообщение DeepSeek. Передаются только этот текст и завершённые пары беседы."));
        prompt.setMaxLength(4096);
        prompt.setClearButtonEnabled(false);
        prompt.setAcceptDrops(false);
        send.setObjectName(QStringLiteral("deepSeekSend"));
        send.setText(QStringLiteral("Отправить"));
        stop.setObjectName(QStringLiteral("deepSeekStop"));
        stop.setText(QStringLiteral("Остановить"));
        retry.setObjectName(QStringLiteral("deepSeekRetry"));
        retry.setText(QStringLiteral("Повторить"));
        for (auto *button : {&send, &stop, &retry}) {
            button->setAutoDefault(false);
            button->setDefault(false);
            button->setFocusPolicy(Qt::StrongFocus);
        }
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(24, 20, 24, 20);
        layout->setSpacing(12);
        layout->addWidget(&title);
        layout->addWidget(&transcript, 1);
        layout->addWidget(&status);
        auto *row = new QHBoxLayout;
        row->setSpacing(8);
        row->addWidget(&prompt, 1);
        row->addWidget(&retry);
        row->addWidget(&stop);
        row->addWidget(&send);
        layout->addLayout(row);
        connect(&send, &QPushButton::clicked, this, [this] {
            if (sendAction)
                sendAction();
        });
        connect(&stop, &QPushButton::clicked, this, [this] {
            if (stopAction)
                stopAction();
        });
        connect(&retry, &QPushButton::clicked, this, [this] {
            if (retryAction)
                retryAction();
        });
        connect(&prompt, &QLineEdit::returnPressed, this, [this] {
            if (send.isEnabled() && sendAction)
                sendAction();
        });
        connect(&prompt, &QLineEdit::textChanged, this, [this](const QString &text) {
            refreshButtons();
            if (draftChanged)
                draftChanged(text);
        });
        hide();
        applyTheme();
        refreshButtons();
    }

    void applyTheme()
    {
        title.setFont(t.role("heading"));
        title.setStyleSheet(QStringLiteral("QLabel { color: %1; }").arg(t.ink.name()));
        transcript.setFont(t.role("body"));
        auto tp = transcript.palette();
        tp.setColor(QPalette::Text, t.ink);
        tp.setColor(QPalette::Base, Qt::transparent);
        tp.setColor(QPalette::Highlight, over(t.canvas, t.selected));
        tp.setColor(QPalette::HighlightedText, t.ink);
        transcript.setPalette(tp);
        transcript.setStyleSheet(QStringLiteral(
            "QPlainTextEdit { background: transparent; border: none; color: %1; }"
            " QScrollBar:vertical { background: transparent; width: 8px; margin: 2px; }"
            " QScrollBar::handle:vertical { background: %2; border-radius: 4px; min-height: 24px; }"
            " QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }"
            " QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }")
            .arg(t.ink.name(), over(t.canvas, t.line).name()));
        status.setFont(t.role("caption"));
        status.setStyleSheet(QStringLiteral("QLabel { color: %1; }").arg(t.sub.name()));
        prompt.setFont(t.role("editor"));
        auto pp = prompt.palette();
        pp.setColor(QPalette::Text, t.ink);
        pp.setColor(QPalette::PlaceholderText, t.sub);
        pp.setColor(QPalette::Highlight, over(t.canvas, t.selected));
        pp.setColor(QPalette::HighlightedText, t.ink);
        prompt.setPalette(pp);
        const auto field = t.tokens["plasmaField"].toObject();
        const auto fieldFill = over(t.canvas, alpha(QColor(field["fill"].toString()),
                                                   field["base"].toDouble(.18)));
        const auto border = over(t.canvas, t.line);
        prompt.setStyleSheet(QStringLiteral(
            "QLineEdit { background: %1; color: %2; border: 1px solid %3; border-radius: %4px;"
            " padding: 8px 12px; selection-background-color: %5; selection-color: %6; }"
            " QLineEdit:focus { border-color: %7; }")
            .arg(fieldFill.name(), t.ink.name(), border.name())
            .arg(t.field).arg(over(t.canvas, t.selected).name(), t.ink.name(), t.focus.name()));
        const auto buttons = t.tokens["button"].toObject();
        const auto primary = buttons["primary"].toObject();
        const auto secondary = buttons["secondary"].toObject();
        const auto disabled = buttons["disabled"].toObject();
        const auto primaryAlpha = primary["alpha"].toArray().at(1).toDouble(.86);
        const auto secondaryAlpha = secondary["alpha"].toArray().at(1).toDouble(.175);
        const auto disabledAlpha = disabled["alpha"].toArray().at(1).toDouble(.055);
        const auto primaryBg = over(t.canvas, alpha(QColor(primary["paint"].toString()), primaryAlpha));
        const auto primaryInk = QColor(primary["ink"].toString());
        const auto secondaryBg = over(t.canvas, alpha(QColor(secondary["paint"].toString()), secondaryAlpha));
        const auto secondaryInk = QColor(secondary["ink"].toString(t.ink.name()));
        const auto disabledBg = over(t.canvas, alpha(QColor(disabled["paint"].toString()), disabledAlpha));
        auto disabledInk = QColor(disabled["ink"].toString(t.ink.name()));
        disabledInk.setAlphaF(disabled["inkAlpha"].toDouble(.56));
        const auto buttonStyle = [&](const QColor &bg, const QColor &ink) {
            return QStringLiteral(
                "QPushButton { background: %1; color: %2; border: 1px solid transparent; border-radius: %3px;"
                " padding: 7px 14px; }"
                " QPushButton:hover { background: %4; }"
                " QPushButton:pressed { background: %5; }"
                " QPushButton:disabled { background: %6; color: %7; }"
                " QPushButton:focus { border-color: %8; }")
                .arg(bg.name(), ink.name()).arg(t.item)
                .arg(over(bg, QColor(255, 255, 255, t.light ? 14 : 18)).name())
                .arg(over(bg, QColor(0, 0, 0, 22)).name())
                .arg(disabledBg.name(), cssColor(disabledInk), t.focus.name());
        };
        send.setFont(t.role("action"));
        stop.setFont(t.role("action"));
        retry.setFont(t.role("action"));
        send.setStyleSheet(buttonStyle(primaryBg, primaryInk));
        stop.setStyleSheet(buttonStyle(secondaryBg, secondaryInk));
        retry.setStyleSheet(buttonStyle(secondaryBg, secondaryInk));
        update();
    }

    void updateFrom(const Chat &chat)
    {
        const QString text = chat.transcript();
        if (transcript.toPlainText() != text) {
            transcript.setPlainText(text);
            transcript.verticalScrollBar()->setValue(transcript.verticalScrollBar()->maximum());
        }
        status.setText(chat.statusText());
        busyState = chat.busy();
        canRetryState = chat.canRetry();
        refreshButtons();
    }
    void setBusy(bool busy)
    {
        busyState = busy;
        canRetryState = false;
        refreshButtons();
    }
    void clearPrompt() { prompt.clear(); }
    void setPromptDraft(const QString &text)
    {
        const QSignalBlocker blocker(prompt);
        prompt.setText(text);
        refreshButtons();
    }
    void focusPrompt()
    {
        prompt.setFocus(Qt::OtherFocusReason);
        prompt.setCursorPosition(prompt.text().size());
    }
    QString promptText() const { return prompt.text(); }

  protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.fillRect(rect(), t.canvas);
    }
    void resizeEvent(QResizeEvent *event) override
    {
        QWidget::resizeEvent(event);
        if (t.canvasRadius > 0)
            setMask(FocusCanvas::input(size(), t.canvasRadius));
        else
            clearMask();
    }
};

} // namespace DeepSeekFocus
