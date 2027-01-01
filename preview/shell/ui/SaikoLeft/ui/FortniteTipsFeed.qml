// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import "FortniteTips.js" as Tips

Item {
    id: feed
    visible:false
    property bool active:false
    property bool russian:true
    // All existing isolated FortniteHost fixtures disable native executable use.
    property var fixture:null
    property var batch:({})
    property string status:"cached"
    property string mode:""
    property string command:""
    property bool cooldown:false
    property int mockRefreshCount:0
    property int commandSequence:0
    readonly property bool pending:mode==="refresh"
    readonly property bool working:mode!==""
    readonly property bool canRefresh: false
    readonly property bool ai: false
    readonly property string sourceLabel: russian ? "Офлайн" : "Offline"
    readonly property string actionText: sourceLabel
    function refresh() { return false }
}
