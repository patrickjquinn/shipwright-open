// SPDX-FileCopyrightText: 2026 Patrick Quinn
// SPDX-License-Identifier: MIT
// The SDK template's main(), unchanged: used by tst_sailfishapp. With
// KEEL_PROBE_OWN_LOOP=1, an app's own main() instead (application(),
// createView(), exec(), as Go or C++ apps with their own setup do), on
// qml/quit.qml.
#include <QGuiApplication>
#include <QQuickView>
#include <sailfishapp.h>

int main(int argc, char *argv[])
{
    if (qEnvironmentVariableIntValue("KEEL_PROBE_OWN_LOOP") == 1) {
        SailfishApp::application(argc, argv);
        QQuickView *view = SailfishApp::createView();
        view->setSource(SailfishApp::pathTo(QStringLiteral("qml/quit.qml")));
        return QGuiApplication::exec();
    }
    return SailfishApp::main(argc, argv);
}
