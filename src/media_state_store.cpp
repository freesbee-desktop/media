#include "media_state_store.h"
#include "media_utils.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

namespace freesbee::media {

namespace {
constexpr int kMaxRecentEntries = 20;
constexpr int kMaxStoredPositions = 200;
constexpr qint64 kMaxStateFileBytes = 1024LL * 1024LL;
constexpr qint64 kMinResumeMs = 5000LL;
} // namespace

MediaStateStore::MediaStateStore(const QString &stateFilePath)
    : m_path(stateFilePath.isEmpty() ? defaultStateFilePath() : stateFilePath)
{
}

QString MediaStateStore::defaultStateFilePath()
{
    QString stateRoot = qEnvironmentVariable("XDG_STATE_HOME");
    if (stateRoot.isEmpty())
        stateRoot = QDir::homePath() + QStringLiteral("/.local/state");
    return QDir::cleanPath(stateRoot + QStringLiteral("/freesbee-media/state.json"));
}

bool MediaStateStore::load()
{
    m_recent.clear();
    m_positions.clear();
    m_positionOrder.clear();

    const QFileInfo fi(m_path);
    if (!fi.exists() || !fi.isFile() || fi.isSymLink())
        return false;
    if (fi.size() > kMaxStateFileBytes)
        return false;

    QFile f(m_path);
    if (!f.open(QIODevice::ReadOnly))
        return false;

    const QJsonDocument doc = QJsonDocument::fromJson(f.read(kMaxStateFileBytes));
    if (!doc.isObject())
        return false;

    const QJsonObject root = doc.object();
    const QJsonArray recArr = root.value(QStringLiteral("recent")).toArray();
    for (const QJsonValue &val : recArr) {
        if (m_recent.size() >= kMaxRecentEntries)
            break;
        if (!val.isObject())
            continue;
        const QJsonObject o = val.toObject();
        const QString fp = o.value(QStringLiteral("path")).toString();
        if (fp.isEmpty() || fp.contains(QStringLiteral("://")))
            continue;

        RecentMediaEntry e;
        e.filePath = fp;
        e.fileName = sanitizeText(QFileInfo(fp).fileName(), 160);
        e.folderDisplay = formatFolderDisplay(QFileInfo(fp).absolutePath());
        const QString kindStr = o.value(QStringLiteral("kind")).toString();
        e.kind = (kindStr == QStringLiteral("audio")) ? MediaKind::Audio : MediaKind::Video;
        e.positionMs = qMax<qint64>(0, o.value(QStringLiteral("positionMs")).toInteger());
        e.durationMs = qMax<qint64>(0, o.value(QStringLiteral("durationMs")).toInteger());
        e.lastOpenedEpoch = o.value(QStringLiteral("lastOpened")).toInteger();
        m_recent.append(e);
    }

    // Version 2 keeps positions newest first, [{path, ms}]; version 1 kept
    // an object, read as it comes.
    const QJsonValue posVal = root.value(QStringLiteral("positions"));
    auto addPosition = [this](const QString &path, qint64 pos) {
        if (m_positions.size() >= kMaxStoredPositions || path.isEmpty()
            || path.contains(QStringLiteral("://")) || pos < kMinResumeMs || m_positions.contains(path))
            return;
        m_positions.insert(path, pos);
        m_positionOrder.append(path);
    };
    if (posVal.isArray()) {
        for (const QJsonValue &v : posVal.toArray()) {
            const QJsonObject o = v.toObject();
            addPosition(o.value(QStringLiteral("path")).toString(), o.value(QStringLiteral("ms")).toInteger());
        }
    } else {
        const QJsonObject posObj = posVal.toObject();
        for (auto it = posObj.constBegin(); it != posObj.constEnd(); ++it)
            addPosition(it.key(), it.value().toInteger());
    }
    return true;
}

bool MediaStateStore::save() const
{
    const QFileInfo fi(m_path);
    if (fi.exists() && fi.isSymLink())
        return false;

    const QString dirPath = fi.absolutePath();
    QDir dir;
    if (!dir.mkpath(dirPath))
        return false;
    QFile::setPermissions(dirPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);

    QJsonArray recArr;
    for (const RecentMediaEntry &e : m_recent) {
        QJsonObject o;
        o.insert(QStringLiteral("path"), e.filePath);
        o.insert(QStringLiteral("kind"), e.kind == MediaKind::Audio ? QStringLiteral("audio") : QStringLiteral("video"));
        o.insert(QStringLiteral("positionMs"), e.positionMs);
        o.insert(QStringLiteral("durationMs"), e.durationMs);
        o.insert(QStringLiteral("lastOpened"), e.lastOpenedEpoch);
        recArr.append(o);
    }

    QJsonArray posArr;
    for (const QString &path : m_positionOrder)
        posArr.append(QJsonObject{{QStringLiteral("path"), path}, {QStringLiteral("ms"), m_positions.value(path)}});

    QJsonObject root;
    root.insert(QStringLiteral("version"), 2);
    root.insert(QStringLiteral("recent"), recArr);
    root.insert(QStringLiteral("positions"), posArr);

    QSaveFile out(m_path);
    if (!out.open(QIODevice::WriteOnly))
        return false;
    out.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    if (!out.commit())
        return false;

    QFile::setPermissions(m_path, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    return true;
}

void MediaStateStore::recordPlayback(const QString &filePath,
                                     MediaKind kind,
                                     qint64 positionMs,
                                     qint64 durationMs)
{
    if (filePath.isEmpty() || kind == MediaKind::None)
        return;

    // Remember resume position for videos when between 5s and 95% complete.
    qint64 savedPos = 0;
    if (kind == MediaKind::Video && durationMs > 0) {
        const qint64 cutoff = static_cast<qint64>(static_cast<double>(durationMs) * 0.95);
        if (positionMs >= kMinResumeMs && positionMs < cutoff) {
            savedPos = positionMs;
            m_positions.insert(filePath, savedPos);
            m_positionOrder.removeAll(filePath);
            m_positionOrder.prepend(filePath);
            // The oldest go first once there are too many.
            while (m_positionOrder.size() > kMaxStoredPositions)
                m_positions.remove(m_positionOrder.takeLast());
        } else {
            m_positions.remove(filePath);
            m_positionOrder.removeAll(filePath);
        }
    }

    // Update recent list (move to top)
    for (int i = m_recent.size() - 1; i >= 0; --i) {
        if (m_recent[i].filePath == filePath)
            m_recent.removeAt(i);
    }

    RecentMediaEntry entry;
    entry.filePath = filePath;
    entry.fileName = sanitizeText(QFileInfo(filePath).fileName(), 160);
    entry.folderDisplay = formatFolderDisplay(QFileInfo(filePath).absolutePath());
    entry.kind = kind;
    entry.positionMs = savedPos > 0 ? savedPos : positionMs;
    entry.durationMs = qMax<qint64>(0, durationMs);
    entry.lastOpenedEpoch = QDateTime::currentSecsSinceEpoch();
    m_recent.prepend(entry);

    while (m_recent.size() > kMaxRecentEntries)
        m_recent.removeLast();
}

qint64 MediaStateStore::resumePositionFor(const QString &filePath) const
{
    return m_positions.value(filePath, 0);
}

void MediaStateStore::clearRecent()
{
    m_recent.clear();
    m_positions.clear();
    m_positionOrder.clear();
}

} // namespace freesbee::media
