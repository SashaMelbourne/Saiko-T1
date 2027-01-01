// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QString>
#include <QStringList>
#include <QList>
#include <QRegularExpression>
#include <QLocale>
#include <QFileInfo>
#include <cmath>
#include "currency.h"

namespace SaikoActions {
struct Action {
    QString id, title, subtitle, icon, payload;
    bool conversion = false;
    bool available = true;
};
struct Unit { QStringList names; QString dimension, ru, en; double factor, shift = 0; };
inline const QList<Unit> units = {
    {{"mm","мм"},"length","мм","mm",.001}, {{"cm","см"},"length","см","cm",.01},
    {{"m","м","метр","метры","метров"},"length","м","m",1}, {{"km","км","километр","километров"},"length","км","km",1000},
    {{"in","inch","inches","дюйм","дюймы","дюймов"},"length","дюйм","in",.0254}, {{"ft","foot","feet","фут","футов"},"length","фут","ft",.3048},
    {{"mi","mile","miles","миля","мили","миль"},"length","миль","mi",1609.344},
    {{"g","г","грамм","граммов"},"mass","г","g",.001}, {{"kg","кг","килограмм","килограммов"},"mass","кг","kg",1},
    {{"lb","lbs","pound","pounds","фунт","фунтов"},"mass","фунт","lb",.45359237}, {{"oz","унция","унций"},"mass","унц.","oz",.028349523125},
    {{"s","sec","сек","сек.","с","секунд"},"time","с","s",1}, {{"min","мин","мин.","минут"},"time","мин","min",60}, {{"h","hr","ч","час","часов"},"time","ч","h",3600}, {{"d","day","days","д","день","дней"},"time","д","d",86400},
    {{"b","байт","байтов"},"data","Б","B",1}, {{"kb","кб"},"data","КБ","KB",1000}, {{"mb","мб"},"data","МБ","MB",1e6}, {{"gb","гб"},"data","ГБ","GB",1e9}, {{"tb","тб"},"data","ТБ","TB",1e12},
    {{"kib","киб"},"data","КиБ","KiB",1024}, {{"mib","миб"},"data","МиБ","MiB",1048576}, {{"gib","гиб"},"data","ГиБ","GiB",1073741824}, {{"tib","тиб"},"data","ТиБ","TiB",1099511627776.0},
    {{"c","°c","с","°с","цельсий"},"temp","°C","°C",1}, {{"f","°f","фаренгейт"},"temp","°F","°F",5.0/9.0,-32*5.0/9.0}, {{"k","°k","кельвин"},"temp","K","K",1,-273.15},
};
inline QList<Action> convert(const QString &term, bool ru)
{
    // Deliberately finite, offline and unambiguous. No currency resolution,
    // expression evaluator, arbitrary shell or network lookup.
    static const QRegularExpression pattern(QStringLiteral(R"(^([+-]?\d{1,15}(?:[.,]\d{1,12})?)\s*([^\s\d]+)\s+(?:в|to|in|->|=)\s*([^\s\d]+)$)"), QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
    if (term.size()>100) return {};
    const auto match=pattern.match(term.trimmed());
    if (!match.hasMatch()) return {};
    auto number=match.captured(1); number.replace(',', '.'); bool ok=false; const double x=number.toDouble(&ok);
    if (!ok || !std::isfinite(x)) return {};
    const auto from=match.captured(2).toCaseFolded(), to=match.captured(3).toCaseFolded();
    for (const auto &a:units) for (const auto &b:units) {
        if (a.dimension!=b.dimension || !a.names.contains(from) || !b.names.contains(to)) continue;
        const double base=x*a.factor+a.shift;
        if (a.dimension=="temp" && base < -273.15-1e-8) return {};
        const double value=(base-b.shift)/b.factor;
        if (!std::isfinite(value) || std::abs(value)>1e18) return {};
        auto n=QString::number(value==0?0:value,'g',8); if (ru) n.replace('.', ',');
        const auto title=n+" "+(ru?b.ru:b.en);
        return {{QStringLiteral("conversion:")+term.toCaseFolded(),title,
            match.captured(1)+" "+(ru?a.ru:a.en)+QStringLiteral(" → ")+(ru?b.ru:b.en)+(ru?QStringLiteral(" · Enter — копировать"):QStringLiteral(" · Enter to copy")),
            QStringLiteral("accessories-calculator"),title,true}};
    }
    return {};
}
inline QList<Action> convertCurrency(const QString &term,bool ru,const std::optional<SaikoCurrency::Table> &table={},const QDate &today=SaikoCurrency::moscowDate()) {
    const auto query=SaikoCurrency::parse(term);if(!query)return {};
    const auto quote=SaikoCurrency::quote(*query,table,today);
    const auto pair=query->source+QStringLiteral(" → ")+query->target;
    const QString id=QStringLiteral("currency:")+term.toCaseFolded();
    if(!quote)return {{id,ru?QStringLiteral("Курс ЦБ недоступен"):QStringLiteral("CBR rate unavailable"),pair,QStringLiteral("accessories-calculator"),{},true,false}};
    const auto value=SaikoCurrency::format(quote->value,ru)+" "+SaikoCurrency::symbol(query->target);
    const auto source=(ru?QStringLiteral("ЦБ РФ "):QStringLiteral("Bank of Russia "))+quote->date.toString("dd.MM.yyyy");
    const auto disclaimer=ru?QStringLiteral(" · не курс обмена"):QStringLiteral(" · not an exchange quote");
    if(quote->stale)return {{id,ru?QStringLiteral("Актуальный курс недоступен"):QStringLiteral("Current rate unavailable"),QStringLiteral("≈ ")+value+QStringLiteral(" · ")+source+(ru?QStringLiteral(" · офлайн"):QStringLiteral(" · offline"))+disclaimer,QStringLiteral("accessories-calculator"),{},true,false}};
    const auto subtitle=query->source==query->target?pair:pair+QStringLiteral(" · ")+source+disclaimer;
    return {{id,value,subtitle,QStringLiteral("accessories-calculator"),value,true,true}};
}
inline bool isPaletteQuery(const QString &term)
{
    const auto t=term.trimmed();
    // Slash commands must not intercept absolute local file paths.
    return t=="/" || (t.startsWith('/') && !t.mid(1).contains('/') && !QFileInfo::exists(t));
}
inline QList<Action> modes(const QString &term, bool ru)
{
    struct Mode { const char *id,*ru,*en,*icon; QStringList aliases; };
    static const QList<Mode> items={
        {"normal","Обычный","Normal","preferences-system",{"обычный","обыч","normal","обычный режим","режим обычный","normal mode","mode normal"}},
        {"focus","Фокус","Focus","view-focus",{"фокус","focus","фокус режим","режим фокус","focus mode","mode focus","включить фокус"}},
        {"cinema","Кино","Cinema","video-display",{"кино","cinema","cinema mode","mode cinema","режим кино","кинорежим"}},
        {"night","Ночной","Night","weather-clear-night",{"ночной","ночь","night","night mode","mode night","режим ночной","ночной режим","ночной режим включить"}},
        {"game","Игровой","Gaming","input-gamepad",{"игровой","игра","game","gaming","game mode","gaming mode","mode game","игровой режим","режим игровой"}}
    };
    auto q=term.trimmed().toCaseFolded(); const bool explicitPalette=isPaletteQuery(q);
    if(explicitPalette) q=q.mid(1).trimmed();
    const bool list=q=="режим" || q=="mode" || q=="режимы" || q=="modes";
    // Bare "Focus" still opens the browser. Outside explicit palette, only
    // a full mode phrase with a clear action intent can match.
    QList<Action> rows;
    for(const auto &m:items){
        bool match=list || (explicitPalette && q.isEmpty());
        for(const auto &alias:m.aliases){
            if(explicitPalette ? alias.startsWith(q) : alias.contains(' ') && alias==q) match=true;
        }
        if(!match) continue;
        const auto type=QString::fromUtf8(ru?m.ru:m.en);
        rows.append({QStringLiteral("mode:")+QString::fromLatin1(m.id),
            ru?QStringLiteral("Режим «%1»").arg(type):QStringLiteral("%1 mode").arg(type),
            ru?QStringLiteral("Переключить системный режим"):QStringLiteral("Switch system mode"),
            QString::fromLatin1(m.icon),QString::fromLatin1(m.id),false});
    }
    return rows;
}
inline QList<Action> find(const QString &term, bool ru)
{
    const auto t=term.trimmed(); if(isPaletteQuery(t)) return modes(t,ru);
    auto rows=convert(t,ru);if(rows.isEmpty())rows=convertCurrency(t,ru);return rows.isEmpty()?modes(t,ru):rows;
}
}
