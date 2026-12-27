#if FREESBEE_MEDIA_HAS_MPV

#include "mpv_video_item.h"
#include "media_utils.h"

#include <QMetaObject>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QQuickWindow>
#include <QLocale>
#include <QVariantMap>
#include <clocale>
#include <mutex>

#include <mpv/client.h>
#include <mpv/render_gl.h>

struct MpvCore {
    mpv_handle *mpv = nullptr;
    // The item, while it lives: mpv's update callback runs on mpv's thread
    // and must not reach an item that is gone.
    std::mutex lock;
    MpvVideoItem *item = nullptr;

    ~MpvCore()
    {
        if (mpv)
            mpv_terminate_destroy(mpv);
    }
};

namespace {

void *getProcAddressMpv(void *ctx, const char *name)
{
    Q_UNUSED(ctx)
    QOpenGLContext *glctx = QOpenGLContext::currentContext();
    if (!glctx)
        return nullptr;
    return reinterpret_cast<void *>(glctx->getProcAddress(QByteArray(name)));
}

class MpvRenderer : public QQuickFramebufferObject::Renderer {
public:
    explicit MpvRenderer(std::shared_ptr<MpvCore> core)
        : m_core(std::move(core))
    {
        if (!m_core->mpv)
            return;
        mpv_opengl_init_params glInit{getProcAddressMpv, nullptr};
        mpv_render_param params[] = {
            {MPV_RENDER_PARAM_API_TYPE, const_cast<char *>(MPV_RENDER_API_TYPE_OPENGL)},
            {MPV_RENDER_PARAM_OPENGL_INIT_PARAMS, &glInit},
            {MPV_RENDER_PARAM_INVALID, nullptr},
        };
        if (mpv_render_context_create(&m_renderCtx, m_core->mpv, params) >= 0)
            mpv_render_context_set_update_callback(m_renderCtx, MpvRenderer::onUpdate, m_core.get());
    }

    // Frees the render context while mpv still exists (m_core holds it);
    // after this the update callback is never called again.
    ~MpvRenderer() override
    {
        if (m_renderCtx) {
            mpv_render_context_free(m_renderCtx);
            m_renderCtx = nullptr;
        }
    }

    QOpenGLFramebufferObject *createFramebufferObject(const QSize &size) override
    {
        return new QOpenGLFramebufferObject(size);
    }

    void render() override
    {
        if (!m_renderCtx)
            return;
        QOpenGLFramebufferObject *fbo = framebufferObject();
        mpv_opengl_fbo mpvFbo{
            static_cast<int>(fbo->handle()),
            fbo->width(),
            fbo->height(),
            0
        };
        int flipY = 0;
        mpv_render_param params[] = {
            {MPV_RENDER_PARAM_OPENGL_FBO, &mpvFbo},
            {MPV_RENDER_PARAM_FLIP_Y, &flipY},
            {MPV_RENDER_PARAM_INVALID, nullptr},
        };
        mpv_render_context_render(m_renderCtx, params);
    }

private:
    static void onUpdate(void *ctx)
    {
        auto *core = static_cast<MpvCore *>(ctx);
        std::lock_guard<std::mutex> guard(core->lock);
        if (core->item)
            QMetaObject::invokeMethod(core->item, "update", Qt::QueuedConnection);
    }

    std::shared_ptr<MpvCore> m_core;
    mpv_render_context *m_renderCtx = nullptr;
};

} // namespace

MpvVideoItem::MpvVideoItem(QQuickItem *parent)
    : QQuickFramebufferObject(parent)
    , m_core(std::make_shared<MpvCore>())
{
    std::setlocale(LC_NUMERIC, "C");
    mpv_handle *mpv = mpv_create();
    if (!mpv)
        return;

    // Security & desktop integration: disable Lua scripts, yt-dlp, terminal, and mpv's own OSC.
    mpv_set_option_string(mpv, "terminal", "no");
    mpv_set_option_string(mpv, "osc", "no");
    mpv_set_option_string(mpv, "osd-level", "0");
    mpv_set_option_string(mpv, "load-scripts", "no");
    mpv_set_option_string(mpv, "ytdl", "no");
    mpv_set_option_string(mpv, "input-default-bindings", "no");
    mpv_set_option_string(mpv, "vo", "libmpv");
    mpv_set_option_string(mpv, "hwdec", "auto-safe");
    // <name>.srt and <name>.<lang>.srt, as Media lists them; the app does not
    // add them again.
    mpv_set_option_string(mpv, "sub-auto", "exact");

    if (mpv_initialize(mpv) < 0) {
        mpv_terminate_destroy(mpv);
        return;
    }
    m_core->mpv = mpv;
    m_core->item = this;

    mpv_observe_property(mpv, 1, "time-pos", MPV_FORMAT_DOUBLE);
    mpv_observe_property(mpv, 2, "duration", MPV_FORMAT_DOUBLE);
    mpv_observe_property(mpv, 3, "pause", MPV_FORMAT_FLAG);
    mpv_observe_property(mpv, 4, "track-list/count", MPV_FORMAT_INT64);
    mpv_observe_property(mpv, 5, "video-params/h", MPV_FORMAT_INT64);
    mpv_observe_property(mpv, 6, "metadata", MPV_FORMAT_NODE);
    mpv_observe_property(mpv, 7, "aid", MPV_FORMAT_STRING);
    mpv_observe_property(mpv, 8, "sid", MPV_FORMAT_STRING);
    mpv_set_wakeup_callback(mpv, MpvVideoItem::onMpvEvents, this);
}

MpvVideoItem::~MpvVideoItem()
{
    {
        std::lock_guard<std::mutex> guard(m_core->lock);
        m_core->item = nullptr;
    }
    if (mpv_handle *mpv = m_core->mpv) {
        mpv_set_wakeup_callback(mpv, nullptr, nullptr);
        // Silence now: the renderer may keep mpv alive a moment longer.
        const char *cmd[] = {"stop", nullptr};
        mpv_command(mpv, cmd);
    }
}

QQuickFramebufferObject::Renderer *MpvVideoItem::createRenderer() const
{
    return new MpvRenderer(m_core);
}

void MpvVideoItem::loadFile(const QString &filePath, qint64 startPositionMs)
{
    mpv_handle *mpv = m_core->mpv;
    if (!mpv || !freesbee::media::isSafeLocalMediaPath(filePath))
        return;
    // Resume through the start option, read as the file opens: a seek sent
    // before the file is loaded is dropped by mpv.
    const QByteArray start = startPositionMs > 0
        ? QByteArray::number(static_cast<double>(startPositionMs) / 1000.0, 'f', 3)
        : QByteArrayLiteral("none");
    mpv_set_property_string(mpv, "start", start.constData());
    const QByteArray pathUtf8 = filePath.toUtf8();
    const char *cmd[] = {"loadfile", pathUtf8.constData(), "replace", nullptr};
    mpv_command_async(mpv, 0, cmd);
}

void MpvVideoItem::setLoopFile(bool loop)
{
    mpv_handle *mpv = m_core->mpv;
    if (!mpv)
        return;
    // mpv unloads a file at its end, so repeat is mpv's own loop.
    const char *value = loop ? "inf" : "no";
    mpv_set_property_async(mpv, 0, "loop-file", MPV_FORMAT_STRING, &value);
}

void MpvVideoItem::setPaused(bool paused)
{
    mpv_handle *mpv = m_core->mpv;
    if (!mpv)
        return;
    int flag = paused ? 1 : 0;
    mpv_set_property_async(mpv, 0, "pause", MPV_FORMAT_FLAG, &flag);
}

void MpvVideoItem::seekMs(qint64 positionMs)
{
    mpv_handle *mpv = m_core->mpv;
    if (!mpv)
        return;
    const double secs = static_cast<double>(qMax<qint64>(0, positionMs)) / 1000.0;
    mpv_set_property_async(mpv, 0, "time-pos", MPV_FORMAT_DOUBLE, const_cast<double *>(&secs));
}

void MpvVideoItem::setVolume(double volume01)
{
    mpv_handle *mpv = m_core->mpv;
    if (!mpv)
        return;
    double vol100 = qBound(0.0, volume01, 1.0) * 100.0;
    mpv_set_property_async(mpv, 0, "volume", MPV_FORMAT_DOUBLE, &vol100);
}

void MpvVideoItem::setMuted(bool muted)
{
    mpv_handle *mpv = m_core->mpv;
    if (!mpv)
        return;
    int flag = muted ? 1 : 0;
    mpv_set_property_async(mpv, 0, "mute", MPV_FORMAT_FLAG, &flag);
}

void MpvVideoItem::setSpeed(double rate)
{
    mpv_handle *mpv = m_core->mpv;
    if (!mpv)
        return;
    double r = qBound(0.5, rate, 2.0);
    mpv_set_property_async(mpv, 0, "speed", MPV_FORMAT_DOUBLE, &r);
}

void MpvVideoItem::setAudioTrack(int trackId)
{
    mpv_handle *mpv = m_core->mpv;
    if (!mpv)
        return;
    int64_t tid = trackId;
    mpv_set_property_async(mpv, 0, "aid", MPV_FORMAT_INT64, &tid);
}

void MpvVideoItem::setSubtitleTrack(int trackId)
{
    mpv_handle *mpv = m_core->mpv;
    if (!mpv)
        return;
    if (trackId <= 0) {
        const char *no = "no";
        mpv_set_property_async(mpv, 0, "sid", MPV_FORMAT_STRING, &no);
    } else {
        int64_t tid = trackId;
        mpv_set_property_async(mpv, 0, "sid", MPV_FORMAT_INT64, &tid);
    }
}

void MpvVideoItem::addExternalSubtitle(const QString &filePath)
{
    mpv_handle *mpv = m_core->mpv;
    if (!mpv || !freesbee::media::isSafeLocalMediaPath(filePath))
        return;
    const QByteArray utf8 = filePath.toUtf8();
    const char *cmd[] = {"sub-add", utf8.constData(), "select", nullptr};
    mpv_command_async(mpv, 0, cmd);
}

void MpvVideoItem::stop()
{
    mpv_handle *mpv = m_core->mpv;
    if (!mpv)
        return;
    const char *cmd[] = {"stop", nullptr};
    mpv_command_async(mpv, 0, cmd);
}

void MpvVideoItem::onMpvEvents(void *ctx)
{
    auto *self = static_cast<MpvVideoItem *>(ctx);
    QMetaObject::invokeMethod(self, "handleMpvEvents", Qt::QueuedConnection);
}

void MpvVideoItem::handleMpvEvents()
{
    mpv_handle *mpv = m_core->mpv;
    while (mpv) {
        mpv_event *ev = mpv_wait_event(mpv, 0);
        if (!ev || ev->event_id == MPV_EVENT_NONE)
            break;

        if (ev->event_id == MPV_EVENT_PROPERTY_CHANGE) {
            auto *prop = static_cast<mpv_event_property *>(ev->data);
            if (!prop || !prop->data)
                continue;
            if (ev->reply_userdata == 1 && prop->format == MPV_FORMAT_DOUBLE) {
                emit positionChanged(static_cast<qint64>(*static_cast<double *>(prop->data) * 1000.0));
            } else if (ev->reply_userdata == 2 && prop->format == MPV_FORMAT_DOUBLE) {
                emit durationChanged(static_cast<qint64>(*static_cast<double *>(prop->data) * 1000.0));
            } else if (ev->reply_userdata == 3 && prop->format == MPV_FORMAT_FLAG) {
                emit pausedChanged(*static_cast<int *>(prop->data) != 0);
            } else if (ev->reply_userdata == 4) {
                refreshTracks();
            } else if (ev->reply_userdata == 6) {
                readMetadata();
            } else if (ev->reply_userdata == 7 || ev->reply_userdata == 8) {
                readSelectedTracks();
            } else if (ev->reply_userdata == 5 && prop->format == MPV_FORMAT_INT64) {
                const int64_t h = *static_cast<int64_t *>(prop->data);
                char *vcodec = mpv_get_property_string(mpv, "video-codec");
                QString info = h > 0 ? QStringLiteral("%1p").arg(h) : QString();
                if (vcodec) {
                    const QString c = freesbee::media::sanitizeText(QString::fromUtf8(vcodec), 24).toUpper();
                    mpv_free(vcodec);
                    if (!c.isEmpty())
                        info = info.isEmpty() ? c : (info + QStringLiteral(" · ") + c);
                }
                emit mediaCodecInfoChanged(info);
            }
        } else if (ev->event_id == MPV_EVENT_FILE_LOADED) {
            readAudioInfo();
            readSelectedTracks();
        } else if (ev->event_id == MPV_EVENT_END_FILE) {
            auto *eof = static_cast<mpv_event_end_file *>(ev->data);
            if (eof && eof->reason == MPV_END_FILE_REASON_EOF)
                emit endOfFile();
        }
    }
}

void MpvVideoItem::refreshTracks()
{
    mpv_handle *mpv = m_core->mpv;
    if (!mpv)
        return;
    int64_t count = 0;
    if (mpv_get_property(mpv, "track-list/count", MPV_FORMAT_INT64, &count) < 0)
        return;

    QVariantList audioList;
    QVariantList subList;
    for (int64_t i = 0; i < count; ++i) {
        const QByteArray typeKey = QStringLiteral("track-list/%1/type").arg(i).toLatin1();
        char *typeStr = mpv_get_property_string(mpv, typeKey.constData());
        if (!typeStr)
            continue;
        const QString type = QString::fromUtf8(typeStr);
        mpv_free(typeStr);

        if (type != QStringLiteral("audio") && type != QStringLiteral("sub"))
            continue;

        int64_t tid = 0;
        const QByteArray idKey = QStringLiteral("track-list/%1/id").arg(i).toLatin1();
        mpv_get_property(mpv, idKey.constData(), MPV_FORMAT_INT64, &tid);

        const QByteArray langKey = QStringLiteral("track-list/%1/lang").arg(i).toLatin1();
        const QByteArray titleKey = QStringLiteral("track-list/%1/title").arg(i).toLatin1();
        char *langStr = mpv_get_property_string(mpv, langKey.constData());
        char *titleStr = mpv_get_property_string(mpv, titleKey.constData());

        QString lang = langStr ? freesbee::media::sanitizeText(QString::fromUtf8(langStr), 20).toUpper() : QString();
        QString title = titleStr ? freesbee::media::sanitizeText(QString::fromUtf8(titleStr), 48) : QString();
        if (langStr) mpv_free(langStr);
        if (titleStr) mpv_free(titleStr);

        QString label = !lang.isEmpty() ? lang : QStringLiteral("#%1").arg(tid);
        if (!title.isEmpty())
            label += QStringLiteral(" · ") + title;

        QVariantMap m;
        m.insert(QStringLiteral("id"), static_cast<int>(tid));
        m.insert(QStringLiteral("label"), label);
        m.insert(QStringLiteral("language"), lang);
        if (type == QStringLiteral("audio"))
            audioList.append(m);
        else
            subList.append(m);
    }

    emit tracksUpdated(audioList, subList);
}

namespace {

QString mpvString(mpv_handle *mpv, const char *name, int maxLength)
{
    char *raw = mpv_get_property_string(mpv, name);
    if (!raw)
        return {};
    const QString value = freesbee::media::sanitizeText(QString::fromUtf8(raw), maxLength);
    mpv_free(raw);
    return value;
}

// "1" -> 1, "no" or anything else -> 0.
int trackId(mpv_handle *mpv, const char *name)
{
    bool ok = false;
    const int id = mpvString(mpv, name, 12).toInt(&ok);
    return ok ? id : 0;
}

} // namespace

void MpvVideoItem::readMetadata()
{
    mpv_handle *mpv = m_core->mpv;
    if (!mpv)
        return;
    QString title, artist, album;
    mpv_node node;
    if (mpv_get_property(mpv, "metadata", MPV_FORMAT_NODE, &node) >= 0) {
        if (node.format == MPV_FORMAT_NODE_MAP && node.u.list) {
            // Tag names vary by format (TITLE, title, Artist...).
            for (int i = 0; i < node.u.list->num; ++i) {
                const mpv_node &value = node.u.list->values[i];
                if (value.format != MPV_FORMAT_STRING || !node.u.list->keys[i])
                    continue;
                const QString key = QString::fromUtf8(node.u.list->keys[i]).toLower();
                const QString text = QString::fromUtf8(value.u.string);
                if (key == QLatin1String("title"))
                    title = freesbee::media::sanitizeText(text, 120);
                else if (key == QLatin1String("artist"))
                    artist = freesbee::media::sanitizeText(text, 100);
                else if (key == QLatin1String("album"))
                    album = freesbee::media::sanitizeText(text, 100);
            }
        }
        mpv_free_node_contents(&node);
    }
    emit metadataUpdated(title, artist, album);
}

void MpvVideoItem::readAudioInfo()
{
    mpv_handle *mpv = m_core->mpv;
    if (!mpv)
        return;
    // e.g. "FLAC · 96 kHz"
    QString info = mpvString(mpv, "audio-codec-name", 16).toUpper();
    int64_t rate = 0;
    if (mpv_get_property(mpv, "audio-params/samplerate", MPV_FORMAT_INT64, &rate) >= 0 && rate > 0) {
        const QString khz = QLocale().toString(static_cast<double>(rate) / 1000.0, 'g', 4) + QStringLiteral(" kHz");
        info = info.isEmpty() ? khz : info + QStringLiteral(" · ") + khz;
    }
    emit audioInfoChanged(info);
}

void MpvVideoItem::readSelectedTracks()
{
    mpv_handle *mpv = m_core->mpv;
    if (!mpv)
        return;
    emit selectedTracksChanged(trackId(mpv, "aid"), trackId(mpv, "sid"));
}

#endif
