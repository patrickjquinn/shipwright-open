// SPDX-FileCopyrightText: 2026 apt-get-update <spam@neptune.one>
// SPDX-License-Identifier: MIT
//
// A ComboBox's menu in a flickable: a tap on the open ComboBox closes it,
// and a menu that opens near the foot scrolls into sight (VerticalAutoScroll).
import QtQuick 2.6
import QtTest 1.0
import Sailfish.Silica 1.0

Item {
    width: 540
    height: 960

    SilicaFlickable {
        id: flick
        anchors.fill: parent
        contentHeight: column.height

        Column {
            id: column
            width: parent.width
            Item { width: 1; height: 300 }
            ComboBox {
                id: top
                label: "Top"
                menu: ContextMenu {
                    MenuItem { text: "a" }
                    MenuItem { text: "b" }
                }
            }
            Item { width: 1; height: 500 }
            ComboBox {
                id: foot
                label: "Foot"
                menu: ContextMenu {
                    MenuItem { text: "a" }
                    MenuItem { text: "b" }
                    MenuItem { text: "c" }
                    MenuItem { text: "d" }
                }
            }
        }
    }

    TestCase {
        name: "ComboBoxMenu"
        when: windowShown

        function init() {
            top.menu.close()
            foot.menu.close()
            tryCompare(top.menu, "height", 0)
            tryCompare(foot.menu, "height", 0)
            flick.contentY = 0
        }

        function openMenu(combo) {
            mouseClick(combo, combo.width / 2, combo.contentHeight / 2)
            tryVerify(function() { return combo.menu._expanded && !combo.menu._displayHeightAnimating })
        }

        function test_tap_on_open_combobox_closes_it() {
            openMenu(top)
            mouseClick(top, top.width / 2, top.contentHeight / 2)
            tryVerify(function() { return !top.menu.active })
            tryCompare(top.menu, "height", 0)
            wait(100)
            verify(!top.menu.active)
        }

        function test_menu_near_foot_scrolls_into_sight() {
            openMenu(foot)
            tryVerify(function() { return foot.menu.mapToItem(flick, 0, foot.menu.height).y <= flick.height + 0.5 })
            verify(flick.contentY > 0)
            foot.menu.close()
            tryCompare(flick, "contentY", 0) // restorePosition
        }
    }
}
