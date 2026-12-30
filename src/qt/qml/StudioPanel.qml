import QtQuick
import QtQuick.Controls.Material

Column {
    id: root
    property bool wide: false
    property bool expanded: false
    property var model: ({})
    spacing: 2
    function refresh() {
        if (visible) model = app.studioPlot(expanded || wide)
        if (visible && (expanded || wide)) chart.requestPaint()
    }
    function tools() {
        const actions=["target","mag","phase","delay","head","copy","match","bench","vst","help"]
        const options=actions.map(k=>({value:k,text:T["x_studio_"+k] + (k==="phase" ? " (°)" : k==="delay" ? " (ms)" : "")}))
        ui.choose(T.x_studio_more,options,"",k=>{
            if (["target","mag","phase","delay"].includes(k)) expanded=true
            app.studioAction(k)
        })
    }
    Component.onCompleted: refresh()
    onExpandedChanged: refresh()
    onVisibleChanged: if (visible) Qt.callLater(refresh)
    Connections { target: app; function onStudioChanged() { Qt.callLater(root.refresh) } }
    Row {
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 3
        Repeater {
            model: ["EQ","↶","↷","A","B","•••"]
            Button {
                required property int index
                required property string modelData
                width: Math.min(48,(root.width-20)/6)
                height: 46
                text: modelData
                visible: index!==0 || !root.wide
                enabled: index===1 ? !!root.model.undo : index===2 ? !!root.model.redo : index!==5 || !root.model.busy
                flat: !highlighted
                background: Rectangle { radius: 12; color: parent.highlighted ? theme.secondaryContainer : parent.down ? Qt.alpha(theme.onSurface,0.10) : "transparent" }
                contentItem: Label {
                    text: parent.text
                    color: parent.highlighted ? theme.onSecondaryContainer : theme.onSurface
                    opacity: parent.enabled ? 1 : 0.38
                    font.weight: parent.highlighted ? Font.DemiBold : Font.Normal
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                highlighted: index===3 ? !root.model.bank : index===4 ? !!root.model.bank : index===0 && root.expanded
                leftPadding: 0
                rightPadding: 0
                Accessible.name: [T.x_studio_chart,T.x_studio_undo,T.x_studio_redo,"A","B",T.x_studio_more][index]
                onClicked: {
                    if (!index) root.expanded=!root.expanded
                    else if (index===5) root.tools()
                    else app.studioAction(["","undo","redo","A","B"][index])
                }
            }
        }
    }
    Label {
        visible: root.wide || root.expanded
        anchors.horizontalCenter: parent.horizontalCenter
        text: root.model.caption || ""
        font.pixelSize: 12
        color: theme.onSurface
    }
    Canvas {
        id: chart
        visible: root.wide || root.expanded
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.max(1,parent.width-24)
        height: root.wide?214:126
        property color ink: theme.onSurface
        onInkChanged: requestPaint()
        onWidthChanged: requestPaint()
        onPaint: {
            const c=getContext("2d"),p=root.model
            c.reset()
            if (!p.left) return
            const w=width-40,h=height-28
            c.font="10px sans-serif"
            c.fillStyle=ink
            c.strokeStyle=Qt.alpha(ink,0.19)
            c.beginPath()
            for (let j=0;j<=3;j++) {
                const x=28+w*j/3
                c.moveTo(x,7); c.lineTo(x,h+7)
                c.fillText(["20","200","2k","20k"][j],x-(j===3?14:6),height-5)
            }
            for (let j=-1;j<=1;j++) {
                const y=7+h*(j+1)/2
                c.moveTo(28,y); c.lineTo(w+28,y)
                c.fillText(String(-j*p.limit),1,y+4)
            }
            c.stroke()
            for (let ch=0;ch<2;ch++) {
                const v=ch?p.right:p.left
                if (!v) continue
                c.strokeStyle=ch?"#ef892c":"#22ac9d"
                c.lineWidth=2
                c.beginPath()
                for (let i=0;i<v.length;i++) {
                    const x=28+w*i/(v.length-1),y=7+h*(1-Math.min(1,Math.max(-1,v[i]/p.limit)))/2
                    if (!i || (p.mode===2 && Math.abs(v[i]-v[i-1])>180)) c.moveTo(x,y)
                    else c.lineTo(x,y)
                }
                c.stroke()
            }
        }
    }
}
