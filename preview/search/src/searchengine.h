// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <KConfig>
#include <KRunner/ResultsModel>
#include <QAbstractListModel>
#include <QTimer>
#include "../core/catalogprovider.h"
#include "cbrprovider.h"
#include <map>
#include <memory>

// Keep the last complete list visible while KRunner collects another query.
// Each result retains a persistent native index only for its own generation.
class SearchEngine final : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QAbstractItemModel *model READ model CONSTANT)
    Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY queryChanged)
    Q_PROPERTY(QString scope READ scope WRITE setScope NOTIFY scopeChanged)
    Q_PROPERTY(QString initialQuery READ initialQuery CONSTANT)
    Q_PROPERTY(QString errorText READ errorText NOTIFY errorTextChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(bool strongMatch READ strongMatch NOTIFY resultsCommitted)
    Q_PROPERTY(int sections READ sections NOTIFY resultsCommitted)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(bool light READ light CONSTANT)
    Q_PROPERTY(int motion READ motion CONSTANT)
    Q_PROPERTY(QVariantMap mediaCatalog READ mediaCatalog NOTIFY mediaCatalogChanged)
public:
    enum Role { Title = Qt::UserRole + 100, Subtitle, Category, IconName,
                IconSource, RunnerId, Available, ResultId };
    explicit SearchEngine(bool light, int motion, const QString &initial = {}, QObject *parent = nullptr, SaikoCurrency::Provider::Options currencyOptions = {});
    ~SearchEngine() override;
    QHash<int, QByteArray> roleNames() const override;
    int rowCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : count(); }
    QVariant data(const QModelIndex &index, int role) const override;
    QAbstractItemModel *model() { return this; }
    QString initialQuery() const { return m_initial; }
    QString query() const { return m_query; }
    void setQuery(const QString &query);
    QString scope() const { return m_scope; }
    void setScope(const QString &scope);
    QString errorText() const { return m_error; }
    bool busy() const { return m_busy; }
    bool strongMatch() const;
    int sections() const;
    int count() const { return m_rows.size(); }
    bool light() const { return m_light; }
    int motion() const { return m_motion; }
    QVariantMap mediaCatalog() const { return m_catalog; }
    Q_INVOKABLE bool openCatalogResult(const QString &id,const QString &url);

    Q_INVOKABLE QString idAt(int row) const;
    Q_INVOKABLE int indexForId(const QString &id) const;
    Q_INVOKABLE bool activate(int row);
    Q_INVOKABLE bool activateExplicit(int row);
    Q_INVOKABLE void clear();
    Q_INVOKABLE void close();

Q_SIGNALS:
    void queryChanged();
    void mediaCatalogChanged();
    void scopeChanged();
    void busyChanged();
    void countChanged();
    void resultsCommitted();
    void errorTextChanged();
    void presented();
    void closeRequested(bool launched);
    void queryRequested(const QString &text, int cursor);

private:
    struct Row {
        QString key, title, subtitle, category, runner, iconName;
        QVariant icon;
        bool available;
        QPersistentModelIndex source;
        int rank;
        bool weak;
        QString coreAction, selectionToken;
    };
    bool activateRow(int row,bool explicitChoice);
    void runNativeQuery(const QString &term);
    KRunner::ResultsModel *modelForScope();
    void finishQuery();
    void publish(QList<Row> rows);
    void setBusy(bool busy);
    void setError(const QString &text);
    void clearCatalog();
    void queueCatalog();
    void fetchSeries(const SaikoCatalog::SeriesSlot &slot);
    void cancelCurrency();
    void publishCurrency(const QString &term,bool ru,const std::optional<SaikoCurrency::Table> &table);

    const bool m_light;
    const int m_motion;
    const QString m_initial;
    QString m_query, m_error;
    QString m_scope = QStringLiteral("all");
    KConfig m_config;
    KConfig m_tabConfig{QString(), KConfig::SimpleConfig};
    std::map<QString, std::unique_ptr<KRunner::ResultsModel>> m_models;
    KRunner::ResultsModel *m_results = nullptr;
    QTimer m_delay, m_catalogDelay, m_currencyDelay;
    SaikoCatalog::Provider m_catalogProvider;
    SaikoCurrency::Provider m_currencyProvider;
    QVariantMap m_catalog;
    QList<Row> m_rows;
    quint64 m_revision = 0, m_started = 0, m_catalogEpoch = 0;
    bool m_busy = false, m_suspended = false;
};
