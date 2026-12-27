#pragma once

#include "media_types.h"

#include <QString>
#include <QStringList>
#include <QVector>

namespace freesbee::media {

MediaKind classifyMediaFile(const QString &filePath);
bool isSupportedMediaFile(const QString &filePath);
bool isSubtitleFile(const QString &filePath);
// Supported, and a .ts file really is an MPEG transport stream (reads it).
bool looksLikeMpegTs(const QString &filePath);
bool isPlayableMediaFile(const QString &filePath);

QString formatTimeMs(qint64 ms);
QString formatFolderDisplay(const QString &dirPath);
QString sanitizeText(const QString &raw, int maxLength = 256);

bool isSafeLocalMediaPath(const QString &path);
bool isSafeExternalUrl(const QString &url);

// Deterministic natural filename comparator (locale-independent)
bool naturalLessThan(const QString &a, const QString &b);

QStringList scanFolderMedia(const QString &currentFilePath, int maxEntries = 5000);
QVector<TrackInfo> findCompanionSubtitles(const QString &videoFilePath, int maxTracks = 32);

QVector<SubtitleCue> parseSrtSubtitles(const QString &srtContent);
QString activeSubtitleText(const QVector<SubtitleCue> &cues, qint64 positionMs);

} // namespace freesbee::media
