#pragma once

#if FREESBEE_MEDIA_HAS_MPV

#include <QQuickFramebufferObject>
#include <QString>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <memory>

struct MpvCore;

class MpvVideoItem : public QQuickFramebufferObject {
    Q_OBJECT
    QML_ELEMENT

public:
    explicit MpvVideoItem(QQuickItem *parent = nullptr);
    ~MpvVideoItem() override;

    Renderer *createRenderer() const override;

    Q_INVOKABLE void loadFile(const QString &filePath, qint64 startPositionMs = 0);
    Q_INVOKABLE void setPaused(bool paused);
    Q_INVOKABLE void seekMs(qint64 positionMs);
    Q_INVOKABLE void setVolume(double volume01);
    Q_INVOKABLE void setMuted(bool muted);
    Q_INVOKABLE void setSpeed(double rate);
    Q_INVOKABLE void setLoopFile(bool loop);
    Q_INVOKABLE void setAudioTrack(int trackId);
    Q_INVOKABLE void setSubtitleTrack(int trackId);
    Q_INVOKABLE void addExternalSubtitle(const QString &filePath);
    Q_INVOKABLE void stop();

signals:
    void positionChanged(qint64 positionMs);
    void durationChanged(qint64 durationMs);
    void pausedChanged(bool paused);
    void tracksUpdated(const QVariantList &audioTracks, const QVariantList &subtitleTracks);
    // The tracks mpv has selected; 0 is none (subtitles off).
    void selectedTracksChanged(int audioTrackId, int subtitleTrackId);
    void mediaCodecInfoChanged(const QString &codecInfo);
    // Tags of the file (empty when it has none) and, for audio, its format.
    void metadataUpdated(const QString &title, const QString &artist, const QString &album);
    void audioInfoChanged(const QString &audioInfo);
    void endOfFile();

private slots:
    void handleMpvEvents();

private:
    static void onMpvEvents(void *ctx);
    void refreshTracks();
    void readMetadata();
    void readAudioInfo();
    void readSelectedTracks();

    // Shared with the renderer, which lives on the render thread and may be
    // destroyed after this item: mpv goes away with the last of the two, so
    // its render context is always freed first, as libmpv requires.
    std::shared_ptr<MpvCore> m_core;
};

#endif
