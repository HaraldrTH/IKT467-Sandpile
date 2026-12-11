import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: window
    visible: true
    width: 1050
    height: 770
    minimumWidth: 760
    minimumHeight: 610
    title: "Sandpile Laboratory — Experiments and Visualization"
    color: "#101827"
    // Basic style plus an inherited palette keeps native controls legible on the dark canvas.
    palette.window: "#101827"
    palette.windowText: "#F2F6FF"
    palette.text: "#F2F6FF"
    palette.base: "#314D70"
    palette.button: "#314D70"
    palette.buttonText: "#F2F6FF"
    palette.highlight: "#347AA6"
    palette.highlightedText: "#FFFFFF"
    palette.placeholderText: "#C0CFE0"

    property bool experimentMode: true
    property string formError: ""
    property var referencePoints: []
    property var graphMetrics: [metricDuration.checked ? "duration" : "", metricDistance.checked ? "distance" : "", metricTopplings.checked ? "topplings" : "", metricCells.checked ? "toppled_cells" : "", metricPeak.checked ? "peak_topples" : ""].filter(x => x !== "")
    property int selectedGeometries: (square4.checked ? 1 : 0) + (square8.checked ? 1 : 0) + (triangular6.checked ? 1 : 0) + (cubic6.checked ? 1 : 0) + (fcc12.checked ? 1 : 0) + (cubic26.checked ? 1 : 0)

    function parameters() {
        let selected = []
        if (square4.checked) selected.push("square4")
        if (square8.checked) selected.push("square8")
        if (triangular6.checked) selected.push("triangular6")
        if (cubic6.checked) selected.push("cubic6")
        if (fcc12.checked) selected.push("fcc12")
        if (cubic26.checked) selected.push("cubic26")
        return {
            geometries: selected.join(","), sizes: sizes.text,
            thresholds: thresholds.text, trials: trials.text,
            additions: additions.text, excessMin: excessMin.text,
            excessMax: excessMax.text, seed: seed.text,
            saveEvery: saveEvery.text, outputRoot: outputRoot.text,
            liveAnalytics: liveAnalytics.checked ? "true" : "false", analyticsMs: analyticsMs.text,
            thresholdMode: thresholdMode.currentText, algorithm: algorithmMode.currentText,
            outputMode: outputMode.currentText, progressTrials: progressTrials.text,
            progressMs: progressMs.text, maxMemoryMiB: maxMemoryMiB.text,
            metrics: [metricDuration.checked ? "duration" : "",metricDistance.checked ? "distance" : "",
                      metricTopplings.checked ? "topplings" : "",metricCells.checked ? "toppled_cells" : "",
                      metricPeak.checked ? "peak_topples" : ""].filter(x => x !== "").join(","),
            initialCsv: initialCsv.text, sequenceCsv: sequenceCsv.text
        }
    }
    function applyParameters(c) {
        const gs=(c.geometries||"").split(",")
        square4.checked=gs.includes("square4")
        square8.checked=gs.includes("square8")
        triangular6.checked=gs.includes("triangular6")
        cubic6.checked=gs.includes("cubic6")
        fcc12.checked=gs.includes("fcc12")
        cubic26.checked=gs.includes("cubic26")
        sizes.text=c.sizes; thresholds.text=c.thresholds
        trials.text=c.trials; additions.text=c.additions
        excessMin.text=c.excessMin; excessMax.text=c.excessMax
        seed.text=c.seed; saveEvery.text=c.saveEvery; outputRoot.text=c.outputRoot
        thresholdMode.currentIndex=thresholdMode.find(c.thresholdMode||"absolute")
        algorithmMode.currentIndex=algorithmMode.find(c.algorithm||"active")
        outputMode.currentIndex=outputMode.find(c.outputMode||"compact")
        progressTrials.text=c.progressTrials||"250"
        progressMs.text=c.progressMs||"500"
        maxMemoryMiB.text=c.maxMemoryMiB||"1024"
        initialCsv.text=c.initialCsv||""; sequenceCsv.text=c.sequenceCsv||""
        liveAnalytics.checked=(c.liveAnalytics||"false")==="true";analyticsMs.text=c.analyticsMs||"1500"
        const ms=(c.metrics||"all").split(",")
        const all=ms.includes("all")
        metricDuration.checked=all||ms.includes("duration")
        metricDistance.checked=all||ms.includes("distance")
        metricTopplings.checked=all||ms.includes("topplings")
        metricCells.checked=all||ms.includes("toppled_cells")
        metricPeak.checked=all||ms.includes("peak_topples")
    }
    function rangeCount(s) {
        let sum = 0
        const groups = s.split(",")
        for (let part of groups) {
            let pieces = part.trim().split(":")
            if (pieces.length === 3) {
                let a = Number(pieces[0]), b = Number(pieces[1]), step = Number(pieces[2])
                if (!Number.isInteger(a) || !Number.isInteger(b) || !Number.isInteger(step) || step <= 0 || b < a) return 0
                sum += Math.floor((b-a)/step)+1
            } else if (pieces.length === 1 && Number.isInteger(Number(pieces[0])) && pieces[0].trim() !== "") sum++
            else return 0
        }
        return sum
    }
    function maxRequestedSide(spec) {
        let max = 0
        for (const part of spec.split(",")) {
            const fields=part.trim().split(":")
            const candidate=Number(fields.length===3 ? fields[1] : fields[0])
            if (Number.isFinite(candidate)) max=Math.max(max,candidate)
        }
        return max
    }
    function fraction(a,b) { return b > 0 ? Math.max(0,Math.min(1,a/b)) : 0 }

    header: Rectangle {
        implicitHeight: 90
        color: "#172237"
        RowLayout {
            anchors.fill: parent; anchors.margins: 22; spacing: 18
            Rectangle { width: 45; height: 45; radius: 12; color: "#284766"
                Text { anchors.centerIn: parent; text: "◉"; color: "#b8e5fa"; font.pixelSize: 30 }
            }
            ColumnLayout {
                spacing: 3
                Label { text: "SANDPILE LABORATORY"; font.pixelSize: 19; font.bold: true; color: "#f4f8ff" }
                Label { text: "Discrete synchronous cascades · C++ computational engine"; color: "#b9c7d8"; font.pixelSize: 12 }
            }
            Item { Layout.fillWidth: true }
            Label { text: "2D square/triangular • 3D cubic-6 / FCC-12 / cubic-26"; color: "#98d9cb" }
        }
    }
    ScrollView {
        anchors.fill: parent
        anchors.margins: 18
        contentWidth: availableWidth
        clip: true
        ColumnLayout {
            width: parent.width
            spacing: 15
            RowLayout {
                spacing: 10
                Button { text: "Experiment mode"; highlighted: window.experimentMode; onClicked: window.experimentMode = true }
                Button { text: "Visual mode"; highlighted: !window.experimentMode; onClicked: window.experimentMode = false }
                Item { Layout.fillWidth: true }
                Label { text: batch.running ? "● Running" : "● Idle"; color: batch.running ? "#89e7b0" : "#b7c4d6" }
            }
            Rectangle {
                visible: !window.experimentMode
                Layout.fillWidth: true
                implicitHeight: visualColumn.implicitHeight + 36
                radius: 12; color: "#1b2a42"
                ColumnLayout {
                    id: visualColumn
                    anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                    anchors.margins: 18; spacing: 10
                    Label { text: "2D avalanche visualization"; color: "white"; font.pixelSize: 19; font.bold: true }
                    Label { text: "Initialize a randomized overloaded lattice, then watch individual synchronous toppling rounds."; color: "#b8cce0"; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                    Rectangle { Layout.fillWidth: true; implicitHeight: sequenceConfig.implicitHeight + 28; color: "#20334a"; radius: 8
                        ColumnLayout { id: sequenceConfig; anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 14; spacing: 8
                            Label { text: "Automatic visual experiment sequence"; color: "white"; font.bold: true; font.pixelSize: 16 }
                            Label { text: "Select 2D geometries, sizes, thresholds and independent trials. The application advances between additions and configurations automatically."; color: "#b8cce0"; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                            RowLayout {
                                CheckBox { id: seq4; text: "Square 4"; checked: true; enabled: !visualSequence.running }
                                CheckBox { id: seq8; text: "Square 8"; checked: false; enabled: !visualSequence.running }
                                CheckBox { id: seq6; text: "Triangular 6"; checked: false; enabled: !visualSequence.running }
                            }
                            GridLayout { columns: 4; Layout.fillWidth: true; columnSpacing: 9; rowSpacing: 6
                                Label { text: "Sizes (3..200)"; color: "#b8cce0" }
                                BrightTextField { id: seqSizes; text: "10:30:10"; Layout.fillWidth: true; enabled: !visualSequence.running }
                                Label { text: "Thresholds / offsets"; color: "#b8cce0" }
                                BrightTextField { id: seqThresholds; text: "9,10"; Layout.fillWidth: true; enabled: !visualSequence.running }
                                Label { text: "Threshold mode"; color: "#b8cce0" }
                                BrightComboBox { id: seqThresholdMode; model: ["absolute", "relative"]; enabled: !visualSequence.running }
                                Label { text: seqThresholdMode.currentText === "relative" ? "Threshold = neighbors + offset" : "Absolute threshold"; color: "#9fdcca" }
                                Item { Layout.fillWidth: true }
                                Label { text: "Trials/config"; color: "#b8cce0" }
                                BrightTextField { id: seqTrials; text: "3"; Layout.fillWidth: true; enabled: !visualSequence.running }
                                Label { text: "Additions/trial"; color: "#b8cce0" }
                                BrightTextField { id: seqAdditions; text: "10"; Layout.fillWidth: true; enabled: !visualSequence.running }
                                Label { text: "Initial min excess"; color: "#b8cce0" }
                                BrightTextField { id: seqMin; text: "1"; Layout.fillWidth: true; enabled: !visualSequence.running }
                                Label { text: "Initial max excess"; color: "#b8cce0" }
                                BrightTextField { id: seqMax; text: "3"; Layout.fillWidth: true; enabled: !visualSequence.running }
                                Label { text: "Base seed"; color: "#b8cce0" }
                                BrightTextField { id: seqSeed; text: "12345"; Layout.fillWidth: true; enabled: !visualSequence.running }
                                Label { text: "Save every"; color: "#b8cce0" }
                                BrightTextField { id: seqSave; text: "500"; Layout.fillWidth: true; enabled: !visualSequence.running }
                                Label { text: "Output folder"; color: "#b8cce0" }
                                BrightTextField { id: seqOutput; text: "results"; Layout.columnSpan: 3; Layout.fillWidth: true; enabled: !visualSequence.running }
                            }
                            RowLayout {
                                Button { text: "Run visual sequence"; highlighted: true; enabled: !visualSequence.running && !batch.running && !visual.active; onClicked: {
                                    autoTimer.stop()
                                    const names = []
                                    if (seq4.checked) names.push("square4")
                                    if (seq8.checked) names.push("square8")
                                    if (seq6.checked) names.push("triangular6")
                                    visualError.text=visualSequence.start({geometries:names.join(","),sizes:seqSizes.text,thresholds:seqThresholds.text,thresholdMode:seqThresholdMode.currentText,trials:seqTrials.text,additions:seqAdditions.text,excessMin:seqMin.text,excessMax:seqMax.text,seed:seqSeed.text,saveEvery:seqSave.text,outputRoot:seqOutput.text},Math.round(seqSpeed.value))
                                } }
                                Button { text: visualSequence.paused ? "Resume" : "Pause"; enabled: visualSequence.running; onClicked: visualSequence.pauseResume() }
                                Button { text: "Step"; enabled: visualSequence.running && visualSequence.paused; onClicked: visualSequence.stepOnce() }
                                Button { text: "Stop and save"; enabled: visualSequence.running; onClicked: visualSequence.stop() }
                                Label { text: "Speed"; color: "#b8cce0" }
                                Slider { id: seqSpeed; from: 1; to: 60; value: 10; stepSize: 1; Layout.preferredWidth: 100; onValueChanged: visualSequence.setSpeed(Math.round(value)) }
                            }
                            Label { text: visualSequence.status; color: "#9fdecf"; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                            ProgressBar { Layout.fillWidth: true; value: visualSequence.total > 0 ? visualSequence.completed / visualSequence.total : 0 }
                            Label { text: "Overall additions: " + visualSequence.completed + " / " + visualSequence.total; color: "#d1dded" }
                            ProgressBar { Layout.fillWidth: true; value: visualSequence.trialTotal > 0 ? visualSequence.trialCompleted / visualSequence.trialTotal : 0 }
                            Label { text: "Current trial additions: " + visualSequence.trialCompleted + " / " + visualSequence.trialTotal; color: "#d1dded" }
                            Label { text: "Results: " + visualSequence.outputPath; color: "#8fdfcc"; Layout.fillWidth: true; wrapMode: Text.WrapAnywhere }
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true; spacing: 10
                        Label { text: "Geometry"; color: "#b8cce0" }
                        BrightComboBox { id: vGeometry; model: ["square4", "square8", "triangular6"]; enabled: !visual.active && !visual.busy && !visualSequence.running }
                        Label { text: "Side"; color: "#b8cce0" }
                        BrightSpinBox { id: vSide; from: 3; to: 200; value: 18; enabled: !visual.active && !visual.busy && !visualSequence.running }
                        Label { text: "Threshold"; color: "#b8cce0" }
                        BrightComboBox { id: vThresholdMode; model: ["absolute", "relative"]; enabled: !visual.active && !visual.busy && !visualSequence.running }
                        BrightSpinBox { id: vThreshold; from: vThresholdMode.currentText === "relative" ? 1 : 5; to: 1000; value: 9; enabled: !visual.active && !visual.busy && !visualSequence.running }
                    }
                    RowLayout {
                        Label { text: "Initial excess"; color: "#b8cce0" }
                        BrightSpinBox { id: vMin; from: 1; to: 1000000; value: 1; enabled: !visual.active && !visual.busy && !visualSequence.running }
                        Label { text: "to"; color: "#b8cce0" }
                        BrightSpinBox { id: vMax; from: 1; to: 1000000; value: 3; enabled: !visual.active && !visual.busy && !visualSequence.running }
                        Label { text: "Seed"; color: "#b8cce0" }
                        BrightTextField { id: vSeed; text: "12345"; Layout.preferredWidth: 130; enabled: !visual.active && !visual.busy && !visualSequence.running }
                        Button { text: "Initialize / reset"; enabled: !visual.active && !visual.busy && !visualSequence.running; onClicked: {
                            autoTimer.stop()
                            visualError.text = visual.initialize(vGeometry.currentText,vSide.value,vThreshold.value + (vThresholdMode.currentText === "relative" ? (vGeometry.currentText === "square8" ? 8 : vGeometry.currentText === "triangular6" ? 6 : 4) : 0),vMin.value,vMax.value,vSeed.text)
                        } }
                    }
                    Label { id: visualError; text: ""; color: "#ffac9e"; Layout.fillWidth: true; wrapMode: Text.WordWrap; visible: text.length>0 }
                    Label { text: visual.status; color: "#b8e5fa"; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                    RowLayout {
                        Button { text: "Add random stress"; enabled: visual.side>0 && !visual.busy && !visual.active && !batch.running && !visualSequence.running; onClicked: {autoTimer.stop();visualError.text=visual.addRandomStress()} }
                        Button { text: "Next synchronous step"; enabled: visual.active && !autoTimer.running && !visualSequence.running; onClicked: visual.advance() }
                        Button { text: autoTimer.running ? "Pause" : "Play"; enabled: visual.active && !visualSequence.running; onClicked: {if(autoTimer.running)autoTimer.stop();else autoTimer.start()} }
                        Button { text: "Stop playback"; enabled: visual.active && !visualSequence.running; onClicked: {autoTimer.stop();visual.stop()} }
                        Label { text: "Speed"; color: "#b8cce0" }
                        Slider { id: vSpeed; from: 1; to: 10; stepSize: 1; value: 5; Layout.preferredWidth: 105 }
                    }
                    Connections { target: visual; function onAdvanceFinished() { if (!visual.active) autoTimer.stop() } }
                    Timer { id: autoTimer; interval: Math.round(1000 / vSpeed.value); repeat: true; running: false; onTriggered: { if(!visual.advance()) stop() } }
                    RowLayout {
                        Layout.fillWidth: true
                        CheckBox { id: showCellStress; text: "Show cell stress values (when zoomed)"; checked: false }
                        Label { text: "Zoom"; color: "#b8cce0" }
                        Slider { id: zoomSlider; from: 1; to: 12; stepSize: 0.5; value: 1; Layout.preferredWidth: 170 }
                        Button { text: "Reset view"; onClicked: {zoomSlider.value=1; latticeCanvas.panX=0; latticeCanvas.panY=0; latticeCanvas.requestPaint()} }
                    }
                    Label { id: inspectedCell; text: "Click a cell to inspect its coordinates and stress. Drag to pan when zoomed."; color: "#b8e5fa"; Layout.fillWidth: true }
                    Label { visible: visual.side >= 100; text: "Large lattice: drawing up to 40,000 cells may lower visual frame rate; stress labels appear only when zoomed in."; color: "#eac375"; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                    Rectangle {
                        Layout.fillWidth: true; Layout.preferredHeight: 500; radius: 8; color: "#101827"; clip: true
                        Canvas {
                            id: latticeCanvas
                            anchors.fill: parent; anchors.margins: 12
                            property real panX: 0
                            property real panY: 0
                            property real unitSize: 1
                            property real originX: 0
                            property real originY: 0
                            property real rowSpacing: Math.sqrt(3)/2
                            function cellAt(px,py) {
                                const n=visual.side; if(n<1)return null
                                const tri=visual.geometry==="triangular6"
                                const y=(py-originY)/unitSize
                                let row=tri ? Math.round(y/rowSpacing-0.5/rowSpacing) : Math.floor(y)
                                // Triangular cell centers: y = (r * sep + 0.5) * unit.
                                const x=(px-originX)/unitSize
                                const col=tri ? Math.round(x-0.5*(row%2)-0.5) : Math.floor(x)
                                if(row<0||row>=n||col<0||col>=n)return null
                                return {row:row,col:col}
                            }
                            onPaint: {
                                const ctx=getContext("2d");ctx.clearRect(0,0,width,height)
                                const n=visual.side;const vals=visual.cells
                                if(n===0||vals.length!==n*n)return
                                const tri=visual.geometry==="triangular6";const sep=rowSpacing
                                const extentX=tri?n+0.5:n;const extentY=tri?(n-1)*sep+1:n
                                const u=Math.min(width/extentX,height/extentY)*zoomSlider.value
                                const left=(width-u*extentX)/2+panX, top=(height-u*extentY)/2+panY
                                unitSize=u;originX=left;originY=top
                                const r0=Math.max(0,Math.floor((-top/u)/(tri?sep:1))-2)
                                const r1=Math.min(n-1,Math.ceil((height-top)/u/(tri?sep:1))+2)
                                const c0=Math.max(0,Math.floor(-left/u)-2)
                                const c1=Math.min(n-1,Math.ceil((width-left)/u)+2)
                                const printLabels=showCellStress.checked && u>=19
                                for(let r=r0;r<=r1;r++)for(let c=c0;c<=c1;c++){
                                    const stress=Number(vals[r*n+c])
                                    ctx.fillStyle=stress>visual.threshold?"#e36f65":(stress===visual.threshold?"#e9be62":"#62b68a")
                                    let cx,cy
                                    if(tri){cx=left+(c+0.5*(r%2)+0.5)*u;cy=top+(r*sep+0.5)*u
                                        ctx.beginPath();ctx.arc(cx,cy,u*0.48,0,2*Math.PI);ctx.fill()
                                    }else{cx=left+(c+0.5)*u;cy=top+(r+0.5)*u
                                        const inset=u>=3?0.4:0;ctx.fillRect(left+c*u+inset,top+r*u+inset,Math.max(0,u-2*inset),Math.max(0,u-2*inset))
                                    }
                                    if(printLabels){ctx.fillStyle="#112233";ctx.font=Math.max(9,Math.min(18,u*0.44))+"px sans-serif";ctx.textAlign="center";ctx.textBaseline="middle";ctx.fillText(String(stress),cx,cy)}
                                }
                            }
                            Connections { target: visual; function onChanged(){latticeCanvas.requestPaint()} }
                            Connections { target: zoomSlider; function onValueChanged(){latticeCanvas.requestPaint()} }
                            Connections { target: showCellStress; function onCheckedChanged(){latticeCanvas.requestPaint()} }
                            onWidthChanged: requestPaint()
                            onHeightChanged: requestPaint()
                            MouseArea {
                                anchors.fill: parent
                                property real lastX: 0
                                property real lastY: 0
                                property bool dragged: false
                                onPressed: mouse => {lastX=mouse.x;lastY=mouse.y;dragged=false}
                                onPositionChanged: mouse => {if(pressed && zoomSlider.value>1){let dx=mouse.x-lastX,dy=mouse.y-lastY; if(Math.abs(dx)+Math.abs(dy)>0)dragged=true; latticeCanvas.panX+=dx;latticeCanvas.panY+=dy;latticeCanvas.requestPaint();lastX=mouse.x;lastY=mouse.y}}
                                onClicked: mouse => {if(dragged)return; const cell=latticeCanvas.cellAt(mouse.x,mouse.y);if(cell){const stress=Number(visual.cells[cell.row*visual.side+cell.col]);inspectedCell.text="Cell ("+cell.row+", "+cell.col+") · stress "+stress+" · threshold "+visual.threshold+" · "+(stress>visual.threshold?"unstable":stress===visual.threshold?"at threshold":"below threshold")}}
                                onWheel: wheel => {zoomSlider.value=Math.max(1,Math.min(12,zoomSlider.value+(wheel.angleDelta.y>0?0.5:-0.5)));wheel.accepted=true}
                            }
                        }
                    }
                    RowLayout {
                        spacing: 20
                        Label { text: "● Below threshold"; color: "#62b68a" }
                        Label { text: "● At threshold"; color: "#e9be62" }
                        Label { text: "● Above threshold"; color: "#e36f65" }
                    }
                    Label {
                        Layout.fillWidth: true; wrapMode: Text.WordWrap; color: "#d1dded"
                        text: "Duration: " + visual.duration + " rounds  |  Topplings: " + visual.topplings + "  |  Distinct cells: " + visual.toppledCells + "  |  Peak simultaneous: " + visual.peakSimultaneous + "  |  Boundary loss: " + visual.boundaryLoss + "  |  Distance² × 4: " + visual.distanceSquaredX4
                    }
                    Label { text: "The visualizer advances the shared C++ engine exactly one synchronous round per step. Playback speed changes display timing, not model behavior. Initial stabilization is not shown or counted."; color: "#92a5b9"; Layout.fillWidth: true; wrapMode: Text.WordWrap; font.pixelSize: 12 }
                }
            }
            RowLayout {
                visible: window.experimentMode
                Layout.fillWidth: true; Layout.alignment: Qt.AlignTop; spacing: 15
                Rectangle {
                    Layout.fillWidth: true; Layout.preferredWidth: 570; Layout.alignment: Qt.AlignTop
                    implicitHeight: configColumn.implicitHeight + 36
                    radius: 12; color: "#1b2a42"
                    ColumnLayout {
                        id: configColumn
                        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                        anchors.margins: 18; spacing: 12
                        Label { text: "Configure exhaustive parameter sweep"; color: "white"; font.bold: true; font.pixelSize: 17 }
                        Label { text: "Geometries (select any combination)"; color: "#b8cce0" }
                        RowLayout {
                            CheckBox { id: square4; text: "Square · 4"; checked: true; enabled: !batch.running }
                            CheckBox { id: square8; text: "Square · 8"; checked: false; enabled: !batch.running }
                            CheckBox { id: triangular6; text: "Triangular · 6"; checked: true; enabled: !batch.running }
                        }
                        RowLayout {
                            CheckBox { id: cubic6; text: "Cubic · 6"; checked: false; enabled: !batch.running }
                            CheckBox { id: fcc12; text: "FCC · 12"; checked: false; enabled: !batch.running }
                            CheckBox { id: cubic26; text: "Cubic · 26"; checked: false; enabled: !batch.running }
                        }
                        Label { text: "Lattice side length (N × N or N × N × N)"; color: "#b8cce0" }
                        BrightTextField { id: sizes; Layout.fillWidth: true; text: "10:30:10"; placeholderText: "e.g. 10:100:10 or 20,50,100"; enabled: !batch.running }
                        Label {
                            visible: cubic26.checked && window.maxRequestedSide(sizes.text) >= 60
                            text: "Large cubic-26 lattice: dense initialization can require many synchronous rounds before the first measured addition. The run monitor now reports stabilization rounds, topplings, and elapsed time."
                            color: "#F2D38F"; wrapMode: Text.WordWrap; Layout.fillWidth: true
                        }
                        Label { text: "Threshold values or offsets (must resolve to > neighbor count)"; color: "#b8cce0" }
                        RowLayout {
                            Label { text: "Threshold interpretation"; color: "#b8cce0" }
                            BrightComboBox { id: thresholdMode; model: ["absolute", "relative"]; enabled: !batch.running }
                            Label { text: thresholdMode.currentText === "relative" ? "Threshold = neighbors + offset" : "Threshold = specified number"; color: "#9fdcca" }
                        }
                        BrightTextField { id: thresholds; Layout.fillWidth: true; text: "9,10"; placeholderText: "e.g. 9:13:2 or 9,10"; enabled: !batch.running }
                        GridLayout {
                            columns: 2; Layout.fillWidth: true; columnSpacing: 12; rowSpacing: 9
                            Label { text: "Independent trials / configuration"; color: "#b8cce0"; Layout.fillWidth: true }
                            BrightTextField { id: trials; text: "3"; Layout.preferredWidth: 138; validator: IntValidator { bottom: 1 } enabled: !batch.running }
                            Label { text: "Stress additions / trial"; color: "#b8cce0" }
                            BrightTextField { id: additions; text: "1000"; Layout.preferredWidth: 138; validator: IntValidator { bottom: 1 } enabled: !batch.running }
                            Label { text: "Initial excess minimum"; color: "#b8cce0" }
                            BrightTextField { id: excessMin; text: "1"; Layout.preferredWidth: 138; validator: IntValidator { bottom: 1 } enabled: !batch.running }
                            Label { text: "Initial excess maximum"; color: "#b8cce0" }
                            BrightTextField { id: excessMax; text: "3"; Layout.preferredWidth: 138; validator: IntValidator { bottom: 1 } enabled: !batch.running }
                            Label { text: "Base random seed"; color: "#b8cce0" }
                            BrightTextField { id: seed; text: "12345"; Layout.preferredWidth: 138; enabled: !batch.running }
                            Label { text: "Save partial results every N additions"; color: "#b8cce0" }
                            BrightTextField { id: saveEvery; text: "500"; Layout.preferredWidth: 138; validator: IntValidator { bottom: 1 } enabled: !batch.running }
                        }
                        Label { text: "Algorithm, results and progress"; color: "#b8cce0" }
                        GridLayout { columns: 2; Layout.fillWidth: true; columnSpacing: 10; rowSpacing: 6
                            Label { text: "Toppling algorithm"; color: "#b8cce0" }
                            BrightComboBox { id: algorithmMode; model: ["active", "reference"]; enabled: !batch.running }
                            Label { text: "Result saving mode"; color: "#b8cce0" }
                            BrightComboBox { id: outputMode; model: ["compact", "detailed"]; enabled: !batch.running }
                            Label { text: "Progress: every N trials"; color: "#b8cce0" }
                            BrightTextField { id: progressTrials; text: "250"; enabled: !batch.running; validator: IntValidator { bottom: 1 } }
                            Label { text: "Progress: maximum ms between updates"; color: "#b8cce0" }
                            BrightTextField { id: progressMs; text: "500"; enabled: !batch.running; validator: IntValidator { bottom: 1 } }
                            Label { text: "Memory budget (MiB)"; color: "#b8cce0" }
                            BrightTextField { id: maxMemoryMiB; text: "1024"; enabled: !batch.running; validator: IntValidator { bottom: 1 } }
                        }
                        Label { text: "Live graphs (non-visual batch mode only)"; color: "#b8cce0" }
                        RowLayout {
                            CheckBox { id: liveAnalytics; text: "Enable live graphs"; checked: false; enabled: !batch.running }
                            Label { text: "Refresh (ms)"; color: "#b8cce0" }
                            BrightTextField { id: analyticsMs; text: "1500"; Layout.preferredWidth: 84; enabled: !batch.running; validator: IntValidator { bottom: 100 } }
                        }
                        Label { text: "Measurements to export"; color: "#b8cce0" }
                        Flow {
                            Layout.fillWidth: true; spacing: 4
                            CheckBox { id: metricDuration; text: "Duration"; checked: true; enabled: !batch.running }
                            CheckBox { id: metricDistance; text: "Distance"; checked: true; enabled: !batch.running }
                            CheckBox { id: metricTopplings; text: "Topplings"; checked: true; enabled: !batch.running }
                            CheckBox { id: metricCells; text: "Distinct cells"; checked: true; enabled: !batch.running }
                            CheckBox { id: metricPeak; text: "Peak simultaneous"; checked: true; enabled: !batch.running }
                        }
                        Label { text: "Optional controlled inputs (CSV paths; leave blank for random)"; color: "#b8cce0"; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                        BrightTextField { id: initialCsv; Layout.fillWidth: true; placeholderText: "Initial full lattice CSV path"; enabled: !batch.running }
                        BrightTextField { id: sequenceCsv; Layout.fillWidth: true; placeholderText: "Ordered addition CSV path"; enabled: !batch.running }
                        Label { text: "Output parent directory (unique batch folder created automatically)"; color: "#b8cce0"; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                        BrightTextField { id: outputRoot; text: "results"; Layout.fillWidth: true; enabled: !batch.running }
                        Label { text: "Import/export experiment configuration (JSON)"; color: "#b8cce0" }
                        RowLayout {
                            Layout.fillWidth: true
                            BrightTextField { id: configJsonPath; text: "experiment_config.json"; Layout.fillWidth: true; enabled: !batch.running }
                            Button { text: "Save"; enabled: !batch.running; onClicked: window.formError=batch.saveConfiguration(window.parameters(),configJsonPath.text) }
                            Button { text: "Load"; enabled: !batch.running; onClicked: {
                                const c=batch.loadConfiguration(configJsonPath.text)
                                if(c.__error)window.formError=c.__error
                                else {window.applyParameters(c);window.formError=""}
                            } }
                        }
                        Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: "#394b63" }
                        Label {
                            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: "#83d6c7"
                            text: "Preview: " + (window.selectedGeometries * window.rangeCount(sizes.text) * window.rangeCount(thresholds.text)).toLocaleString() + " configurations · " + (window.selectedGeometries * window.rangeCount(sizes.text) * window.rangeCount(thresholds.text) * Number(trials.text||0)).toLocaleString() + " independent trials"
                        }
                        Label { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: "#b6c5d6"; text: "Each trial begins from a freshly randomized, overloaded lattice. Initial settling is excluded from the statistics; later additions share the same evolving stable lattice."; font.pixelSize: 12 }
                        Label { visible: window.formError !== ""; text: window.formError; Layout.fillWidth: true; wrapMode: Text.WordWrap; color: "#ffac9e" }
                        RowLayout {
                            Layout.fillWidth: true
                            Button {
                                text: "Run experiment sweep"; highlighted: true; enabled: !batch.running
                                onClicked: {
                                    window.formError = batch.validate(window.parameters())
                                    if (window.formError === "") batch.startBatch(window.parameters())
                                }
                            }
                            Button { text: batch.cancelPending ? "Stopping…" : "Stop and save"; enabled: batch.running && !batch.cancelPending; onClicked: batch.stopBatch() }
                        }
                    }
                }
                Rectangle {
                    Layout.fillWidth: true; Layout.preferredWidth: 375; Layout.alignment: Qt.AlignTop
                    implicitHeight: rightColumn.implicitHeight + 36; radius: 12; color: "#1b2a42"
                    ColumnLayout {
                        id: rightColumn; anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 18; spacing: 13
                        Label { text: "Run monitor"; color: "white"; font.bold: true; font.pixelSize: 17 }
                        Label { text: batch.status; Layout.fillWidth: true; wrapMode: Text.WordWrap; color: "#afd1f5" }
                        Label { text: "Overall additions"; color: "#c0d0e2" }
                        ProgressBar { Layout.fillWidth: true; value: window.fraction(batch.overallCompleted,batch.overallTotal) }
                        Label { text: batch.overallCompleted.toLocaleString() + " / " + batch.overallTotal.toLocaleString(); color: "#e5edf7" }
                        Label { text: "Current trial additions"; color: "#c0d0e2" }
                        ProgressBar { Layout.fillWidth: true; value: window.fraction(batch.currentCompleted,batch.currentTotal) }
                        Label { text: batch.currentCompleted.toLocaleString() + " / " + batch.currentTotal.toLocaleString(); color: "#e5edf7" }
                        Label { text: "These bars count completed stress additions. During initialization, the status above instead displays stabilization rounds, topplings and elapsed time (not an estimated percentage)."; color: "#9eafc2"; Layout.fillWidth: true; wrapMode: Text.WordWrap; font.pixelSize: 12 }
                        Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: "#394b63" }
                        Label { text: "Results directory"; color: "#c0d0e2" }
                        BrightTextArea { Layout.fillWidth: true; readOnly: true; wrapMode: TextEdit.WrapAnywhere; text: batch.outputPath; color: "#8fdfcc"; background: Rectangle { color: "#23354e"; radius: 5 } implicitHeight: 70 }
                        Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: "#394b63" }
                        Label { text: "Live accumulated avalanche distributions"; color: "white"; font.bold: true; font.pixelSize: 17 }
                        Label { text: "Current geometry/size/effective threshold: " + (batch.analytics.geometry||"—") + " / " + (batch.analytics.side||"—") + " / " + (batch.analytics.threshold||"—"); color: "#a9bed0"; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                        RowLayout {
                            CheckBox { id: plotLogScale; text: "Log-log axes"; checked: true }
                            CheckBox { id: plotNormalize; text: "Relative frequency"; checked: false }
                        }
                        RowLayout {
                            CheckBox { id: plotTheory; text: "Power-law guide"; checked: false }
                            Label { text: "Exponent"; color: "#a9bed0" }
                            BrightTextField { id: plotExponent; text: "1.5"; Layout.preferredWidth: 60; validator: DoubleValidator { bottom: 0.01 } }
                        }
                        Label { text: "Optional reference CSV (measurement,frequency)"; color: "#a9bed0"; wrapMode: Text.WordWrap }
                        BrightComboBox { id: referenceMetricCombo; model: ["duration", "distance", "topplings", "toppled_cells", "peak_topples"]; Layout.fillWidth: true }
                        BrightTextField { id: referenceFile; placeholderText: "Path to saved frequency CSV"; Layout.fillWidth: true }
                        Button { text: "Load reference distribution"; onClicked: {
                            window.referencePoints=batch.loadReferenceCsv(referenceFile.text)
                            formError=window.referencePoints.length?"Reference curve loaded (compare only compatible configurations).":"Reference file could not be read or had no data."
                        } }
                        Label { text: batch.analytics.sampled ? "Display samples plotted bins for responsiveness; CSV exports contain every exact bin." : "Blue: accumulated data · orange: reference CSV · purple: power-law guide (not a fit)."; color: "#9eafc2"; Layout.fillWidth: true; wrapMode: Text.WordWrap; font.pixelSize: 11 }
                        Repeater {
                            model: ["duration", "distance", "topplings", "toppled_cells", "peak_topples"]
                            delegate: FrequencyGraph {
                                required property string modelData
                                metricName: modelData
                                chartTitle: ({duration:"Cascade duration",distance:"Maximum distance squared × 4",topplings:"Total topplings",toppled_cells:"Distinct toppled cells",peak_topples:"Peak simultaneous topplings"})[modelData]
                                Layout.fillWidth: true
                                visible: liveAnalytics.checked && window.graphMetrics.indexOf(modelData)>=0
                                analytics: batch.analytics
                                logLog: plotLogScale.checked
                                normalized: plotNormalize.checked
                                showTheory: plotTheory.checked
                                theoryExponent: Number(plotExponent.text)
                                referencePoints: window.referencePoints
                                referenceMetric: referenceMetricCombo.currentText
                            }
                        }
                        Label { text: "Batch log"; color: "#c0d0e2" }
                        ScrollView { Layout.fillWidth: true; Layout.preferredHeight: 200; clip: true
                            BrightTextArea { text: batch.logText; readOnly: true; wrapMode: TextEdit.Wrap; color: "#cbd9e8"; font.family: "Consolas"; font.pixelSize: 11; background: Rectangle { color: "#111e30"; radius: 5 } }
                        }
                    }
                }
            }
            Label {
                visible: window.experimentMode; Layout.fillWidth: true; wrapMode: Text.WordWrap
                text: "Research defaults: strict toppling (stress > threshold), full nominal boundary loss, synchronous updates, no burn-in, per-configuration frequency CSVs. Manual stop saves collected frequencies; it does not enable resume."
                color: "#92a5b9"; font.pixelSize: 12
            }
        }
    }
}
