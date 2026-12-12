// SPDX-FileCopyrightText: 2026 apt-get-update <spam@neptune.one>
// SPDX-License-Identifier: MIT
// Quits at once, as Keel's ApplicationWindow does when the card is closed.
import QtQuick 2.0

Item {
    Component.onCompleted: Qt.quit()
}
