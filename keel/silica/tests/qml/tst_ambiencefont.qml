// SPDX-FileCopyrightText: 2026 apt-get-update <spam@neptune.one>
// SPDX-License-Identifier: MIT
// The ambience's font is the application font: a plain Text item, which
// does not bind Theme.fontFamily as Silica's labels do, uses it too.
import QtQuick 2.6
import QtTest 1.0
import Sailfish.Silica 1.0
import Keel 1.0

TestCase {
    name: "AmbienceFont"

    Text {
        id: plain
        text: "42"
    }

    function test_plain_text_uses_ambience_font() {
        verify(Theme.fontFamily.length > 0)
        compare(Qt.application.font.family, Theme.fontFamily)
        compare(plain.font.family, Theme.fontFamily)
    }
}
