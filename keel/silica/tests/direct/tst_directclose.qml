// SPDX-FileCopyrightText: 2026 apt-get-update <spam@neptune.one>
// SPDX-License-Identifier: MIT
// Direct mode: Lipstick's close is refused once (the app is told to close
// and quits), then the app's own quit closes its windows.
import QtQuick
import QtQuick.Window
import QtTest
import Keel 1.0

TestCase {
    name: "DirectClose"
    when: windowShown
    Window { id: win; width: 100; height: 100 }
    SignalSpy { id: spy; target: Shell; signalName: "closeRequested" }

    function test_close() {
        win.show()
        tryCompare(win, "visible", true)
        win.close()
        compare(win.visible, true)
        compare(spy.count, 1)
        win.close()
        compare(win.visible, false)
        compare(spy.count, 1)
    }
}
