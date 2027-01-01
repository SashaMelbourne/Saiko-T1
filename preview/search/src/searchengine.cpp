// SPDX-License-Identifier: GPL-2.0-or-later
#include "searchengine.h"
#include "localactions.h"
#include "intentclient.h"
#include <QJsonArray>
#include <QClipboard>
#include <QDesktopServices>
#include <QGuiApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>

#include <KConfigGroup>
#include <KRunner/AbstractRunner>
#include <KRunner/QueryMatch>
#include <KRunner/RunnerManager>
#include <QCryptographicHash>
#include <QEventLoop>
#include <QIcon>
#include <QFileInfo>
#include <QLocale>
#include <QPointer>
#include <QSet>
#include <QThread>
#include <algorithm>

namespace {
constexpr int settleMs = 115;

// No shell runner, network search, browser history, logout or power controls.
// Native runners and the fixed local action catalogue only; no shell or arbitrary command execution.
const QHash<QString, QStringList> providers = {
    {"all", {"krunner_services", "krunner_systemsettings", "calculator",
             "baloosearch", "krunner_recentdocuments"}},
    {"apps", {"krunner_services"}},
    {"settings", {"krunner_systemsettings"}},
    {"files", {"baloosearch", "krunner_recentdocuments"}},
    {"tabs", {"browsertabs"}},
};

QString identity(const KRunner::QueryMatch &match)
{
    const auto id = match.id().isEmpty() ? match.text() + QChar(0) + match.subtext() : match.id();
    // A runner-supplied id can itself contain a full URL.
    if (match.runner()->id() == "browsertabs")
        return "browsertabs:" + QCryptographicHash::hash(id.toUtf8(), QCryptographicHash::Sha256).toHex();
    return match.runner()->id() + ':' + id;
}

QString tabHost(const KRunner::QueryMatch &match)
{
    auto urls = match.urls();
    urls.append(QUrl(match.subtext()));
    urls.append(QUrl(match.text()));
    for (const auto &url : urls)
        if (url.isValid() && (url.scheme() == "https" || url.scheme() == "http") && !url.host().isEmpty())
            return url.host();
    return {};
}

bool permitted(const KRunner::QueryMatch &match, const QString &scope)
{
    if (!match.isValid() || !match.runner()) return false;
    const auto id = match.runner()->id();
    if (!providers.value(scope).contains(id)) return false;
    if (id == "krunner_recentdocuments" || id == "baloosearch") {
        const auto urls = match.urls();
        if (urls.isEmpty()) return false;
        for (const auto &url : urls)
            if (!url.isLocalFile() || !url.host().isEmpty()) return false;
    }
    return true;
}
}

SearchEngine::SearchEngine(bool light, int motion, const QString &initial, QObject *parent, SaikoCurrency::Provider::Options currencyOptions)
    : QAbstractListModel(parent), m_light(light), m_motion(motion), m_initial(initial),
      m_config("saiko-searchrc", KConfig::SimpleConfig), m_currencyProvider(std::move(currencyOptions))
{
    m_results = modelForScope();
    SaikoIntent::prewarmIfOptedIn();
    m_delay.setSingleShot(true);
    m_catalogDelay.setSingleShot(true);
    m_currencyDelay.setSingleShot(true);
    connect(&m_catalogDelay,&QTimer::timeout,this,[this]{
        if(m_suspended||m_scope!="all"||!SaikoCatalog::enabled())return;
        const auto slot=SaikoCatalog::seriesSlot(m_query);
        if(!slot.id)return;
        const auto epoch=m_catalogEpoch;
        const auto query=m_query;
        // The slow lane is independent of RunnerManager and cannot publish
        // over another revision, scope, request to the agent, or a closed view.
        auto resolved=[this,epoch,query,slot](const QJsonObject &answer){
            if(m_suspended||epoch!=m_catalogEpoch||query!=m_query||m_scope!="all"||
               !SaikoCatalog::enabled())return;
            if(answer.isEmpty()){
                if(!slot.explicitCue)return;
            }else if(!SaikoIntent::optedIn()||!SaikoCatalog::routeAccepted(slot,answer))return;
            if(slot.direct){fetchSeries(slot);return;}
            // Neutral "find ..." can refer to a local document, place or app.
            // No outbound lookup on typing, no replacement of local results.
            if(m_busy || count())return;
            const bool ru=QLocale().language()==QLocale::Russian;
            const auto icon=QStringLiteral("video-x-generic-symbolic");
            publish({{QStringLiteral("series:")+QString::number(slot.id),slot.title,
                      ru?QStringLiteral("Найти в TVmaze · ↓ и Enter или клик"):QStringLiteral("Look up on TVmaze · ↓ then Enter or click"),
                      ru?QStringLiteral("Сериалы"):QStringLiteral("TV series"),
                      QStringLiteral("saiko_manual_action"),icon,QVariant(icon),true,{},4,false}});
        };
        if(!SaikoIntent::optedIn()||!SaikoIntent::available()){resolved({});return;}
        SaikoIntent::request(this,{{"op","route"},{"context",slot.frame},{"slot_type","series_title"}},
                             std::move(resolved),300);
    });
    // Let a burst of typing, deletion or input-method commits settle. Never
    // resize the view for partial runner updates or a transient empty field.
    connect(&m_delay, &QTimer::timeout, this, [this] {
        if (m_query.trimmed().isEmpty()) { publish({}); return; }
        m_started = m_revision;
        const auto term=m_query.trimmed();
        const bool ru=QLocale().language()==QLocale::Russian;
        if(m_scope=="all")if(const auto currency=SaikoCurrency::parse(term)) {
            // The public preview is cache-only. No background rate requests.
            publishCurrency(term,ru,m_currencyProvider.current());
            return;
        }
        const auto actions=m_scope=="all" ? SaikoActions::find(term,ru) : QList<SaikoActions::Action>{};
        const bool palette=m_scope=="all" && SaikoActions::isPaletteQuery(term);
        if (palette && SaikoIntent::available() && (term=="/обучение"||term=="/learning")) {
            const auto group=ru?QStringLiteral("Обучение"):QStringLiteral("Learning");
            QList<Row> rows;
            rows.append({"learning:on",ru?QStringLiteral("Включить обучение"):QStringLiteral("Enable learning"),ru?QStringLiteral("Запоминать только подтверждённые действия"):QStringLiteral("Learn only confirmed actions"),group,"saiko_learning","settings-configure",QStringLiteral("settings-configure"),true,{},10,false,"on",{}});
            rows.append({"learning:off",ru?QStringLiteral("Выключить обучение"):QStringLiteral("Disable learning"),ru?QStringLiteral("Не учитывать и не записывать новые фразы"):QStringLiteral("Stop recording or using learned phrases"),group,"saiko_learning","settings-configure",QStringLiteral("settings-configure"),true,{},10,false,"off",{}});
            rows.append({"learning:reset",ru?QStringLiteral("Сбросить обучение"):QStringLiteral("Reset learning"),ru?QStringLiteral("Удалить только локальные соответствия"):QStringLiteral("Forget local associations only"),group,"saiko_learning","edit-clear",QStringLiteral("edit-clear"),true,{},10,false,"reset",{}});
            publish(std::move(rows));return;
        }
        if (!actions.isEmpty()) {
            QList<Row> rows;
            for(const auto &a:actions) {
                const auto category=a.conversion?(ru?QStringLiteral("Конвертация"):QStringLiteral("Conversion")):(ru?QStringLiteral("Действия"):QStringLiteral("Actions"));
                rows.append({a.id,a.title,a.subtitle,category,QStringLiteral("saiko_local_action"),a.icon,QVariant(a.icon),a.available,{},10,false});
            }
            publish(std::move(rows)); return;
        }
        // Text is sent to an opted-in *local* intent service only. Explicit
        // palette phrases or plausible imperative phrases can be ranked; URLs,
        // paths and regular terms stay in the native search. Never delay ordinary search.
        static const QRegularExpression cue(QStringLiteral(R"(^(?:включ\w*|переключ\w*|вруби|поставь|сделай|верни|отключи|пора|найди|хочу посмотреть|enable|switch|set|activate|turn on|find|show me)\b)"),QRegularExpression::CaseInsensitiveOption|QRegularExpression::UseUnicodePropertiesOption);
        const bool semantic=m_scope=="all" && term.size()<=160 && (palette ||
            (cue.match(term).hasMatch() && !term.contains('/') && !term.contains("://") &&
             !(SaikoCatalog::enabled() && SaikoCatalog::seriesSlot(term).id)));
        if(semantic && !SaikoIntent::available())SaikoIntent::prewarmIfOptedIn();
        if(semantic && SaikoIntent::optedIn() && SaikoIntent::available()) {
            const auto revision=m_revision;
            SaikoIntent::request(this,{{"op","rank"},{"query",term}},[this,term,revision,ru,palette](QJsonObject result){
                if(m_revision!=revision||m_suspended||!m_busy)return;
                QList<Row> rows; QSet<QString> seen;
                auto token=result.value("selection_token").toString();
                if(token.size()>128)token.clear();
                auto add=[&](QString id,bool manual){
                    if(seen.contains(id))return;
                    // No service-returned title, URL or command ever reaches dispatch.
                    for(const auto &a:SaikoActions::modes("/",ru)){
                        if(a.payload!=id)continue;
                        const auto category=manual?(ru?QStringLiteral("Выбрать для обучения"):QStringLiteral("Choose to learn")):(ru?QStringLiteral("Действия"):QStringLiteral("Actions"));
                        rows.append({QStringLiteral("intent:")+id,a.title,manual?(ru?QStringLiteral("Выбрать режим и запомнить фразу"):QStringLiteral("Choose mode and learn phrase")):a.subtitle,category,manual?QStringLiteral("saiko_manual_action"):QStringLiteral("saiko_core_action"),a.icon,QVariant(a.icon),a.available,{},10,false,id,token});seen.insert(id);break;
                    }
                };
                for(const auto &v:result.value("suggestions").toArray()) {if(rows.size()>=2)break;add(v.toObject().value("action_id").toString(),false);}
                if(palette&&!token.isEmpty())for(const auto &v:result.value("manual_choices").toArray()) {if(rows.size()>=7)break;add(v.toString(),true);}
                if(!rows.isEmpty()||palette){publish(std::move(rows));return;}
                runNativeQuery(term);
            });
            return;
        }
        if(palette){publish({});return;}
        runNativeQuery(term);
    });
    connect(this, &SearchEngine::presented, this, [this] {
        if (!m_results || !m_suspended) return;
        m_suspended = false;
        if (m_busy) m_delay.start(settleMs);
        queueCatalog();
    });
    setQuery(initial);
}

void SearchEngine::runNativeQuery(const QString &term)
{
    m_results->setQueryString(term);
    finishQuery();
}

KRunner::ResultsModel *SearchEngine::modelForScope()
{
    // Never launch the browser runner and filter it out afterwards. Give
    // each scope its own immutable allowlist and create it only on demand.
    auto &source = m_models[m_scope];
    if (source) return source.get();
    auto &config = m_scope == "tabs" ? m_tabConfig : m_config;
    source = std::make_unique<KRunner::ResultsModel>(config.group("Plugins"), config.group("State"));
    auto *model = source.get();
    auto *manager = model->runnerManager();
    manager->setHistoryEnabled(false);
    manager->setAllowedRunners(providers.value(m_scope));
    model->setLimit(30);
    connect(model, &KRunner::ResultsModel::queryingChanged, this, [this, model] {
        if (model == m_results) finishQuery();
    });
    connect(model, &KRunner::ResultsModel::queryStringChangeRequested, this,
            [this, model](const QString &text, int cursor) {
        if (model == m_results && !m_suspended && !m_busy) Q_EMIT queryRequested(text, cursor);
    });
    manager->setupMatchSession();
    return model;
}

SearchEngine::~SearchEngine()
{
    ++m_revision;
    m_suspended = true;
    m_delay.stop();cancelCurrency();
    m_results = nullptr;
    // clear() cancels results, not an in-flight plugin call. RunnerManager
    // asks its worker threads to quit during destruction, without joining
    // them. Finish those calls before QApplication and KDE globals go away.
    QList<QPointer<QThread>> workers;
    for (auto &[scope, model] : m_models) {
        model->clear();
        auto *manager = model->runnerManager();
        manager->matchSessionComplete();
        for (auto *runner : manager->runners()) {
            auto *worker = runner->thread();
            if (worker && worker != QThread::currentThread()) workers.append(worker);
        }
    }
    m_models.clear();
    // A worker can still require a synchronous call into the main thread.
    // Keep serving Qt events without accepting input until it has finished.
    for (const auto &worker : workers) {
        if (!worker) continue;
        QEventLoop loop;
        connect(worker, &QThread::finished, &loop, &QEventLoop::quit, Qt::QueuedConnection);
        if (worker->isRunning()) loop.exec(QEventLoop::ExcludeUserInputEvents);
        if (worker) worker->wait();
    }
}

QHash<int, QByteArray> SearchEngine::roleNames() const
{
    return {{Title, "title"}, {Subtitle, "subtitle"}, {Category, "category"},
            {IconName, "iconName"}, {IconSource, "iconSource"}, {RunnerId, "runnerId"},
            {Available, "available"}, {ResultId, "resultId"}};
}

bool SearchEngine::strongMatch() const
{
    // A hit in a hidden keyword or in the body of a document is useful,
    // but should not outrank an explicit question to the optional assistant.
    return std::any_of(m_rows.cbegin(), m_rows.cend(), [](const Row &row) {
        return row.available && (row.rank >= 4
            || (row.rank == 3 && (row.runner == "baloosearch" || row.runner == "krunner_recentdocuments")));
    });
}

int SearchEngine::sections() const
{
    int count = 0;
    QString previous;
    for (const auto &row : m_rows) {
        if (!row.category.isEmpty() && row.category != previous) ++count;
        previous = row.category;
    }
    return count;
}

QString SearchEngine::idAt(int row) const
{
    return row >= 0 && row < count() ? m_rows.at(row).key : QString();
}

int SearchEngine::indexForId(const QString &id) const
{
    for (int i = 0; i < count(); ++i)
        if (m_rows.at(i).key == id) return i;
    return -1;
}

QVariant SearchEngine::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= count()) return {};
    const auto &row = m_rows.at(index.row());
    switch (role) {
    case ResultId: return row.key;
    case Title: case Qt::DisplayRole: return row.title;
    case Subtitle: return row.subtitle;
    case Category: return row.category;
    case IconName: return row.iconName;
    case IconSource: case Qt::DecorationRole: return row.icon;
    case RunnerId: return row.runner;
    case Available: return row.available;
    default: return {};
    }
}

void SearchEngine::setBusy(bool busy)
{
    if (m_busy == busy) return;
    m_busy = busy;
    Q_EMIT busyChanged();
}

void SearchEngine::setScope(const QString &scope)
{
    if (!m_results || scope == m_scope || !providers.contains(scope)) return;
    ++m_revision;
    clearCatalog();cancelCurrency();
    m_delay.stop();
    setBusy(true);
    m_results->clear();
    setError({});
    // Keep old rows during edits within a scope, but never show tab titles
    // or retain clickable indices after a switch back to local search.
    if (!m_rows.isEmpty()) {
        beginRemoveRows({}, 0, count() - 1);
        m_rows.clear();
        endRemoveRows();
        Q_EMIT countChanged();
    }
    m_scope = scope;
    m_results = modelForScope();
    queueCatalog();
    if (!m_suspended) m_delay.start(0);
    Q_EMIT scopeChanged();
}

void SearchEngine::setQuery(const QString &text)
{
    if (!m_results || text == m_query) return;
    const auto term = text.trimmed();
    // A space between words is another keystroke. Reuse an identical
    // trimmed query only after its results have actually been published.
    const bool changed = m_busy || term != m_query.trimmed();
    // An initial query or a paste into a settled empty field already has
    // a complete term. Defer one event turn so a same-turn clear can cancel.
    const bool ready = !m_busy && m_query.isEmpty() && term.size() >= 3;
    m_query = text;
    clearCatalog();
    if (changed) {
        cancelCurrency();
        ++m_revision;
        setBusy(true);
        setError({});
        // Cancel only the native query. Its indices can no longer be run,
        // but the view still owns the preceding labels, icons and stable IDs.
        m_delay.stop();
        m_results->clear();
        if (!m_suspended) m_delay.start(ready ? 0 : settleMs);
    }
    queueCatalog();
    Q_EMIT queryChanged();
    if (!changed && !m_busy) Q_EMIT resultsCommitted();
}

void SearchEngine::finishQuery()
{
    if (!m_results || m_results->querying() || m_started != m_revision || !m_busy) return;
    // KRunner can complete synchronously or emit its final model changes in
    // the same event. Ignore queued completions overtaken by another edit.
    QTimer::singleShot(0, this, [this, revision = m_revision] {
        const auto term = m_query.trimmed();
        if (!m_busy || m_revision != revision || m_results->querying()
            || m_results->queryString() != term) return;

        QList<Row> rows;
        QSet<QString> seen;
        bool direct = false;
        for (int i = 0; i < m_results->rowCount(); ++i) {
            const auto idx = m_results->index(i, 0);
            const auto match = m_results->getQueryMatch(idx);
            if (!permitted(match, m_scope)) continue;
            const auto key = identity(match);
            if (seen.contains(key)) continue;
            seen.insert(key);
            const auto runner = match.runner()->id();
            auto title = match.text();
            auto subtitle = match.subtext();
            auto name = match.iconName();
            auto category = match.matchCategory();
            if (runner == "browsertabs") {
                // Browser integration may return a URL in place of a title
                // or an icon. Do not hand paths, credentials or URLs to QML.
                const bool ru = QLocale().language() == QLocale::Russian;
                subtitle = tabHost(match);
                if (title.trimmed().isEmpty() || title.contains("://"))
                    title = !subtitle.isEmpty() ? subtitle : ru ? QStringLiteral("Вкладка") : QStringLiteral("Tab");
                name = QStringLiteral("internet-web-browser");
                category = ru ? QStringLiteral("Вкладки") : QStringLiteral("Tabs");
            }
            QVariant icon = name;
            if (name.isEmpty()) {
                const auto image = match.icon();
                icon = image.isNull() ? QVariant(QStringLiteral("system-search-symbolic")) : QVariant(image);
            }

            // Runner scores use different scales. Compare visible text first,
            // then retain KRunner's ordering within each class of matches.
            const auto insensitive = Qt::CaseInsensitive;
            const int rank = runner == "calculator" ? 8
                : !title.compare(term, insensitive) ? (runner == "krunner_services" ? 7 : 6)
                : title.startsWith(term, insensitive) ? 5
                : !subtitle.compare(term, insensitive) ? 4
                : title.contains(term, insensitive) ? 3
                : subtitle.contains(term, insensitive) || name.contains(term, insensitive) ? 2 : 0;
            direct |= rank > 0;
            // "dol" also fuzzy-matches Konsole and Volume in the apps
            // runner. Suppress weak hidden matches only with a direct hit.
            // Keep Baloo content matches and typo-only queries intact.
            const bool weak = rank == 0 && match.categoryRelevance() < 70
                && ((runner == "krunner_services" && match.relevance() < 300)
                 || (runner == "krunner_systemsettings" && match.relevance() < .4));
            rows.push_back({key, title, subtitle, category, runner, name, icon,
                            match.isEnabled(), idx, rank, weak});
        }
        if (direct) rows.removeIf([](const Row &r) { return r.weak; });
        std::stable_sort(rows.begin(), rows.end(), [](const Row &a, const Row &b) { return a.rank > b.rank; });
        // A section takes the position of its best result. Keep its remaining
        // rows in score order instead of repeating the same header further down.
        QHash<QString, int> sections;
        for (const auto &row : std::as_const(rows))
            if (!sections.contains(row.category)) sections.insert(row.category, sections.size());
        std::stable_sort(rows.begin(), rows.end(), [&sections](const Row &a, const Row &b) {
            return sections.value(a.category) < sections.value(b.category);
        });
        publish(std::move(rows));
    });
}

void SearchEngine::publish(QList<Row> rows)
{
    const auto revision = m_revision;
    const int oldCount = count();
    // Insert or move retained rows to their final positions before removing
    // the tail. A nonempty replacement never exposes an empty list to QML.
    for (int i = 0; i < rows.size(); ++i) {
        const auto &next = rows.at(i);
        const int from = indexForId(next.key);
        if (from < 0) {
            beginInsertRows({}, i, i);
            m_rows.insert(i, next);
            endInsertRows();
            continue;
        }
        if (from != i) {
            beginMoveRows({}, from, from, {}, i);
            m_rows.move(from, i);
            endMoveRows();
        }
        auto &old = m_rows[i];
        const bool changed = old.title != next.title || old.subtitle != next.subtitle
            || old.category != next.category || old.iconName != next.iconName
            || old.icon != next.icon || old.available != next.available;
        old = next;
        if (changed) Q_EMIT dataChanged(index(i), index(i));
    }
    if (count() > rows.size()) {
        beginRemoveRows({}, rows.size(), count() - 1);
        m_rows.resize(rows.size());
        endRemoveRows();
    }
    if (count() != oldCount) Q_EMIT countChanged();
    // A view can synchronously edit the query from a model signal. Do not
    // mark that newer request as finished or enable its previous actions.
    if (revision != m_revision) return;
    setBusy(false);
    if (revision == m_revision) Q_EMIT resultsCommitted();
}

bool SearchEngine::activate(int row){return activateRow(row,false);}
bool SearchEngine::activateExplicit(int row){return activateRow(row,true);}
bool SearchEngine::activateRow(int row,bool explicitChoice)
{
    if (row < 0 || row >= count() || m_busy || m_suspended || m_query.trimmed().isEmpty()) return false;
    const auto rowData=m_rows.at(row);
    const bool semantic=rowData.runner=="saiko_core_action"||rowData.runner=="saiko_manual_action";
    // Reuse the manual-choice contract of SearchResults. A default cursor,
    // a hover or a pending Enter from the previous result is not consent.
    if(rowData.runner=="saiko_manual_action" && rowData.key.startsWith("series:")){
        if(!explicitChoice||m_scope!="all"||!SaikoCatalog::enabled()||!m_catalog.isEmpty())return false;
        const auto slot=SaikoCatalog::seriesSlot(m_query);
        if(!slot.id||slot.direct||rowData.key!="series:"+QString::number(slot.id))return false;
        fetchSeries(slot);
        return true;
    }
    if(rowData.runner=="saiko_learning") {
        if(m_scope!="all"||!SaikoIntent::available()||(m_query.trimmed()!="/learning"&&m_query.trimmed()!="/обучение"))return false;
        QJsonObject req; if(rowData.coreAction=="reset")req={{"op","reset"}};
        else if(rowData.coreAction=="on"||rowData.coreAction=="off")req={{"op","learning"},{"enabled",rowData.coreAction=="on"}};
        else return false;
        setBusy(true);SaikoIntent::request(this,req,[this,revision=m_revision](QJsonObject result){
            if(m_revision!=revision||m_suspended)return;setBusy(false);
            if(result.isEmpty()){setError(QLocale().language()==QLocale::Russian?QStringLiteral("Локальный поиск недоступен"):QStringLiteral("Local intent unavailable"));return;}
            m_suspended=true;Q_EMIT closeRequested(true);
        },500);return true;
    }
    if (rowData.runner=="saiko_local_action"||semantic) {
        if (m_scope!="all"||(rowData.runner=="saiko_manual_action"&&!explicitChoice)) return false;
        const bool ru=QLocale().language()==QLocale::Russian;
        const bool currency=!semantic&&rowData.key.startsWith("currency:");
        const auto actions=semantic?SaikoActions::modes("/",ru):currency?
            SaikoActions::convertCurrency(m_query.trimmed(),ru,m_currencyProvider.current(),m_currencyProvider.today()):SaikoActions::find(m_query.trimmed(),ru);
        for (const auto &action:actions) {
            if(semantic?action.payload!=rowData.coreAction:action.id!=idAt(row)) continue;
            if(action.conversion) {
                if(!rowData.available||!action.available||action.payload.isEmpty()||!QGuiApplication::clipboard()) return false;
                // A Moscow-day rollover or updated rate cannot silently copy a value different from the visible row.
                if(currency&&(action.title!=rowData.title||action.subtitle!=rowData.subtitle))return false;
                QGuiApplication::clipboard()->setText(action.payload);
                m_suspended=true; Q_EMIT closeRequested(true); return true;
            }
            // Fixed destination, method and allowlisted payload from catalogue;
            // user must explicitly activate a fresh result with Enter/click.
            auto request=QDBusMessage::createMethodCall("org.saiko.T1","/SaikoT1","org.saiko.T1","Mode");
            request << action.payload;
            auto *watcher=new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(request,2500),this);
            setBusy(true);
            connect(watcher,&QDBusPendingCallWatcher::finished,this,[this,watcher,revision=m_revision,ru,token=rowData.selectionToken,actionId=action.payload]{
                QDBusPendingReply<QString> reply=*watcher; watcher->deleteLater();
                if(m_revision!=revision || m_suspended) return;
                setBusy(false);
                if(reply.isError() || reply.value()!="ok") {
                    setError(ru?QStringLiteral("Не удалось переключить режим"):QStringLiteral("Could not switch mode"));
                    return;
                }
                // Only report an explicitly accepted mode selection, never just display or typing.
                if(!token.isEmpty())SaikoIntent::request(this,{{"op","confirm"},{"selection_token",token},{"action_id",actionId},{"successful_selection",true}},[](QJsonObject){},500);
                m_suspended=true; Q_EMIT closeRequested(true);
            });
            return true;
        }
        return false;
    }
    if(m_results->queryString()!=m_query.trimmed()) return false;
    const auto source = m_rows.at(row).source;
    if (!source.isValid() || source.model() != m_results) return false;
    const auto match = m_results->getQueryMatch(source);
    if (!permitted(match, m_scope) || !match.isEnabled() || identity(match) != idAt(row)) {
        setError(QLocale().language() == QLocale::Russian
            ? QStringLiteral("Результат недоступен") : QStringLiteral("Result unavailable"));
        return false;
    }
    // KRunner handles launching through KIO and informational matches such
    // as calculator results. Its return value means the view may be closed.
    if (match.runner()->id() == "krunner_recentdocuments" || match.runner()->id() == "baloosearch") {
        for (const auto &url : match.urls()) {
            const QFileInfo target(url.toLocalFile());
            if (!target.exists() || (!target.isDir() && (!target.isFile() || target.isExecutable()
                || target.suffix().compare("desktop", Qt::CaseInsensitive) == 0))) {
                setError(QLocale().language() == QLocale::Russian
                    ? QStringLiteral("Откройте этот файл в Dolphin") : QStringLiteral("Open this file in Dolphin"));
                return false;
            }
        }
    }
    if (m_results->run(source)) {
        m_suspended = true;
        Q_EMIT closeRequested(true);
    }
    return true;
}

void SearchEngine::setError(const QString &text)
{
    if (m_error == text) return;
    m_error = text;
    Q_EMIT errorTextChanged();
}

void SearchEngine::clear()
{
    if (!m_results) return;
    setQuery({});
    m_delay.stop();
    if (m_busy || count()) publish({});
}

void SearchEngine::close()
{
    if (!m_results) return;
    // Keep the last complete rows visible and inert through the exit.
    // Never launch runners halfway through a dismissal or after shutdown.
    m_suspended = true;
    clearCatalog();cancelCurrency();
    if (m_busy) {
        ++m_revision;
        m_delay.stop();
        m_results->clear();
    }
    Q_EMIT closeRequested(false);
}

void SearchEngine::cancelCurrency(){m_currencyDelay.stop();m_currencyProvider.cancelWaiter();}
void SearchEngine::publishCurrency(const QString &term,bool ru,const std::optional<SaikoCurrency::Table> &table){
    QList<Row> rows;const auto actions=SaikoActions::convertCurrency(term,ru,table,m_currencyProvider.today());
    for(const auto &a:actions)rows.append({a.id,a.title,a.subtitle,ru?QStringLiteral("Конвертация"):QStringLiteral("Conversion"),QStringLiteral("saiko_local_action"),a.icon,QVariant(a.icon),a.available,{},10,false});
    publish(std::move(rows));
}
void SearchEngine::clearCatalog(){
    ++m_catalogEpoch;
    m_catalogDelay.stop();m_catalogProvider.cancel();
    if(!m_catalog.isEmpty()){m_catalog.clear();Q_EMIT mediaCatalogChanged();}
}
void SearchEngine::queueCatalog(){
    if(!m_suspended && m_scope=="all" && m_query.size()<=160 &&
       m_query.contains(' ') && SaikoCatalog::enabled())m_catalogDelay.start(450);
}
void SearchEngine::fetchSeries(const SaikoCatalog::SeriesSlot &slot){
    const auto revision=m_revision;
    const auto query=m_query;
    m_catalogProvider.lookup(slot,QLocale().language()==QLocale::Russian,[this,revision,query](QVariantList rows){
        if(m_suspended||m_revision!=revision||m_query!=query||m_scope!="all"||rows.isEmpty()||
           !SaikoCatalog::enabled())return;
        m_catalog={{"query",query},{"source","TVmaze"},{"items",rows}};
        Q_EMIT mediaCatalogChanged();
    });
}
bool SearchEngine::openCatalogResult(const QString &id,const QString &url){
    if(m_suspended||m_busy||m_scope!="all"||!SaikoCatalog::enabled()||m_catalog.value("query").toString()!=m_query||!SaikoCatalog::safeDetail(QUrl(url,QUrl::StrictMode)))return false;
    for(const auto &v:m_catalog.value("items").toList()){const auto row=v.toMap();
        if(row.value("id").toString()==id&&row.value("catalogUrl").toString()==url&&row.value("actionId").toString()=="open_catalog"){
            if(!QDesktopServices::openUrl(QUrl(url)))return false;
            m_suspended=true;clearCatalog();Q_EMIT closeRequested(true);return true;
        }
    }return false;
}
