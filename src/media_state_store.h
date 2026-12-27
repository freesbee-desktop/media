#pragma once

#include "media_types.h"

#include <QHash>
#include <QString>
#include <QStringList>
#include <QVector>

namespace freesbee::media {

class MediaStateStore {
public:
    explicit MediaStateStore(const QString &stateFilePath = {});

    static QString defaultStateFilePath();

    bool load();
    bool save() const;

    void recordPlayback(const QString &filePath,
                        MediaKind kind,
                        qint64 positionMs,
                        qint64 durationMs);

    qint64 resumePositionFor(const QString &filePath) const;
    QVector<RecentMediaEntry> recentFiles() const { return m_recent; }
    void clearRecent();

private:
    QString m_path;
    QVector<RecentMediaEntry> m_recent;
    QHash<QString, qint64> m_positions;
    QStringList m_positionOrder; // paths in m_positions, most recent first
};

} // namespace freesbee::media
