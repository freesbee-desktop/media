#pragma once

#include <QObject>
#include <QPointer>
#include <QString>

#include <memory>

class QWindow;

// Keeps the screens on while a video plays. Freesbee's shell blanks the
// screens through the compositor's idle notifications (ext-idle-notify-v1),
// which honor Wayland idle inhibitors on a visible surface, so this asks
// labwc for one on the player's window (idle-inhibit-unstable-v1).
// D-Bus org.freedesktop.ScreenSaver is not used: nothing answers it there.
class IdleInhibitor : public QObject {
    Q_OBJECT

public:
    explicit IdleInhibitor(QObject *parent = nullptr);
    ~IdleInhibitor() override;

    // The window whose surface holds the inhibitor (the app's main window).
    void setWindow(QWindow *window);

    // True only while the compositor has actually been asked: the "screen
    // stays on" badge must not claim it otherwise.
    bool isActive() const { return m_inhibitor != nullptr; }
    void setActive(bool active);

signals:
    void activeChanged();

private:
    void apply();

    struct Inhibitor;
    QPointer<QWindow> m_window;
    bool m_wanted = false;
    std::unique_ptr<Inhibitor> m_inhibitor;
};
