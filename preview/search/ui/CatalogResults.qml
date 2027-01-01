// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import org.kde.kirigami as Kirigami
import "SaikoType.js" as T1
import "MaterialInk.js" as MaterialInk

// A rich result type inside Search, not a second window or playback UI.
// A trusted adapter supplies normalized results for the current committed query.
Item {
    id: root
    objectName: "catalogResults"
    required property var items
    required property color ink
    required property bool russian
    property bool regularActive: false
    property bool materialLight: false
    required property bool composing
    property int currentIndex:0
    readonly property bool current: visible && enabled && !composing && items.length>0
    readonly property var selected: currentIndex>=0 && currentIndex<items.length?items[currentIndex]:null
    readonly property string selectedTitle: selected?.title??""
    readonly property string copyId: selected?.id??""
    readonly property int page: Math.max(1,items.length-1)
    readonly property bool canAsk:false
    readonly property int footer: width>=480?46:38
    readonly property int heroHeight:width<440?102:118
    implicitHeight: items.length? 6+26+heroHeight+(items.length>1?31+46*(items.length-1):0)+12+footer:0
    signal activated(string id,string catalogUrl)
    signal focusQuery()
    property string previousIds: ""
    onItemsChanged: { const ids=items.map(v=>v.id).join("|"); if(ids!==previousIds)currentIndex=0; previousIds=ids }
    function choose(index:int):void { if(current&&index>=0&&index<items.length)currentIndex=index }
    function moveBy(step:int):void {
        if(!current)return
        const n=currentIndex+step;choose(Math.abs(step)>1?Math.max(0,Math.min(items.length-1,n)):(n+items.length)%items.length)
    }
    function countLabel(n:int):string { if(!russian)return n+(n===1?" result":" results"); if(n%100>=11&&n%100<=14)return n+" результатов";return n+(n%10===1?" результат":n%10>=2&&n%10<=4?" результата":" результатов") }
    function safeUrl(s):bool { return typeof s==="string" && /^https:\/\/www\.tvmaze\.com\/(shows|episodes)\/[0-9]+\/[a-z0-9-]+$/.test(s) }
    function openCurrent():void { if(current&&selected?.id&&safeUrl(selected.catalogUrl))activated(selected.id,selected.catalogUrl) }
    function hoverAt(position:point):void {
        if(!current)return
        const p=mapFromItem(parent,position)
        if(p.x<12||p.x>width-12)return
        if(p.y>=hero.y&&p.y<hero.y+hero.height){choose(0);return}
        if(p.y>=alternatives.y&&p.y<alternatives.y+alternatives.height)choose(1+Math.floor((p.y-alternatives.y)/46))
    }
    component Copy: SaikoText {
        renderType:Text.NativeRendering
        textRole:T1.navigation
        color:root.ink; textFormat:Text.PlainText
        maximumLineCount:1; elide:Text.ElideRight
    }
    component Hairline: Rectangle { x:25;width:parent.width-50;height:1/(Window.window?.devicePixelRatio??Screen.devicePixelRatio??1);color:root.ink;opacity:.13 }
    Hairline { y:0 }
    Copy { x:26;y:9; width:parent.width-52;height:20;text:root.russian?"TVmaze · Каталог":"TVmaze · Catalog"; textRole:T1.section;opacity:MaterialInk.textOpacity(root.regularActive,.70) }
    Item {
        id:hero; objectName:"catalogHero"; x:12;y:32;width:parent.width-24;height:root.heroHeight;visible:root.items.length>0
        readonly property var entry:root.items[0]??({})
        readonly property bool chosen:root.currentIndex===0
        Accessible.role:Accessible.ListItem;Accessible.selected:chosen;Accessible.name:entry.title??"";Accessible.description:entry.meta??""
        Accessible.onPressAction:{root.choose(0);root.openCurrent()}
        Rectangle { anchors.fill:parent;radius:12;color:MaterialInk.selection(root.materialLight,root.regularActive,root.ink);opacity:heroTap.pressed?.14:hero.chosen?.08:0 }
        Item {
            id:posterArea;objectName:"catalogPoster";x:14;y:10;height:parent.height-20;width:Math.round(height*210/295)
            Rectangle {anchors.fill:parent;radius:6;color:root.ink;opacity:.08}
            Image {id:poster; anchors.fill:parent; source:typeof hero.entry.poster==="string" && hero.entry.poster.startsWith("file:")?hero.entry.poster:""; fillMode:Image.PreserveAspectFit;smooth:true;asynchronous:false }
            Kirigami.Icon { visible:poster.status!==Image.Ready;anchors.centerIn:parent;width:24;height:24;source:"video-x-generic-symbolic";isMask:true;color:root.ink;opacity:MaterialInk.textOpacity(root.regularActive,.60) }
        }
        Column {
            id:heroText; objectName:"catalogHeroText";x:posterArea.x+posterArea.width+14;y:12;width:parent.width-x-16;spacing:4
            Copy { objectName:"catalogTitle";width:parent.width;text:hero.entry.title??""; textRole:T1.heading }
            Copy { width:parent.width;text:hero.entry.meta??"";textRole:T1.resultDetail;opacity:MaterialInk.textOpacity(root.regularActive,.76) }
            Copy { width:parent.width;text:hero.entry.genres??"";textRole:T1.resultDetail;opacity:MaterialInk.textOpacity(root.regularActive,.70) }
            Copy { visible:!!hero.entry.status||!!hero.entry.rating; width:parent.width; text:[hero.entry.status,hero.entry.rating].filter(v=>v).join(" · ");textRole:T1.resultDetail;opacity:MaterialInk.textOpacity(root.regularActive,.82) }
        }
        TapHandler {id:heroTap; enabled:root.current; onTapped:{root.focusQuery();root.choose(0);root.openCurrent()}}
        HoverHandler { cursorShape:Qt.PointingHandCursor }
    }
    Copy {x:26;y:hero.y+hero.height+11;width:parent.width-52;height:20;visible:root.items.length>1;text:root.russian?"Также в каталоге":"Also in catalog";textRole:T1.section;opacity:MaterialInk.textOpacity(root.regularActive,.70) }
    Column {
        id:alternatives;x:12;y:hero.y+hero.height+31;width:parent.width-24;spacing:0
        Repeater {
            model:root.items.slice(1)
            delegate:Item {
                id:row; required property var modelData;required property int index
                objectName:"catalogAlternative"+(index+1);width:alternatives.width;height:46
                readonly property bool selected:root.currentIndex===index+1
                Accessible.role:Accessible.ListItem;Accessible.selected:selected;Accessible.name:modelData.title;Accessible.description:modelData.meta
                Accessible.onPressAction:{root.choose(index+1);root.openCurrent()}
                Rectangle { anchors.fill:parent;radius:12;color:MaterialInk.selection(root.materialLight,root.regularActive,root.ink);opacity:tap.pressed?.14:row.selected?.08:0 }
                Kirigami.Icon {x:17;anchors.verticalCenter:parent.verticalCenter;width:25;height:25;source:modelData.kind==="episode"?"view-media-playlist-symbolic":"video-x-generic-symbolic";isMask:true;color:root.ink;opacity:MaterialInk.textOpacity(root.regularActive,.84);roundToIconSize:false }
                Column {x:54;anchors.verticalCenter:parent.verticalCenter;width:parent.width-68;spacing:0
                    Copy {width:parent.width;text:modelData.title;textRole:row.selected?T1.selectedResult:T1.result}
                    Copy {width:parent.width;text:modelData.meta;textRole:T1.resultDetail;opacity:MaterialInk.textOpacity(root.regularActive,.72)}
                }
                TapHandler {id:tap;enabled:root.current;onTapped:{root.focusQuery();root.choose(row.index+1);root.openCurrent()}}
                HoverHandler { cursorShape:Qt.PointingHandCursor }
            }
        }
    }
    Item {
        id:footerRow; x:0;y:parent.height-root.footer;width:parent.width;height:root.footer
        Hairline {y:0}
        Copy {x:26;anchors.verticalCenter:parent.verticalCenter; text:root.countLabel(root.items.length);opacity:MaterialInk.textOpacity(root.regularActive,.65);textRole:T1.caption}
        Row {
            anchors.right:parent.right;anchors.rightMargin:26;anchors.verticalCenter:parent.verticalCenter;spacing:18
            Copy {visible:root.width>=480;text:root.russian?"↑↓  Выбрать":"↑↓  Select";opacity:MaterialInk.textOpacity(root.regularActive,.70);textRole:T1.caption}
            Copy {text:root.russian?"Enter  Открыть карточку":"Enter  Open catalog";textRole:T1.action}
            Copy {visible:root.width>=420;text:root.russian?"Esc  Закрыть":"Esc  Close";opacity:MaterialInk.textOpacity(root.regularActive,.70);textRole:T1.caption}
        }
    }
}
