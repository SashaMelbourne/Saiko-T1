// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "glass.h"
#include "omnibox.h"
#include "start-field.h"
#include "typed-sites.h"
#include "google-source.h"
#include "google-consent.h"
#include "deepseek.h"
#include <QAccessible>
#include <QInputMethodEvent>
#include <QFocusFrame>
#include <QtQuickWidgets/QQuickWidget>
#include <QtQuick/QQuickWindow>
#include <QtWebEngineWidgets/QWebEngineView>
#include "../canvas_gpu.h"
#include "navigationcue.h"
#include <QtCore/QDataStream>
#include <QtCore/QElapsedTimer>
#include <QtCore/QPointer>
#include <QtWidgets/QLabel>
#include <QtWebEngineWidgets/QWebEngineView>
#include <QtWebEngineCore/QWebEngineCertificateError>
#include <QtWebEngineCore/QWebEngineDownloadRequest>
#include <QtWebEngineCore/QWebEngineFileSystemAccessRequest>
#include <QtWebEngineCore/QWebEngineHistory>
#include <QtWebEngineCore/QWebEngineLoadingInfo>
#include <QtWebEngineCore/QWebEngineNavigationRequest>
#include <QtWebEngineCore/QWebEngineNewWindowRequest>
#include <QtWebEngineCore/QWebEnginePermission>
#include <QtWebEngineCore/QWebEngineProfile>
#include <QtWebEngineCore/QWebEngineSettings>
#include <QtWebEngineCore/QWebEngineUrlRequestInterceptor>
#ifdef SAIKO_PREVIEW
#include "downloads.h"
#endif

namespace WebTrial {
inline bool allowed(const QUrl &u) {
    return u.isValid() && (u.scheme() == "http" || u.scheme() == "https") && !u.host().isEmpty() &&
           u.userInfo().isEmpty() && !u.authority().contains('@');
}
inline QUrl parse(QString text) {
    text = text.trimmed();
    if (text.isEmpty() || text.contains(QRegularExpression(R"([\x00-\x20\\])")))
        return {};
    if (!text.contains("://"))
        text.prepend("https://");
    QUrl url(text, QUrl::StrictMode);
    return allowed(url) ? url : QUrl();
}
inline QString full(const QUrl &u) {
    return u.toString(QUrl::FullyEncoded);
}
inline QString cleaned(QString s) {
    static const QRegularExpression control(R"([\p{Cc}\p{Cf}])");
    return s.left(150).remove(control).simplified();
}

// Test runs additionally restrict subresources to their single fixture origin.
// This interceptor has no UI access and can be called from WebEngine's IO thread.
struct RequestPolicy final : QWebEngineUrlRequestInterceptor {
    const QUrl origin;
    explicit RequestPolicy(QUrl restricted) : origin(restricted) {}
    void interceptRequest(QWebEngineUrlRequestInfo &info) override {
        const auto u = info.requestUrl();
        if (origin.isValid()) {
            info.block(!allowed(u) || origin.scheme() != u.scheme() || origin.authority() != u.authority() ||
                       info.requestMethod() != "GET");
        } else if (!allowed(u) && u.scheme() != "data" && u.scheme() != "blob" && u.scheme() != "about")
            info.block(true);
    }
};
class Document final : public QWebEnginePage {
  public:
    using QWebEnginePage::QWebEnginePage;
    bool acceptNavigationRequest(const QUrl &url, NavigationType, bool main) override {
        return allowed(url) || (!main && url == QUrl("about:blank"));
    }
    QStringList chooseFiles(FileSelectionMode, const QStringList &, const QStringList &) override {
        return {};
    }
    void javaScriptAlert(const QUrl &, const QString &) override {}
    bool javaScriptConfirm(const QUrl &, const QString &) override { return false; }
    bool javaScriptPrompt(const QUrl &, const QString &, const QString &, QString *) override {
        return false;
    }
    void javaScriptConsoleMessage(JavaScriptConsoleMessageLevel, const QString &, int,
                                  const QString &) override {}
};
struct Surface {
    QWebEngineView *view = nullptr;
    QUrl pending, failed, typedTarget;
    bool typedStarted=false;
    Typed::RootInput rootInput;
    Typed::RootInput waitingForCleanRoot;
    std::weak_ptr<Typed::SiteMark> loadedMark;
    int opener = 0;
    FocusCanvas::Clip clip;
    NavigationCue cue;
    bool waiting = false, armed = false;
    quint64 generation = 0;
    QUrl presentedOrigin;
    int previousEntry = -1;
    QDateTime previousVisit;
    bool returnQueued = false;
    QMetaObject::Connection frameConnection;
    QString error;
    QWebEnginePage *doc() const { return view->page(); }
    QWebEngineHistory *history() const { return view->history(); }
};

// Paint only the narrow outside border. The compositor gets rectangular web
// buffers, while the radius is rasterized with antialiasing at the actual DPR.
class FrameEdge final : public QWidget {
    Theme &theme;
    const bool &shared;
    QRect content;
    QWidget blocked{parentWidget()};
    int radius = 0;

  public:
    FrameEdge(QWidget *owner, Theme &t, const bool &windowMaterial) : QWidget(owner), theme(t), shared(windowMaterial) {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        blocked.setAttribute(Qt::WA_NoSystemBackground);
        blocked.setFocusPolicy(Qt::NoFocus);
        blocked.hide();
        hide();
    }
    void hideEvent(QHideEvent *) override { blocked.hide(); }
    void align(QRect viewport) {
        // The GL texture remains rectangular in logical coordinates.
        // Consume presses on just the discarded arcs. Masking the view
        // itself would also quantise antialiasing to whole logical pixels.
        if (viewport != content || theme.canvasRadius != radius) {
            radius=theme.canvasRadius;
            blocked.setGeometry(viewport);
            const auto outside=QRegion(blocked.rect())-FocusCanvas::input(viewport.size(),radius);
            if (!outside.isEmpty()) blocked.setMask(outside);
            else blocked.clearMask();
        }
        blocked.setVisible(!blocked.mask().isEmpty());
        if (content != viewport || geometry() != parentWidget()->rect()) {
            content = viewport;
            setGeometry(parentWidget()->rect());
            int inset = theme.canvasRadius + 3;
            setMask(QRegion(content.adjusted(-2, 0, 2, 2)) -
                    QRegion(content.adjusted(inset, inset, -inset, -inset)));
        }
        show();
        update();
    }
    void paintEvent(QPaintEvent *) override {
        const auto d = devicePixelRatioF();
        // Match Qt's device-pixel origin and texture size separately.
        const qreal left = qRound(content.left()*d)/d, top = qRound(content.top()*d)/d;
        const qreal right = left+FocusCanvas::extent(content.left(),content.width(),d)/d;
        const qreal bottom = top+FocusCanvas::extent(content.top(),content.height(),d)/d;
        QPainterPath edge;
        edge.addRect(QRectF(rect()));
        edge.addPath(FocusCanvas::outline({left,top,right-left,bottom-top},theme.canvasRadius));
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        if (shared) {
            p.setCompositionMode(QPainter::CompositionMode_Source);
            p.fillPath(edge, theme.windowSurface);
        } else {
            p.fillPath(edge, theme.base);
        }
    }
};
class Window final : public Browser {
  public:
    std::function<void(int,QWebEnginePage*)> observeDocument;
    std::function<void()> observeMaterial;
    NativeGlass optics{*this};
    QWebEngineProfile &profile;
    QHash<int, Surface> surfaces;
    QHash<int, QByteArray> saved;
    FrameEdge frame{this, t, sharedChrome};
    StartField landing{this,t};
    int landingOwner=0;
    // Embedded under the trusted start field. No top-level popup on a blank tab.
    Sheet matches{this,t,art};
    Typed::Index sites;
    bool composing=false;
    static constexpr int historyRow=Choice::history;
    // Never derive an outbound query from the page, the clipboard or a
    // suggestion. Track the origin of each edit, not just its final characters.
    Remote::Source google;
    Remote::Consent googleConsent;
    static constexpr int suggestionRow=Choice::google;
    static constexpr int deepSeekRow=Choice::deepseek;
    QPointer<DeepSeekProvider> deepseek;
    DeepSeekFocus::Panel answerPanel{this, t};
    QHash<int, DeepSeekFocus::Chat> answers;
    int answerPanelTab = 0;
    int answerActiveTab = 0;
    QString answerActiveId;
    QPointer<QLineEdit> remoteReview,typedByUser,predictedLine;
    QString typedPhrase,prediction;
    quint64 editSerial=0;
    struct PausedCompletion {
        QLineEdit *field=nullptr;
        int owner=0, first=0, row=-1, target=-1;
        QString text, selected, hint;
        QStringList results;
    } paused;
    bool holdingAddress() const override { return paused.field!=nullptr; }
    void resetPrediction() {
        ++editSerial;
        prediction.clear();
        predictedLine.clear();
    }
    void cancelPhrase() {
        paused={};
        google.cancel();
        resetPrediction();
        typedPhrase.clear();
        typedByUser.clear();
        remoteReview.clear();
    }
    bool deepSeekBusy() const { return !answerActiveId.isEmpty(); }
    DeepSeekFocus::Chat *currentAnswer() {
        auto it = answers.find(state.current().id);
        return it == answers.end() ? nullptr : &it.value();
    }
    QString nextDeepSeekRequestId() {
        if (deepseek)
            return deepseek->newRequestId();
        static quint64 localCounter = 0;
        return QStringLiteral("local-deepseek-%1").arg(++localCounter);
    }
    QString deepSeekFailureCode() {
        if (deepseek && !deepseek->ready())
            return QStringLiteral("auth");
        return QStringLiteral("unavailable");
    }
    void cancelDeepSeekSilent() {
        if (answerActiveId.isEmpty())
            return;
        const QString id = std::exchange(answerActiveId, QString());
        const int tab = std::exchange(answerActiveTab, 0);
        auto it = answers.find(tab);
        if (it != answers.end())
            it.value().stop();
        if (deepseek)
            deepseek->cancel(id);
    }
    void stopDeepSeek() {
        if (answerActiveId.isEmpty())
            return;
        const int tab = answerActiveTab;
        cancelDeepSeekSilent();
        if (state.current().id == tab)
            refreshAnswerPanel();
    }
    void clearAnswerForTab(int id) {
        if (answerActiveTab == id)
            cancelDeepSeekSilent();
        answers.remove(id);
        if (state.current().id == id)
            refreshAnswerPanel();
    }
    void attachDeepSeek(DeepSeekProvider *provider) {
        if (deepseek.data() == provider) {
            refreshAnswerPanel();
            return;
        }
        cancelDeepSeekSilent();
        if (deepseek)
            disconnect(deepseek, nullptr, this, nullptr);
        deepseek = provider;
        if (!provider) {
            refreshAnswerPanel();
            return;
        }
        connect(provider, &QObject::destroyed, this, [this, provider] {
            if (deepseek.data() && deepseek.data() != provider)
                return;
            deepseek = nullptr;
            if (!answerActiveId.isEmpty()) {
                const int tab = std::exchange(answerActiveTab, 0);
                answerActiveId.clear();
                auto it = answers.find(tab);
                if (it != answers.end())
                    it.value().stop();
                if (state.current().id == tab)
                    refreshAnswerPanel();
            } else {
                refreshAnswerPanel();
            }
        });
        connect(provider, &DeepSeekProvider::chunk, this,
                [this](const QString &id, const QString &text) { onDeepSeekChunk(id, text); });
        connect(provider, &DeepSeekProvider::completed, this,
                [this](const QString &id) { onDeepSeekCompleted(id); });
        connect(provider, &DeepSeekProvider::failed, this,
                [this](const QString &id, const QString &code) { onDeepSeekFailed(id, code); });
        connect(provider, &DeepSeekProvider::readyChanged, this, [this, provider] {
            if (deepseek.data() != provider)
                return;
            if (!provider->ready() && deepSeekBusy())
                stopDeepSeek();
            else
                refreshAnswerPanel();
        });
        refreshAnswerPanel();
    }
    void onDeepSeekChunk(const QString &id, const QString &text) {
        if (id.isEmpty() || id != answerActiveId)
            return;
        auto it = answers.find(answerActiveTab);
        if (it == answers.end() || !it.value().acceptChunk(id, text))
            return;
        if (state.current().id == answerActiveTab)
            refreshAnswerPanel();
    }
    void onDeepSeekCompleted(const QString &id) {
        if (id.isEmpty() || id != answerActiveId)
            return;
        const int tab = answerActiveTab;
        const QString active = std::exchange(answerActiveId, QString());
        answerActiveTab = 0;
        auto it = answers.find(tab);
        if (it == answers.end())
            return;
        it.value().acceptCompleted(active);
        if (state.current().id == tab)
            refreshAnswerPanel();
    }
    void onDeepSeekFailed(const QString &id, const QString &code) {
        if (id.isEmpty() || id != answerActiveId)
            return;
        const int tab = answerActiveTab;
        const QString active = std::exchange(answerActiveId, QString());
        answerActiveTab = 0;
        auto it = answers.find(tab);
        if (it == answers.end())
            return;
        it.value().acceptFailed(active, code);
        if (state.current().id == tab)
            refreshAnswerPanel();
    }
    void appendDeepSeek(Sheet &list, const QString &needle, bool center) {
        const QString prompt = needle.trimmed();
        if (!DeepSeekFocus::isQuestionLike(prompt))
            return;
        const bool busy = deepSeekBusy();
        const int owner = state.current().id;
        list.items.append({QStringLiteral("Спросить DeepSeek"),
                           busy ? QStringLiteral("Уже отвечает")
                                : QStringLiteral("Только текст вопроса"),
                           [this, center, owner, prompt] {
                               QLineEdit *input = center
                                   ? static_cast<QLineEdit *>(&landing) : &edit;
                               if (!input->isVisible() || !input->hasFocus() ||
                                   state.current().id != owner ||
                                   input->text().trimmed() != prompt)
                                   return;
                               askDeepSeek(prompt, center, owner);
                           },
                           blank, deepSeekRow, QStringLiteral("edit-find"), !busy});
    }
    void askDeepSeek(const QString &raw, bool center, int owner) {
        const QString prompt = raw.trimmed();
        if (prompt.isEmpty() || !DeepSeekFocus::isQuestionLike(prompt) ||
            state.current().id != owner)
            return;
        if (deepSeekBusy()) {
            message(QStringLiteral("DeepSeek уже отвечает"));
            return;
        }
        if (prompt.toUtf8().size() > DeepSeekProvider::kMaxPromptBytes) {
            message(QStringLiteral("Слишком длинный запрос для DeepSeek"));
            return;
        }
        QLineEdit *input = center ? static_cast<QLineEdit *>(&landing) : &edit;
        if (!input->isVisible() || !input->hasFocus() ||
            input->text().trimmed() != prompt)
            return;
        cancelPhrase();
        matches.dismiss();
        dismiss();
        if (center) {
            landing.clear();
            drafts.remove(owner);
        }
        const bool reuseBlank = page().site == Blank && !surface();
        int tabId = state.current().id;
        if (!reuseBlank) {
            beforeTabChange();
            state.open();
            tabId = state.current().id;
        }
        auto &tab = state.tabs[state.index(tabId)];
        tab.history = {Page{Answer, QString(), QStringLiteral("DeepSeek"), {}, {}, {}}};
        tab.pos = 0;
        answers.remove(tabId);
        answers.insert(tabId, DeepSeekFocus::Chat{});
        auto &chat = answers[tabId];
        const QString id = nextDeepSeekRequestId();
        if (!chat.begin(prompt, id))
            return;
        answerActiveTab = tabId;
        answerActiveId = id;
        layoutChrome();
        refreshAnswerPanel();
        focusPage();
        if (!deepseek) {
            onDeepSeekFailed(id, deepSeekFailureCode());
        } else {
            const bool accepted = deepseek->submit(id, chat.prompt, chat.historyPayload());
            if (!accepted && answerActiveId == id)
                onDeepSeekFailed(id, deepSeekFailureCode());
        }
        refreshAnswerPanel();
    }
    void sendAnswerPrompt() {
        const int tab = state.current().id;
        if (page().site != Answer || deepSeekBusy())
            return;
        auto it = answers.find(tab);
        if (it == answers.end())
            return;
        const QString prompt = answerPanel.promptText().trimmed();
        if (prompt.isEmpty())
            return;
        if (prompt.toUtf8().size() > DeepSeekProvider::kMaxPromptBytes) {
            message(QStringLiteral("Слишком длинный запрос для DeepSeek"));
            return;
        }
        const QString id = nextDeepSeekRequestId();
        if (!it.value().begin(prompt, id))
            return;
        answerActiveTab = tab;
        answerActiveId = id;
        answerPanel.clearPrompt();
        refreshAnswerPanel();
        if (!deepseek) {
            onDeepSeekFailed(id, deepSeekFailureCode());
        } else {
            const bool accepted = deepseek->submit(id, it.value().prompt,
                                                   it.value().historyPayload());
            if (!accepted && answerActiveId == id)
                onDeepSeekFailed(id, deepSeekFailureCode());
        }
        answerPanel.focusPrompt();
        refreshAnswerPanel();
    }
    void retryAnswerPrompt() {
        const int tab = state.current().id;
        if (page().site != Answer || deepSeekBusy())
            return;
        auto it = answers.find(tab);
        if (it == answers.end())
            return;
        const QString id = nextDeepSeekRequestId();
        if (!it.value().prepareRetry(id))
            return;
        answerActiveTab = tab;
        answerActiveId = id;
        refreshAnswerPanel();
        if (!deepseek) {
            onDeepSeekFailed(id, deepSeekFailureCode());
        } else {
            const bool accepted = deepseek->submit(id, it.value().prompt,
                                                   it.value().historyPayload());
            if (!accepted && answerActiveId == id)
                onDeepSeekFailed(id, deepSeekFailureCode());
        }
        answerPanel.focusPrompt();
        refreshAnswerPanel();
    }
    void refreshAnswerPanel() {
        const int tab = state.current().id;
        const bool isAnswer = page().site == Answer && answers.contains(tab) && !surface();
        if (!isAnswer) {
            if (answerPanelTab != 0) {
                answerPanelTab = 0;
                answerPanel.clearPrompt();
            }
            answerPanel.hide();
            return;
        }
        if (answerPanelTab != tab) {
            answerPanelTab = tab;
            answerPanel.setPromptDraft(answers.value(tab).draft);
        }
        const auto chat = answers.value(tab);
        const bool wasVisible = answerPanel.isVisible();
        answerPanel.updateFrom(chat);
        answerPanel.setGeometry(view);
        answerPanel.setMask(t.canvasRadius > 0
                                ? FocusCanvas::input(view.size(), t.canvasRadius)
                                : QRegion());
        answerPanel.show();
        if (!wasVisible && !sheet.isVisible() && !edit.isVisible() && !landing.isVisible())
            answerPanel.raise();
    }
    void beforeTabChange() override { stopDeepSeek(); }
    void expectEdit(QLineEdit &input, const QString &addition, bool backspace=false, bool del=false) {
        if (!google.enabled() || input.text().size()>1024 || addition.size()>68) return;
        const int length=input.text().size(), n=input.selectionLength();
        const int pos=n ? input.selectionStart() : input.cursorPosition();
        const bool start=length==0 || n==length;
        if (!start && (typedByUser!=&input || input.text()!=typedPhrase)) return;
        if (addition.isEmpty() && !backspace && !del) return;
        // A pasted/injected/committed programmatic value will not match a
        // physical edit prediction. Never append to an untrusted base string.
        if (backspace && !n && !pos) return;
        if (del && !n && pos==length) return;
        const int first=pos-int(backspace && !n);
        const int remove=n ? n : int(backspace || del);
        const auto next=start ? addition : QString(typedPhrase).replace(first,remove,addition);
        static const QRegularExpression phrase(QStringLiteral(R"(\A[A-Za-zА-Яа-яЁё ]{0,68}\z)"));
        if (!phrase.match(next).hasMatch()) return;
        predictedLine=&input;
        prediction=next;
        QTimer::singleShot(0,this,[this,serial=editSerial]{
            if (serial==editSerial) resetPrediction();
        });
    }
    // Keep an existing list only for the same editor, tab and unchanged text.
    // The start list is a child. The Ctrl+L tooltip must not float above
    // another application. Retain its labels, never stale actions or a timer.
    void pauseCompletion() {
        if (holdingAddress() || composing || remoteReview || QApplication::activeModalWidget()) return;
        const bool center=emptyGlass() && !sheet.isVisible() && !edit.isVisible();
        QLineEdit *input=center?static_cast<QLineEdit *>(&landing):&edit;
        auto &list=center?matches:sheet;
        if (!input->isVisible() || !input->isEnabled() || focusWidget()!=input ||
            input->text().isEmpty() || input->text().trimmed().startsWith('>') ||
            (center && landingOwner!=state.current().id) ||
            (!center && list.kind!=Sheet::Address)) return;
        google.cancel();
        resetPrediction();
        paused.field=input;
        paused.owner=state.current().id;
        paused.text=input->text();
        paused.first=list.first;
        if (center) return;
        if (list.row>=0 && list.row<list.items.size()) {
            const auto &hit=list.items.at(list.row);
            paused.row=list.row;
            paused.target=hit.tab;
            paused.selected=hit.text;
            paused.hint=hit.hint;
        }
        for (const auto &hit:std::as_const(list.items))
            if (hit.tab==suggestionRow) paused.results.append(hit.text);
        sheet.dismiss();
    }
    void resumeCompletion() {
        if (!holdingAddress() || !isActiveWindow()) return;
        auto old=std::exchange(paused,{});
        auto *input=old.field;
        const bool center=input==&landing;
        if (!input->hasFocus() || !input->isVisible() || !input->isEnabled() ||
            input->text()!=old.text || old.owner!=state.current().id || composing ||
            QApplication::activeModalWidget() || sheet.isVisible() ||
            (center && (!emptyGlass() || landingOwner!=old.owner))) {
            cancelPhrase();
            if (center) matches.dismiss();
            else if (edit.isVisible() && !sheet.isVisible()) dismiss();
            return;
        }
        auto &list=center?matches:sheet;
        if (!center) {
            suggest();
            appendGoogle(input,old.owner,old.text,old.results);
            // Alt+Tab restores an existing list without another entrance.
            list.finishExpansion();
            // A background tab may have closed or navigated in the meantime.
            if (old.row>=0) {
                list.row=-1;
                for (int i=0;i<list.items.size();++i) {
                    const auto &item=list.items.at(i);
                    if (item.tab==old.target && item.text==old.selected && item.hint==old.hint) {
                        list.row=i;
                        break;
                    }
                }
            }
        }
        if (list.isVisible()) {
            list.first=qBound(0,old.first,qMax(0,int(list.items.size())-list.count));
            list.update();
        }
    }
    void guardInput(QWidget *widget, QEvent *ev) {
        const auto type=ev->type();
        const bool inEditor=widget==&landing || widget==&edit;
        if ((type==QEvent::WindowDeactivate && (widget==this || inEditor)) ||
            (type==QEvent::FocusOut && inEditor &&
              (static_cast<QFocusEvent *>(ev)->reason()==Qt::ActiveWindowFocusReason || !isActiveWindow()))) {
            pauseCompletion();
            if (holdingAddress()) return;
        }
        if (holdingAddress() && ((widget==this && type==QEvent::WindowActivate) ||
                                (widget==paused.field && type==QEvent::FocusIn)))
            QTimer::singleShot(0,this,[this]{resumeCompletion();});
        if ((type==QEvent::WindowDeactivate && (widget==this || inEditor)) ||
            (inEditor && (type==QEvent::FocusOut || type==QEvent::Hide)) ||
            (type==QEvent::Hide && widget==this)) {
            cancelPhrase();
            return;
        }
        if (type==QEvent::MouseButtonPress || type==QEvent::TouchBegin || type==QEvent::Wheel ||
            type==QEvent::Drop || type==QEvent::ContextMenu) {
            google.cancel();
            resetPrediction();
            if (widget!=&matches && widget!=&sheet) remoteReview.clear();
            return;
        }
        if (!inEditor || !(type==QEvent::KeyPress || type==QEvent::InputMethod)) return;
        auto &input=widget==&edit?edit:static_cast<QLineEdit &>(landing);
        google.cancel();
        resetPrediction();
        if (!input.hasFocus()) return;
        if (type==QEvent::InputMethod) {
            auto *ime=static_cast<QInputMethodEvent*>(ev);
            if (!ime->commitString().isEmpty()) remoteReview.clear();
            if (ev->spontaneous() && ime->preeditString().isEmpty() && !ime->replacementStart() &&
                !ime->replacementLength()) expectEdit(input,ime->commitString());
            return;
        }
        auto *key=static_cast<QKeyEvent*>(ev);
        if (key->key()==Qt::Key_Escape || key->key()==Qt::Key_Backspace || key->key()==Qt::Key_Delete ||
            (!key->text().isEmpty() && key->text().at(0).isPrint())) remoteReview.clear();
        if (composing || !ev->spontaneous() ||
            (key->modifiers() & ~(Qt::ShiftModifier|Qt::KeypadModifier))) return;
        if (key->key()==Qt::Key_Backspace || key->key()==Qt::Key_Delete)
            expectEdit(input,{},key->key()==Qt::Key_Backspace,key->key()==Qt::Key_Delete);
        else if (!key->text().isEmpty() && key->text().size()==1)
            expectEdit(input,key->text());
    }
    bool ownsQuery(QLineEdit *input,int id,const QString &raw) {
        if (!google.enabled() || !input || !input->isVisible() || !input->isEnabled() ||
            !input->hasFocus() || !isActiveWindow() || composing || profile.isOffTheRecord() ||
            QApplication::activeModalWidget() || state.current().id!=id || typedByUser!=input ||
            input->text()!=raw || typedPhrase!=raw || input->hasSelectedText()) return false;
        if (input==&landing) return emptyGlass() && landingOwner==id && !sheet.isVisible() && !edit.isVisible();
        return input==&edit && sheet.isVisible() && sheet.kind==Sheet::Address;
    }
    void onEdit(QLineEdit &input) {
        paused={};
        google.cancel();
        if (remoteReview) remoteReview.clear();
        if (!google.enabled() || predictedLine!=&input || input.text()!=prediction) {
            cancelPhrase();
            return;
        }
        typedByUser=&input;
        typedPhrase=prediction;
        resetPrediction();
        if (!Remote::query(typedPhrase)) return;
        const int owner=state.current().id;
        const auto raw=typedPhrase;
        QPointer<QLineEdit> field=&input;
        const auto valid=[this,field,owner,raw]{return ownsQuery(field.data(),owner,raw);};
        google.schedule(raw,valid,[this,field,owner,raw](const QStringList &options){
            appendGoogle(field,owner,raw,options);
        });
    }
    void appendGoogle(QPointer<QLineEdit> input,int owner,const QString &raw,const QStringList &options) {
        const auto valid=[this,input,owner,raw]{return ownsQuery(input.data(),owner,raw);};
        if (options.isEmpty() || !valid()) return;
        const bool center=input==&landing;
        auto &list=center ? matches:sheet;
        if (list.isVisible() && (list.first || list.hovered>=0 || list.row>(center?-1:0))) return;
        // Keep the explicit DeepSeek row outside the normal suggestion
        // limits so Google results keep their original order and capacity.
        Choice deepSeekChoice;
        bool hasDeepSeek = false;
        for (int i=0;i<list.items.size();++i) {
            if (list.items.at(i).tab==Choice::deepseek) {
                deepSeekChoice=list.items.takeAt(i);
                hasDeepSeek=true;
                break;
            }
        }
        const int limit=center?5:8;
        // Make room for search results only once the service actually replies.
        // Never displace a selected, hovered or scrolled local result.
        const int keep=limit-qMin(2,int(options.size()));
        while (list.items.size()>keep && list.items.last().tab==historyRow) list.items.removeLast();
        const int before=list.items.size();
        for (const auto &option:options) {
            if (list.items.size()>=limit) break;
            if (!Remote::usable(raw,option)) continue;
            list.items.append({option,"Google",[this,raw,option,valid]{
                if (!valid() || !Remote::usable(raw,option)) return;
                cancelPhrase();
                matches.dismiss();
                submitText(option);
            },blank,suggestionRow,"edit-find"});
        }
        if (hasDeepSeek) list.items.append(deepSeekChoice);
        if (list.items.size()==before+(hasDeepSeek?1:0)) return;
        if (center) alignMatches();
        else expandAddress({},sheet.row);
    }
    void attachProvider(const QString &root) {
        if (profile.isOffTheRecord()) return;
        googleConsent.attach(root);
        google.enable(googleConsent.remembered());
    }
    enum class ProviderMode { Local, Session, Always };
    void toggleProvider(ProviderMode mode) {
        cancelPhrase();
        google.enable(false);
        dismiss();
        matches.dismiss();
        landing.clear();
        if (mode==ProviderMode::Local) {
            message(googleConsent.forget() ? "Подсказки Google выключены"
                                           : "Google выключен до выхода. Не удалось забыть выбор");
            return;
        }
        if (profile.isOffTheRecord()) return;
        const bool permanent=mode==ProviderMode::Always;
        if (permanent && !googleConsent.remember()) {
            message(googleConsent.remembered() ? "Проверьте сохранённое разрешение Google"
                                               : "Не удалось сохранить выбор. Подсказки Google выключены");
            return;
        }
        google.enable(true);
        message(permanent?"Подсказки Google включены. Выбор сохранён":"Подсказки Google включены до выхода");
    }
    bool providerReview(Sheet &list) {
        const bool center=&list==&matches;
        QLineEdit *input=center?static_cast<QLineEdit*>(&landing):&edit;
        if (remoteReview!=input || google.enabled()) return false;
        list.items.append({"Только локальные подсказки","Отмена",[this]{
            cancelPhrase();
            matches.dismiss();
            dismiss();
            landing.clear();
        },blank,-1,"go-previous"});
        const auto choose=[this,center](ProviderMode mode){
            QLineEdit *line=center?static_cast<QLineEdit*>(&landing):&edit;
            if (remoteReview==line && isActiveWindow() && line->hasFocus() &&
                line->isVisible() && line->text().trimmed().startsWith('>') &&
                !QApplication::activeModalWidget() && !google.enabled()) toggleProvider(mode);
        };
        list.items.append({"Отправлять ввод в Google","До выхода",
                           [choose]{choose(ProviderMode::Session);},blank,-1,"edit-find"});
        if (googleConsent.available())
            list.items.append({"Всегда отправлять ввод в Google","Запомнить выбор",
                               [choose]{choose(ProviderMode::Always);},blank,-1,"edit-find"});
        return true;
    }
    void openSuggestionChoices() override {
        dismiss();
        // Let the menu release its Wayland grab before focusing the editor.
        QTimer::singleShot(0,this,[this]{
            if (!isActiveWindow() || QApplication::activeModalWidget()) return;
            startEdit();
            if (emptyGlass()) {
                landing.setText(">");
                landing.end(false);
                suggestLanding();
            } else {
                edit.setText(">");
                edit.end(false);
                suggest();
            }
        });
    }
    void providerCommand(Sheet &list,const QString &needle) {
        if (profile.isOffTheRecord()) return;
        const bool center=&list==&matches;
        const bool saved=googleConsent.remembered();
        const auto title=google.enabled()?QStringLiteral("Отключить подсказки Google"):
                         saved?QStringLiteral("Забыть разрешение Google"):QStringLiteral("Подсказки Google…");
        if (!title.contains(needle,Qt::CaseInsensitive)) return;
        list.items.append({title,saved?"Забыть выбор":google.enabled()?"До выхода":"Выкл.",[this,center]{
            if (google.enabled() || googleConsent.remembered()) { toggleProvider(ProviderMode::Local);return; }
            cancelPhrase();
            remoteReview=center?static_cast<QLineEdit*>(&landing):&edit;
            if (center) suggestLanding(); else suggest();
        },blank,-1,"edit-find"});
    }


    // The address sheet is in the widget backing store, while its matching
    // cutout lives in the Quick texture. Coalesce only the paint request
    // until the local scene has submitted that mask, including on Escape.
    // Never block the event loop, the editor, or wait for a web page load.
    QRect maskRect;
    QTimer maskDeadline;
    QMetaObject::Connection maskReady;
    bool deferredPaint=false;
    void submitMask() {
        maskDeadline.stop();
        disconnect(maskReady);
        if (std::exchange(deferredPaint,false))
            QCoreApplication::postEvent(this,new QEvent(QEvent::UpdateRequest),Qt::LowEventPriority);
    }
    bool event(QEvent *e) override {
        if (e->type()==QEvent::UpdateRequest && maskDeadline.isActive()) {
            deferredPaint=true;
            return true;
        }
        return Browser::event(e);
    }
    void bindCompletion() {
        maskDeadline.setSingleShot(true);
        maskDeadline.setTimerType(Qt::PreciseTimer);
        connect(&maskDeadline,&QTimer::timeout,this,&Window::submitMask);
        sheet.syncInput=[this] {
            if (edit.isVisible()) edit.raise();
            sheet.windowBehind=sharedChrome && !isFullScreen();
            if (auto *s=surface()) syncCanvas(*s);
            optics.sync();
            update(field);
        };
        matches.embedded=true;
        // Don't let Qt focus the parent window (and dismiss the match list)
        // between a mouse press and its delivery to a focusless child.
        matches.setFocusPolicy(Qt::ClickFocus);
        matches.setFocusProxy(&landing);
        matches.setObjectName("localSuggestions");
        matches.setAccessibleName("Вкладки и недавние адреса");
        for (auto *line:{static_cast<QLineEdit *>(&landing),&edit}) {
            line->setAccessibleDescription(line->accessibleDescription()+
                " Стрелки выбирают подсказку. Tab подставляет адрес. Shift+Delete забывает сохранённый сайт.");
        }
        completionInput=[this](QWidget *w,QEvent *e){return localInput(w,e);};
        connect(&landing,&QLineEdit::textEdited,this,[this]{onEdit(landing);suggestLanding();});
        connect(&edit,&QLineEdit::textEdited,this,[this]{onEdit(edit);});
        for (auto *line:{static_cast<QLineEdit *>(&landing),&edit}) {
            line->setAccessibleDescription(line->accessibleDescription()+
                " Введите знак больше, чтобы выбрать хранение адресов или подсказки Google.");
            connect(line,&QLineEdit::textChanged,this,[this,line]{
                if (paused.field==line && line->text()!=paused.text) cancelPhrase();
                if (typedByUser==line && line->text()!=typedPhrase &&
                    (predictedLine!=line || line->text()!=prediction)) cancelPhrase();
            });
        }
    }
    void cancelLocalWrites(const QUrl &url={}) {
        for (auto &s:surfaces) {
            if (url.isEmpty() || url==s.waitingForCleanRoot.entered) s.waitingForCleanRoot={};
            if (!url.isEmpty() && url!=s.typedTarget) continue;
            s.rootInput={};
            s.typedTarget=QUrl();
            s.typedStarted=false;
        }
    }
    void noteLoad(int id,QWebEnginePage *doc,const QWebEngineLoadingInfo &info,bool accepted) {
        auto i=surfaces.find(id);
        if (i==surfaces.end() || i->doc()!=doc) return;
        const auto typed=std::exchange(i->typedTarget,QUrl());
        const bool begun=std::exchange(i->typedStarted,false);
        const auto root=std::exchange(i->rootInput,Typed::RootInput{});
        if (!begun || typed.isEmpty() || !Typed::permitted(typed) || profile.isOffTheRecord() ||
            info.url()!=doc->url()) return;
        const auto requested=Typed::canonical(doc->requestedUrl());
        const bool direct=typed==info.url() && typed==requested;
        // The narrow keyboard path never changes the session-replay decision
        // in preview/recovery.h. No-store pages contribute no response text.
        using Info=QWebEngineLoadingInfo;
        const bool inputOnly=sites.persists() && root.matches(typed,requested,info.url()) &&
            info.status()==Info::LoadSucceededStatus && info.errorDomain()==Info::HttpStatusCodeDomain &&
            info.errorCode()==200 && !info.isErrorPage() && !info.isDownload();
        if (!direct && !inputOnly) return;
        // Enter on an unchanged, selected address is not a new edit.
        // A no-store refresh alone must not erase a saved keyboard root.
        const bool keepRoot=inputOnly || (sites.persists() && Resume::eligible(typed) && sites.find(typed));
        if (Typed::privateResponse(info.responseHeaders(),keepRoot)) {
            if (!sites.forget(typed)) message("Не удалось удалить сохранённый адрес");
            return;
        }
        if (!inputOnly && !accepted) return;
        if (inputOnly && root.transient && info.url()!=root.page) {
            i->waitingForCleanRoot=root;
            return;
        }
        recordSite(*i,id,typed,info.url(),direct && accepted ? doc->title() : QString());
    }
    void recordSite(Surface &s,int id,const QUrl &typed,const QUrl &pageUrl,const QString &title) {
        const int row=state.index(id);
        if (row<0) return;
        const auto &entry=state.tabs.at(row).page();
        auto icon=entry.url==full(pageUrl) ? entry.siteIcon : QIcon();
        // A same-document URL cleanup need not trigger another iconChanged.
        if (icon.isNull() && s.doc()->url()==pageUrl && !s.doc()->icon().isNull())
            icon=QIcon(s.doc()->icon().pixmap(QSize(32,32)));
        if (!sites.remember(typed,title,pageUrl,icon))
            message("Не удалось обновить сохранённые подсказки");
        if (const auto *written=sites.find(typed);written && written->mark->icon.isNull())
            s.loadedMark=written->mark;
    }
    void updateHistoryMark(const std::shared_ptr<Typed::SiteMark> &mark,const QIcon &icon) {
        if (icon.isNull()) return;
        mark->icon=icon;
        if (sites.persists() && !sites.syncIcons()) message("Не удалось сохранить значок сайта");
        // Google can append rows and the user can navigate in the meantime.
        // Match record identity, never keep a row index or rebuild the sheet.
        for (auto *list:{&matches,&sheet}) {
            if (list->kind!=Sheet::Address || !list->isVisible()) continue;
            for (auto &choice:list->items) {
                if (choice.tab!=historyRow) continue;
                const auto *record=sites.find(QUrl(choice.page.url,QUrl::StrictMode));
                if (!record || record->mark!=mark) continue;
                choice.page.siteIcon=icon;
                choice.glyph.clear();
                list->update();
                break;
            }
        }
    }
    void loadHistoryMark(const Typed::Record &hit) {
        // At most one local profile lookup per visible record lifetime.
        // Never request /favicon.ico, probe a guessed alias or send the prefix.
        auto &slot=*hit.mark;
        if (!slot.icon.isNull() || slot.lookedUp || profile.isOffTheRecord()) return;
        slot.lookedUp=true;
        const auto page=slot.page.isEmpty() ? hit.url : slot.page;
        profile.requestIconForPageURL(page,32,
            [window=QPointer<Window>(this),weak=std::weak_ptr<Typed::SiteMark>(hit.mark),page]
            (const QIcon &icon,const QUrl &,const QUrl &assigned) {
                const auto mark=weak.lock();
                if (!window || !mark || icon.isNull() || assigned!=page || !mark->icon.isNull()) return;
                window->updateHistoryMark(mark,QIcon(icon.pixmap(QSize(32,32))));
            });
    }
    void localCommands(Sheet &list,const QString &needle) {
        if (remoteReview) { list.items.clear(); if (providerReview(list)) return; }
        providerCommand(list,needle);
        auto command=[&](QString label,QString hint,QString glyph,Action action){
            if (label.contains(needle,Qt::CaseInsensitive))
                list.items.append({label,hint,std::move(action),blank,-1,glyph});
        };
        if (sites.available()) {
            const bool enabled=sites.persists();
            command(enabled?"Отключить и забыть адреса":"Запоминать адреса сайтов",
                    enabled?QString():"30 дней","view-history",
                    [this,enabled]{
                dismiss();
                landing.clear();
                matches.dismiss();
                cancelLocalWrites();
                const bool changed=sites.setPersistent(!enabled);
                message(!changed?"Не удалось изменить сохранённые подсказки":
                        enabled?"Сохранённые подсказки удалены":"Сайты будут храниться до 30 дней");
            });
        }
        if (sites.size())
            command("Очистить локальные подсказки",{},"edit-clear-history",[this]{
                dismiss();
                landing.clear();
                matches.dismiss();
                cancelLocalWrites();
                message(sites.clear()?"Подсказки удалены":"Не удалось удалить сохранённые подсказки");
            });
    }
    void appendMatches(Sheet &list,const QString &needle,bool center) {
        if (needle.isEmpty() || needle.size()>256 || needle.startsWith('>')) return;
        QSet<QUrl> skip;
        for (const auto &tab:std::as_const(state.tabs)) {
            const auto &p=tab.page();
            if (p.site!=Web) continue;
            const auto url=Typed::canonical(QUrl(p.url,QUrl::StrictMode));
            if (!allowed(url)) continue;
            const bool seen=skip.contains(url);
            skip.insert(url);
            if (!center || seen || list.items.size()>=3 || tab.id==state.current().id ||
                !Typed::permitted(url) || !matchesPage(p,needle)) continue;
            list.items.append({Typed::key(url),"К вкладке",[this,id=tab.id,url] {
                matches.dismiss();
                const int idx=state.index(id);
                if (idx>=0 && Typed::canonical(QUrl(state.tabs.at(idx).page().url,QUrl::StrictMode))==url)
                    select(id);
                else suggestLanding();
            },p,tab.id,{}});
        }
        auto first=list.items.size();
        for (const auto &hit:sites.match(needle,skip)) {
            if ((center && list.items.size()>=5) || (!center && list.items.size()-first>=4)) break;
            const auto url=Typed::target(hit.url);
            const auto page=Page{Web,url,hit.title,{},{},hit.mark->icon};
            list.items.append({Typed::key(hit.url),hit.title,[this,url]{
                matches.dismiss();
                submitText(url,true);
            },page,historyRow,page.siteIcon.isNull()?QStringLiteral("view-history"):QString()});
            loadHistoryMark(hit);
        }
    }
    void suggestLanding() {
        matches.dismiss();
        matches.row=-1;
        if (!emptyGlass() || !landing.isVisible() || !landing.hasFocus() ||
            landingOwner!=state.current().id || sheet.isVisible() || edit.isVisible() || composing) return;
        const QString needle=landing.text().trimmed();
        if (needle.startsWith('>')) localCommands(matches,needle.mid(1).trimmed());
        else {
            appendMatches(matches,needle,true);
            appendDeepSeek(matches,needle,true);
        }
        if (matches.items.isEmpty()) return;
        alignMatches();
    }
    void alignMatches() {
        if (matches.items.isEmpty()) return;
        const auto box=landing.geometry();
        // Keep the 54 dp field centred and every 42 dp click target intact.
        // Match the same gap before and after pointer or keyboard selection.
        constexpr int gap = 18;
        const int y=box.bottom()+1+gap;
        if (height()-y<66) { matches.dismiss(); return; }
        const int saved=matches.row;
        matches.arrange(Sheet::Address,{box.left(),y,box.width(),qMin(height()-y-8,225)}, {},saved);
    }
    void announce(Sheet &list,QLineEdit &input) {
        if (list.row<0 || list.row>=list.items.size() || !QAccessible::isActive()) return;
        const auto &choice=list.items.at(list.row);
        QAccessibleAnnouncementEvent notice(&input,choice.text+" "+choice.hint);
        QAccessible::updateAccessibility(&notice);
    }
    bool localInput(QWidget *widget,QEvent *ev) {
        guardInput(widget,ev);
        const auto type=ev->type();
        const bool center=widget==&landing;
        const bool losingKeyboard=center && type==QEvent::FocusOut &&
            static_cast<QFocusEvent *>(ev)->reason()!=Qt::MouseFocusReason;
        if (((type==QEvent::WindowDeactivate || losingKeyboard) && paused.field!=&landing) ||
            (center && type==QEvent::Hide) ||
            ((type==QEvent::MouseButtonPress || type==QEvent::TouchBegin) &&
              widget!=&matches && widget!=&landing)) {
            if (matches.isVisible()) matches.dismiss();
        }
        if (!center && widget!=&edit) return false;
        auto &input=center?static_cast<QLineEdit &>(landing):edit;
        auto &list=center?matches:sheet;
        if (type==QEvent::FocusOut || type==QEvent::Hide) { composing=false; return false; }
        if (type==QEvent::InputMethod) {
            composing=!static_cast<QInputMethodEvent *>(ev)->preeditString().isEmpty();
            if (composing && center) matches.dismiss();
            return false;
        }
        if (type!=QEvent::KeyPress || !input.hasFocus()) return false;
        auto *key=static_cast<QKeyEvent *>(ev);
        const auto code=key->key();
        if (composing)
            return code==Qt::Key_Enter || code==Qt::Key_Return || code==Qt::Key_Up || code==Qt::Key_Down;
        const auto mods=key->modifiers();
        if (center && mods.testFlag(Qt::ControlModifier) && code==Qt::Key_L) matches.dismiss();
        if (!list.isVisible() || list.kind!=Sheet::Address) return false;
        const bool cmd=input.text().trimmed().startsWith('>');
        if (center && code==Qt::Key_Escape && mods==Qt::NoModifier) {
            matches.dismiss();
            return true;
        }
        if ((code==Qt::Key_Down || code==Qt::Key_Up) && mods==Qt::NoModifier) {
            list.step(code==Qt::Key_Down?1:-1);
            announce(list,input);
            return true;
        }
        // A wheel may have moved the previous selection out of view.
        const int keyedRow=list.row;
        const auto valid=[&](int row){
            return row>=list.first && row<list.first+list.count && row<list.items.size();
        };
        if (code==Qt::Key_Delete && mods==Qt::ShiftModifier && valid(keyedRow) &&
            list.items.at(keyedRow).tab==historyRow) {
            const auto url=QUrl(list.items.at(keyedRow).page.url,QUrl::StrictMode);
            cancelLocalWrites(url);
            if (!sites.forget(url)) message("Не удалось удалить сохранённый адрес");
            if (center) suggestLanding(); else suggest();
            return true;
        }
        if (code==Qt::Key_Tab && mods==Qt::NoModifier && !cmd) {
            int row=keyedRow;
            if ((valid(row) && list.items.at(row).tab==suggestionRow) ||
                (!valid(row) && valid(list.first) && list.items.at(list.first).tab==suggestionRow)) {
                if (!valid(row)) row=list.first;
                const auto phrase=list.items.at(row).text;
                if (!google.enabled() || !Remote::usable(input.text(),phrase)) return true;
                cancelPhrase();
                input.setText(phrase);
                input.setModified(true);
                input.end(false);
                if (center) matches.dismiss(); else suggest();
                return true;
            }
            if (!valid(row) || list.items.at(row).page.site!=Web) {
                row=list.first;
                while (valid(row) && list.items.at(row).page.site!=Web) ++row;
            }
            if (!valid(row)) return false;
            const auto url=QUrl(list.items.at(row).page.url,QUrl::StrictMode);
            if (!Typed::permitted(Typed::canonical(url))) return false;
            if (list.items.at(row).tab>=0) {
                const int idx=state.index(list.items.at(row).tab);
                if (idx<0 || QUrl(state.tabs.at(idx).page().url,QUrl::StrictMode)!=url) {
                    if (center) suggestLanding(); else suggest();
                    return true;
                }
            }
            input.setText(Typed::target(url));
            input.setModified(true);
            input.end(false);
            if (center) matches.dismiss(); else suggest();
            return true;
        }
        if (code==Qt::Key_Return || code==Qt::Key_Enter) {
            // Merely hovering a row must not retarget Enter.
            if (valid(keyedRow)) { list.accept(keyedRow); return true; }
            if (list.first>0 || cmd) return true;
            if (center) {
                matches.dismiss();
                return false;
            }
            if (!cmd && !input.text().trimmed().isEmpty()) {
                submit();
                return true;
            }
        }
        return false;
    }

    QLabel notice{this};
    QTimer noticeTimer;
    QElapsedTimer clock;
    QTimer cueTimer;
#ifdef SAIKO_PREVIEW
    std::unique_ptr<FocusDownloads> downloads;
#endif
    int downloadsCancelled = 0, windowsOpened = 0;

    Window(QWebEngineProfile &profile, bool light, bool focus, bool animate)
        : Browser(light, focus, animate), profile(profile) {
        bindCompletion();
        answerPanel.sendAction=[this]{ sendAnswerPrompt(); };
        answerPanel.stopAction=[this]{ stopDeepSeek(); };
        answerPanel.retryAction=[this]{ retryAnswerPrompt(); };
        answerPanel.draftChanged=[this](const QString &text){
            if (answerPanelTab != 0 && answers.contains(answerPanelTab))
                answers[answerPanelTab].draft=text;
        };
        state.tabs.clear();
        state.open();
        clock.start();
        cueTimer.setSingleShot(true);
        cueTimer.setTimerType(Qt::PreciseTimer);
        connect(&cueTimer, &QTimer::timeout, this, [this] { refreshCue(); });
        edit.setAccessibleName("Полный адрес страницы или команда");
        edit.setPlaceholderText("Введите адрес или запрос");
        connect(&landing,&QLineEdit::textChanged,this,[this] {
            if (notice.isVisible() && notice.text()==invalidAddress()) {
                noticeTimer.stop();
                notice.hide();
            }
        });
        connect(&landing,&QLineEdit::returnPressed,this,[this] {
            if (emptyGlass() && landingOwner==state.current().id && landing.isVisible() &&
                landing.hasFocus() && !sheet.isVisible()) submitText(landing.text(),landing.isModified());
        });
        edit.setMaxLength(2 * 1024 * 1024);
        notice.hide();
        notice.setAttribute(Qt::WA_TransparentForMouseEvents);
        noticeTimer.setSingleShot(true);
        connect(&noticeTimer, &QTimer::timeout, &notice, &QLabel::hide);
#ifdef SAIKO_PREVIEW
        // The shipping menu is click/keyboard only. A compact favicon list
        // avoids grabbing web content or keeping screenshots of open tabs.
        sheet.compactTabs = true;
        // A direct HTTP attachment has no committed document. Retire only
        // this empty renderer after the file chooser / transfer is finished.
        connect(&profile, &QWebEngineProfile::downloadRequested, this, [this](QWebEngineDownloadRequest *d) {
            auto *s = surface();
            if (!s || s->doc() != d->page() || s->history()->count() || !allowed(s->pending))
                return;
            auto retire = [this, id = state.current().id, pending = s->pending] {
                const int row = state.index(id);
                if (row < 0 || !surfaces.contains(id))
                    return;
                auto &entry = surfaces[id];
                const bool active = state.selected == row;
                if (entry.pending != pending || entry.history()->count() || !entry.error.isEmpty() ||
                    (active && (edit.isVisible() || sheet.isVisible())))
                    return;
                const int opener = entry.opener;
                auto *view = entry.view;
                disconnect(view->page(), nullptr, this, nullptr);
                surfaces.remove(id);
                sheet.previews.remove(id);
                view->hide();
                view->deleteLater();
                if (state.tabs.size() == 1) {
                    state.current().history = {blank};
                } else {
                    state.tabs.removeAt(row);
                    const int previous = state.index(opener);
                    if (active && previous >= 0)
                        state.selected = previous;
                    else if (state.selected > row || state.selected == state.tabs.size())
                        --state.selected;
                }
                layoutChrome();
                if (active)
                    focusPage();
            };
            connect(d, &QWebEngineDownloadRequest::isFinishedChanged, this, retire, Qt::QueuedConnection);
            connect(d, &QObject::destroyed, this, retire, Qt::QueuedConnection);
        });
        downloads = std::make_unique<FocusDownloads>(profile, *this);
        downloads->setColors(t.sheet, t.ink, t.accent);
#else
        connect(&profile, &QWebEngineProfile::downloadRequested, this, [this](QWebEngineDownloadRequest *d) {
            d->cancel();
            ++downloadsCancelled;
            message("Скачивание отключено в пробной версии");
        });
#endif
        layoutChrome();
    }
    ~Window() override {
        cancelDeepSeekSilent();
        answers.clear();
        qApp->removeEventFilter(this);
        disconnect(maskReady);
        completionInput={};
        google.enable(false);
#ifdef SAIKO_PREVIEW
        downloads.reset();
#endif
        for (auto *w : findChildren<QWebEngineView *>(QString(), Qt::FindDirectChildrenOnly)) {
            disconnect(w->page(), nullptr, this, nullptr);
            delete w;
        }
    }
    void themes(bool light) override {
        notice.hide();
        noticeTimer.stop();
        notice.setStyleSheet({});
        Browser::themes(light);
#ifdef SAIKO_PREVIEW
        downloads->setColors(t.sheet, t.ink, t.accent);
#endif
        edit.setPalette(inputPalette());
        answerPanel.applyTheme();
        refreshAnswerPanel();
        frame.update();
    }
#ifdef SAIKO_PREVIEW
    void changeEvent(QEvent *event) override {
        Browser::changeEvent(event);
        if (event->type()==QEvent::ActivationChange && isActiveWindow() && isVisible() &&
            emptyGlass() && !sheet.isVisible() && !edit.isVisible()) focusLanding(false);
        if (event->type()==QEvent::ActivationChange && isActiveWindow() && isVisible() &&
            page().site==Answer && !sheet.isVisible() && !edit.isVisible() &&
            (!focusWidget() || focusWidget()==this)) focusPage();
        if (event->type() == QEvent::ActivationChange && isActiveWindow() && focusWidget() == this &&
            !edit.isVisible() && !sheet.isVisible() && surface())
            focusPage();
        if (event->type() == QEvent::PaletteChange && downloads) {
            const bool light = qApp->palette().window().color().lightnessF() > .5;
            if (t.light != light)
                themes(light);
        }
    }
#endif
    void message(const QString &text) {
        notice.setFont(t.role("action"));
        notice.setText(text);
        notice.setStyleSheet(
            QString("QLabel {background:%1; color:%2; border-radius:10px; padding:10px 16px;}")
                .arg(t.sheet.name(), t.ink.name()));
        notice.adjustSize();
        notice.move((width() - notice.width()) / 2, height() - notice.height() - 28);
        notice.raise();
        notice.show();
        noticeTimer.start(2200);
    }
    Surface *surface() {
        auto i = surfaces.find(state.current().id);
        return i == surfaces.end() ? nullptr : &i.value();
    }
#include "presentation.h"
    bool canGo(int d) override {
        auto *s = surface();
        return s && (d < 0 ? s->history()->canGoBack() : s->history()->canGoForward());
    }
    bool pendingTab(int id) override {
        const auto i=surfaces.constFind(id);
        return i!=surfaces.cend() && (i->waiting || i->doc()->isLoading());
    }
    bool failedTab(int id) override {
        const auto current=surfaces.constFind(id);
        return current!=surfaces.cend() && !current->error.isEmpty();
    }
    bool loadFailed() override { return surface() && !surface()->error.isEmpty(); }
    bool loading() override {
        const auto *s = surface();
        return s && s->error.isEmpty() && s->doc()->isLoading();
    }
    qreal navigationOpacity() override {
        const auto *s = surface();
        return s ? s->cue.opacity(clock.elapsed(), t.feedback) : 0.;
    }
    void refreshCue() {
        cueTimer.stop();
        const auto *s = surface();
        // Keep the deadline while editing. Esc may expose the address again
        // without relaying out the chrome.
        if (!s || !header())
            return;
        const int next = s->cue.next(clock.elapsed(), t.feedback);
        if (next)
            cueTimer.start(next);
        update(cueRect());
    }
    void settleCue(int id) {
        auto it = surfaces.find(id);
        if (it == surfaces.end() || it->cue.end < 0 || it->cue.end <= clock.elapsed())
            return;
        it->cue.settle(clock.elapsed());
        if (id == state.current().id)
            refreshCue();
    }
    QString titleSuffix() const override { return profile.isOffTheRecord() ? " · WebEngine" : ""; }
    bool isDocument(QWidget *w) const override {
        for (auto *obj = w; obj; obj = obj->parentWidget())
            if (qobject_cast<QWebEngineView *>(obj))
                return true;
        return false;
    }
    // Visible plus only. Explicit Ctrl+T, the menu and external launches
    // continue to create a tab. No scan or deduplication of other tabs.
    void plusTab() override {
        if (emptyGlass() && !loading() && landingOwner==state.current().id &&
            landing.text().isEmpty() && !composing) {
            startEdit();
            return;
        }
        newTab();
    }
    struct Draft { QString text; bool modified=false; };
    QHash<int,Draft> drafts; // Live blank tabs only. Never in session storage.
    void syncLanding() {
        const int id=emptyGlass() ? state.current().id : 0;
        if (id!=landingOwner) {
            cancelPhrase();
            matches.dismiss();
            if (landingOwner && landingOwner!=state.current().id &&
                state.index(landingOwner)>=0 && !landing.text().isEmpty())
                drafts.insert(landingOwner,Draft{landing.text(),landing.isModified()});
            landingOwner=id;
            // Programmatic restoration is not a trusted edit for Google.
            const auto draft=id?drafts.take(id):Draft{};
            landing.setText(draft.text);
            landing.setModified(draft.modified);
        }
        if (!id) {
            landing.hide();
            return;
        }
        landing.align(size(),inputPalette());
        if (matches.isVisible()) alignMatches();
        landing.show();
    }
    void focusLanding(bool select) {
        syncLanding();
        if (!landing.isVisible() || !landing.isEnabled() || sheet.isVisible() ||
            edit.isVisible() || QApplication::activeModalWidget()) return;
        landing.setFocus(Qt::OtherFocusReason);
        if (select) landing.selectAll();
    }
    void startEdit() override {
        cancelPhrase();
        if (!emptyGlass()) {
            Browser::startEdit();
            return;
        }
        resetOrigin();
        hint.hide();
        preview.stop();
        linger.stop();
        peek=false;
        sheet.dismiss();
        edit.hide();
        visibilityForEdit(false);
        matches.dismiss();
        focusLanding(true);
    }
    void focusPage() override {
        if (page().site == Answer) {
            if (answerPanel.isVisible()) {
                answerPanel.focusPrompt();
                return;
            }
            setFocus();
            return;
        }
        if (emptyGlass()) {
            focusLanding(false);
            return;
        }
        // When an external URL starts a new window, set its child focus
        // before activation too. This never requests desktop focus.
        if (auto *s = surface(); s && s->view->isVisible() && !s->waiting)
            s->view->setFocus(Qt::OtherFocusReason);
        else
            setFocus();
    }
    void syncCanvas(Surface &s) {
        auto *w=s.view;
        const bool shared=sharedChrome && !isFullScreen();
        const bool attached=shared && sheet.joined() && sheet.isVisible() && w->geometry()==view;
        const QRect next=attached?sheet.geometry():QRect();
        const bool gpu=s.clip.sync(w,isFullScreen()?0:t.canvasRadius,shared?t.windowSurface.color().alpha():255,
                                  next,attached?t.field+2:0);
        if (maskRect!=next) {
            maskRect=next;
            if (gpu && w->isVisible() && !maskDeadline.isActive()) {
                auto *child=w->findChild<QQuickWidget *>();
                if (auto *scene=child ? child->quickWindow() : nullptr) {
                    maskReady=connect(scene,&QQuickWindow::afterFrameEnd,this,&Window::submitMask);
                    maskDeadline.start(32); // bounded fallback if Quick stops presenting
                }
            }
        }
        if (attached && !gpu && s.error.isEmpty()) sheet.windowBehind=false;
    }
    void visit(Page p) override {
        clearAnswerForTab(state.current().id);
        Browser::visit(p);
    }
    void documentLayout() override {
        syncLanding();
        refreshCue();
        optics.sync();
        for (auto i = surfaces.begin(); i != surfaces.end(); ++i) {
            auto *w = i->view;
            if (i.key() != state.current().id || !i->error.isEmpty()) {
                if (i.key() == preparing && i->error.isEmpty() && state.current().id == previousId)
                    continue;
                w->hide();
                continue;
            }
            // Keep the live surface sized for the final viewport. The compositor
            // may draw a Quick texture behind a transparent masked widget.
            const QRect target = coverDocument() ? view.translated(width() + 16, 0) : view;
            if (w->geometry()!=target && target!=view)
                coalesceSwap(i.key(),*i);
            if (w->geometry() != target)
                w->setGeometry(target);
            w->setEnabled(!i->waiting && !preparing);
            if (isFullScreen() && header())
                w->setMask(QRegion(w->rect().adjusted(0, bar, 0, 0)));
            else if (!w->mask().isEmpty())
                w->clearMask();
            w->show();
            syncCanvas(*i);
        }
        if (!isFullScreen() && surface() && !loadFailed() && !coverDocument())
            frame.align(view);
        else
            frame.hide();
        if (heldTab && (heldTab!=state.current().id || !surface() || !surface()->waiting ||
                        !surface()->error.isEmpty() || !coverDocument()))
            finishCoalescing();
        if (observeMaterial)
            observeMaterial();
        if (page().site == Answer && answers.contains(state.current().id))
            refreshAnswerPanel();
        else
            answerPanel.hide();
    }
    void rememberView(int id) {
        if (sheet.compactTabs || !surfaces.contains(id) || id != state.current().id)
            return;
        auto &s = surfaces[id];
        if (s.doc()->isLoading() || !s.view->isVisible() || !s.error.isEmpty())
            return;
        auto image = s.view->grab().toImage().scaled(170, 105, Qt::KeepAspectRatioByExpanding,
                                                     Qt::SmoothTransformation);
        if (!image.isNull())
            sheet.previews[id] = image.copy((image.width() - 170) / 2, (image.height() - 105) / 2, 170, 105);
    }
    void showTabs() override {
        if (sheet.kind != Sheet::Tabs)
            rememberView(state.current().id);
        Browser::showTabs();
    }
    bool emptyGlass() override { return !surface() && page().site == Blank; }
    // A decorative part of the trusted new-tab surface, never a button,
    // a child widget, or a layer over a pending document.
    QPixmap landingMark;
    bool lightMark=false;
    // Same viewBox, stroke widths, tilt and caps as the approved Focus mark.
    // The pigment lives only in the brand equator. The meridians consist
    // entirely of a cut in the window material over KWin's refracted scene.
    struct Globe {
        QPainterPath aperture, equator;
        Globe() {
            QTransform orient;
            orient.translate(46,46);
            orient.rotate(-25);
            const auto glassStroke=[&](QPainterPath path,qreal width) {
                QPainterPathStroker pen;
                pen.setWidth(width);
                pen.setCapStyle(Qt::RoundCap);
                return orient.map(pen.createStroke(path));
            };
            QPainterPath circle,axis,line;
            circle.addEllipse(QPointF(),35.5,35.5);
            axis.addEllipse(QPointF(),14.5,36.);
            line.moveTo(-39,0);
            line.lineTo(39,0);
            equator=glassStroke(line,9.);
            aperture=glassStroke(circle,8.).united(glassStroke(axis,7.2)).united(equator);
        }
    };
    void paintGlobe(QPainter &p,const QRect &target) {
        if (!optics.prism() || target.width()!=56 || !sharedChrome || isFullScreen()) {
            p.drawPixmap(target,landingMark);
            return;
        }
        static const Globe globe;
        p.translate(target.topLeft());
        p.scale(target.width()/92.,target.height()/92.);
        // Dark retains its own window layer. Its existing transmission
        // controls the amount of the aperture opened into the KWin lens.
        // DestinationOut reads alpha only. No added tint or wallpaper lookup.
        const qreal transmission=1.-t.windowSurface.color().alphaF();
        p.setCompositionMode(QPainter::CompositionMode_DestinationOut);
        p.setOpacity(t.light ? 1. : transmission);
        p.fillPath(globe.aperture,Qt::black);
        p.setOpacity(1.);
        p.setCompositionMode(t.light ? QPainter::CompositionMode_SourceOver :
                                       QPainter::CompositionMode_DestinationOver);
        p.setClipPath(globe.equator,Qt::IntersectClip);
        p.drawPixmap(QRect(0,0,92,92),landingMark);
    }
    void documentPaint(QPainter &p) override {
        if (page().site == Answer) {
            p.fillRect(view, t.canvas);
            return;
        }
        if (emptyGlass()) {
            const QRect field=landing.geometry();
            const int available=field.top()-view.top();
            const int gap=qBound(12,available/7,16);
            const int side=qMin(56,available-2*gap);
            if (side>=48) {
                if (landingMark.isNull() || lightMark!=t.light) {
                    lightMark=t.light;
                    landingMark=QIcon(":/assets/focus/focus.svg").pixmap(256,256);
                }
                const QRect target((width()-side)/2,field.top()-gap-side,side,side);
                p.save();
                p.setRenderHint(QPainter::SmoothPixmapTransform);
                paintGlobe(p,target);
                p.restore();
            }
            return;
        }
        if (coverDocument())
            return;
        p.fillRect(view, t.canvas);
        auto *s = surface();
        if (!s || s->error.isEmpty())
            return;
        const auto body = QRectF(view);
        const auto cy = body.y() + body.height() * .43;
        const auto o=trustedOrigin(page().url,true);
        const auto font=t.role("navigation");
        const QString origin=o.valid ? (o.http?QString():QStringLiteral("https://"))+o.compact(font,body.width()-104) :
                                     QStringLiteral("Адрес недоступен");
        label(p,{body.x()+20,cy+54,body.width()-40,26},origin,font,t.ink,
              Qt::AlignCenter|Qt::TextForceLeftToRight,Qt::ElideNone);
        t.icon(p, "view-refresh", QRectF(body.x(), cy - 76, body.width(), 42), 29, t.sub);
        label(p, {body.x() + 20, cy - 26, body.width() - 40, 38}, "Не удалось открыть страницу",
              t.font(24, 500, -.7), t.ink, Qt::AlignCenter);
        label(p, {body.x() + 18, cy + 14, body.width() - 36, 27},
              s->error, t.role("navigation"), t.sub, Qt::AlignCenter);
    }
    void updateTab(int id, bool iconEvent = false) {
        const auto row = state.index(id);
        if (row < 0 || !surfaces.contains(id))
            return;
        auto &s = surfaces[id];
        const auto url = s.failed.isValid() ? s.failed : s.doc()->url();
        const auto display = allowed(url) ? url : s.pending;
        if (!allowed(display))
            return;
        QString title = s.error.isEmpty() ? cleaned(s.doc()->title()) : "Ошибка загрузки";
        if (title.isEmpty())
            title = display.host();
        auto &entry = state.tabs[row].history[0];
        const auto next = full(display);
        const bool syncEdit = id == state.current().id && edit.isVisible() && !edit.isModified() &&
                              edit.text() == entry.url && entry.url != next;
        // A restored QWebEngineHistory may supply no favicon, including
        // after Back. Never borrow a mark from another tab or URL.
        auto &recent = state.tabs[row].recentIcons;
        QIcon icon;
        if (s.error.isEmpty()) {
            if (iconEvent && allowed(url) && !s.doc()->icon().isNull()) {
                icon = QIcon(s.doc()->icon().pixmap(QSize(32, 32)));
                if (next.size() <= 4096) {
                    recent.removeIf([&](const auto &pair) { return pair.first == next; });
                    recent.prepend({next,icon});
                    if (recent.size() > 8)
                        recent.removeLast();
                }
            } else if (entry.url == next && !entry.siteIcon.isNull()) {
                icon = entry.siteIcon;
            } else {
                for (const auto &pair : std::as_const(recent)) {
                    if (pair.first == next) {
                        icon = pair.second;
                        break;
                    }
                }
            }
        }
        entry = Page{Web, next, title, {}, {}, icon};
        // Icons can arrive after loadSucceeded and even after a local
        // database miss. Only the exact document that saved the row may
        // supply a late icon; removal and replacement revoke the weak link.
        if (iconEvent && s.error.isEmpty() && !s.doc()->icon().isNull()) {
            if (const auto mark=s.loadedMark.lock();mark && mark->page==url) {
                s.loadedMark.reset();
                updateHistoryMark(mark,icon);
            }
        }
        if (matches.isVisible()) {
            for (auto &choice:matches.items) {
                if (choice.tab==id && choice.page.url!=entry.url) {
                    matches.dismiss();
                    break;
                }
                if (choice.tab==id && iconEvent) {
                    choice.page.siteIcon=entry.siteIcon;
                    matches.update();
                }
            }
        }
        // A background page can finish a redirect while the list is open.
        // Keep the row attached to its original tab id, even under the pointer.
        if (sheet.kind == Sheet::Tabs || sheet.kind == Sheet::Address) {
            for (auto &choice : sheet.items) {
                if (choice.tab != id)
                    continue;
                choice.page = entry;
                choice.text = title;
                choice.hint = entry.domain();
                sheet.update();
                break;
            }
        }
        if (syncEdit) {
            edit.setText(next);
            edit.selectAll();
            suggest();
        }
        layoutChrome();
    }
    Surface &create(int id) {
        if (surfaces.contains(id))
            return surfaces[id];
        auto *w = new QWebEngineView(this);
        auto *doc = new Document(&profile, w);
        w->setPage(doc);
        w->lower();
        w->setContextMenuPolicy(Qt::NoContextMenu);
        w->setAcceptDrops(false);
        w->hide();
        auto &s = surfaces[id];
        s.view = w;
        if (observeDocument)
            observeDocument(id, doc);
        connect(doc,&QWebEnginePage::navigationRequested,this,[this,id,doc](QWebEngineNavigationRequest &r) {
            auto it=surfaces.find(id);
            if (!r.isMainFrame() || it==surfaces.end() || it->doc()!=doc) return;
            it->loadedMark.reset();
            it->waitingForCleanRoot={};
            using Nav=QWebEngineNavigationRequest;
            const auto type=r.navigationType();
            it->rootInput.observe(Typed::canonical(r.url()),type==Nav::TypedNavigation && !r.hasFormData(),
                                  type==Nav::RedirectNavigation && !r.hasFormData());
        });
        beginPresentation(s);
        connect(doc, &QWebEnginePage::permissionRequested, this, [](QWebEnginePermission p) { p.deny(); });
        connect(doc, &QWebEnginePage::fileSystemAccessRequested, this,
                [](QWebEngineFileSystemAccessRequest r) { r.reject(); });
        connect(doc, &QWebEnginePage::certificateError, this,
                [](QWebEngineCertificateError e) { e.rejectCertificate(); });
        connect(doc, &QWebEnginePage::newWindowRequested, this, [this, id](QWebEngineNewWindowRequest &r) {
            auto url = r.requestedUrl();
            if (state.current().id != id || !r.isUserInitiated() || !allowed(url))
                return;
            // Do not hand a popup a handle to its opener, or trust its requested geometry.
            QTimer::singleShot(0, this, [this, url, id] {
                if (state.current().id != id)
                    return;
                ++windowsOpened;
                dismiss();
                state.open();
                navigate(url, id);
            });
        });
        connect(doc, &QWebEnginePage::urlChanged, this, [this, id, doc](const QUrl &u) {
            if (!surfaces.contains(id) || surfaces[id].doc()!=doc) return;
            const auto pending=std::exchange(surfaces[id].waitingForCleanRoot,Typed::RootInput{});
            if (allowed(u)) {
                auto &s = surfaces[id];
                // An unfinished page and its replacement can share a single
                // Qt loading interval. A cross-origin commit still needs its
                // own protected presentation, even with no new start signal.
                const QUrl site = origin(u);
                const bool changed = !s.presentedOrigin.isEmpty() && site != s.presentedOrigin;
                const bool lateSource = !changed && !s.presentedOrigin.isEmpty() && s.waiting &&
                    s.doc()->isLoading() && allowed(s.pending) && site != origin(s.pending);
                if (s.error.isEmpty() && !lateSource && (s.waiting || changed)) {
                    if (!s.waiting || !allowed(s.pending) || origin(s.pending) != site)
                        beginPresentation(s);
                    s.pending = u;
                }
                settleCue(id);
                const auto serial = s.generation;
                // Some documents keep subresources alive indefinitely. A
                // bounded fallback is still required for pages with no new
                // layout, but a URL alone can precede styles and first paint.
                const int fallback = s.doc()->isLoading() ? 1100 : 90;
                QTimer::singleShot(fallback, this, [this,id,serial,site,guard=QPointer(s.doc())] {
                    const auto it = surfaces.constFind(id);
                    if (guard && it != surfaces.cend() && it->doc() == guard &&
                        it->generation == serial && origin(guard->url()) == site)
                        drawWhenReady(id);
                });
                updateTab(id);
                if (!pending.entered.isEmpty() && pending.page==u && u==doc->url() &&
                    sites.persists() && !profile.isOffTheRecord() && !doc->isLoading())
                    recordSite(surfaces[id],id,pending.entered,u,{});
            }
        });
        connect(doc, &QWebEnginePage::titleChanged, this, [this, id] {
            updateTab(id);
            checkReturn(id);
        });
        connect(doc, &QWebEnginePage::iconChanged, this, [this,id,doc] {
            const auto it=surfaces.constFind(id);
            if (it!=surfaces.cend() && it->doc()==doc) updateTab(id,true);
        });
        // Qt exposes no first-contentful-paint signal here. A committed URL
        // or nonempty layout can retire the hint early, never the Stop action.
        connect(doc, &QWebEnginePage::contentsSizeChanged, this, [this, id, doc](const QSizeF &size) {
            if (!size.isEmpty() && allowed(doc->url())) {
                settleCue(id);
                drawWhenReady(id);
            }
        });
        connect(doc, &QWebEnginePage::loadProgress, this, [this, id](int amount) {
            if (amount >= 100) {
                settleCue(id);
                drawWhenReady(id);
            } else {
                checkReturn(id);
            }
        });
        connect(doc, &QWebEnginePage::loadingChanged, this, [this, id](const QWebEngineLoadingInfo &info) {
            if (!surfaces.contains(id))
                return;
            auto &s = surfaces[id];
            using Info = QWebEngineLoadingInfo;
            // Stop can leave the previously committed document intact. Its
            // view was disabled during the pending load and lost focus.
            const bool resumeInput = info.status() == Info::LoadStoppedStatus &&
                s.waiting && !info.isDownload() && state.current().id == id && allowed(s.doc()->url()) &&
                !s.presentedOrigin.isEmpty() && origin(s.doc()->url()) == s.presentedOrigin;
            if (info.status() == Info::LoadStartedStatus) {
                s.waitingForCleanRoot={};
                s.loadedMark.reset();
                if (s.typedStarted || s.typedTarget!=Typed::canonical(info.url())) s.typedTarget=QUrl();
                s.typedStarted=!s.typedTarget.isEmpty();
                if (id == state.current().id)
                    retireStop();
                if (id == state.current().id && (sheet.kind == Sheet::Menu || sheet.kind == Sheet::Tabs))
                    dismiss();
                sheet.previews.remove(id);
                beginPresentation(s);
                if (allowed(info.url()))
                    s.pending = info.url();
                if (allowed(s.pending) && !s.presentedOrigin.isEmpty() &&
                    origin(s.pending)!=s.presentedOrigin) {
                    const auto entry = s.history()->currentItem();
                    if (entry.isValid()) {
                        s.previousEntry = s.history()->currentItemIndex();
                        s.previousVisit = entry.lastVisited();
                    }
                }
                s.error.clear();
                s.failed = QUrl();
                s.cue.start(clock.elapsed());
            } else if (info.status() == Info::LoadSucceededStatus) {
                // A server can redirect back to the original document, in
                // which case Qt need not emit a second URL change.
                if (s.waiting && !s.doc()->isLoading() && allowed(s.doc()->url()) &&
                    origin(s.pending) != origin(s.doc()->url())) {
                    beginPresentation(s);
                    s.pending = s.doc()->url();
                }
                drawWhenReady(id);
                s.cue.settle(clock.elapsed());
                if (!sheet.compactTabs)
                    QTimer::singleShot(240, this, [this, id] { rememberView(id); });
            } else {
                s.cue.cancel();
                cancelPresentation(s);
                if (info.status() == Info::LoadStoppedStatus && !info.isDownload() &&
                    !allowed(s.doc()->url()) && allowed(s.pending)) {
                    s.failed = s.pending;
                    s.error = "Загрузка остановлена.";
                }
            }
            if (info.status() == Info::LoadFailedStatus && !info.isDownload() && allowed(info.url())) {
                s.failed = info.url();
                s.presentedOrigin.clear();
                s.error = info.errorDomain() == Info::CertificateErrorDomain
                              ? "Нет доверенного соединения. Сертификат отклонён."
                              : "Проверьте адрес и соединение.";
            }
            const auto serial = s.generation;
            const QPointer<QWebEnginePage> original = s.doc();
            updateTab(id);
            if (resumeInput) {
                QTimer::singleShot(0,this,[this,id,serial,original]{
                    auto *current = surface();
                    if (!original || !current || state.current().id != id || current->doc() != original ||
                        current->generation != serial || current->waiting || !current->error.isEmpty() ||
                        original->isLoading() || preparing || !current->view->isVisible() ||
                        !current->view->isEnabled() || edit.isVisible() || sheet.isVisible() ||
                        !isActiveWindow() || QApplication::activeModalWidget() ||
                        (focusWidget() && focusWidget()!=this && !isDocument(focusWidget())))
                        return;
                    focusPage();
                });
            }
        });
        connect(doc, &QWebEnginePage::renderProcessTerminated, this, [this, id](auto, int) {
            if (!surfaces.contains(id))
                return;
            auto &s = surfaces[id];
            s.cue.cancel();
            cancelPresentation(s);
            s.presentedOrigin.clear();
            s.typedTarget=QUrl();
            s.typedStarted=false;
            s.rootInput={};
            s.waitingForCleanRoot={};
            s.loadedMark.reset();
            s.error = "Процесс страницы завершён.";
            updateTab(id);
        });
        return s;
    }
    void navigate(QUrl url, int opener = 0, bool typed = false, bool manual = false) {
        if (!allowed(url)) {
            message("Введите адрес HTTP или HTTPS без логина и пароля");
            return;
        }
        clearAnswerForTab(state.current().id);
        dismiss();
        notice.hide();
        const int id = state.current().id;
        auto &s = create(id);
        s.opener = opener;
        const auto candidate=Typed::canonical(url);
        s.typedTarget=(typed && Typed::permitted(candidate))?candidate:QUrl();
        s.typedStarted=false;
        s.rootInput={};
        s.waitingForCleanRoot={};
        s.loadedMark.reset();
        if (manual && sites.persists() && !profile.isOffTheRecord())
            s.rootInput.start(s.typedTarget);
        beginPresentation(s);
        s.pending = url;
        s.error.clear();
        s.failed = QUrl();
        updateTab(id);
        s.doc()->load(url);
        focusPage();
    }
    void load() override {
        auto *s = surface();
        if (!s) {
            if (page().site == Answer) {
                focusPage();
                return;
            }
            startEdit();
            return;
        }
        if (!s->error.isEmpty()) {
            navigate(s->failed.isValid() ? s->failed : s->doc()->url());
            return;
        }
        s->view->reload();
    }
    void stop() override {
        if (auto *s = surface())
            s->view->stop();
    }
    void go(int d) override {
        dismiss();
        if (!canGo(d))
            return;
        auto *h = surface()->history();
        if (d < 0)
            h->back();
        else
            h->forward();
        focusPage();
    }
    void remove(int id, bool keepList = false) override {
        if (state.index(id) < 0)
            return;
        clearAnswerForTab(id);
        const int answerRow = state.index(id);
        if (answerRow >= 0 && state.tabs.at(answerRow).page().site == Answer) {
            state.tabs[answerRow].history = {blank};
            state.tabs[answerRow].pos = 0;
        }
        dismiss();
        if (surfaces.contains(id)) {
            sheet.previews.remove(id);
            auto s = surfaces.take(id);
            disconnect(s.doc(), nullptr, this, nullptr);
            s.view->stop();
            s.view->hide();
            // The closed list holds history only, never a live renderer.
            QByteArray bytes;
            QDataStream out(&bytes, QIODevice::WriteOnly);
            out << *s.history();
            if (out.status() == QDataStream::Ok && bytes.size() <= 1024 * 1024)
                saved.insert(id, bytes);
            s.view->deleteLater();
        }
        drafts.remove(id);
        state.remove(id);
        saved.removeIf([this](auto it) {
            for (const auto &closed : state.closed)
                if (closed.tab.id == it.key())
                    return false;
            return true;
        });
        layoutChrome();
        if (keepList && state.tabs.size() > 1)
            showTabs();
        else
            focusPage();
    }
    void restore() override {
        if (state.closed.isEmpty())
            return;
        beforeTabChange();
        dismiss();
        state.restore();
        if (page().site == Answer && !answers.contains(state.current().id)) {
            state.tabs[state.selected].history = {blank};
            state.tabs[state.selected].pos = 0;
        }
        const int id = state.current().id;
        const QUrl url(page().url);
        auto bytes = saved.take(id);
        if (!bytes.isEmpty()) {
            auto &s = create(id);
            s.pending = url;
            QDataStream in(bytes);
            in >> *s.history();
            if (in.status() == QDataStream::Ok && s.history()->count() > 0) {
                layoutChrome();
                focusPage();
                return;
            }
        }
        if (allowed(url))
            navigate(url);
        else {
            layoutChrome();
            startEdit();
        }
    }
    static QString invalidAddress() {
        return QStringLiteral("Проверьте адрес. Разрешены HTTP и HTTPS без логина и пароля.");
    }
    void submitText(const QString &text,bool manual=false) {
        cancelPhrase();
        const auto target=Omni::classify(text);
        if (target.kind==Omni::Kind::Empty) {
            if (!emptyGlass()) dismiss();
            return;
        }
        if (target.kind==Omni::Kind::Blocked || !allowed(target.url)) {
            message(invalidAddress());
            return;
        }
        matches.dismiss();
        navigate(target.url,0,target.kind==Omni::Kind::Address,manual);
    }
    void submit() override { submitText(edit.text(),edit.isModified()); }
    static bool matchesPage(const Page &p,const QString &q) {
        if (q.size()==1)
            return p.title.startsWith(q,Qt::CaseInsensitive) ||
                   Typed::startsWith(QUrl(p.url,QUrl::StrictMode),q);
        return (p.title+' '+p.url).contains(q,Qt::CaseInsensitive);
    }
    void suggest() override {
        if (edit.isVisible())
            alignEditor();
        QString q = edit.text().trimmed();
        if (edit.hasSelectedText() && q == page().url)
            q.clear();
        if (emptyGlass() && q.isEmpty()) {
            sheet.dismiss();
            return;
        }
        const bool command = q.startsWith('>');
        if (command)
            q = q.mid(1).trimmed();
        sheet.items.clear();
        if (command) {
            localCommands(sheet,q);
            if (!remoteReview) for (const auto &c : commands())
                if (c.text.contains(q, Qt::CaseInsensitive))
                    sheet.items.append(c);
        } else {
            if (!q.isEmpty()) {
                const auto target=Omni::classify(q);
                const auto url=target.url;
                const bool search=target.kind==Omni::Kind::Search;
                sheet.items.append({search ? "Искать в Google" : allowed(url) ? "Перейти" :
                                    "Только HTTP и HTTPS без учётных данных",
                                    allowed(url) && !search ? (url.scheme()=="http" ? "http://" : "") +
                                                        url.authority(QUrl::FullyEncoded) : QString(),
                                    [this] { submit(); }, blank, -1, search?"edit-find":"go-next", allowed(url)});
            }
            for (const auto &tab : state.tabs) {
                const auto &p = tab.page();
                if (tab.id == state.current().id || p.site != Web)
                    continue;
                if (!matchesPage(p,q))
                    continue;
                sheet.items.append({p.title, p.domain(), [this, id = tab.id] { select(id); }, p, tab.id, {}});
                if (q.isEmpty() && sheet.items.size() == 4)
                    break;
            }
        }
        if (!command) appendMatches(sheet,q,false);
        if (!command) appendDeepSeek(sheet,q,false);
        if (sheet.items.isEmpty() && !command && q.isEmpty()) {
            sheet.items.append({"Команды", ">", sheet.commands, blank, -1, "view-more"});
        }
        const bool tabs=!command && q.isEmpty() && sheet.items[0].tab>=0;
        expandAddress(remoteReview?"Подсказки Google":command?"Команды":tabs?"Вкладки":"",
                      q.isEmpty() || sheet.items.isEmpty() || command ? -1 : 0);
        sheet.commandHint=tabs;
    }
};

inline void configure(QWebEngineProfile &profile, RequestPolicy &policy, bool motion) {
#ifndef SAIKO_PREVIEW
    if (!profile.isOffTheRecord())
        qFatal("Expected an off-the-record profile");
    profile.setHttpCacheType(QWebEngineProfile::MemoryHttpCache);
    profile.setPersistentCookiesPolicy(QWebEngineProfile::NoPersistentCookies);
#endif
    profile.setUrlRequestInterceptor(&policy);
    auto *s = profile.settings();
    s->setUnknownUrlSchemePolicy(QWebEngineSettings::DisallowUnknownUrlSchemes);
    for (auto option :
         {QWebEngineSettings::JavascriptCanOpenWindows,
          QWebEngineSettings::AllowWindowActivationFromJavaScript,
          QWebEngineSettings::FocusOnNavigationEnabled, QWebEngineSettings::LocalContentCanAccessFileUrls,
          QWebEngineSettings::LocalContentCanAccessRemoteUrls, QWebEngineSettings::NavigateOnDropEnabled,
          QWebEngineSettings::JavascriptCanAccessClipboard, QWebEngineSettings::DnsPrefetchEnabled,
          QWebEngineSettings::FullScreenSupportEnabled, QWebEngineSettings::ScreenCaptureEnabled,
          QWebEngineSettings::AllowRunningInsecureContent,
          QWebEngineSettings::AllowGeolocationOnInsecureOrigins, QWebEngineSettings::JavascriptCanPaste,
          QWebEngineSettings::HyperlinkAuditingEnabled, QWebEngineSettings::PluginsEnabled})
        s->setAttribute(option, false);
    if (!motion)
        s->setAttribute(QWebEngineSettings::ScrollAnimatorEnabled, false);
}
} // namespace WebTrial
