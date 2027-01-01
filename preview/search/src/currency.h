// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QDate>
#include <QDateTime>
#include <QTimeZone>
#include <QXmlStreamReader>
#include <QSet>
#include <QDir>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>
#include <QUrlQuery>
#include <unistd.h>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <utility>
#include <cmath>
#include <optional>

namespace SaikoCurrency {
struct Query { double amount; QString source,target; };
struct Quote { double value; QDate date; bool stale; };
struct Table { QDate asOf,effective; QHash<QString,double> rubPerUnit; };
constexpr qsizetype maxXml=128*1024, maxCache=64*1024;
inline QDate moscowDate(const QDateTime &utc=QDateTime::currentDateTimeUtc()) {
    const QTimeZone zone("Europe/Moscow");return zone.isValid()&&utc.isValid()?utc.toTimeZone(zone).date():QDate{};
}
inline QString code(QString term) {
    static const QHash<QString,QString> names={
        {"usd","USD"},{"$","USD"},{"dollar","USD"},{"dollars","USD"},{"доллар","USD"},{"доллара","USD"},{"долларов","USD"},{"доллары","USD"},{"долларах","USD"},{"долларе","USD"},
        {"rub","RUB"},{"₽","RUB"},{"ruble","RUB"},{"rubles","RUB"},{"rouble","RUB"},{"roubles","RUB"},{"руб","RUB"},{"руб.","RUB"},{"рубль","RUB"},{"рубля","RUB"},{"рублей","RUB"},{"рубли","RUB"},{"рублях","RUB"},{"рубле","RUB"},
        {"eur","EUR"},{"€","EUR"},{"euro","EUR"},{"euros","EUR"},{"евро","EUR"},
        {"cny","CNY"},{"rmb","CNY"},{"yuan","CNY"},{"юань","CNY"},{"юаня","CNY"},{"юаней","CNY"},{"юани","CNY"},
        {"gbp","GBP"},{"£","GBP"},{"pound sterling","GBP"},{"фунт стерлингов","GBP"},{"фунтов стерлингов","GBP"},{"фунты стерлингов","GBP"},
        {"jpy","JPY"},{"yen","JPY"},{"иена","JPY"},{"иен","JPY"},{"йена","JPY"},{"йен","JPY"},{"chf","CHF"},{"hkd","HKD"}
    };
    return names.value(term.simplified().toCaseFolded());
}
inline std::optional<Query> parse(const QString &term) {
    if(term.size()>100)return {};
    static const QRegularExpression pattern(QStringLiteral(R"(^([+-]?\d{1,15}(?:[.,]\d{1,8})?)\s*([^\d]+?)\s+(?:в|to|in|->|=)\s*([^\d]+)$)"),QRegularExpression::CaseInsensitiveOption|QRegularExpression::UseUnicodePropertiesOption);
    auto m=pattern.match(term.trimmed());if(!m.hasMatch())return {};
    auto amount=m.captured(1);amount.replace(',','.');bool ok=false;const double number=amount.toDouble(&ok);
    const auto a=code(m.captured(2)),b=code(m.captured(3));
    if(!ok||!std::isfinite(number)||std::abs(number)>1e12||a.isEmpty()||b.isEmpty())return {};
    return Query{number,a,b};
}
inline bool isoCode(const QString &code) {
    static const QRegularExpression allowed(QStringLiteral("^[A-Z]{3}$"));return allowed.match(code).hasMatch();
}
inline bool validRate(double n){return std::isfinite(n)&&n>0&&n<=1e12;}
inline std::optional<double> positiveDecimal(QString s) {
    static const QRegularExpression allowed(QStringLiteral(R"(^[0-9]{1,14}(?:[.,][0-9]{1,12})?$)"));
    if(!allowed.match(s).hasMatch())return {};s.replace(',','.');bool ok=false;double result=s.toDouble(&ok);
    if(!ok||!validRate(result))return {};return result;
}
inline QUrl dailyUrl(const QDate &moscow) {
    if(!moscow.isValid())return {};QUrl url(QStringLiteral("https://www.cbr.ru/scripts/XML_daily.asp"));QUrlQuery q;
    q.addQueryItem(QStringLiteral("date_req"),moscow.toString(QStringLiteral("dd/MM/yyyy")));url.setQuery(q);return url;
}
inline std::optional<Table> parseXml(const QByteArray &bytes,const QDate &requested) {
    if(!requested.isValid()||bytes.isEmpty()||bytes.size()>maxXml||bytes.contains('\0')||bytes.contains("<!DOCTYPE")||bytes.contains("<!ENTITY"))return {};
    QXmlStreamReader xml(bytes);xml.setEntityExpansionLimit(1024);
    if(!xml.readNextStartElement()||xml.name()!=QStringLiteral("ValCurs")||!xml.namespaceUri().isEmpty())return {};
    const auto dateString=xml.attributes().value(QStringLiteral("Date")).toString();
    const auto effective=QDate::fromString(dateString,QStringLiteral("dd.MM.yyyy"));
    if(!effective.isValid()||effective.toString(QStringLiteral("dd.MM.yyyy"))!=dateString||effective>requested)return {};
    Table t{requested,effective,{}};QSet<QString> ids;
    while(xml.readNextStartElement()) {
        if(xml.name()!=QStringLiteral("Valute")||!xml.namespaceUri().isEmpty()||t.rubPerUnit.size()>=256)return {};
        const auto id=xml.attributes().value(QStringLiteral("ID")).toString();
        static const QRegularExpression idPattern(QStringLiteral("^R[0-9]{4,8}[A-Z]{0,2}$"));
        if(!idPattern.match(id).hasMatch()||ids.contains(id))return {};ids.insert(id);
        QHash<QString,QString> fields;
        while(xml.readNextStartElement()) {
            const auto key=xml.name().toString();
            if(!xml.namespaceUri().isEmpty()||fields.contains(key)||!QStringList{"NumCode","CharCode","Nominal","Name","Value","VunitRate"}.contains(key))return {};
            const auto v=xml.readElementText(QXmlStreamReader::ErrorOnUnexpectedElement).trimmed();
            if(xml.hasError()||v.isEmpty()||v.size()>256)return {};fields.insert(key,v);
        }
        if(xml.hasError()||xml.name()!=QStringLiteral("Valute"))return {};
        const auto code=fields.value("CharCode");const auto nominalString=fields.value("Nominal");
        static const QRegularExpression nominalPattern(QStringLiteral("^[1-9][0-9]{0,8}$"));
        if(!isoCode(code)||code=="RUB"||t.rubPerUnit.contains(code)||!nominalPattern.match(nominalString).hasMatch())return {};
        bool nominalOk=false;const auto nominal=nominalString.toUInt(&nominalOk);const auto value=positiveDecimal(fields.value("Value"));
        if(!nominalOk||!nominal||!value||!validRate(*value/nominal))return {};
        // CBR's informational VunitRate can be scientific notation (IRR).
        // Never use it for arithmetic: normalize the primary Value/Nominal pair.
        if(fields.contains("VunitRate")) {
            static const QRegularExpression unitPattern(QStringLiteral(R"(^[0-9]{1,14}(?:[.,][0-9]{1,12})?(?:[eE][+-]?[0-9]{1,2})?$)"));
            auto unit=fields.value("VunitRate");if(!unitPattern.match(unit).hasMatch())return {};unit.replace(',','.');bool unitOk=false;const double rate=unit.toDouble(&unitOk);if(!unitOk||!validRate(rate))return {};
        }
        t.rubPerUnit.insert(code,*value/nominal);
    }
    if(xml.hasError()||xml.name()!=QStringLiteral("ValCurs")||t.rubPerUnit.isEmpty())return {};
    while(!xml.atEnd())xml.readNext();if(xml.hasError())return {};
    return t;
}
inline std::optional<Quote> quote(const Query &q,const std::optional<Table> &table,const QDate &today) {
    if(!today.isValid())return {};
    if(q.source==q.target)return Quote{q.amount,today,false};
    if(!table||!table->asOf.isValid()||!table->effective.isValid()||table->effective>table->asOf||table->asOf>today)return {};
    const auto rate=[&](const QString &c){return c=="RUB"?1.:table->rubPerUnit.value(c,0.);};
    const double from=rate(q.source),to=rate(q.target);if(!validRate(from)||!validRate(to))return {};
    const double value=q.amount*from/to;if(!std::isfinite(value)||std::abs(value)>1e18)return {};
    // A current Moscow-date response is authoritative even on a long holiday.
    // Once the requested date changes, we cannot assert that the table has not been superseded.
    return Quote{value,table->effective,table->asOf!=today};
}
inline QByteArray encodeCache(const Table &t) {
    QJsonObject rates;for(auto i=t.rubPerUnit.constBegin();i!=t.rubPerUnit.constEnd();++i)rates.insert(i.key(),i.value());
    return QJsonDocument(QJsonObject{{"version",1},{"source","https://www.cbr.ru/scripts/XML_daily.asp"},{"asOf",t.asOf.toString(Qt::ISODate)},{"effective",t.effective.toString(Qt::ISODate)},{"rubPerUnit",rates}}).toJson(QJsonDocument::Compact);
}
inline std::optional<Table> decodeCache(const QByteArray &bytes,const QDate &today) {
    if(!today.isValid()||bytes.isEmpty()||bytes.size()>maxCache)return {};
    QJsonParseError err;auto doc=QJsonDocument::fromJson(bytes,&err);if(err.error!=QJsonParseError::NoError||!doc.isObject())return {};
    const auto o=doc.object();const QStringList keys=o.keys();if(QSet<QString>(keys.begin(),keys.end())!=QSet<QString>{"version","source","asOf","effective","rubPerUnit"}||o.value("version").toDouble()!=1||o.value("source").toString()!="https://www.cbr.ru/scripts/XML_daily.asp"||!o.value("rubPerUnit").isObject())return {};
    const auto asOf=QDate::fromString(o.value("asOf").toString(),Qt::ISODate),effective=QDate::fromString(o.value("effective").toString(),Qt::ISODate);
    if(!asOf.isValid()||!effective.isValid()||asOf.toString(Qt::ISODate)!=o.value("asOf").toString()||effective.toString(Qt::ISODate)!=o.value("effective").toString()||effective>asOf||asOf>today)return {};
    const auto rates=o.value("rubPerUnit").toObject();if(rates.isEmpty()||rates.size()>256)return {};
    Table table{asOf,effective,{}};for(auto i=rates.constBegin();i!=rates.constEnd();++i) {if(!isoCode(i.key())||i.key()=="RUB"||!i.value().isDouble()||!validRate(i.value().toDouble()))return {};table.rubPerUnit.insert(i.key(),i.value().toDouble());}return table;
}
inline QString defaultCacheDirectory() {
    const auto base=QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation);return base.isEmpty()?QString():base+"/saiko-t1-currency";
}
class Cache final {
    const QString dir;
    static bool privatePermissions(const QFileInfo &i){return i.ownerId()==::getuid()&&!i.isSymLink()&&!(i.permissions()&(QFileDevice::ReadGroup|QFileDevice::WriteGroup|QFileDevice::ExeGroup|QFileDevice::ReadOther|QFileDevice::WriteOther|QFileDevice::ExeOther));}
    bool privateDirectory(bool create)const {
        if(dir.isEmpty()||!QDir::isAbsolutePath(dir))return false;
        QFileInfo i(dir);if(!i.exists()&&create){if(i.isSymLink()||!QDir().mkpath(dir)||!QFile::setPermissions(dir,QFileDevice::ReadOwner|QFileDevice::WriteOwner|QFileDevice::ExeOwner))return false;i.refresh();}
        return i.isDir()&&privatePermissions(i);
    }
public:
    explicit Cache(QString path=defaultCacheDirectory()):dir(std::move(path)){}
    QString path()const{return dir+"/cbr-daily-v1.json";}
    std::optional<Table> load(const QDate &today)const {
        if(!privateDirectory(false))return {};QFileInfo i(path());if(!i.isFile()||!privatePermissions(i)||i.size()>maxCache)return {};
        QFile f(path());if(!f.open(QIODevice::ReadOnly))return {};return decodeCache(f.read(maxCache+1),today);
    }
    bool store(const Table &table,const QDate &today)const {
        const auto bytes=encodeCache(table);if(!decodeCache(bytes,today)||!privateDirectory(true))return false;
        QFileInfo i(path());if(i.isSymLink()||(i.exists()&&(!i.isFile()||!privatePermissions(i))))return false;
        if(const auto prior=load(today);prior&&(prior->asOf>table.asOf||prior->effective>table.effective))return false;
        QSaveFile f(path());f.setDirectWriteFallback(false);if(!f.open(QIODevice::WriteOnly)||!f.setPermissions(QFileDevice::ReadOwner|QFileDevice::WriteOwner)||f.write(bytes)!=bytes.size()) {f.cancelWriting();return false;}return f.commit();
    }
};
inline QString format(double value, bool ru) {
    auto locale=ru?QLocale(QLocale::Russian):QLocale(QLocale::English);return locale.toString(value,'f',2);
}
inline QString symbol(const QString &c) {return c=="RUB"?QStringLiteral("₽"):c=="USD"?QStringLiteral("$"):c=="EUR"?QStringLiteral("€"):c;}
}
