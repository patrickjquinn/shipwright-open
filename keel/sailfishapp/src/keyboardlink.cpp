// SPDX-FileCopyrightText: 2026 apt-get-update <spam@neptune.one>
// SPDX-License-Identifier: MIT
//
// The keyboard's container link for direct mode (keellauncher_p.h).
//
// Sailfish's Qt 6 Maliit input context asks the app's container, on a
// private peer-to-peer D-Bus at $FLATPAK_MALIIT_CONTAINER_DBUS, which way the
// app's content faces and whether the app is in front (org.container, as
// qt-runner and keel-shell serve it). In direct mode there is no container:
// without a link the plugin skipped it (or, before Keel's maliit patch,
// crashed as the keyboard opened), and the keyboard stayed in portrait in a
// landscape app. Here the app is its own container.
//
// The plugin connects once, as the application is made, and waits for its
// answers there. QtDBus answers only once the event loop runs, which hung the
// start, so a thread of its own answers it by hand: D-Bus's handshake, the
// object's description, its two properties, and the two signals the plugin
// listens for (not PropertiesChanged).

#include "keellauncher_p.h"

#include <QGuiApplication>
#include <QPointer>
#include <QString>
#include <QWindow>

#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <poll.h>
#include <string>
#include <sys/socket.h>
#include <sys/un.h>
#include <thread>
#include <unistd.h>
#include <vector>

static_assert(Q_BYTE_ORDER == Q_LITTLE_ENDIAN, "the messages are written little-endian ('l')");

namespace {

const char *const kIface = "org.container"; // maliit-framework's names (sailfishos-flatpak fork)

// QtDBus reads the properties from the object's description: without it the
// plugin read no state, took the app as not in front and dropped every turn.
const char *const kDescription = R"(<!DOCTYPE node PUBLIC "-//freedesktop//DTD D-BUS Object Introspection 1.0//EN"
 "http://www.freedesktop.org/standards/dbus/1.0/introspect.dtd">
<node>
 <interface name="org.container">
  <property name="activeState" type="i" access="read"/>
  <property name="orientation" type="i" access="read"/>
  <method name="keyboardRect">
   <arg type="b" direction="in"/><arg type="i" direction="in"/><arg type="i" direction="in"/>
   <arg type="i" direction="in"/><arg type="i" direction="in"/>
  </method>
  <signal name="orientationChanged"><arg type="i"/></signal>
  <signal name="activeStateChanged"><arg type="b"/></signal>
 </interface>
 <interface name="org.freedesktop.DBus.Properties">
  <method name="Get"><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="v" direction="out"/></method>
  <method name="GetAll"><arg type="s" direction="in"/><arg type="a{sv}" direction="out"/></method>
 </interface>
 <interface name="org.freedesktop.DBus.Introspectable">
  <method name="Introspect"><arg type="s" direction="out"/></method>
 </interface>
</node>
)";

// D-Bus's wire format, the little of it used: each value aligned to its size
// from the message's start (a body starts on 8, so the same from the body's).
struct Out
{
    std::string b;
    void align(size_t n) { b.resize((b.size() + n - 1) / n * n, '\0'); }
    void u8(uint8_t v) { b.push_back(char(v)); }
    void u32(uint32_t v)
    {
        align(4);
        b.append(reinterpret_cast<const char *>(&v), 4);
    }
    void str(const std::string &s) // s, o
    {
        u32(uint32_t(s.size()));
        b += s;
        b.push_back('\0');
    }
    void sig(const std::string &s) // g
    {
        u8(uint8_t(s.size()));
        b += s;
        b.push_back('\0');
    }
    void field(uint8_t code, char type, const std::string &s) // a header field: (yv)
    {
        align(8);
        u8(code);
        sig(std::string(1, type));
        type == 'g' ? sig(s) : str(s);
    }
    void field(uint8_t code, uint32_t v)
    {
        align(8);
        u8(code);
        sig("u");
        u32(v);
    }
};

struct In
{
    const std::string &b;
    size_t at;
    void align(size_t n) { at = (at + n - 1) / n * n; }
    uint32_t u32()
    {
        align(4);
        uint32_t v = 0;
        if (at + 4 <= b.size())
            memcpy(&v, &b[at], 4);
        at += 4;
        return v;
    }
    std::string take(size_t n)
    {
        std::string s = at + n <= b.size() ? b.substr(at, n) : std::string();
        at += n + 1; // and its NUL
        return s;
    }
    std::string str() { return take(u32()); }
    std::string sig() { return at < b.size() ? take(uint8_t(b[at++])) : std::string(); }
};

// One message: type (1 call, 2 return, 3 error, 4 signal), its header
// fields, its body.
template<typename Fields>
std::string message(uint8_t type, uint32_t serial, const std::string &sig, const std::string &body, Fields fields)
{
    Out h;
    h.u8('l');
    h.u8(type);
    h.u8(0); // flags
    h.u8(1); // version
    h.u32(uint32_t(body.size()));
    h.u32(serial);
    h.u32(0); // the fields' length, below
    fields(h);
    if (!sig.empty())
        h.field(8, 'g', sig);
    const uint32_t length = uint32_t(h.b.size() - 16);
    memcpy(&h.b[12], &length, 4);
    h.align(8);
    return h.b + body;
}

std::string variant(int v) // v: an int
{
    Out o;
    o.sig("i");
    o.u32(uint32_t(v));
    return o.b;
}

class Link
{
public:
    QString address;

    bool listen(const QByteArray &path)
    {
        sockaddr_un addr {};
        addr.sun_family = AF_UNIX;
        if (size_t(path.size()) >= sizeof addr.sun_path)
            return false;
        memcpy(addr.sun_path, path.constData(), size_t(path.size()));
        ::unlink(path.constData()); // a file left by a process with the same pid
        m_listen = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
        if (m_listen < 0 || ::bind(m_listen, reinterpret_cast<sockaddr *>(&addr), sizeof addr) < 0
            || ::listen(m_listen, 4) < 0) {
            qWarning("keel: keyboard link: %s", strerror(errno)); // the plugin skips a link that leads nowhere
            if (m_listen >= 0)
                ::close(m_listen);
            m_listen = -1;
            return false;
        }
        m_path = path;
        address = QStringLiteral("unix:path=") + QString::fromLocal8Bit(path);
        std::thread(&Link::serve, this).detach(); // for the life of the process
        return true;
    }

    void removeFile() { ::unlink(m_path.constData()); }

    // A turn, the app to the front or behind: each plugin hears it.
    void set(int angle, bool active)
    {
        std::lock_guard<std::mutex> lock(m_lock);
        const auto signal = [this](const char *name, const char *sig, uint32_t v) {
            Out o;
            o.u32(v);
            for (int fd : m_peers)
                send(fd, message(4, serial(), sig, o.b, [name](Out &h) {
                    h.field(1, 'o', "/");
                    h.field(2, 's', kIface);
                    h.field(3, 's', name);
                }));
        };
        if (angle != m_angle)
            signal("orientationChanged", "i", uint32_t(angle));
        if (active != m_active)
            signal("activeStateChanged", "b", active ? 1 : 0);
        m_angle = angle;
        m_active = active;
    }

private:
    struct Peer
    {
        int fd;
        std::string in; // read, not yet answered
        bool nul = false, begun = false; // the handshake's NUL byte, its BEGIN
    };

    // The thread: plugins come, their messages are answered, they go.
    void serve()
    {
        std::vector<Peer> peers;
        for (;;) {
            std::vector<pollfd> fds { { m_listen, POLLIN, 0 } };
            for (const Peer &p : peers)
                fds.push_back({ p.fd, POLLIN, 0 });
            if (::poll(fds.data(), fds.size(), -1) < 0) {
                if (errno == EINTR)
                    continue;
                return;
            }
            for (size_t i = peers.size(); i-- > 0;) {
                if (!fds[i + 1].revents || read(peers[i]))
                    continue;
                std::lock_guard<std::mutex> lock(m_lock); // no signal to it as it closes
                m_peers.erase(std::remove(m_peers.begin(), m_peers.end(), peers[i].fd), m_peers.end());
                ::close(peers[i].fd);
                peers.erase(peers.begin() + long(i));
            }
            if (fds[0].revents & POLLIN) {
                const int fd = ::accept4(m_listen, nullptr, nullptr, SOCK_CLOEXEC);
                if (fd >= 0)
                    peers.push_back({ fd, {} });
            }
        }
    }

    // What a plugin sent: first D-Bus's handshake (a NUL byte, then AUTH with
    // any mechanism, the socket being the user's own: OK; no Unix fds; until
    // BEGIN), then its messages. False: gone.
    bool read(Peer &p)
    {
        char buf[4096];
        const ssize_t n = ::recv(p.fd, buf, sizeof buf, 0);
        if (n <= 0)
            return false;
        p.in.append(buf, size_t(n));
        if (!p.nul) {
            if (p.in[0] != '\0')
                return false;
            p.in.erase(0, 1);
            p.nul = true;
        }
        for (size_t end; !p.begun && (end = p.in.find("\r\n")) != std::string::npos;) {
            const std::string line = p.in.substr(0, end);
            p.in.erase(0, end + 2);
            std::lock_guard<std::mutex> lock(m_lock);
            if (line == "BEGIN") {
                p.begun = true;
                m_peers.push_back(p.fd);
            } else if (line == "AUTH") { // which mechanisms?
                send(p.fd, "REJECTED EXTERNAL\r\n");
            } else if (line.rfind("AUTH ", 0) == 0) {
                char ok[64];
                snprintf(ok, sizeof ok, "OK %032x\r\n", unsigned(::getpid())); // the server's id
                send(p.fd, ok);
            } else {
                send(p.fd, "ERROR\r\n"); // NEGOTIATE_UNIX_FD, DATA...
            }
        }
        while (p.begun && p.in.size() >= 16) {
            if (p.in[0] != 'l')
                return false; // big-endian: not from this device
            uint32_t body, fields;
            memcpy(&body, &p.in[4], 4);
            memcpy(&fields, &p.in[12], 4);
            const size_t size = (16 + size_t(fields) + 7) / 8 * 8 + body;
            if (p.in.size() < size)
                break;
            answer(p, p.in.substr(0, size));
            p.in.erase(0, size);
        }
        return true;
    }

    // A call answered: the description, a property, all of them, keyboardRect
    // (ignored: Silica lays out by Qt's keyboard rectangle); else an error.
    // Signals and returns from the plugin: nothing.
    void answer(Peer &p, const std::string &msg)
    {
        const uint8_t type = uint8_t(msg[1]), flags = uint8_t(msg[2]);
        uint32_t asked, fields; // the call's serial
        memcpy(&asked, &msg[8], 4);
        memcpy(&fields, &msg[12], 4);
        std::string member;
        In r { msg, 16 };
        const size_t end = 16 + fields;
        while (r.at < end) {
            r.align(8);
            if (r.at >= end)
                break;
            const uint8_t code = uint8_t(msg[r.at++]);
            const std::string t = r.sig();
            std::string value;
            if (t == "s" || t == "o")
                value = r.str();
            else if (t == "g")
                value = r.sig();
            else if (t == "u")
                r.u32();
            else
                return; // no such header field
            if (code == 3)
                member = value;
        }
        if (type != 1 || (flags & 1)) // not a call, or no reply wanted
            return;
        In args { msg, (end + 7) / 8 * 8 };
        std::lock_guard<std::mutex> lock(m_lock);
        const auto property = [this](const std::string &name) {
            return name == "orientation" ? m_angle : m_active ? 1 : 0;
        };
        std::string sig, body;
        if (member == "Introspect") {
            Out o;
            o.str(kDescription);
            sig = "s", body = o.b;
        } else if (member == "Get") {
            const std::string in = args.str(), name = args.str();
            if (in != kIface || (name != "orientation" && name != "activeState"))
                member.clear();
            sig = "v", body = variant(property(name));
        } else if (member == "GetAll") {
            Out o; // a{sv}: its length, then the entries from 8
            o.u32(0);
            o.align(8);
            if (args.str() == kIface) {
                for (const char *name : { "activeState", "orientation" }) {
                    o.align(8);
                    o.str(name);
                    o.b += variant(property(name)); // a variant is aligned on 1: no gap
                }
            }
            const uint32_t length = uint32_t(o.b.size() - 8);
            memcpy(&o.b[0], &length, 4);
            sig = "a{sv}", body = o.b;
        } else if (member != "keyboardRect" && member != "Ping") {
            member.clear();
        }
        if (member.empty()) {
            send(p.fd, message(3, serial(), "", "", [asked](Out &h) {
                h.field(4, 's', "org.freedesktop.DBus.Error.UnknownMethod");
                h.field(5, asked);
            }));
            return;
        }
        send(p.fd, message(2, serial(), sig, body, [asked](Out &h) { h.field(5, asked); }));
    }

    void send(int fd, const std::string &data) // with m_lock held
    {
        for (size_t at = 0; at < data.size();) {
            const ssize_t n = ::send(fd, data.data() + at, data.size() - at, MSG_NOSIGNAL);
            if (n < 0 && errno == EINTR)
                continue;
            if (n <= 0)
                return; // gone: its thread sees it
            at += size_t(n);
        }
    }

    uint32_t serial() { return ++m_serial; } // with m_lock held

    int m_listen = -1;
    QByteArray m_path;
    std::mutex m_lock; // the state, the writes, the plugins heard
    int m_angle = 0; // as Maliit counts it: 0, 90, 180, 270
    bool m_active = true;
    uint32_t m_serial = 0;
    std::vector<int> m_peers; // past the handshake: they hear the signals
};

Link *g_link = nullptr;

int degrees(Qt::ScreenOrientation o)
{
    switch (o) {
    case Qt::LandscapeOrientation:
        return 90;
    case Qt::InvertedPortraitOrientation:
        return 180;
    case Qt::InvertedLandscapeOrientation:
        return 270;
    default:
        return 0; // portrait, or not reported yet
    }
}

} // namespace

namespace Keel::detail {

QString serveKeyboardLink(const QByteArray &path)
{
    if (g_link)
        return g_link->address; // the booster's, made before the app came
    auto *link = new Link; // for the life of the process: its thread reads it
    if (!link->listen(path)) {
        delete link;
        return QString();
    }
    g_link = link;
    return link->address;
}

void setKeyboardState(int angle, bool active)
{
    if (g_link)
        g_link->set(angle, active);
}

void followKeyboardState()
{
    static bool following = false;
    if (!g_link || following || !qGuiApp)
        return;
    following = true;
    // The app's content orientation (Silica's ShellClient reports the
    // page's), from the window in front; the cover turns with Lipstick.
    struct State
    {
        QPointer<QWindow> window;
        QMetaObject::Connection turned;
        int angle = 0;
    };
    static State state;
    const auto update = [] {
        setKeyboardState(state.angle, QGuiApplication::applicationState() == Qt::ApplicationActive);
    };
    const auto follow = [update](QWindow *w) {
        if (!w || w == state.window || w->property("keelCover").toBool())
            return;
        QObject::disconnect(state.turned);
        state.window = w;
        state.turned = QObject::connect(w, &QWindow::contentOrientationChanged, qGuiApp,
                                        [update](Qt::ScreenOrientation o) {
                                            state.angle = degrees(o);
                                            update();
                                        });
        state.angle = degrees(w->contentOrientation());
        update();
    };
    QObject::connect(qGuiApp, &QGuiApplication::focusWindowChanged, qGuiApp, follow);
    QObject::connect(qGuiApp, &QGuiApplication::applicationStateChanged, qGuiApp, update);
    QObject::connect(qGuiApp, &QCoreApplication::aboutToQuit, qGuiApp, [] { g_link->removeFile(); });
    follow(QGuiApplication::focusWindow());
}

} // namespace Keel::detail
