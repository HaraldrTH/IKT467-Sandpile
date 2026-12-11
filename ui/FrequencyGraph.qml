import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    property string metricName: "duration"
    property string chartTitle: "Duration"
    property var analytics: ({})
    property bool logLog: true
    property bool normalized: false
    property bool showTheory: false
    property real theoryExponent: 1.5
    property var referencePoints: []
    property string referenceMetric: ""
    property var bins: (analytics.histograms && analytics.histograms[metricName]) ? analytics.histograms[metricName] : []
    property real samples: Number(analytics.recorded || 0)
    color: "#152137"; radius: 8
    implicitHeight: 255
    border.width: 1; border.color: "#344a64"
    onBinsChanged: plot.requestPaint()
    onLogLogChanged: plot.requestPaint()
    onNormalizedChanged: plot.requestPaint()
    onShowTheoryChanged: plot.requestPaint()
    onTheoryExponentChanged: plot.requestPaint()
    onReferencePointsChanged: plot.requestPaint()
    onSamplesChanged: plot.requestPaint()
    ColumnLayout {
        anchors.fill: parent; anchors.margins: 10; spacing: 3
        RowLayout {
            Layout.fillWidth: true
            Label { text: root.chartTitle; color: "#eff6fc"; font.bold: true }
            Item { Layout.fillWidth: true }
            Label { text: root.samples.toLocaleString() + " additions"; color: "#a9bed0"; font.pixelSize: 11 }
        }
        Canvas {
            id: plot
            Layout.fillWidth: true; Layout.fillHeight: true
            onWidthChanged: requestPaint()
            onHeightChanged: requestPaint()
            onPaint: {
                const ctx=getContext("2d"), w=width,h=height;
                ctx.clearRect(0,0,w,h)
                const left=55,top=15,right=Math.max(left+10,w-17),bottom=Math.max(top+10,h-34)
                const n=root.samples
                // Frequencies are kept as raw exact counts. A log axis only displays positive pairs.
                const data=[]
                for(let i=0;i<root.bins.length;i++){
                    const pair=root.bins[i],raw=Number(pair[0]),x=root.metricName==="distance"?Math.sqrt(raw)/2:raw, count=Number(pair[1])
                    if(x>0 && count>0) data.push([x,root.normalized&&n>0?count/n:count])
                }
                const ref=[]
                if(root.referenceMetric===root.metricName){
                    for(let i=0;i<root.referencePoints.length;i++){
                        const item=root.referencePoints[i],raw=Number(item[0]),x=root.metricName==="distance"?Math.sqrt(raw)/2:raw,y=Number(item[1])
                        if(x>0 && y>0)ref.push([x,y])
                    }
                }
                let xmin=Infinity,xmax=0,ymin=Infinity,ymax=0
                for(const pair of data.concat(ref)){
                    xmin=Math.min(xmin,pair[0]);xmax=Math.max(xmax,pair[0]);
                    ymin=Math.min(ymin,pair[1]);ymax=Math.max(ymax,pair[1]);
                }
                if(data.length && root.showTheory){
                    let x0=data[0][0],y0=data[0][1]
                    for(let i=0;i<data.length;i++){if(data[i][0]<x0){x0=data[i][0];y0=data[i][1]}}
                    // Anchor theoretical line at first observed positive bin; not a statistical fit.
                    if(root.theoryExponent>0 && xmax>=x0){ymin=Math.min(ymin,y0*Math.pow(xmax/x0,-root.theoryExponent));ymax=Math.max(ymax,y0)}
                }
                if(!isFinite(xmin)){xmin=1;xmax=10;ymin=root.normalized?0.001:1;ymax=root.normalized?1:10}
                if(xmax<=xmin)xmax=xmin*2
                if(ymax<=ymin)ymax=ymin*2
                if(root.logLog){xmin=Math.max(1e-20,xmin/1.2);xmax*=1.2;ymin=Math.max(1e-20,ymin/1.2);ymax*=1.2}
                else {xmin=0;ymin=0;xmax*=1.1;ymax*=1.1}
                const tx=v=>root.logLog?Math.log(v)/Math.LN10:v
                const xp=v=>left+(tx(v)-tx(xmin))/(tx(xmax)-tx(xmin))*(right-left)
                const yp=v=>bottom-(tx(v)-tx(ymin))/(tx(ymax)-tx(ymin))*(bottom-top)
                ctx.lineWidth=1;ctx.strokeStyle="#647993";ctx.beginPath();ctx.moveTo(left,top);ctx.lineTo(left,bottom);ctx.lineTo(right,bottom);ctx.stroke()
                ctx.font="10px sans-serif";ctx.textAlign="center";ctx.fillStyle="#a9bed0"
                for(let i=0;i<=4;i++){
                    const fraction=i/4,xx=left+(right-left)*fraction, yy=bottom-(bottom-top)*fraction
                    const xv=root.logLog?Math.pow(10,tx(xmin)+(tx(xmax)-tx(xmin))*fraction):xmin+(xmax-xmin)*fraction
                    const yv=root.logLog?Math.pow(10,tx(ymin)+(tx(ymax)-tx(ymin))*fraction):ymin+(ymax-ymin)*fraction
                    const label=v=>v>=1000?v.toExponential(0):v<0.01?v.toExponential(0):Number(v.toPrecision(2)).toString()
                    ctx.fillText(label(xv),xx,bottom+14)
                    ctx.textAlign="right";ctx.fillText(label(yv),left-5,yy+3);ctx.textAlign="center"
                    if(i>0){ctx.strokeStyle="#253851";ctx.beginPath();ctx.moveTo(left,yy);ctx.lineTo(right,yy);ctx.stroke()}
                }
                const draw=(points,color,dashed)=>{
                    if(points.length===0)return
                    ctx.beginPath();ctx.strokeStyle=color;ctx.lineWidth=2;ctx.setLineDash(dashed?[5,5]:[])
                    let valid=0
                    for(const point of points){if(point[0]<=0||point[1]<=0)continue
                        const x=xp(point[0]),y=yp(point[1]);if(!isFinite(x)||!isFinite(y))continue
                        if(valid===0)ctx.moveTo(x,y);else ctx.lineTo(x,y);valid++
                    }
                    if(valid>1)ctx.stroke()
                    ctx.setLineDash([])
                    if(valid===1){ctx.beginPath();ctx.arc(xp(points[0][0]),yp(points[0][1]),3,0,2*Math.PI);ctx.fillStyle=color;ctx.fill()}
                }
                draw(data,"#72d4fa",false)
                draw(ref,"#edbc6b",true)
                if(root.showTheory && data.length && root.theoryExponent>0){
                    let x0=data[0][0],y0=data[0][1];for(const pair of data)if(pair[0]<x0){x0=pair[0];y0=pair[1]}
                    draw([[x0,y0],[xmax,y0*Math.pow(xmax/x0,-root.theoryExponent)]],"#dc8ce5",true)
                }
            }
        }
        Label { color: "#a9bed0"; font.pixelSize: 10; Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter
            text: root.metricName==="distance" ? "X: Euclidean distance  ·  Y: " + (root.normalized?"fraction":"frequency") : "X: " + root.metricName + "  ·  Y: " + (root.normalized?"fraction":"frequency")
        }
        Label { color: "#b8cada"; font.pixelSize: 10
            text: "Zero measurements: " + (function(){for(const pair of root.bins)if(Number(pair[0])===0)return Number(pair[1]);return 0})() + " (excluded from logarithmic plot)" }
    }
}
