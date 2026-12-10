// SPDX-FileCopyrightText: 2026 apt-get-update <spam@neptune.one>
// SPDX-License-Identifier: MIT
//
// The keyboard link (keyboardlink.cpp) as the Maliit plugin sees it: a
// QtDBus peer connection reading org.container's properties and signals.

#include "keellauncher_p.h"

#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMessage>
#include <QDBusVariant>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

class Listener : public QObject
{
    Q_OBJECT
public:
    int angle = -1;
    bool active = true;
public slots:
    void onOrientation(int a) { angle = a; }
    void onActive(bool b) { active = b; }
};

class tst_KeyboardLink : public QObject
{
    Q_OBJECT
private slots:
    void answersAsAContainer();
};

void tst_KeyboardLink::answersAsAContainer()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString address = Keel::detail::serveKeyboardLink(QFile::encodeName(dir.filePath(QStringLiteral("kb"))));
    QVERIFY(address.startsWith(QStringLiteral("unix:path=")));
    QCOMPARE(Keel::detail::serveKeyboardLink("ignored"), address);

    QDBusConnection bus = QDBusConnection::connectToPeer(address, QStringLiteral("plugin"));
    QVERIFY2(bus.isConnected(), qPrintable(bus.lastError().message()));
    QDBusInterface container(QString(), QStringLiteral("/"), QStringLiteral("org.container"), bus);
    QVERIFY(container.isValid());
    QCOMPARE(container.property("orientation").toInt(), 0);
    QCOMPARE(container.property("activeState").toInt(), 1);

    Listener listener;
    QVERIFY(bus.connect(QString(), QStringLiteral("/"), QStringLiteral("org.container"),
                        QStringLiteral("orientationChanged"), &listener, SLOT(onOrientation(int))));
    QVERIFY(bus.connect(QString(), QStringLiteral("/"), QStringLiteral("org.container"),
                        QStringLiteral("activeStateChanged"), &listener, SLOT(onActive(bool))));
    Keel::detail::setKeyboardState(90, false);
    QTRY_COMPARE(listener.angle, 90);
    QTRY_COMPARE(listener.active, false);
    QCOMPARE(container.property("orientation").toInt(), 90);
    QCOMPARE(container.property("activeState").toInt(), 0);

    // keyboardRect is taken; anything else is refused.
    QCOMPARE(container.call(QStringLiteral("keyboardRect"), true, 0, 0, 10, 10).type(), QDBusMessage::ReplyMessage);
    QCOMPARE(container.call(QStringLiteral("nothing")).type(), QDBusMessage::ErrorMessage);

    // The window in front gives the angle.
    Keel::detail::followKeyboardState();
    QWindow window;
    window.show();
    window.requestActivate();
    QTRY_COMPARE(QGuiApplication::focusWindow(), &window);
    window.reportContentOrientationChange(Qt::InvertedLandscapeOrientation);
    QTRY_COMPARE(listener.angle, 270);
    QDBusConnection::disconnectFromPeer(QStringLiteral("plugin"));
}

QTEST_MAIN(tst_KeyboardLink)
#include "tst_keyboardlink.moc"
