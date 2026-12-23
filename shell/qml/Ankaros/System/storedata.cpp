#include "storedata.h"

#include <QRegularExpression>

#include <algorithm>
#include <cmath>

namespace {

// Katalogdaki her boyutun içinde olan ortak temel (GTK, yazı tipleri) ve Debian katmanı (MB)
constexpr int sharedDownload = 33;
constexpr int layerDownload = 110;

// "1,234 MB" -> 1234, "512 kB" -> 1
int megabytes(const QString &number, const QString &unit)
{
    double value = QString(number).remove(QLatin1Char(',')).toDouble();
    if (unit == QLatin1String("GB"))
        value *= 1000;
    else if (unit == QLatin1String("kB"))
        value /= 1000;
    else if (unit == QLatin1String("B"))
        value /= 1000000;
    return value > 0 ? std::max(1, static_cast<int>(std::lround(value))) : 0;
}

bool isApplicationPackage(const QString &name)
{
    static const QRegularExpression support(QStringLiteral(
        "^(lib|python3?-|golang-|librust-|ruby-|node-|r-cran-|r-bioc-|php-|elpa-|texlive-|"
        "gir1\\.2-|fonts-|linux-|task-|haskell-|ghc-|ocaml-|lua-|vim-|xfonts-|mingw)|"
        "-(dev|doc|docs|dbg|dbgsym|data|common|perl|bin|plugins?|examples|headers|"
        "themes?|locale|lang|i18n|server-common)$|-l10n(-|$)|-locale-|-(dev|dbg)-|-plugin-|"
        "-dictionary-"));
    return !support.match(name).hasMatch();
}

} // namespace

namespace StoreData {

QVariantList parseCatalog(const QString &text)
{
    QVariantList apps;
    for (const QString &line : text.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        const QStringList fields = line.split(QLatin1Char('\t'));
        if (line.startsWith(QLatin1Char('#')) || fields.size() < 12)
            continue;
        const QStringList packages = fields[2].split(QLatin1Char(' '), Qt::SkipEmptyParts);
        if (fields[0].isEmpty() || packages.isEmpty())
            continue;
        apps.append(QVariantMap{{QStringLiteral("id"), fields[0]},
                                {QStringLiteral("name"), fields[1]},
                                {QStringLiteral("package"), packages.first()},
                                {QStringLiteral("packages"), packages},
                                {QStringLiteral("kind"), fields[3]},
                                {QStringLiteral("category"), fields[4]},
                                {QStringLiteral("publisher"), fields[5]},
                                {QStringLiteral("license"), fields[6]},
                                {QStringLiteral("contents"), fields[7]},
                                {QStringLiteral("firstRun"), fields[8]},
                                {QStringLiteral("download"), fields[9].toInt()},
                                {QStringLiteral("disk"), fields[10].toInt()},
                                {QStringLiteral("description"), fields[11]},
                                {QStringLiteral("repo"), false}});
    }
    return apps;
}

QStringList searchWords(const QString &query)
{
    return query.toLower().split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
}

QString searchPattern(const QString &word)
{
    QString pattern;
    for (const QChar c : word) {
        if (QStringLiteral("\\.[]{}()*+?^$|").contains(c))
            pattern += QLatin1Char('\\');
        pattern += c;
    }
    return pattern;
}

QVariantList parseSearch(const QString &output, const QString &query, qsizetype limit)
{
    struct Match
    {
        int rank;
        QString name;
        QString summary;
    };
    const QStringList words = searchWords(query);
    if (words.isEmpty())
        return {};
    std::vector<Match> matches;
    for (const QString &line : output.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        const qsizetype split = line.indexOf(QLatin1String(" - "));
        if (split <= 0)
            continue;
        const QString name = line.left(split);
        const QString summary = line.mid(split + 3).trimmed();
        if (!isApplicationPackage(name))
            continue;
        // apt uzun açıklamada da arar, burada yalnızca görünen yazılarda geçenler kalır
        int rank = 0;
        for (const QString &word : words) {
            const QRegularExpression whole(
                QStringLiteral("\\b%1\\b").arg(QRegularExpression::escape(word)),
                QRegularExpression::CaseInsensitiveOption);
            if (name == word)
                rank += 0;
            else if (name.startsWith(word))
                rank += 1;
            else if (name.contains(word))
                rank += 2;
            else if (whole.match(summary).hasMatch())
                rank += 3;
            else
                rank += 1000;
        }
        if (rank < 1000)
            matches.push_back({rank, name, summary});
    }
    std::sort(matches.begin(), matches.end(), [](const Match &a, const Match &b) {
        if (a.rank != b.rank)
            return a.rank < b.rank;
        return a.name.size() != b.name.size() ? a.name.size() < b.name.size() : a.name < b.name;
    });
    QVariantList results;
    for (const Match &match : matches) {
        if (results.size() == limit)
            break;
        results.append(QVariantMap{{QStringLiteral("id"), match.name},
                                   {QStringLiteral("name"), match.name},
                                   {QStringLiteral("package"), match.name},
                                   {QStringLiteral("packages"), QStringList{match.name}},
                                   {QStringLiteral("kind"), match.summary},
                                   {QStringLiteral("repo"), true}});
    }
    return results;
}

QVariantMap parseDetails(const QString &output)
{
    static const QRegularExpression size(
        QStringLiteral("^(Need to get|After this operation,) (?:[\\d.,]+ [kMG]?B/)?([\\d.,]+) "
                       "([kMG]?B)"));
    QVariantMap details;
    QStringList description;
    QString summary;
    bool inDescription = false;
    for (const QString &line : output.split(QLatin1Char('\n'))) {
        if (inDescription && line.startsWith(QLatin1Char(' '))) {
            // Yalnızca ilk paragraf, sonrası çoğu zaman özellik listesidir
            if (line.trimmed() == QLatin1String("."))
                inDescription = false;
            else
                description.append(line.trimmed());
            continue;
        }
        inDescription = false;
        const QString value = line.section(QLatin1String(": "), 1).trimmed();
        if (line.startsWith(QLatin1String("Version: "))) {
            details[QStringLiteral("version")] = value;
        } else if (line.startsWith(QLatin1String("Description"))) {
            // apt çoğu katmanda yalnızca kısa açıklamayı bilir
            if (!line.startsWith(QLatin1String("Description-md5")))
                summary = value;
            inDescription =
                description.isEmpty() && !line.startsWith(QLatin1String("Description-md5"));
        } else if (const auto match = size.match(line); match.hasMatch()) {
            const bool download = match.captured(1).startsWith(QLatin1Char('N'));
            details[download ? QStringLiteral("download") : QStringLiteral("disk")] =
                megabytes(match.captured(2), match.captured(3));
        }
    }
    details[QStringLiteral("description")] =
        description.isEmpty() ? summary : description.join(QLatin1Char(' '));
    return details;
}

int downloadSize(const QVariantList &apps, bool withLayer)
{
    if (apps.isEmpty())
        return 0;
    int total = sharedDownload + (withLayer ? layerDownload : 0);
    for (const QVariant &app : apps)
        total +=
            std::max(0, app.toMap().value(QStringLiteral("download")).toInt() - sharedDownload);
    return total;
}

} // namespace StoreData
