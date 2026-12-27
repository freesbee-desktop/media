#pragma once

#include <QString>
#include <QVector>

namespace freesbee::media {

enum class MediaKind {
    None = 0,
    Video,
    Audio
};

struct TrackInfo {
    int id = 0;            // 0 = Off / None for subtitles; >= 1 for tracks
    QString label;
    QString language;
    QString externalPath;  // non-empty for companion .srt/.vtt files
};

struct SubtitleCue {
    qint64 startMs = 0;
    qint64 endMs = 0;
    QString text;
};

struct RecentMediaEntry {
    QString filePath;
    QString fileName;
    QString folderDisplay;
    MediaKind kind = MediaKind::Video;
    qint64 positionMs = 0;
    qint64 durationMs = 0;
    qint64 lastOpenedEpoch = 0;
};

} // namespace freesbee::media
