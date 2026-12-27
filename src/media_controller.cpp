#include "media_controller.h"
#include "media_utils.h"
#if FREESBEE_MEDIA_HAS_MPV
#include "mpv_video_item.h"
#endif

#include <QDesktopServices>
#include <QFile>
#include <QFileInfo>
#include <QSize>
#include <QVariantMap>

#if FREESBEE_MEDIA_HAS_QT_MULTIMEDIA
#include <QAudioOutput>
#include <QMediaMetaData>
#include <QMediaPlayer>
#include <QVideoSink>
#endif

using namespace freesbee::media;

namespace {
constexpr qint64 kMaxSubtitleBytes = 4LL * 1024LL * 1024LL;
}

MediaController::MediaController(DemoPreset demoPreset,
                                 bool startDark,
                                 const QString &initialFile,
                                 QObject *parent)
    : QObject(parent)
    , m_demoPreset(demoPreset)
    , m_startDark(startDark)
{
    connect(&m_idleInhibitor, &IdleInhibitor::activeChanged,
            this, &MediaController::screenAwakeChanged);

    m_demoTimer.setInterval(250);
    connect(&m_demoTimer, &QTimer::timeout, this, [this]() {
        if (!demoMode() || !m_playing || m_durationMs <= 0)
            return;
        m_positionMs += static_cast<qint64>(250.0 * m_rate);
        if (m_positionMs >= m_durationMs) {
            if (m_repeat) {
                m_positionMs = 0;
            } else {
                m_positionMs = m_durationMs;
                m_playing = false;
                m_demoTimer.stop();
                updateIdleInhibit();
                emit playbackChanged();
            }
        }
        updateActiveSubtitle();
        emit positionChanged();
    });

#if FREESBEE_MEDIA_HAS_QT_MULTIMEDIA
    if (!demoMode() && !usesMpv()) {
        m_qtPlayer = new QMediaPlayer(this);
        m_qtAudio = new QAudioOutput(this);
        m_qtPlayer->setAudioOutput(m_qtAudio);
        m_qtAudio->setVolume(static_cast<float>(m_volume));

        connect(m_qtPlayer, &QMediaPlayer::positionChanged, this, [this](qint64 pos) {
            m_positionMs = pos;
            updateActiveSubtitle();
            emit positionChanged();
        });
        connect(m_qtPlayer, &QMediaPlayer::durationChanged, this, [this](qint64 dur) {
            m_durationMs = dur;
            emit durationChanged();
            emit positionChanged();
        });
        connect(m_qtPlayer, &QMediaPlayer::playbackStateChanged, this, [this](QMediaPlayer::PlaybackState st) {
            m_playing = (st == QMediaPlayer::PlayingState);
            updateIdleInhibit();
            emit playbackChanged();
        });
        connect(m_qtPlayer, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus status) {
            if (status == QMediaPlayer::EndOfMedia) {
                if (m_repeat) {
                    m_qtPlayer->setPosition(0);
                    m_qtPlayer->play();
                } else if (hasNext()) {
                    nextFile();
                }
            }
        });
        connect(m_qtPlayer, &QMediaPlayer::metaDataChanged, this, [this]() {
            const QMediaMetaData md = m_qtPlayer->metaData();
            const QString t = sanitizeText(md.stringValue(QMediaMetaData::Title), 120);
            const QString a = sanitizeText(md.stringValue(QMediaMetaData::ContributingArtist), 100);
            const QString al = sanitizeText(md.stringValue(QMediaMetaData::AlbumTitle), 100);
            if (!t.isEmpty())
                m_title = t;
            if (!a.isEmpty())
                m_artist = a;
            if (!al.isEmpty())
                m_album = al;
            const QSize res = md.value(QMediaMetaData::Resolution).toSize();
            if (res.isValid() && res.height() > 0)
                m_codecBadge = QStringLiteral("%1p").arg(res.height());
            emit metadataChanged();
        });
        connect(m_qtPlayer, &QMediaPlayer::tracksChanged, this, [this]() {
            m_audioTracks.clear();
            const auto aTracks = m_qtPlayer->audioTracks();
            for (int i = 0; i < aTracks.size(); ++i) {
                const QString lang = sanitizeText(aTracks[i].stringValue(QMediaMetaData::Language), 24).toUpper();
                QVariantMap m;
                m.insert(QStringLiteral("id"), i + 1);
                m.insert(QStringLiteral("label"), lang.isEmpty() ? tr("Track %1").arg(i + 1) : lang);
                m.insert(QStringLiteral("language"), lang);
                m_audioTracks.append(m);
            }
            if (m_audioTracks.isEmpty()) {
                QVariantMap m;
                m.insert(QStringLiteral("id"), 1);
                m.insert(QStringLiteral("label"), tr("Default"));
                m.insert(QStringLiteral("language"), QString());
                m_audioTracks.append(m);
            }
            emit tracksChanged();
        });
        connect(m_qtPlayer, &QMediaPlayer::errorOccurred, this, [this](QMediaPlayer::Error, const QString &err) {
            setStatus(tr("Playback error: %1").arg(sanitizeText(err, 140)));
        });
    }
#endif

    if (demoMode()) {
        loadDemoRecents();
        if (m_demoPreset == DemoPreset::Video)
            loadDemoVideo();
        else if (m_demoPreset == DemoPreset::Audio)
            loadDemoAudio();
    } else {
        m_store.load();
        rebuildRecentModel();
        if (!initialFile.isEmpty())
            openFile(initialFile);
    }
}

MediaController::~MediaController()
{
    persistCurrentPosition();
    m_idleInhibitor.setActive(false);
}

QString MediaController::appVersion() const
{
    return QStringLiteral(MEDIA_VERSION);
}

bool MediaController::usesMpv() const
{
#if FREESBEE_MEDIA_HAS_MPV
    return !demoMode();
#else
    return false;
#endif
}

bool MediaController::usesQtMultimedia() const
{
#if FREESBEE_MEDIA_HAS_QT_MULTIMEDIA
    return !demoMode() && !usesMpv();
#else
    return false;
#endif
}

QString MediaController::engineLabel() const
{
    if (demoMode())
        return QStringLiteral("Demo");
    if (usesMpv())
        return QStringLiteral("libmpv");
    if (usesQtMultimedia())
        return QStringLiteral("Qt Multimedia");
    return QStringLiteral("Stub");
}

QString MediaController::folderPositionText() const
{
    if (m_folderIndex < 0 || m_folderFiles.isEmpty())
        return {};
    if (isAudio())
        return tr("Track %1 of %2  ·  %3").arg(m_folderIndex + 1).arg(m_folderFiles.size()).arg(m_folderDisplay);
    return tr("%1 / %2 in folder").arg(m_folderIndex + 1).arg(m_folderFiles.size());
}

QString MediaController::positionText() const
{
    return formatTimeMs(m_positionMs);
}

QString MediaController::durationText() const
{
    return formatTimeMs(m_durationMs);
}

double MediaController::progress() const
{
    if (m_durationMs <= 0)
        return 0.0;
    return qBound(0.0, static_cast<double>(m_positionMs) / static_cast<double>(m_durationMs), 1.0);
}

QString MediaController::activeAudioLabel() const
{
    for (const QVariant &v : m_audioTracks) {
        const QVariantMap m = v.toMap();
        if (m.value(QStringLiteral("id")).toInt() == m_activeAudioTrack)
            return m.value(QStringLiteral("label")).toString();
    }
    return tr("Default");
}

QString MediaController::activeSubtitleLabel() const
{
    if (m_activeSubtitleTrack <= 0)
        return tr("Off");
    for (const QVariant &v : m_subtitleTracks) {
        const QVariantMap m = v.toMap();
        if (m.value(QStringLiteral("id")).toInt() == m_activeSubtitleTrack)
            return m.value(QStringLiteral("label")).toString();
    }
    return tr("Off");
}

QString MediaController::normalizeLocalPath(const QString &pathOrUrl) const
{
    const QString trimmed = pathOrUrl.trimmed();
    if (trimmed.startsWith(QStringLiteral("file://"))) {
        const QUrl u(trimmed);
        if (u.isLocalFile())
            return u.toLocalFile();
        return {};
    }
    return trimmed;
}

void MediaController::openFile(const QString &pathOrUrl)
{
    if (demoMode()) {
        if (pathOrUrl.endsWith(QStringLiteral(".flac"), Qt::CaseInsensitive)
            || pathOrUrl.endsWith(QStringLiteral(".mp3"), Qt::CaseInsensitive)) {
            loadDemoAudio();
        } else {
            loadDemoVideo();
        }
        return;
    }

    const QString localPath = normalizeLocalPath(pathOrUrl);
    if (!isSafeLocalMediaPath(localPath)) {
        setStatus(tr("File cannot be opened: %1").arg(sanitizeText(pathOrUrl, 120)));
        return;
    }

    if (isSubtitleFile(localPath)) {
        openSubtitleFile(localPath);
        return;
    }

    const MediaKind kind = isPlayableMediaFile(localPath) ? classifyMediaFile(localPath) : MediaKind::None;
    if (kind == MediaKind::None) {
        setStatus(tr("Unsupported media format: %1").arg(sanitizeText(QFileInfo(localPath).fileName(), 80)));
        return;
    }

    persistCurrentPosition();

    const QFileInfo fi(localPath);
    m_kind = kind;
    m_filePath = fi.absoluteFilePath();
    m_fileName = sanitizeText(fi.fileName(), 160);
    m_folderDisplay = formatFolderDisplay(fi.absolutePath());
    m_folderFiles = scanFolderMedia(m_filePath);
    m_folderIndex = static_cast<int>(m_folderFiles.indexOf(m_filePath));

    m_title = sanitizeText(fi.completeBaseName(), 120);
    m_artist = tr("Unknown Artist");
    m_album = m_folderDisplay;
    m_codecBadge = fi.suffix().toUpper();

    m_positionMs = 0;
    m_durationMs = 0;
    m_playing = true;
    m_srtCues.clear();
    m_activeSubtitleText.clear();

    // Auto-discover companion subtitles (<same-name>.srt / .vtt)
    m_subtitleTracks.clear();
    QVariantMap offSub;
    offSub.insert(QStringLiteral("id"), 0);
    offSub.insert(QStringLiteral("label"), tr("Off"));
    offSub.insert(QStringLiteral("externalPath"), QString());
    m_subtitleTracks.append(offSub);

    const auto companionSubs = findCompanionSubtitles(m_filePath);
    for (const TrackInfo &t : companionSubs) {
        QVariantMap sm;
        sm.insert(QStringLiteral("id"), t.id);
        sm.insert(QStringLiteral("label"), t.label);
        sm.insert(QStringLiteral("language"), t.language);
        sm.insert(QStringLiteral("externalPath"), t.externalPath);
        m_subtitleTracks.append(sm);
    }
    m_activeSubtitleTrack = companionSubs.isEmpty() ? 0 : companionSubs.first().id;
    if (!companionSubs.isEmpty() && !usesMpv())
        loadExternalSrtCues(companionSubs.first().externalPath);
    // mpv loads the same files itself (sub-auto=exact) and numbers the tracks
    // its own way: its list replaces this one as soon as the file opens.
    if (usesMpv()) {
        m_subtitleTracks = {offSub};
        m_activeSubtitleTrack = 0;
    }

    m_audioTracks.clear();
    QVariantMap defAudio;
    defAudio.insert(QStringLiteral("id"), 1);
    defAudio.insert(QStringLiteral("label"), tr("Default"));
    m_audioTracks.append(defAudio);
    m_activeAudioTrack = 1;

    const qint64 resumeMs = (kind == MediaKind::Video) ? m_store.resumePositionFor(m_filePath) : 0;
    if (resumeMs > 0)
        setStatus(tr("Resumed at %1").arg(formatTimeMs(resumeMs)));
    else
        clearStatusMessage();

    if (usesMpv()) {
        emit mpvLoadRequested(m_filePath, resumeMs);
        emit mpvVolumeRequested(m_volume);
        emit mpvMutedRequested(m_muted);
        emit mpvSpeedRequested(m_rate);
        emit mpvLoopRequested(m_repeat);
    }
#if FREESBEE_MEDIA_HAS_QT_MULTIMEDIA
    else if (m_qtPlayer) {
        m_qtPlayer->setSource(QUrl::fromLocalFile(m_filePath));
        m_qtPlayer->setPlaybackRate(m_rate);
        if (resumeMs > 0)
            m_qtPlayer->setPosition(resumeMs);
        m_qtPlayer->play();
    }
#endif

    m_store.recordPlayback(m_filePath, m_kind, resumeMs, m_durationMs);
    m_store.save();
    rebuildRecentModel();
    updateIdleInhibit();

    emit mediaChanged();
    emit metadataChanged();
    emit playbackChanged();
    emit positionChanged();
    emit durationChanged();
    emit tracksChanged();
    emit subtitleTextChanged();
}

void MediaController::openSubtitleFile(const QString &pathOrUrl)
{
    const QString localPath = normalizeLocalPath(pathOrUrl);
    if (!isSafeLocalMediaPath(localPath) || !isSubtitleFile(localPath)) {
        setStatus(tr("Unsupported subtitle file."));
        return;
    }

    if (usesMpv()) {
        // mpv adds and selects it; its track list and selection follow.
        emit mpvExternalSubtitleRequested(localPath);
        return;
    }

    const int newId = 200 + static_cast<int>(m_subtitleTracks.size());
    QVariantMap sm;
    sm.insert(QStringLiteral("id"), newId);
    sm.insert(QStringLiteral("label"), sanitizeText(QFileInfo(localPath).fileName(), 64));
    sm.insert(QStringLiteral("externalPath"), localPath);
    m_subtitleTracks.append(sm);
    m_activeSubtitleTrack = newId;

    loadExternalSrtCues(localPath);
    updateActiveSubtitle();
    emit tracksChanged();
    emit subtitleTextChanged();
}

void MediaController::closeMedia()
{
    persistCurrentPosition();
    m_demoTimer.stop();
    if (usesMpv())
        emit mpvStopRequested();
#if FREESBEE_MEDIA_HAS_QT_MULTIMEDIA
    if (m_qtPlayer)
        m_qtPlayer->stop();
#endif

    m_kind = MediaKind::None;
    m_filePath.clear();
    m_fileName.clear();
    m_folderFiles.clear();
    m_folderIndex = -1;
    m_playing = false;
    m_positionMs = 0;
    m_durationMs = 0;
    m_srtCues.clear();
    m_activeSubtitleText.clear();
    updateIdleInhibit();

    emit mediaChanged();
    emit playbackChanged();
    emit positionChanged();
    emit durationChanged();
    emit subtitleTextChanged();
}

void MediaController::togglePlayPause()
{
    if (!hasMedia())
        return;
    m_playing = !m_playing;
    if (demoMode()) {
        if (m_playing)
            m_demoTimer.start();
        else
            m_demoTimer.stop();
    } else if (usesMpv()) {
        emit mpvPauseRequested(!m_playing);
    }
#if FREESBEE_MEDIA_HAS_QT_MULTIMEDIA
    else if (m_qtPlayer) {
        if (m_playing)
            m_qtPlayer->play();
        else
            m_qtPlayer->pause();
    }
#endif
    updateIdleInhibit();
    emit playbackChanged();
}

void MediaController::seekMs(qint64 ms)
{
    if (!hasMedia())
        return;
    const qint64 target = m_durationMs > 0 ? qBound<qint64>(0, ms, m_durationMs) : qMax<qint64>(0, ms);
    m_positionMs = target;
    if (usesMpv()) {
        emit mpvSeekRequested(target);
    }
#if FREESBEE_MEDIA_HAS_QT_MULTIMEDIA
    else if (m_qtPlayer) {
        m_qtPlayer->setPosition(target);
    }
#endif
    updateActiveSubtitle();
    emit positionChanged();
}

void MediaController::seekRelativeMs(qint64 deltaMs)
{
    seekMs(m_positionMs + deltaMs);
}

void MediaController::setVolume(double v)
{
    const double clamped = qBound(0.0, v, 1.0);
    if (qFuzzyCompare(m_volume, clamped))
        return;
    m_volume = clamped;
    if (m_muted && m_volume > 0.0)
        m_muted = false;

    if (usesMpv()) {
        emit mpvVolumeRequested(m_volume);
        emit mpvMutedRequested(m_muted);
    }
#if FREESBEE_MEDIA_HAS_QT_MULTIMEDIA
    if (m_qtAudio) {
        m_qtAudio->setVolume(static_cast<float>(m_volume));
        m_qtAudio->setMuted(m_muted);
    }
#endif
    emit volumeChanged();
}

void MediaController::adjustVolume(double delta)
{
    setVolume(m_volume + delta);
}

void MediaController::setMuted(bool m)
{
    if (m_muted == m)
        return;
    m_muted = m;
    if (usesMpv())
        emit mpvMutedRequested(m_muted);
#if FREESBEE_MEDIA_HAS_QT_MULTIMEDIA
    if (m_qtAudio)
        m_qtAudio->setMuted(m_muted);
#endif
    emit volumeChanged();
}

void MediaController::toggleMute()
{
    setMuted(!m_muted);
}

void MediaController::setPlaybackRate(double r)
{
    const double clamped = qBound(0.5, r, 2.0);
    if (qFuzzyCompare(m_rate, clamped))
        return;
    m_rate = clamped;
    if (usesMpv())
        emit mpvSpeedRequested(m_rate);
#if FREESBEE_MEDIA_HAS_QT_MULTIMEDIA
    if (m_qtPlayer)
        m_qtPlayer->setPlaybackRate(m_rate);
#endif
    emit rateChanged();
}

void MediaController::cycleSpeed()
{
    static const QVector<double> speeds = {0.5, 0.75, 1.0, 1.25, 1.5, 2.0};
    int nextIdx = 0;
    for (int i = 0; i < speeds.size(); ++i) {
        if (qAbs(m_rate - speeds[i]) < 0.05) {
            nextIdx = (i + 1) % speeds.size();
            break;
        }
    }
    setPlaybackRate(speeds[nextIdx]);
}

void MediaController::setRepeatEnabled(bool rep)
{
    if (m_repeat == rep)
        return;
    m_repeat = rep;
    if (usesMpv())
        emit mpvLoopRequested(m_repeat);
    emit repeatChanged();
}

void MediaController::toggleRepeat()
{
    setRepeatEnabled(!m_repeat);
}

void MediaController::nextFile()
{
    if (!hasNext())
        return;
    if (demoMode()) {
        if (isVideo())
            loadDemoAudio();
        else
            loadDemoVideo();
        return;
    }
    openFile(m_folderFiles[m_folderIndex + 1]);
}

void MediaController::prevFile()
{
    if (!hasPrev())
        return;
    if (demoMode()) {
        if (isAudio())
            loadDemoVideo();
        else
            loadDemoAudio();
        return;
    }
    openFile(m_folderFiles[m_folderIndex - 1]);
}

void MediaController::selectAudioTrack(int trackId)
{
    m_activeAudioTrack = trackId;
    if (usesMpv()) {
        emit mpvAudioTrackRequested(trackId);
    }
#if FREESBEE_MEDIA_HAS_QT_MULTIMEDIA
    else if (m_qtPlayer && trackId >= 1) {
        m_qtPlayer->setActiveAudioTrack(trackId - 1);
    }
#endif
    emit tracksChanged();
}

void MediaController::selectSubtitleTrack(int trackId)
{
    m_activeSubtitleTrack = trackId;
    if (usesMpv()) {
        emit mpvSubtitleTrackRequested(trackId);
    } else if (!demoMode()) {
        m_srtCues.clear();
        if (trackId > 0) {
            for (const QVariant &v : m_subtitleTracks) {
                const QVariantMap m = v.toMap();
                if (m.value(QStringLiteral("id")).toInt() == trackId) {
                    const QString extPath = m.value(QStringLiteral("externalPath")).toString();
                    if (!extPath.isEmpty())
                        loadExternalSrtCues(extPath);
                    break;
                }
            }
        }
        updateActiveSubtitle();
    } else {
        m_activeSubtitleText = (trackId > 0)
            ? tr("Welcome to FreeBSD 15.1 on Freesbee.")
            : QString();
        emit subtitleTextChanged();
    }
    emit tracksChanged();
}

void MediaController::cycleAudioTrack()
{
    if (m_audioTracks.size() <= 1)
        return;
    int idx = 0;
    for (int i = 0; i < m_audioTracks.size(); ++i) {
        if (m_audioTracks[i].toMap().value(QStringLiteral("id")).toInt() == m_activeAudioTrack) {
            idx = (i + 1) % m_audioTracks.size();
            break;
        }
    }
    selectAudioTrack(m_audioTracks[idx].toMap().value(QStringLiteral("id")).toInt());
}

void MediaController::cycleSubtitleTrack()
{
    if (m_subtitleTracks.size() <= 1)
        return;
    int idx = 0;
    for (int i = 0; i < m_subtitleTracks.size(); ++i) {
        if (m_subtitleTracks[i].toMap().value(QStringLiteral("id")).toInt() == m_activeSubtitleTrack) {
            idx = (i + 1) % m_subtitleTracks.size();
            break;
        }
    }
    selectSubtitleTrack(m_subtitleTracks[idx].toMap().value(QStringLiteral("id")).toInt());
}

void MediaController::clearRecent()
{
    if (demoMode()) {
        m_recentModel.clear();
        emit recentFilesChanged();
        return;
    }
    m_store.clearRecent();
    m_store.save();
    rebuildRecentModel();
}

void MediaController::openExternalUrl(const QString &url)
{
    if (!isSafeExternalUrl(url))
        return;
    QDesktopServices::openUrl(QUrl(url, QUrl::StrictMode));
}

void MediaController::clearStatusMessage()
{
    if (m_statusMessage.isEmpty())
        return;
    m_statusMessage.clear();
    emit statusMessageChanged();
}

void MediaController::attachEngineItem(QObject *item)
{
    if (!item)
        return;

#if FREESBEE_MEDIA_HAS_MPV
    if (auto *mpvItem = qobject_cast<MpvVideoItem *>(item)) {
        connect(mpvItem, &MpvVideoItem::positionChanged, this, &MediaController::onMpvPosition);
        connect(mpvItem, &MpvVideoItem::durationChanged, this, &MediaController::onMpvDuration);
        connect(mpvItem, &MpvVideoItem::pausedChanged, this, &MediaController::onMpvPaused);
        connect(mpvItem, &MpvVideoItem::tracksUpdated, this, &MediaController::onMpvTracks);
        connect(mpvItem, &MpvVideoItem::mediaCodecInfoChanged, this, &MediaController::onMpvCodecInfo);
        connect(mpvItem, &MpvVideoItem::endOfFile, this, &MediaController::onMpvEndOfFile);
        connect(mpvItem, &MpvVideoItem::selectedTracksChanged, this, &MediaController::onMpvSelectedTracks);
        connect(mpvItem, &MpvVideoItem::metadataUpdated, this, &MediaController::onMpvMetadata);
        connect(mpvItem, &MpvVideoItem::audioInfoChanged, this, &MediaController::onMpvAudioInfo);
        connect(this, &MediaController::mpvLoopRequested, mpvItem, &MpvVideoItem::setLoopFile);

        connect(this, &MediaController::mpvLoadRequested, mpvItem, &MpvVideoItem::loadFile);
        connect(this, &MediaController::mpvPauseRequested, mpvItem, &MpvVideoItem::setPaused);
        connect(this, &MediaController::mpvSeekRequested, mpvItem, &MpvVideoItem::seekMs);
        connect(this, &MediaController::mpvVolumeRequested, mpvItem, &MpvVideoItem::setVolume);
        connect(this, &MediaController::mpvMutedRequested, mpvItem, &MpvVideoItem::setMuted);
        connect(this, &MediaController::mpvSpeedRequested, mpvItem, &MpvVideoItem::setSpeed);
        connect(this, &MediaController::mpvAudioTrackRequested, mpvItem, &MpvVideoItem::setAudioTrack);
        connect(this, &MediaController::mpvSubtitleTrackRequested, mpvItem, &MpvVideoItem::setSubtitleTrack);
        connect(this, &MediaController::mpvExternalSubtitleRequested, mpvItem, &MpvVideoItem::addExternalSubtitle);
        connect(this, &MediaController::mpvStopRequested, mpvItem, &MpvVideoItem::stop);
        return;
    }
#endif

#if FREESBEE_MEDIA_HAS_QT_MULTIMEDIA
    const QVariant sinkVar = item->property("videoSink");
    if (auto *sink = sinkVar.value<QObject *>())
        attachVideoSink(sink);
#endif
}

void MediaController::attachVideoSink(QObject *sink)
{
#if FREESBEE_MEDIA_HAS_QT_MULTIMEDIA
    if (m_qtPlayer)
        m_qtPlayer->setVideoSink(qobject_cast<QVideoSink *>(sink));
#else
    Q_UNUSED(sink)
#endif
}

void MediaController::onMpvPosition(qint64 ms)
{
    m_positionMs = ms;
    emit positionChanged();
}

void MediaController::onMpvDuration(qint64 ms)
{
    m_durationMs = ms;
    emit durationChanged();
}

void MediaController::onMpvPaused(bool paused)
{
    m_playing = !paused;
    updateIdleInhibit();
    emit playbackChanged();
}

void MediaController::onMpvTracks(const QVariantList &audio, const QVariantList &subs)
{
    if (!audio.isEmpty())
        m_audioTracks = audio;

    QVariantList mergedSubs;
    QVariantMap off;
    off.insert(QStringLiteral("id"), 0);
    off.insert(QStringLiteral("label"), tr("Off"));
    mergedSubs.append(off);
    for (const QVariant &s : subs)
        mergedSubs.append(s);
    m_subtitleTracks = mergedSubs;
    emit tracksChanged();
}

void MediaController::onMpvCodecInfo(const QString &info)
{
    if (!info.isEmpty()) {
        m_codecBadge = info;
        emit metadataChanged();
    }
}

void MediaController::onMpvSelectedTracks(int audioTrackId, int subtitleTrackId)
{
    if (audioTrackId > 0)
        m_activeAudioTrack = audioTrackId;
    m_activeSubtitleTrack = subtitleTrackId;
    emit tracksChanged();
}

// Tags replace the guesses from the file name; a file without them keeps
// those.
void MediaController::onMpvMetadata(const QString &title, const QString &artist, const QString &album)
{
    if (!title.isEmpty())
        m_title = title;
    if (!artist.isEmpty())
        m_artist = artist;
    if (!album.isEmpty())
        m_album = album;
    emit metadataChanged();
}

void MediaController::onMpvAudioInfo(const QString &info)
{
    if (!isAudio() || info.isEmpty())
        return;
    m_codecBadge = info;
    emit metadataChanged();
}

// With repeat on, mpv loops the file itself and never reaches its end.
void MediaController::onMpvEndOfFile()
{
    if (hasNext()) {
        nextFile();
    } else {
        m_playing = false;
        updateIdleInhibit();
        emit playbackChanged();
    }
}

void MediaController::loadDemoVideo()
{
    m_demoTimer.stop();
    m_kind = MediaKind::Video;
    m_filePath = QStringLiteral("/home/demo/Videos/freesbee-desktop-tour.mkv");
    m_fileName = QStringLiteral("freesbee-desktop-tour.mkv");
    m_folderDisplay = QStringLiteral("~/Videos");
    m_folderFiles = {
        QStringLiteral("/home/demo/Videos/01-install.mkv"),
        m_filePath,
        QStringLiteral("/home/demo/Videos/03-zfs-snapshots.mkv"),
        QStringLiteral("/home/demo/Videos/04-jails.mkv"),
        QStringLiteral("/home/demo/Videos/05-wayland.mkv"),
        QStringLiteral("/home/demo/Videos/06-audio.flac"),
    };
    m_folderIndex = 1;

    m_title = QStringLiteral("Freesbee Desktop Tour");
    m_artist = QStringLiteral("Freesbee Project");
    m_album = QStringLiteral("FreeBSD 15.1");
    m_codecBadge = QStringLiteral("1080p · H.264");

    m_positionMs = (14LL * 60LL + 22LL) * 1000LL;
    m_durationMs = (42LL * 60LL + 10LL) * 1000LL;
    m_playing = true;

    m_audioTracks = {
        QVariantMap{{QStringLiteral("id"), 1}, {QStringLiteral("label"), QStringLiteral("EN")}},
        QVariantMap{{QStringLiteral("id"), 2}, {QStringLiteral("label"), QStringLiteral("PT-BR")}},
    };
    m_activeAudioTrack = 1;

    m_subtitleTracks = {
        QVariantMap{{QStringLiteral("id"), 0}, {QStringLiteral("label"), tr("Off")}},
        QVariantMap{{QStringLiteral("id"), 1}, {QStringLiteral("label"), QStringLiteral("PT-BR")}},
        QVariantMap{{QStringLiteral("id"), 2}, {QStringLiteral("label"), QStringLiteral("EN")}},
    };
    m_activeSubtitleTrack = 1;
    m_activeSubtitleText = tr("Welcome to FreeBSD 15.1 on Freesbee.");

    updateIdleInhibit();
    emit mediaChanged();
    emit metadataChanged();
    emit playbackChanged();
    emit positionChanged();
    emit durationChanged();
    emit tracksChanged();
    emit subtitleTextChanged();
}

void MediaController::loadDemoAudio()
{
    m_demoTimer.stop();
    m_kind = MediaKind::Audio;
    m_filePath = QStringLiteral("/home/demo/Music/Nocturnes/03-Midnight over Guanabara.flac");
    m_fileName = QStringLiteral("03-Midnight over Guanabara.flac");
    m_folderDisplay = QStringLiteral("~/Music/Nocturnes");
    m_folderFiles.clear();
    for (int i = 1; i <= 12; ++i)
        m_folderFiles.append(QStringLiteral("/home/demo/Music/Nocturnes/%1.flac").arg(i, 2, 10, QLatin1Char('0')));
    m_folderIndex = 2;

    m_title = QStringLiteral("Midnight over Guanabara");
    m_artist = QStringLiteral("Trio Horizonte");
    m_album = QStringLiteral("Nocturnes (2026)");
    m_codecBadge = QStringLiteral("FLAC · 96 kHz");

    m_positionMs = (2LL * 60LL + 18LL) * 1000LL;
    m_durationMs = (4LL * 60LL + 46LL) * 1000LL;
    m_playing = true;

    m_audioTracks = {
        QVariantMap{{QStringLiteral("id"), 1}, {QStringLiteral("label"), QStringLiteral("FLAC Stereo")}},
    };
    m_activeAudioTrack = 1;
    m_subtitleTracks = {QVariantMap{{QStringLiteral("id"), 0}, {QStringLiteral("label"), tr("Off")}}};
    m_activeSubtitleTrack = 0;
    m_activeSubtitleText.clear();

    updateIdleInhibit();
    emit mediaChanged();
    emit metadataChanged();
    emit playbackChanged();
    emit positionChanged();
    emit durationChanged();
    emit tracksChanged();
    emit subtitleTextChanged();
}

void MediaController::loadDemoRecents()
{
    m_recentModel = {
        QVariantMap{
            {QStringLiteral("filePath"), QStringLiteral("/home/demo/Videos/freesbee-desktop-tour.mkv")},
            {QStringLiteral("fileName"), QStringLiteral("freesbee-desktop-tour.mkv")},
            {QStringLiteral("folderDisplay"), QStringLiteral("~/Videos")},
            {QStringLiteral("isVideo"), true},
            {QStringLiteral("kindBadge"), tr("VIDEO")},
            {QStringLiteral("positionSummary"), tr("Resume at 14:22 / 42:10")},
        },
        QVariantMap{
            {QStringLiteral("filePath"), QStringLiteral("/home/demo/Music/Nocturnes/03-Midnight over Guanabara.flac")},
            {QStringLiteral("fileName"), QStringLiteral("Midnight over Guanabara.flac")},
            {QStringLiteral("folderDisplay"), QStringLiteral("~/Music/Nocturnes")},
            {QStringLiteral("isVideo"), false},
            {QStringLiteral("kindBadge"), tr("AUDIO")},
            {QStringLiteral("positionSummary"), QStringLiteral("02:18 / 04:46")},
        },
        QVariantMap{
            {QStringLiteral("filePath"), QStringLiteral("/home/demo/Downloads/zfs-snapshots-talk.mp4")},
            {QStringLiteral("fileName"), QStringLiteral("zfs-snapshots-talk.mp4")},
            {QStringLiteral("folderDisplay"), QStringLiteral("~/Downloads")},
            {QStringLiteral("isVideo"), true},
            {QStringLiteral("kindBadge"), tr("VIDEO")},
            {QStringLiteral("positionSummary"), tr("Resume at 08:05 / 26:40")},
        },
    };
    emit recentFilesChanged();
}

void MediaController::rebuildRecentModel()
{
    m_recentModel.clear();
    for (const RecentMediaEntry &e : m_store.recentFiles()) {
        QVariantMap rm;
        rm.insert(QStringLiteral("filePath"), e.filePath);
        rm.insert(QStringLiteral("fileName"), e.fileName);
        rm.insert(QStringLiteral("folderDisplay"), e.folderDisplay);
        rm.insert(QStringLiteral("isVideo"), e.kind == MediaKind::Video);
        rm.insert(QStringLiteral("kindBadge"), e.kind == MediaKind::Video ? tr("VIDEO") : tr("AUDIO"));

        const qint64 resume = m_store.resumePositionFor(e.filePath);
        QString posSummary;
        if (resume > 0 && e.durationMs > 0)
            posSummary = tr("Resume at %1 / %2").arg(formatTimeMs(resume), formatTimeMs(e.durationMs));
        else if (e.durationMs > 0)
            posSummary = QStringLiteral("%1 / %2").arg(formatTimeMs(e.positionMs), formatTimeMs(e.durationMs));
        rm.insert(QStringLiteral("positionSummary"), posSummary);
        m_recentModel.append(rm);
    }
    emit recentFilesChanged();
}

void MediaController::updateIdleInhibit()
{
    const bool keepAwake = (m_kind == MediaKind::Video) && m_playing;
    m_idleInhibitor.setActive(keepAwake);
}

void MediaController::persistCurrentPosition()
{
    if (demoMode() || m_filePath.isEmpty() || m_kind == MediaKind::None)
        return;
    m_store.recordPlayback(m_filePath, m_kind, m_positionMs, m_durationMs);
    m_store.save();
}

void MediaController::loadExternalSrtCues(const QString &srtPath)
{
    m_srtCues.clear();
    const QFileInfo fi(srtPath);
    if (!fi.exists() || !fi.isFile() || fi.isSymLink() || fi.size() > kMaxSubtitleBytes)
        return;
    QFile f(srtPath);
    if (!f.open(QIODevice::ReadOnly))
        return;
    m_srtCues = parseSrtSubtitles(QString::fromUtf8(f.read(kMaxSubtitleBytes)));
}

void MediaController::updateActiveSubtitle()
{
    if (demoMode() || usesMpv())
        return;
    const QString next = (m_activeSubtitleTrack > 0)
        ? freesbee::media::activeSubtitleText(m_srtCues, m_positionMs)
        : QString();
    if (next == m_activeSubtitleText)
        return;
    m_activeSubtitleText = next;
    emit subtitleTextChanged();
}

void MediaController::setStatus(const QString &msg)
{
    m_statusMessage = msg;
    emit statusMessageChanged();
}
