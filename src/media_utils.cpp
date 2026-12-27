#include "media_utils.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>
#include <QUrl>
#include <algorithm>

namespace freesbee::media {

namespace {

const QSet<QString> &videoExtensions()
{
    static const QSet<QString> exts = {
        QStringLiteral("mp4"), QStringLiteral("m4v"), QStringLiteral("mkv"),
        QStringLiteral("webm"), QStringLiteral("mov"), QStringLiteral("avi"),
        QStringLiteral("mpg"), QStringLiteral("mpeg"), QStringLiteral("ogv"),
        QStringLiteral("ts"), QStringLiteral("m2ts"), QStringLiteral("flv"),
        QStringLiteral("wmv"),
    };
    return exts;
}

const QSet<QString> &audioExtensions()
{
    static const QSet<QString> exts = {
        QStringLiteral("mp3"), QStringLiteral("flac"), QStringLiteral("ogg"),
        QStringLiteral("oga"), QStringLiteral("opus"), QStringLiteral("m4a"),
        QStringLiteral("aac"), QStringLiteral("wav"), QStringLiteral("wma"),
        QStringLiteral("aiff"), QStringLiteral("aif"), QStringLiteral("alac"),
        QStringLiteral("wv"),
    };
    return exts;
}

const QSet<QString> &subtitleExtensions()
{
    static const QSet<QString> exts = {
        QStringLiteral("srt"), QStringLiteral("vtt"), QStringLiteral("ass"),
        QStringLiteral("ssa"),
    };
    return exts;
}

QString stripHtmlLikeTags(const QString &input)
{
    QString out;
    out.reserve(input.size());
    bool inTag = false;
    for (const QChar ch : input) {
        if (ch == QLatin1Char('<')) {
            inTag = true;
            continue;
        }
        if (ch == QLatin1Char('>')) {
            inTag = false;
            continue;
        }
        if (!inTag)
            out.append(ch);
    }
    return out;
}

qint64 parseSrtTimestamp(const QString &hh, const QString &mm, const QString &ss, const QString &ms)
{
    return (hh.toLongLong() * 3600LL + mm.toLongLong() * 60LL + ss.toLongLong()) * 1000LL + ms.toLongLong();
}

} // namespace

MediaKind classifyMediaFile(const QString &filePath)
{
    const QString ext = QFileInfo(filePath).suffix().toLower();
    if (videoExtensions().contains(ext))
        return MediaKind::Video;
    if (audioExtensions().contains(ext))
        return MediaKind::Audio;
    return MediaKind::None;
}

bool isSupportedMediaFile(const QString &filePath)
{
    return classifyMediaFile(filePath) != MediaKind::None;
}

bool looksLikeMpegTs(const QString &filePath)
{
    // MPEG transport stream packets are 188 bytes, each starting with 0x47;
    // a TypeScript or Qt Linguist .ts file is text.
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    const QByteArray head = f.read(189);
    return head.size() == 189 && head.at(0) == 0x47 && head.at(188) == 0x47;
}

bool isPlayableMediaFile(const QString &filePath)
{
    if (!isSupportedMediaFile(filePath))
        return false;
    if (QFileInfo(filePath).suffix().compare(QLatin1String("ts"), Qt::CaseInsensitive) == 0)
        return looksLikeMpegTs(filePath);
    return true;
}

bool isSubtitleFile(const QString &filePath)
{
    return subtitleExtensions().contains(QFileInfo(filePath).suffix().toLower());
}

QString formatTimeMs(qint64 ms)
{
    if (ms < 0)
        ms = 0;
    const qint64 totalSec = ms / 1000LL;
    const qint64 hours = totalSec / 3600LL;
    const qint64 minutes = (totalSec % 3600LL) / 60LL;
    const qint64 seconds = totalSec % 60LL;
    if (hours > 0) {
        return QStringLiteral("%1:%2:%3")
            .arg(hours)
            .arg(minutes, 2, 10, QLatin1Char('0'))
            .arg(seconds, 2, 10, QLatin1Char('0'));
    }
    return QStringLiteral("%1:%2")
        .arg(minutes, 2, 10, QLatin1Char('0'))
        .arg(seconds, 2, 10, QLatin1Char('0'));
}

QString formatFolderDisplay(const QString &dirPath)
{
    const QString clean = QDir::cleanPath(dirPath);
    const QString home = QDir::cleanPath(QDir::homePath());
    if (!home.isEmpty() && clean == home)
        return QStringLiteral("~");
    if (!home.isEmpty() && clean.startsWith(home + QLatin1Char('/')))
        return QLatin1Char('~') + clean.mid(home.size());
    return clean;
}

QString sanitizeText(const QString &raw, int maxLength)
{
    QString out;
    out.reserve(qMin(raw.size(), maxLength));
    for (const QChar ch : raw) {
        if (out.size() >= maxLength)
            break;
        const ushort code = ch.unicode();
        if (code < 0x20 || code == 0x7F) {
            if (code == '\t' || code == '\n' || code == '\r')
                out.append(QLatin1Char(' '));
            continue;
        }
        if ((code >= 0x202A && code <= 0x202E) || (code >= 0x2066 && code <= 0x2069))
            continue;
        out.append(ch);
    }
    return out.trimmed();
}

bool isSafeLocalMediaPath(const QString &path)
{
    if (path.isEmpty() || path.size() > 4096)
        return false;
    for (const QChar ch : path) {
        if (ch.unicode() < 0x20 || ch.unicode() == 0x7F)
            return false;
    }
    if (path.contains(QStringLiteral("://")))
        return false;
    const QFileInfo fi(path);
    return fi.exists() && fi.isFile() && fi.isReadable();
}

bool isSafeExternalUrl(const QString &url)
{
    if (url.isEmpty() || url.size() > 2048)
        return false;
    for (const QChar ch : url) {
        if (ch.unicode() <= 0x20 || ch.unicode() == 0x7F)
            return false;
    }
    const QUrl parsed(url, QUrl::StrictMode);
    if (!parsed.isValid() || parsed.scheme() != QStringLiteral("https"))
        return false;
    if (parsed.host().isEmpty() || !parsed.userInfo().isEmpty())
        return false;
    return true;
}

bool naturalLessThan(const QString &a, const QString &b)
{
    qsizetype i = 0;
    qsizetype j = 0;
    const qsizetype na = a.size();
    const qsizetype nb = b.size();

    while (i < na && j < nb) {
        if (a[i].isDigit() && b[j].isDigit()) {
            qsizetype iEnd = i;
            while (iEnd < na && a[iEnd].isDigit())
                ++iEnd;
            qsizetype jEnd = j;
            while (jEnd < nb && b[jEnd].isDigit())
                ++jEnd;

            // Compare numeric chunks without overflow
            qsizetype ia = i;
            while (ia < iEnd && a[ia] == QLatin1Char('0'))
                ++ia;
            qsizetype jb = j;
            while (jb < jEnd && b[jb] == QLatin1Char('0'))
                ++jb;

            const qsizetype lenA = iEnd - ia;
            const qsizetype lenB = jEnd - jb;
            if (lenA != lenB)
                return lenA < lenB;
            for (qsizetype k = 0; k < lenA; ++k) {
                if (a[ia + k] != b[jb + k])
                    return a[ia + k] < b[jb + k];
            }
            if ((iEnd - i) != (jEnd - j))
                return (iEnd - i) < (jEnd - j);
            i = iEnd;
            j = jEnd;
        } else {
            const QChar ca = a[i].toLower();
            const QChar cb = b[j].toLower();
            if (ca != cb)
                return ca < cb;
            ++i;
            ++j;
        }
    }
    return (na - i) < (nb - j);
}

QStringList scanFolderMedia(const QString &currentFilePath, int maxEntries)
{
    const QFileInfo curFi(currentFilePath);
    if (!curFi.exists() || !curFi.isFile())
        return {};

    const QDir dir = curFi.dir();
    const QFileInfoList entries = dir.entryInfoList(QDir::Files | QDir::Readable | QDir::NoDotAndDotDot);

    QStringList files;
    files.reserve(qMin(entries.size(), static_cast<qsizetype>(maxEntries)));
    for (const QFileInfo &fi : entries) {
        if (files.size() >= maxEntries)
            break;
        if (isPlayableMediaFile(fi.absoluteFilePath()))
            files.append(fi.absoluteFilePath());
    }

    std::sort(files.begin(), files.end(), [](const QString &a, const QString &b) {
        return naturalLessThan(QFileInfo(a).fileName(), QFileInfo(b).fileName());
    });
    return files;
}

QVector<TrackInfo> findCompanionSubtitles(const QString &videoFilePath, int maxTracks)
{
    QVector<TrackInfo> tracks;
    const QFileInfo vfi(videoFilePath);
    if (!vfi.exists() || !vfi.isFile())
        return tracks;

    const QString stem = vfi.completeBaseName();
    if (stem.isEmpty())
        return tracks;

    const QDir dir = vfi.dir();
    const QFileInfoList entries = dir.entryInfoList(QDir::Files | QDir::Readable | QDir::NoDotAndDotDot);

    QStringList matched;
    for (const QFileInfo &fi : entries) {
        if (fi.isSymLink())
            continue;
        if (!isSubtitleFile(fi.fileName()))
            continue;
        const QString base = fi.completeBaseName();
        if (base == stem || base.startsWith(stem + QLatin1Char('.')))
            matched.append(fi.absoluteFilePath());
    }

    std::sort(matched.begin(), matched.end(), [](const QString &a, const QString &b) {
        return naturalLessThan(QFileInfo(a).fileName(), QFileInfo(b).fileName());
    });

    int nextId = 100;
    for (const QString &subPath : matched) {
        if (tracks.size() >= maxTracks)
            break;
        const QFileInfo sfi(subPath);
        const QString base = sfi.completeBaseName();
        QString lang;
        if (base.size() > stem.size() + 1)
            lang = sanitizeText(base.mid(stem.size() + 1), 24).toUpper();
        TrackInfo t;
        t.id = nextId++;
        t.language = lang;
        t.label = lang.isEmpty() ? sanitizeText(sfi.fileName(), 64) : (lang + QStringLiteral(" (") + sfi.suffix().toUpper() + QLatin1Char(')'));
        t.externalPath = subPath;
        tracks.append(t);
    }
    return tracks;
}

QVector<SubtitleCue> parseSrtSubtitles(const QString &srtContent)
{
    QVector<SubtitleCue> cues;
    static const QRegularExpression timeRe(
        QStringLiteral("^(\\d{1,2}):(\\d{2}):(\\d{2})[,.](\\d{3})\\s*-->\\s*(\\d{1,2}):(\\d{2}):(\\d{2})[,.](\\d{3})"));

    QString normalized = srtContent;
    normalized.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    normalized.replace(QLatin1Char('\r'), QLatin1Char('\n'));

    const QStringList blocks = normalized.split(QStringLiteral("\n\n"), Qt::SkipEmptyParts);
    cues.reserve(qMin(blocks.size(), static_cast<qsizetype>(20000)));

    for (const QString &block : blocks) {
        if (cues.size() >= 20000)
            break;
        const QStringList lines = block.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        int timeIdx = -1;
        QRegularExpressionMatch match;
        for (int i = 0; i < qMin(lines.size(), static_cast<qsizetype>(2)); ++i) {
            match = timeRe.match(lines[i].trimmed());
            if (match.hasMatch()) {
                timeIdx = i;
                break;
            }
        }
        if (timeIdx < 0 || timeIdx + 1 >= lines.size())
            continue;

        SubtitleCue cue;
        cue.startMs = parseSrtTimestamp(match.captured(1), match.captured(2), match.captured(3), match.captured(4));
        cue.endMs = parseSrtTimestamp(match.captured(5), match.captured(6), match.captured(7), match.captured(8));
        if (cue.endMs <= cue.startMs)
            continue;

        QStringList textLines;
        for (int i = timeIdx + 1; i < lines.size(); ++i) {
            const QString cleaned = sanitizeText(stripHtmlLikeTags(lines[i]), 240);
            if (!cleaned.isEmpty())
                textLines.append(cleaned);
        }
        if (!textLines.isEmpty()) {
            cue.text = textLines.join(QLatin1Char('\n'));
            cues.append(cue);
        }
    }

    std::sort(cues.begin(), cues.end(), [](const SubtitleCue &a, const SubtitleCue &b) {
        return a.startMs < b.startMs;
    });
    return cues;
}

QString activeSubtitleText(const QVector<SubtitleCue> &cues, qint64 positionMs)
{
    for (const SubtitleCue &c : cues) {
        if (positionMs < c.startMs)
            break;
        if (positionMs >= c.startMs && positionMs <= c.endMs)
            return c.text;
    }
    return {};
}

} // namespace freesbee::media
