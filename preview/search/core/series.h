// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QByteArrayView>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStringList>

namespace SaikoCatalog {
// No user strings are ever used to form a URL. This index is a build input,
// not an online translation service. Its only output is a public numeric ID.
inline QString titleKey(QString value) {
    value=value.normalized(QString::NormalizationForm_KC).toCaseFolded();
    value.replace(QChar(0x451),QChar(0x435));
    static const QRegularExpression separators(QStringLiteral(R"([^\p{L}\p{N}]+)"),QRegularExpression::UseUnicodePropertiesOption);
    value.remove(separators);return value;
}
inline qint64 seriesId(QByteArray key) {
    if(key.isEmpty()||key.size()>240)return 0;
    static constexpr char data[] =
#include "catalog_index.inc"
    ;
    // Binary search over the immutable UTF-8 bytes without allocating an
    // object per title or mapping anything from the user's directories.
    key+='\t';
    const QByteArrayView table(data,sizeof(data)-1);
    qsizetype start=0, stop=table.size();
    while(start<stop){
        const auto middle=start+(stop-start)/2;
        const auto line=table.first(middle).lastIndexOf('\n')+1;
        const auto end=table.indexOf('\n',line);
        const auto row=table.sliced(line,end-line);
        if(row.startsWith(key))return row.sliced(key.size()).toLongLong();
        if(row<QByteArrayView(key))start=end+1;else stop=line;
    }
    return 0;
}
inline qint64 spokenId(const QString &key) {
    // Conservative phonetic fallback only for Cyrillic, explicit series cues.
    if(key.size()<7)return 0;
    static const QString letters=QStringLiteral("абвгдежзийклмнопрстуфхцчшщъыьэюя");
    static const char *map[]={"a","b","v","g","d","a","zh","z","a","a","k","l","m","n","a","p","r","s","t","a","f","h","ts","ch","sh","shch","","a","","a","a","a"};
    QByteArray sound("~");
    for(const auto ch:key){const auto i=letters.indexOf(ch);if(i<0)return 0;sound+=map[i];}
    return seriesId(sound);
}

struct SeriesSlot {
    QString frame, title;
    qint64 id=0;
    bool direct=false;
    bool explicitCue=false;
};
// Apply privacy/negation policy before any semantic work. Match a WHOLE
// suffix, never an arbitrary substring embedded in a question or a file.
inline SeriesSlot seriesSlot(const QString &raw) {
    static const auto flags=QRegularExpression::CaseInsensitiveOption|QRegularExpression::UseUnicodePropertiesOption;
    static const QRegularExpression safe(QStringLiteral(R"re(\A[\p{L}\p{N} "'’«»,.&\-–—]+\z)re"),flags);
    static const QRegularExpression blocked(QStringLiteral(R"(\b(?:не|нет|без|никогда|отмен\w*|выключ\w*|отключ\w*|удал\w*|мой|мои|мою|моя|мо[её]|моих|письм\w*|заметк\w*|запис\w*|ключ|логин|наш\w*|личн\w*|телефон\w*|парол\w*|токен\w*|номер|карт[уы]|адрес\w*|секрет\w*|почт\w*|аккаунт\w*|паспорт\w*|файл\w*|папк\w*|документ\w*|контакт\w*|скач\w*|зачем|где смотреть|когда|почему|объясни|расскажи|not|never|no|don['’]?t|do not|without|cancel|stop|delete|my|our|personal|private|login|note|message|home|phone|card|password|token|key|address|secret|account|file|folder|document|contact|email|download|why|when|explain)\b|(?:[0-9][ ,\-]*){7})"),flags);
    // A dotted abbreviation or ampersand in a catalog title is fine. File
    // suffixes, domains, paths, query strings and punctuation in context are not.
    static const QRegularExpression unsafePunctuation(QStringLiteral(R"(\.(?! )|(?<! )&|&(?! ))"));
    if(raw.size()>160 || !safe.match(raw).hasMatch() || blocked.match(raw).hasMatch()
       || unsafePunctuation.match(raw).hasMatch())return {};
    auto query=raw.simplified();
    static const QRegularExpression courtesy(QStringLiteral(R"([, ]+(?:пожалуйста|please)$)"),flags);
    query.remove(courtesy);
    const auto parts=query.split(' ');
    if(parts.size()<2||parts.size()>18)return {};
    static const QRegularExpression context(QStringLiteral(R"(^[a-zа-яё ,’'\-]+$)"),flags);
    static const QRegularExpression media(QStringLiteral(R"(\b(?:сериал|телесериал|сериалы|series|tv show|смотреть|посмотреть|глянуть|watch|watching|stream)$)"),flags);
    static const QRegularExpression cue(QStringLiteral(R"(^(?:(?:включи|найди|покажи|хочу посмотреть) )?(?:сериал|телесериал)$|^(?:find|show|watch) (?:the )?(?:tv )?(?:series|show)$)"),flags);
    static const QRegularExpression question(QStringLiteral(R"(\b(?:где|что|как|кто|сколько|года|фильм|кино|movie|film|when|where|why|how|what|who|about|про|режим|mode|open|открой|запусти)\b)"),flags);
    if(seriesId(titleKey(query).toUtf8()))return {}; // bare known title
    for(qsizetype i=1;i<parts.size()&&i<=9;++i){
        auto frame=QStringList(parts.first(i)).join(' ').toCaseFolded();
        if(!context.match(frame).hasMatch() || question.match(frame).hasMatch())break;
        auto title=QStringList(parts.sliced(i)).join(' ');
        if(title.size()>80)continue;
        if(title.size()>=2 && ((title.front()==u'«' && title.back()==u'»')||
                               (title.front()=='"' && title.back()=='"')))title=title.mid(1,title.size()-2);
        if(title.isEmpty()||!title.front().isLetterOrNumber()||!title.back().isLetterOrNumber())continue;
        const auto key=titleKey(title);
        const bool explicitCue=cue.match(frame).hasMatch();
        auto id=seriesId(key.toUtf8());
        if(!id&&explicitCue)id=spokenId(key);
        if(!id){
            // Preserve a typed title for an explicit but unresolved cue.
            // Never shorten an unknown title until some unrelated suffix fits.
            if(explicitCue && key.size()>=2)return {frame,title,0,true,true};
            continue;
        }
        const bool direct=explicitCue||media.match(frame).hasMatch();
        if(!direct && key.size()<4)continue;
        return {frame,title,id,direct,explicitCue};
    }
    return {};
}
// An advisory response can only refer to the single, independently resolved
// title slot. No arbitrary URL, action, ID or generated title crosses IPC.
inline bool routeAccepted(const SeriesSlot &slot,const QJsonObject &answer) {
    return slot.id>0 && answer.value("intent")=="media_search" &&
           answer.value("slots").toObject().value("series_title").toInt(-1)==0;
}
}
