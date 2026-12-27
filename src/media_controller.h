#pragma once

#include "idle_inhibitor.h"
#include "media_state_store.h"
#include "media_types.h"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#if FREESBEE_MEDIA_HAS_QT_MULTIMEDIA
class QMediaPlayer;
class QAudioOutput;
#endif

class QWindow;

class MediaController : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("MediaController is provided as an initial property from C++.")

    Q_PROPERTY(QString appVersion READ appVersion CONSTANT)
    Q_PROPERTY(bool demoMode READ demoMode CONSTANT)
    Q_PROPERTY(bool startDark READ startDark CONSTANT)
    Q_PROPERTY(bool usesMpv READ usesMpv CONSTANT)
    Q_PROPERTY(bool usesQtMultimedia READ usesQtMultimedia CONSTANT)
    Q_PROPERTY(QString engineLabel READ engineLabel CONSTANT)

    Q_PROPERTY(bool hasMedia READ hasMedia NOTIFY mediaChanged)
    Q_PROPERTY(bool isVideo READ isVideo NOTIFY mediaChanged)
    Q_PROPERTY(bool isAudio READ isAudio NOTIFY mediaChanged)
    Q_PROPERTY(QString filePath READ filePath NOTIFY mediaChanged)
    Q_PROPERTY(QString fileName READ fileName NOTIFY mediaChanged)
    Q_PROPERTY(QString folderDisplay READ folderDisplay NOTIFY mediaChanged)
    Q_PROPERTY(QString folderPositionText READ folderPositionText NOTIFY mediaChanged)
    Q_PROPERTY(bool hasPrev READ hasPrev NOTIFY mediaChanged)
    Q_PROPERTY(bool hasNext READ hasNext NOTIFY mediaChanged)

    Q_PROPERTY(QString mediaTitle READ mediaTitle NOTIFY metadataChanged)
    Q_PROPERTY(QString mediaArtist READ mediaArtist NOTIFY metadataChanged)
    Q_PROPERTY(QString mediaAlbum READ mediaAlbum NOTIFY metadataChanged)
    Q_PROPERTY(QString codecBadge READ codecBadge NOTIFY metadataChanged)

    Q_PROPERTY(bool playing READ playing NOTIFY playbackChanged)
    Q_PROPERTY(qint64 positionMs READ positionMs NOTIFY positionChanged)
    Q_PROPERTY(qint64 durationMs READ durationMs NOTIFY durationChanged)
    Q_PROPERTY(QString positionText READ positionText NOTIFY positionChanged)
    Q_PROPERTY(QString durationText READ durationText NOTIFY durationChanged)
    Q_PROPERTY(double progress READ progress NOTIFY positionChanged)

    Q_PROPERTY(double volume READ volume WRITE setVolume NOTIFY volumeChanged)
    Q_PROPERTY(bool muted READ muted WRITE setMuted NOTIFY volumeChanged)
    Q_PROPERTY(double playbackRate READ playbackRate WRITE setPlaybackRate NOTIFY rateChanged)
    Q_PROPERTY(bool repeatEnabled READ repeatEnabled WRITE setRepeatEnabled NOTIFY repeatChanged)
    Q_PROPERTY(bool screenAwake READ screenAwake NOTIFY screenAwakeChanged)

    Q_PROPERTY(QVariantList audioTracks READ audioTracks NOTIFY tracksChanged)
    Q_PROPERTY(QVariantList subtitleTracks READ subtitleTracks NOTIFY tracksChanged)
    Q_PROPERTY(int activeAudioTrack READ activeAudioTrack NOTIFY tracksChanged)
    Q_PROPERTY(int activeSubtitleTrack READ activeSubtitleTrack NOTIFY tracksChanged)
    Q_PROPERTY(QString activeAudioLabel READ activeAudioLabel NOTIFY tracksChanged)
    Q_PROPERTY(QString activeSubtitleLabel READ activeSubtitleLabel NOTIFY tracksChanged)
    Q_PROPERTY(QString activeSubtitleText READ activeSubtitleText NOTIFY subtitleTextChanged)

    Q_PROPERTY(QVariantList recentFiles READ recentFiles NOTIFY recentFilesChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)

public:
    enum class DemoPreset {
        None,
        Video,
        Audio,
        Empty
    };

    explicit MediaController(DemoPreset demoPreset = DemoPreset::None,
                             bool startDark = false,
                             const QString &initialFile = {},
                             QObject *parent = nullptr);
    ~MediaController() override;

    QString appVersion() const;
    bool demoMode() const { return m_demoPreset != DemoPreset::None; }
    bool startDark() const { return m_startDark; }
    bool usesMpv() const;
    bool usesQtMultimedia() const;
    QString engineLabel() const;

    bool hasMedia() const { return m_kind != freesbee::media::MediaKind::None; }
    bool isVideo() const { return m_kind == freesbee::media::MediaKind::Video; }
    bool isAudio() const { return m_kind == freesbee::media::MediaKind::Audio; }
    QString filePath() const { return m_filePath; }
    QString fileName() const { return m_fileName; }
    QString folderDisplay() const { return m_folderDisplay; }
    QString folderPositionText() const;
    bool hasPrev() const { return m_folderIndex > 0; }
    bool hasNext() const { return m_folderIndex >= 0 && m_folderIndex + 1 < m_folderFiles.size(); }

    QString mediaTitle() const { return m_title; }
    QString mediaArtist() const { return m_artist; }
    QString mediaAlbum() const { return m_album; }
    QString codecBadge() const { return m_codecBadge; }

    bool playing() const { return m_playing; }
    qint64 positionMs() const { return m_positionMs; }
    qint64 durationMs() const { return m_durationMs; }
    QString positionText() const;
    QString durationText() const;
    double progress() const;

    double volume() const { return m_volume; }
    void setVolume(double v);
    bool muted() const { return m_muted; }
    void setMuted(bool m);

    double playbackRate() const { return m_rate; }
    void setPlaybackRate(double r);
    bool repeatEnabled() const { return m_repeat; }
    void setRepeatEnabled(bool rep);
    bool screenAwake() const { return m_idleInhibitor.isActive(); }

    QVariantList audioTracks() const { return m_audioTracks; }
    QVariantList subtitleTracks() const { return m_subtitleTracks; }
    int activeAudioTrack() const { return m_activeAudioTrack; }
    int activeSubtitleTrack() const { return m_activeSubtitleTrack; }
    QString activeAudioLabel() const;
    QString activeSubtitleLabel() const;
    QString activeSubtitleText() const { return m_activeSubtitleText; }

    QVariantList recentFiles() const { return m_recentModel; }
    QString statusMessage() const { return m_statusMessage; }

    Q_INVOKABLE void openFile(const QString &pathOrUrl);
    Q_INVOKABLE void openSubtitleFile(const QString &pathOrUrl);
    Q_INVOKABLE void closeMedia();
    Q_INVOKABLE void togglePlayPause();
    Q_INVOKABLE void seekMs(qint64 ms);
    Q_INVOKABLE void seekRelativeMs(qint64 deltaMs);
    Q_INVOKABLE void adjustVolume(double delta);
    Q_INVOKABLE void toggleMute();
    Q_INVOKABLE void cycleSpeed();
    Q_INVOKABLE void toggleRepeat();
    Q_INVOKABLE void nextFile();
    Q_INVOKABLE void prevFile();
    Q_INVOKABLE void selectAudioTrack(int trackId);
    Q_INVOKABLE void selectSubtitleTrack(int trackId);
    Q_INVOKABLE void cycleAudioTrack();
    Q_INVOKABLE void cycleSubtitleTrack();
    Q_INVOKABLE void clearRecent();
    Q_INVOKABLE void openExternalUrl(const QString &url);
    Q_INVOKABLE void clearStatusMessage();

    // Backend integration hooks called by QML VideoCanvas
    Q_INVOKABLE void attachEngineItem(QObject *item);
    Q_INVOKABLE void attachVideoSink(QObject *sink);
    Q_INVOKABLE void onMpvPosition(qint64 ms);
    Q_INVOKABLE void onMpvDuration(qint64 ms);
    Q_INVOKABLE void onMpvPaused(bool paused);
    Q_INVOKABLE void onMpvTracks(const QVariantList &audio, const QVariantList &subs);
    Q_INVOKABLE void onMpvCodecInfo(const QString &info);
    Q_INVOKABLE void onMpvEndOfFile();
    void onMpvSelectedTracks(int audioTrackId, int subtitleTrackId);
    void onMpvMetadata(const QString &title, const QString &artist, const QString &album);
    void onMpvAudioInfo(const QString &info);
    // The window that keeps the screens on while a video plays.
    void setWindow(QWindow *window) { m_idleInhibitor.setWindow(window); }

signals:
    void mediaChanged();
    void metadataChanged();
    void playbackChanged();
    void positionChanged();
    void durationChanged();
    void volumeChanged();
    void rateChanged();
    void repeatChanged();
    void screenAwakeChanged();
    void tracksChanged();
    void subtitleTextChanged();
    void recentFilesChanged();
    void statusMessageChanged();

    // Commands forwarded to MpvVideoItem when libmpv is active
    void mpvLoadRequested(const QString &filePath, qint64 startPositionMs);
    void mpvPauseRequested(bool paused);
    void mpvSeekRequested(qint64 positionMs);
    void mpvVolumeRequested(double volume01);
    void mpvMutedRequested(bool muted);
    void mpvSpeedRequested(double rate);
    void mpvAudioTrackRequested(int trackId);
    void mpvSubtitleTrackRequested(int trackId);
    void mpvExternalSubtitleRequested(const QString &filePath);
    void mpvStopRequested();
    void mpvLoopRequested(bool loop);

private:
    void loadDemoVideo();
    void loadDemoAudio();
    void loadDemoRecents();
    void rebuildRecentModel();
    void updateIdleInhibit();
    void persistCurrentPosition();
    void loadExternalSrtCues(const QString &srtPath);
    void updateActiveSubtitle();
    void setStatus(const QString &msg);
    QString normalizeLocalPath(const QString &pathOrUrl) const;

    DemoPreset m_demoPreset = DemoPreset::None;
    bool m_startDark = false;

    freesbee::media::MediaStateStore m_store;
    IdleInhibitor m_idleInhibitor;

    freesbee::media::MediaKind m_kind = freesbee::media::MediaKind::None;
    QString m_filePath;
    QString m_fileName;
    QString m_folderDisplay;
    QStringList m_folderFiles;
    int m_folderIndex = -1;

    QString m_title;
    QString m_artist;
    QString m_album;
    QString m_codecBadge;

    bool m_playing = false;
    qint64 m_positionMs = 0;
    qint64 m_durationMs = 0;
    double m_volume = 0.80;
    bool m_muted = false;
    double m_rate = 1.0;
    bool m_repeat = false;

    QVariantList m_audioTracks;
    QVariantList m_subtitleTracks;
    int m_activeAudioTrack = 1;
    int m_activeSubtitleTrack = 0;
    QVector<freesbee::media::SubtitleCue> m_srtCues;
    QString m_activeSubtitleText;

    QVariantList m_recentModel;
    QString m_statusMessage;
    QTimer m_demoTimer;

#if FREESBEE_MEDIA_HAS_QT_MULTIMEDIA
    QMediaPlayer *m_qtPlayer = nullptr;
    QAudioOutput *m_qtAudio = nullptr;
#endif
};
