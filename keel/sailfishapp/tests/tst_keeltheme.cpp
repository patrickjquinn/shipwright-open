// SPDX-FileCopyrightText: 2026 apt-get-update <spam@neptune.one>
// SPDX-License-Identifier: MIT
//
// keel-theme: the colour scheme an app asks for becomes Qt's.

#include <QGuiApplication>
#include <QSignalSpy>
#include <QStyleHints>
#include <QTest>

class TestKeelTheme : public QObject
{
    Q_OBJECT

private slots:
    void requestedSchemeIsQts()
    {
        QStyleHints *hints = QGuiApplication::styleHints();
        QCOMPARE(hints->colorScheme(), Qt::ColorScheme::Unknown);
        QSignalSpy changed(hints, &QStyleHints::colorSchemeChanged);

        hints->setColorScheme(Qt::ColorScheme::Dark);
        QCOMPARE(hints->colorScheme(), Qt::ColorScheme::Dark);
        QCOMPARE(changed.count(), 1);

        hints->setColorScheme(Qt::ColorScheme::Light);
        QCOMPARE(hints->colorScheme(), Qt::ColorScheme::Light);
        QCOMPARE(changed.count(), 2);

        hints->setColorScheme(Qt::ColorScheme::Light);
        QCOMPARE(changed.count(), 2);
    }
};

QTEST_MAIN(TestKeelTheme)
#include "tst_keeltheme.moc"
