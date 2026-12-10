// SPDX-FileCopyrightText: 2026 apt-get-update <spam@neptune.one>
// SPDX-License-Identifier: MIT
//
// PulleyMenuLogic's drag rules, as Silica's C++ has them: a drag that began
// away from the top, or went from it into the content, never opens the
// menu; a page that fits stays still under it; a page at its top stays
// there when its header grows.
import QtQuick 2.6
import QtTest 1.0
import Sailfish.Silica 1.0

Item {
    id: root
    width: 540
    height: 960

    Row {
        anchors.fill: parent

        SilicaFlickable {
            id: tall
            width: root.width / 3
            height: root.height
            contentHeight: root.height * 3
            PullDownMenu {
                id: tallMenu
                MenuItem { text: "Item" }
            }
        }
        SilicaFlickable {
            id: short
            width: root.width / 3
            height: root.height
            contentHeight: root.height / 2
            PullDownMenu {
                id: shortMenu
                MenuItem { text: "Item" }
            }
        }
        SilicaListView {
            id: list
            width: root.width / 3
            height: root.height
            model: 30
            header: Item { id: head; width: list.width; height: list.headerHeight }
            property real headerHeight: 10
            delegate: Label { text: "row " + index; height: Theme.itemSizeSmall }
            PullDownMenu {
                id: listMenu
                MenuItem { text: "Item" }
            }
        }
    }

    TestCase {
        name: "PulleyDrag"
        when: windowShown

        function dragFrom(item, y, distance, release) {
            var x = item.width / 2
            mousePress(item, x, y)
            var steps = 60
            for (var i = 1; i <= steps; ++i)
                mouseMove(item, x, y + distance * i / steps, 5)
            if (release)
                mouseRelease(item, x, y + distance)
        }

        function test_drag_from_inside_never_opens() {
            tall.contentY = tall.originY + 200
            dragFrom(tall, 100, 700, false)
            verify(!tallMenu.active, "a drag that began away from the top keeps the menu shut")
            verify(tallMenu._activationInhibited)
            mouseRelease(tall, tall.width / 2, 800)
            tryCompare(tall, "contentY", tallMenu._inactivePosition)
            verify(!tallMenu._activationInhibited, "let go on release")
        }

        function test_into_content_then_back_never_opens() {
            tall.contentY = tallMenu._inactivePosition
            var x = tall.width / 2
            mousePress(tall, x, 500)
            for (var i = 1; i <= 30; ++i)
                mouseMove(tall, x, 500 - 10 * i, 5)
            verify(tallMenu._activationInhibited)
            for (i = 1; i <= 60; ++i)
                mouseMove(tall, x, 200 + 10 * i, 5)
            verify(!tallMenu.active, "into the content, then back up: shut until released")
            mouseRelease(tall, x, 800)
            tryCompare(tall, "contentY", tallMenu._inactivePosition)
        }

        function test_short_page_stays_still() {
            short.contentY = shortMenu._inactivePosition
            var x = short.width / 2
            mousePress(short, x, 600)
            for (var i = 1; i <= 30; ++i) {
                mouseMove(short, x, 600 - 10 * i, 5)
                verify(Math.abs(short.contentY - shortMenu._inactivePosition) < 1,
                       "a page that fits does not move into its content")
            }
            mouseRelease(short, x, 300)
        }

        function test_top_follows_a_growing_header() {
            list.contentY = listMenu._inactivePosition
            tryCompare(list, "moving", false)
            list.headerHeight = 200
            tryCompare(list, "contentY", listMenu._inactivePosition)
        }

        function test_drag_from_top_still_opens() {
            tryCompare(tall, "moving", false)
            tall.contentY = tallMenu._inactivePosition
            tryVerify(function() { return tallMenu._activationPermitted })
            var x = tall.width / 2
            var y = 100
            mousePress(tall, x, y)
            for (var i = 1; i < 300 && !tallMenu.active; ++i) {
                y += 2
                mouseMove(tall, x, y, 5)
            }
            verify(tallMenu.active, "a drag from the top opens the menu as before")
            mouseRelease(tall, x, y)
            tryCompare(tallMenu, "active", false)
        }
    }
}
