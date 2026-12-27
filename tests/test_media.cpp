#include "media_state_store.h"
#include "media_utils.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QTemporaryDir>
#include <cstdio>
#include <cstdlib>

using namespace freesbee::media;

namespace {

int g_failures = 0;

void expect(bool cond, const char *msg)
{
    if (!cond) {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failures;
    }
}

void testClassificationAndFormatting()
{
    expect(classifyMediaFile(QStringLiteral("/tmp/movie.MKV")) == MediaKind::Video, "mkv classified video");
    expect(classifyMediaFile(QStringLiteral("/tmp/song.flac")) == MediaKind::Audio, "flac classified audio");
    expect(classifyMediaFile(QStringLiteral("/tmp/notes.txt")) == MediaKind::None, "txt rejected");
    expect(isSubtitleFile(QStringLiteral("/tmp/movie.srt")), "srt classified subtitle");

    expect(formatTimeMs(0) == QStringLiteral("00:00"), "format 0ms");
    expect(formatTimeMs(142000) == QStringLiteral("02:22"), "format mm:ss");
    expect(formatTimeMs(3661000) == QStringLiteral("1:01:01"), "format h:mm:ss");

    expect(naturalLessThan(QStringLiteral("ep2.mkv"), QStringLiteral("ep10.mkv")), "natural sort ep2 < ep10");
}

void testFolderAndSubtitleDiscovery()
{
    QTemporaryDir tmp;
    expect(tmp.isValid(), "temp dir created");

    auto touch = [&](const QString &name, const QByteArray &data = "x") {
        QFile f(tmp.filePath(name));
        expect(f.open(QIODevice::WriteOnly), "touch temp file");
        f.write(data);
        f.close();
    };

    touch(QStringLiteral("ep10.mkv"));
    touch(QStringLiteral("ep2.mkv"));
    touch(QStringLiteral("ep2.srt"),
          "1\n00:00:01,000 --> 00:00:04,500\n<i>Hello</i> <b>Freesbee</b>!\n\n"
          "2\n00:00:06,000 --> 00:00:08,000\nSecond line\n");
    touch(QStringLiteral("ep2.pt-br.srt"), "1\n00:00:01,000 --> 00:00:02,000\nOla\n");
    touch(QStringLiteral("readme.txt"));

    const QStringList folder = scanFolderMedia(tmp.filePath(QStringLiteral("ep2.mkv")));
    expect(folder.size() == 2
           && QFileInfo(folder[0]).fileName() == QStringLiteral("ep2.mkv")
           && QFileInfo(folder[1]).fileName() == QStringLiteral("ep10.mkv"),
           "scanFolderMedia sorts naturally and filters non-media");

    const auto subs = findCompanionSubtitles(tmp.filePath(QStringLiteral("ep2.mkv")));
    expect(subs.size() == 2, "findCompanionSubtitles discovers both .srt files");

    QFile sf(tmp.filePath(QStringLiteral("ep2.srt")));
    expect(sf.open(QIODevice::ReadOnly), "read srt");
    const auto cues = parseSrtSubtitles(QString::fromUtf8(sf.readAll()));
    expect(cues.size() == 2, "parseSrtSubtitles parses 2 cues");
    expect(activeSubtitleText(cues, 2000) == QStringLiteral("Hello Freesbee!"),
           "activeSubtitleText strips HTML tags cleanly");
    expect(activeSubtitleText(cues, 5000).isEmpty(), "gap between cues returns empty");
}

void testStateStoreAndPermissions()
{
    QTemporaryDir tmp;
    expect(tmp.isValid(), "state temp dir created");
    const QString stateFile = tmp.filePath(QStringLiteral("sub/state.json"));

    MediaStateStore store(stateFile);
    store.recordPlayback(QStringLiteral("/tmp/film.mkv"), MediaKind::Video, 300000, 1200000);
    store.recordPlayback(QStringLiteral("/tmp/finished.mkv"), MediaKind::Video, 1180000, 1200000);
    expect(store.save(), "MediaStateStore saves atomically");

    const QFileInfo sfi(stateFile);
    const QFileDevice::Permissions perms = sfi.permissions();
    expect((perms & QFileDevice::ReadGroup) == 0 && (perms & QFileDevice::ReadOther) == 0,
           "state.json is 0600 (owner-only)");

    MediaStateStore reloaded(stateFile);
    expect(reloaded.load(), "MediaStateStore reloads cleanly");
    expect(reloaded.resumePositionFor(QStringLiteral("/tmp/film.mkv")) == 300000,
           "mid-video position remembered");
    expect(reloaded.resumePositionFor(QStringLiteral("/tmp/finished.mkv")) == 0,
           "finished video (>95%) clears resume position");
    expect(reloaded.recentFiles().size() == 2, "recent files list preserved");

    // Symlink refusal on state file
    const QString linkPath = tmp.filePath(QStringLiteral("link.json"));
    expect(QFile::link(stateFile, linkPath), "create test symlink");
    MediaStateStore symStore(linkPath);
    expect(!symStore.load(), "MediaStateStore refuses loading symlink");
    expect(!symStore.save(), "MediaStateStore refuses writing symlink");

    // Only the 200 most recent positions are kept, the oldest dropped.
    MediaStateStore many(tmp.filePath(QStringLiteral("many/state.json")));
    for (int i = 0; i < 205; ++i)
        many.recordPlayback(QStringLiteral("/v/%1.mkv").arg(i), MediaKind::Video, 60000, 1200000);
    expect(many.save(), "many positions saved");
    MediaStateStore manyBack(tmp.filePath(QStringLiteral("many/state.json")));
    expect(manyBack.load(), "many positions reload");
    expect(manyBack.resumePositionFor(QStringLiteral("/v/204.mkv")) == 60000
               && manyBack.resumePositionFor(QStringLiteral("/v/5.mkv")) == 60000
               && manyBack.resumePositionFor(QStringLiteral("/v/4.mkv")) == 0,
           "the oldest positions go first");

    // Version 1 kept positions as an object.
    const QString oldFile = tmp.filePath(QStringLiteral("old.json"));
    QFile old(oldFile);
    expect(old.open(QIODevice::WriteOnly), "write a version 1 state");
    old.write(R"({"version":1,"recent":[],"positions":{"/tmp/a.mkv":90000}})");
    old.close();
    MediaStateStore oldStore(oldFile);
    expect(oldStore.load() && oldStore.resumePositionFor(QStringLiteral("/tmp/a.mkv")) == 90000,
           "version 1 positions still read");
}

void testTransportStreams()
{
    QTemporaryDir tmp;
    const QString stream = tmp.filePath(QStringLiteral("show.ts"));
    const QString code = tmp.filePath(QStringLiteral("main.ts"));
    QFile a(stream);
    expect(a.open(QIODevice::WriteOnly), "write a transport stream");
    QByteArray packets(188 * 2, '\0');
    packets[0] = 0x47;
    packets[188] = 0x47;
    a.write(packets);
    a.close();
    QFile b(code);
    expect(b.open(QIODevice::WriteOnly), "write a TypeScript file");
    b.write(QByteArray("export const answer: number = 42;\n").repeated(10));
    b.close();
    expect(isPlayableMediaFile(stream), "an MPEG-TS .ts file plays");
    expect(!isPlayableMediaFile(code), "a TypeScript .ts file does not");
    expect(scanFolderMedia(stream).size() == 1, "folder stepping skips TypeScript files");
}

void testSecurityBoundaries()
{
    // Local media path checks (blocks remote schemes & control characters)
    expect(!isSafeLocalMediaPath(QStringLiteral("https://evil.example/video.mp4")), "https URL rejected as local media");
    expect(!isSafeLocalMediaPath(QStringLiteral("rtsp://example.com/stream")), "rtsp URL rejected");
    expect(!isSafeLocalMediaPath(QStringLiteral("/tmp/bad\nfile.mp4")), "control char media path rejected");

    // External URL checks
    expect(isSafeExternalUrl(QStringLiteral("https://github.com/freesbee-desktop/media")), "valid https URL allowed");
    expect(!isSafeExternalUrl(QStringLiteral("http://example.com/")), "http URL rejected");
    expect(!isSafeExternalUrl(QStringLiteral("file:///etc/passwd")), "file:// rejected");
    expect(!isSafeExternalUrl(QStringLiteral("javascript:alert(1)")), "javascript: rejected");
    expect(!isSafeExternalUrl(QStringLiteral("https://user:pass@example.com/")), "userinfo rejected");

    // Sanitization (BiDi overrides/isolates & ANSI escapes)
    const QString dirty = QStringLiteral("track\u202Eevil\u2066iso\u2069\x1B[31m\nfoo");
    const QString clean = sanitizeText(dirty, 32);
    expect(!clean.contains(QChar(0x202E)) && !clean.contains(QChar(0x2066)) && !clean.contains(QLatin1Char('\x1B')),
           "sanitizeText strips BiDi and ANSI escapes");

    // SRT XSS/HTML tag stripping
    const auto xssCues = parseSrtSubtitles(
        QStringLiteral("1\n00:00:00,000 --> 00:00:05,000\n<script>alert(1)</script>Safe\u202EText\n"));
    expect(xssCues.size() == 1 && !xssCues[0].text.contains(QLatin1Char('<'))
           && !xssCues[0].text.contains(QChar(0x202E)),
           "SRT parser strips markup and BiDi characters");
}

} // namespace

int main()
{
    QLocale::setDefault(QLocale::c());

    testClassificationAndFormatting();
    testFolderAndSubtitleDiscovery();
    testStateStoreAndPermissions();
    testTransportStreams();
    testSecurityBoundaries();

    if (g_failures > 0) {
        std::fprintf(stderr, "%d test(s) failed.\n", g_failures);
        return EXIT_FAILURE;
    }
    std::printf("All media_core tests passed.\n");
    return EXIT_SUCCESS;
}
