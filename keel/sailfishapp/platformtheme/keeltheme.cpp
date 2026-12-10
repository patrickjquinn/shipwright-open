// SPDX-FileCopyrightText: 2026 apt-get-update <spam@neptune.one>
// SPDX-License-Identifier: MIT
//
// keel-theme: the Qt platform theme of Keel's direct mode
// (QT_QPA_PLATFORMTHEME=keel, set by Keel's launcher). It is Qt's generic
// Unix theme, the one Qt picks on Sailfish OS without it, with one change:
// the colour scheme is the one the app asks for, and Sailfish.Silica's Theme
// asks for the ambience's (QStyleHints::setColorScheme()). Qt's style hints
// (Qt.styleHints in QML) and QtWebEngine (CSS prefers-color-scheme) read it
// from here. The generic theme ignores such a request and reports the scheme
// as unknown, which every site takes as light.

#include <QtGui/qpa/qplatformthemeplugin.h>
#include <qpa/qwindowsysteminterface.h>
#if __has_include(<QtGui/private/qgenericunixtheme_p.h>)
#include <QtGui/private/qgenericunixtheme_p.h> // Qt 6.9 and later
#else
#include <QtGui/private/qgenericunixthemes_p.h>
#endif

namespace {

class KeelTheme : public QGenericUnixTheme
{
public:
    Qt::ColorScheme colorScheme() const override { return m_colorScheme; }

    void requestColorScheme(Qt::ColorScheme scheme) override
    {
        if (scheme == m_colorScheme)
            return;
        m_colorScheme = scheme;
        // Qt reads colorScheme() again and emits QStyleHints::colorSchemeChanged
        // before setColorScheme() returns.
        QWindowSystemInterface::handleThemeChange<QWindowSystemInterface::SynchronousDelivery>();
    }

private:
    Qt::ColorScheme m_colorScheme = Qt::ColorScheme::Unknown;
};

} // namespace

class KeelThemePlugin : public QPlatformThemePlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID QPlatformThemeFactoryInterface_iid FILE "keel-theme.json")

public:
    QPlatformTheme *create(const QString &key, const QStringList &paramList) override
    {
        Q_UNUSED(key)
        Q_UNUSED(paramList)
        return new KeelTheme;
    }
};

#include "keeltheme.moc"
