import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Controls.Material 2.15
import QtQuick.Layouts 1.15
import QtQuick.Window 2.15
import QtQuick.Dialogs

// 阅读页 —— 完全对照 legado ReadBookActivity + ReadStyleDialog + ReadAloudDialog：
//   · 分页排版（C++ Paginator，覆盖/滑动/仿真/滚动/无动画五种翻页）
//   · 九宫格点击区域（与原版默认一致，可在"设置"里调整）
//   · 主菜单：顶部（返回/书名/换源/⋮）+ 底部（4 圆钮/页面进度/目录/朗读/界面/设置）
//   · 界面面板：字重 | 字体 | 缩进 | 边距 | 信息 tabs；字号/字距/行距/段距滑条；
//     翻页动画；主题预设圆块；亮度（跟随系统开关）
//   · 朗读面板：上一段/播放暂停/下一段、语速、定时、停止
//   · 自动翻页（滚动速度可调）、全文搜索、书签
Page {
    id: page
    property var nav: null
    readonly property string pageName: "reader"
    // 正文起始 y：无页眉时用顶部边距（默认 0），有页眉时给页眉留出高度
    readonly property real bodyTop: rc.showHeaderLine ? Math.max(rc.paddingT, 18) : rc.paddingT
    title: app.currentBookName
    background: Rectangle {
        color: rc.bgColor
        // 自定义背景图（夜间模式不显示，保持纯色深底）
        Image {
            visible: rc.bgImage !== "" && !rc.nightMode
            anchors.fill: parent
            source: rc.bgImage === "" ? "" : "file:///" + rc.bgImage.replace(/\\/g, "/")
            fillMode: Image.PreserveAspectCrop
        }
    }

    // 阅读配置（ReadConfig: 排版/主题/点击区域）
    readonly property var rc: app.readConfig

    // 菜单/面板配色：跟随阅读主题（legado 的菜单直接用当前阅读底色与文字色），
    // 否则绿色的纸张背景上会突然弹出一块白色系统面板，观感割裂。
    readonly property color menuBg: rc.bgColor
    readonly property color menuFg: rc.textColor
    readonly property color menuFgSub: Qt.rgba(rc.textColor.r, rc.textColor.g, rc.textColor.b, 0.62)
    readonly property color menuChip: Qt.rgba(rc.textColor.r, rc.textColor.g, rc.textColor.b, 0.10)

    property bool menuVisible: false
    property int menuSheet: 0          // 0 无 1 界面 2 朗读 3 设置
    property var pages: []             // 分页结果（数组 of 行数组）
    property int pageIndex: 0
    readonly property int pageCount: pages.length
    property bool autoReading: false
    property bool searchOpen: false
    property string pendingSearchText: ""   // 从选中文字跳到全文搜索时预填关键词
    property bool guideVisible: false      // 首次进入阅读的九宫格点击引导
    property string selectParagraph: ""    // 长按选中的段落文本
    property bool editOpen: false
    onSearchOpenChanged: if (searchOpen) searchPopup.open()

    // 翻页动画状态机（progress 0→1 表示动画完成度，拖拽时跟随手指）
    property bool flipping: false
    property int flipFrom: -1
    property int flipTo: -1
    property bool flipForward: true
    property real flipProgress: 0
    property bool dragFlip: false        // 当前动画由手指拖拽驱动
    property bool flipPrepare: false     // 点击翻页时等待当前页快照就绪
    property bool flipAnimLive: false    // 防止 stop() 触发 onStopped 误提交
    property bool curlPainted: false     // 仿真 Canvas 至少画过一帧（用于隐藏兜底页）

    // 仿真卷页快照：把当前页拍成位图，Canvas 才能按任意曲线裁剪/镜像
    property string flipSnapKey: ""
    property string flipSnapPendingKey: ""
    property bool flipSnapReady: false

    // 滚动模式
    property bool scrollMode: rc.pageAnim === "scroll"

    // 拖拽
    property real dragStartX: 0
    property real dragDelta: 0
    property bool dragging: false

    onMenuSheetChanged: if (menuSheet !== 0) menuVisible = true

    // 顶部系统状态栏：保留显示并跟随阅读主题底色（参考福瑞音乐的状态栏处理）。
    // Android 侧据此同步状态栏颜色与图标明暗；桌面为 no-op。
    function syncStatusBar() {
        platform.setStatusBarColor(rc.bgColor)
        platform.setNavigationBarColor(rc.bgColor)
    }

    Component.onCompleted: {
        app.beginReading()
        repaginateTimer.restart()
        forceActiveFocus()
        // 首次进入阅读：分页完成后再展示点击区域引导（对齐 legado 首次提示）
        if (!rc.guideShown)
            guideTimer.restart()
        platform.setImmersive(rc.fullScreen)
        platform.setStatusBarHidden(rc.immersive)
        syncStatusBar()
        applyScreenSettings()
        if (nav && nav.setWindowFullScreen)
            nav.setWindowFullScreen(rc.fullScreen)
    }
    Component.onDestruction: {
        app.endReading()
        platform.setKeepLight(0)
        platform.setScreenOrientation(0)
        platform.setImmersive(false)
        platform.setStatusBarHidden(false)
        // 离开阅读页恢复应用默认状态栏（移动端顶栏主色）与底部导航栏底色。
        platform.setStatusBarColor(uiPalette.primary)
        platform.setNavigationBarColor(uiPalette.bottom)
        if (nav && nav.setWindowFullScreen)
            nav.setWindowFullScreen(false)
    }
    onVisibleChanged: {
        if (visible) {
            forceActiveFocus()
            applyScreenSettings()
            if (nav && nav.setWindowFullScreen)
                nav.setWindowFullScreen(rc.fullScreen)
        } else if (nav && nav.setWindowFullScreen) {
            nav.setWindowFullScreen(false)
        }
        platform.setImmersive(visible && rc.fullScreen)
        platform.setStatusBarHidden(visible && rc.immersive)
        if (visible) {
            syncStatusBar()
        } else {
            platform.setStatusBarColor(uiPalette.primary)
            platform.setNavigationBarColor(uiPalette.bottom)
        }
    }

    // 阅读期间保持亮屏 / 锁定屏幕方向（对应 legado keep_light + screenOrientation）
    function applyScreenSettings() {
        if (!page.visible)
            return
        platform.setKeepLight(rc.keepLight)
        platform.setScreenOrientation(rc.screenOrientation)
    }
    Connections {
        target: rc
        function onChanged() { if (page.visible) page.applyScreenSettings() }
    }
    Timer { id: guideTimer; interval: 650; onTriggered: if (!rc.guideShown && app.currentBookType === 0) page.showGuide() }

    // 音量键翻页（对应 legado volumeKeyPage，设置里可关；方向键翻页由下方 Keys.onPressed 统一处理）
    Keys.onVolumeUpPressed: {
        if (app.currentBookType === 0 && rc.volumeKeyPage && menuSheet === 0 && !menuVisible) {
            page.turnPrev(); event.accepted = true
        }
    }
    Keys.onVolumeDownPressed: {
        if (app.currentBookType === 0 && rc.volumeKeyPage && menuSheet === 0 && !menuVisible) {
            page.turnNext(); event.accepted = true
        }
    }

    function repaginate() {
        // 音频 / 图片书源不需要文本分页
        if (app.currentBookType !== 0)
            return
        if (pageArea.width <= 0 || pageArea.height <= 0)
            return
        // 重新分页会改变页内容，正在进行的翻页动画必须放弃
        cancelFlip()
        pages = app.paginate(pageArea.width, pageArea.height)
        if (jumpFirstPage && pages.length > 0) {
            // 下一章翻页：新章节从头开始（对齐 legado PageView；否则会沿用上一章的
            // 页码停在末章尾页，见「第三章结尾点下一章跳到第四章结尾」）。
            pageIndex = 0
            jumpFirstPage = false
        } else if (jumpLastPage && pages.length > 0) {
            // 上一章翻页：新章节加载完成后停到最后一页（legado 的 PageView 行为）
            pageIndex = pages.length - 1
            jumpLastPage = false
        } else if (pageIndex >= pages.length) {
            pageIndex = Math.max(0, pages.length - 1)
        }
        invalidateFlipSnapshot()
        scheduleSnapshot()
        updateProgress()
    }

    property int lastProgressSent: -1
    function updateProgress() {
        if (pageCount <= 0)
            return
        const p = Math.round(pageIndex * 100 / Math.max(1, pageCount - 1))
        if (p !== lastProgressSent) {
            lastProgressSent = p
            app.setProgress(p)
        }
    }

    function lineItems(list) { return list }

    function pageForParagraph(p) {
        for (let i = 0; i < pages.length; ++i) {
            const pg = pages[i]
            for (let j = 0; j < pg.length; ++j)
                if (pg[j].p === p) return i
        }
        return -1
    }

    function turnNext() {
        if (flipping) return
        if (pageIndex < pageCount - 1) {
            startFlip(pageIndex + 1, true)
        } else if (app.currentChapterIndex < app.chapterCount - 1) {
            jumpFirstPage = true
            app.nextChapter()
        } else {
            app.setStatus("已是最后一章")
        }
    }

    function turnPrev() {
        if (flipping) return
        if (pageIndex > 0) {
            startFlip(pageIndex - 1, false)
        } else if (app.currentChapterIndex > 0) {
            app.prevChapter()
            jumpLastPage = true
        } else {
            app.setStatus("已是第一章")
        }
    }
    property bool jumpLastPage: false
    property bool jumpFirstPage: false

    function startFlip(target, forward) {
        if (rc.pageAnim === "none") {
            pageIndex = target
            updateProgress()
            return
        }
        if (flipping)
            return
        flipFrom = pageIndex
        flipTo = target
        flipForward = forward
        flipProgress = 0
        dragFlip = false
        flipPrepare = false
        flipping = true
        curlPainted = false
        if (rc.pageAnim === "simulate") {
            // 卷页必须有当前页位图；快照通常已预取，没有就先等一小会儿
            if (flipSnapReady && flipSnapKey === snapshotKey()) {
                animateFlip(1, 240)
            } else {
                flipPrepare = true
                flipPrepareTimer.restart()
                requestFlipSnapshot()
            }
        } else {
            animateFlip(1, 240)
        }
    }

    // 拖拽开始：不重置 progress，由手指位置决定卷起/滑动程度
    function beginDragFlip(target, forward) {
        if (flipping)
            return
        if (rc.pageAnim === "none" || rc.pageAnim === "scroll")
            return
        flipFrom = pageIndex
        flipTo = target
        flipForward = forward
        flipProgress = 0
        flipPrepare = false
        dragFlip = true
        flipping = true
        curlPainted = false
        if (rc.pageAnim === "simulate")
            requestFlipSnapshot()
    }

    function animateFlip(to, ms) {
        flipAnimLive = false
        flipAnim.stop()
        flipAnim.from = flipProgress
        flipAnim.to = to
        flipAnim.duration = Math.max(80, ms)
        flipAnimLive = true
        flipAnim.restart()
    }

    function stopFlipAnimation() {
        flipAnimLive = false
        flipAnim.stop()
    }

    // 松手后从当前位置收尾：commit=true 补完翻页，否则弹回当前页。
    // 距离和速度共同决定，短促快滑也能翻页（贴近 legado 的手势判定）。
    function settleFlip(commit) {
        if (!flipping)
            return
        dragFlip = false
        flipPrepare = false
        const p = Math.max(0, Math.min(1, flipProgress))
        if (commit)
            animateFlip(1, 100 + 180 * (1 - p))
        else
            animateFlip(0, 90 + 170 * p)
    }

    function cancelFlip() {
        stopFlipAnimation()
        flipPrepareTimer.stop()
        flipping = false
        dragFlip = false
        flipPrepare = false
        flipProgress = 0
    }

    function finishFlipAnimation() {
        flipPrepareTimer.stop()
        if (flipProgress >= 0.999) {
            const target = flipTo
            flipping = false
            dragFlip = false
            flipProgress = 0
            if (target >= 0 && target < pageCount)
                pageIndex = target
            updateProgress()
            scheduleSnapshot()
        } else {
            flipping = false
            dragFlip = false
            flipProgress = 0
            scheduleSnapshot()
        }
    }

    // ---- 仿真卷页快照 ----
    // 快照只依赖页面内容与排版参数；键不同就重新抓一次。
    function snapshotKey() {
        if (pageArea.width <= 0 || pageArea.height <= 0)
            return ""
        return [app.currentBookName, app.currentChapterIndex, page.pageIndex,
                Math.round(pageArea.width), Math.round(pageArea.height),
                rc.textSize, rc.textBold, rc.letterSpacing, rc.lineSpacingExtra,
                rc.paragraphSpacing, rc.paddingH, rc.paddingT, rc.paddingB,
                rc.fontName, rc.bgColor, rc.bgImage, rc.nightMode].join("|")
    }

    function requestFlipSnapshot() {
        if (rc.pageAnim !== "simulate")
            return
        const key = snapshotKey()
        if (key === "" || key === flipSnapPendingKey)
            return
        if (key === flipSnapKey && flipSnapReady)
            return
        flipSnapPendingKey = key
        staticPage.grabToImage(function (result) {
            if (page.flipSnapPendingKey !== key)
                return
            page.flipSnapPendingKey = ""
            // 抓图期间又翻了页的话，这张图已经过期
            if (key !== page.snapshotKey())
                return
            page.flipSnapKey = key
            page.flipSnapReady = false
            flipSnapshot.source = result.url
        })
    }

    function handleSnapshotStatus() {
        const ready = flipSnapshot.status === Image.Ready
                && flipSnapKey === snapshotKey()
        flipSnapReady = ready
        if (!ready) {
            if (rc.pageAnim === "simulate")
                curlCanvas.requestPaint()
            return
        }
        // 点击翻页时一直等到快照就绪再启动动画，避免先出现一块空白页
        if (flipping && flipPrepare) {
            flipPrepare = false
            flipPrepareTimer.stop()
            animateFlip(1, 240)
        }
        if (rc.pageAnim === "simulate")
            curlCanvas.requestPaint()
    }

    function invalidateFlipSnapshot() {
        flipSnapKey = ""
        flipSnapPendingKey = ""
        flipSnapReady = false
        flipSnapshot.source = ""
    }

    function scheduleSnapshot() {
        if (rc.pageAnim === "simulate" && !flipping)
            snapshotTimer.restart()
    }

    onPageIndexChanged: {
        if (!page.flipping) {
            page.invalidateFlipSnapshot()
            page.scheduleSnapshot()
        }
    }

    // ---- 仿真卷页绘制（逐点对照 legado SimulationPageDelegate）----
    // 抓住的页角 C 与手指 T 决定两条贝塞尔折痕：纸张从页角卷起，背面经过镜像
    // 变换显示当前页的反面。Canvas 里先用 destination-out 挖掉翻起区域，
    // 再在 path0 ∩ path1 内画纸背、在折痕旁画投影，最后描折痕高光。
    function paintCurl(ctx, w, h) {
        ctx.setTransform(1, 0, 0, 1, 0, 0)
        ctx.globalCompositeOperation = "source-over"
        ctx.globalAlpha = 1
        ctx.clearRect(0, 0, w, h)
        if (!flipSnapReady || w <= 0 || h <= 0)
            return
        const p = flipProgress
        // 收尾交给真正的翻页：折痕退化后继续画只会剩下一整页纸背。
        // 此时 Canvas 保持全透明，下层目标页完整可见。
        if (p >= 0.985)
            return

        // 当前页整页先画上：progress 为 0 时它就是静止底图，避免闪出下一层
        ctx.drawImage(flipSnapshot, 0, 0, w, h)
        if (p <= 0.001)
            return

        const fwd = flipForward
        const C = { x: fwd ? w : 0, y: h }        // 被抓住的页角
        // legado：点击翻页从 (0.9w, 0.9h) 起手，动画终点是对侧页底。
        const T0 = { x: fwd ? w * 0.9 : w * 0.1, y: h * 0.9 }
        const T1 = { x: fwd ? -w : 2 * w, y: h }
        const T = { x: T0.x + (T1.x - T0.x) * p, y: T0.y + (T1.y - T0.y) * p }
        // 退化保护：T 与页角重合 / 同高时公式会除以 0。
        if (Math.abs(T.x - C.x) < 0.5)
            T.x = C.x + (fwd ? -0.5 : 0.5)
        if (Math.abs(T.y - C.y) < 0.5)
            T.y = C.y - 0.5

        const M = { x: (C.x + T.x) / 2, y: (C.y + T.y) / 2 }
        const denX = C.x - M.x
        const denY = C.y - M.y
        if (Math.abs(denX) < 1e-3 || Math.abs(denY) < 1e-3)
            return
        // 远在屏外的点等同无穷远；夹到有限范围，否则 Canvas 光栅化会卡死。
        function clampPt(pt) {
            return { x: Math.max(-3 * w, Math.min(4 * w, pt.x)),
                     y: Math.max(-3 * h, Math.min(4 * h, pt.y)) }
        }
        const b1 = clampPt({ x: M.x - (C.y - M.y) * (C.y - M.y) / denX, y: C.y })
        const b2 = clampPt({ x: C.x, y: M.y - (C.x - M.x) * (C.x - M.x) / denY })
        const start1 = clampPt({ x: b1.x - (C.x - b1.x) / 2, y: C.y })
        const start2 = clampPt({ x: C.x, y: b2.y - (C.y - b2.y) / 2 })

        // 直线交点（legado getCross）；平行/非有限时退回第一个点。
        function cross(P1, P2, P3, P4) {
            const a1 = (P2.y - P1.y) / ((P2.x - P1.x) || 1e-6)
            const c1 = (P1.x * P2.y - P2.x * P1.y) / ((P1.x - P2.x) || 1e-6)
            const a2 = (P4.y - P3.y) / ((P4.x - P3.x) || 1e-6)
            const c2 = (P3.x * P4.y - P4.x * P3.y) / ((P3.x - P4.x) || 1e-6)
            const den = a1 - a2
            if (Math.abs(den) < 1e-6)
                return { x: P1.x, y: P1.y }
            const x = (c2 - c1) / den
            const y = a1 * x + c1
            if (!isFinite(x) || !isFinite(y))
                return { x: P1.x, y: P1.y }
            return { x: x, y: y }
        }
        const end1 = clampPt(cross(T, b1, start1, start2))
        const end2 = clampPt(cross(T, b2, start1, start2))
        const vertex1 = clampPt({ x: (start1.x + 2 * b1.x + end1.x) / 4,
                                  y: (start1.y + 2 * b1.y + end1.y) / 4 })
        const vertex2 = clampPt({ x: (start2.x + 2 * b2.x + end2.x) / 4,
                                  y: (start2.y + 2 * b2.y + end2.y) / 4 })

        // 翻起区域（legado mPath0）
        function path0(c) {
            c.beginPath()
            c.moveTo(start1.x, start1.y)
            c.quadraticCurveTo(b1.x, b1.y, end1.x, end1.y)
            c.lineTo(T.x, T.y)
            c.lineTo(end2.x, end2.y)
            c.quadraticCurveTo(b2.x, b2.y, start2.x, start2.y)
            c.lineTo(C.x, C.y)
            c.closePath()
        }
        // 纸背区域（legado mPath1）
        function path1(c) {
            c.beginPath()
            c.moveTo(vertex2.x, vertex2.y)
            c.lineTo(vertex1.x, vertex1.y)
            c.lineTo(end1.x, end1.y)
            c.lineTo(T.x, T.y)
            c.lineTo(end2.x, end2.y)
            c.closePath()
        }
        function foldCurve(c) {
            c.beginPath()
            c.moveTo(start1.x, start1.y)
            c.quadraticCurveTo(b1.x, b1.y, end1.x, end1.y)
        }
        function foldCurve2(c) {
            c.beginPath()
            c.moveTo(end2.x, end2.y)
            c.quadraticCurveTo(b2.x, b2.y, start2.x, start2.y)
        }

        // 1) 挖掉翻起区域 → 露出下层目标页
        ctx.save()
        ctx.globalCompositeOperation = "destination-out"
        path0(ctx)
        ctx.fillStyle = "rgba(0,0,0,1)"
        ctx.fill()
        ctx.restore()

        const bgc = Qt.lighter(rc.bgColor, 1.0)
        const paper = Qt.rgba(bgc.r * 0.94 + 0.06,
                              bgc.g * 0.94 + 0.06,
                              bgc.b * 0.94 + 0.06, 1)

        // 2) 目标页靠近折痕的投影（只压折痕附近，不能糊满整页）
        ctx.save()
        path0(ctx)
        ctx.clip()
        const sd = Math.hypot(w, h) * 0.28
        const dl = Math.hypot(C.x - M.x, C.y - M.y) || 1
        const sh = ctx.createLinearGradient(M.x, M.y,
                                            M.x + (C.x - M.x) / dl * sd,
                                            M.y + (C.y - M.y) / dl * sd)
        sh.addColorStop(0, "rgba(0,0,0,0.45)")
        sh.addColorStop(0.35, "rgba(0,0,0,0.16)")
        sh.addColorStop(1, "rgba(0,0,0,0)")
        ctx.fillStyle = sh
        ctx.fillRect(0, 0, w, h)
        ctx.restore()

        // 3) 翻起的纸张背面：限制在 path0 ∩ path1 内（legado 同时 clip 两条路径）
        ctx.save()
        path0(ctx)
        ctx.clip()
        path1(ctx)
        ctx.shadowColor = "rgba(0,0,0,0.40)"
        ctx.shadowBlur = 16
        ctx.fillStyle = paper
        ctx.fill()
        ctx.shadowColor = "rgba(0,0,0,0)"
        ctx.shadowBlur = 0

        ctx.save()
        path1(ctx)
        ctx.clip()
        // legado 的镜像矩阵：以 (b1, b2) 连线为镜像轴。
        const dis = Math.hypot(C.x - b1.x, b2.y - C.y) || 1
        const f8 = (C.x - b1.x) / dis
        const f9 = (b2.y - C.y) / dis
        const ma = 1 - 2 * f9 * f9, mb = 2 * f8 * f9
        const mc = 2 * f8 * f9, md = 1 - 2 * f8 * f8
        const me = b1.x - (ma * b1.x + mc * b1.y)
        const mf = b1.y - (mb * b1.x + md * b1.y)
        ctx.save()
        ctx.setTransform(ma, mb, mc, md, me, mf)
        ctx.globalAlpha = 0.30
        ctx.drawImage(flipSnapshot, 0, 0, w, h)
        ctx.restore()
        ctx.globalAlpha = 1
        ctx.fillStyle = Qt.rgba(bgc.r, bgc.g, bgc.b, 0.55)
        ctx.fillRect(0, 0, w, h)
        const fg = ctx.createLinearGradient(M.x, M.y, T.x, T.y)
        fg.addColorStop(0, "rgba(0,0,0,0.38)")
        fg.addColorStop(0.25, "rgba(0,0,0,0.12)")
        fg.addColorStop(0.6, "rgba(255,255,255,0.12)")
        fg.addColorStop(1, "rgba(255,255,255,0.30)")
        ctx.fillStyle = fg
        ctx.fillRect(0, 0, w, h)
        ctx.restore()
        ctx.restore()

        // 4) 折痕的暗边 + 高光，模拟卷曲的圆柱面
        ctx.save()
        ctx.strokeStyle = "rgba(0,0,0,0.16)"
        ctx.lineWidth = 2.5
        foldCurve(ctx)
        ctx.stroke()
        foldCurve2(ctx)
        ctx.stroke()
        ctx.strokeStyle = "rgba(255,255,255,0.45)"
        ctx.lineWidth = 1.2
        foldCurve(ctx)
        ctx.stroke()
        foldCurve2(ctx)
        ctx.stroke()
        ctx.restore()
    }

    // 九宫格动作执行（与 legado ClickAction 一致）
    function doAction(action) {
        switch (action) {
        case -1: break
        case 0: page.toggleMenu(); break
        case 1: turnNext(); break
        case 2: turnPrev(); break
        case 3: page.jumpFirstPage = true; app.nextChapter(); break
        case 4: page.jumpLastPage = true; app.prevChapter(); break
        case 5: app.tts.prevParagraph(); break
        case 6: app.tts.nextParagraph(); break
        case 7: app.addBookmark(app.currentChapterTitle); break
        case 8: page.openEditor(); break
        case 9: app.setStatus("替换净化始终生效"); break
        case 10: if (nav) nav.openToc(); break
        case 11: page.pendingSearchText = ""; page.searchOpen = true; break
        case 12: toggleAutoRead(); break
        }
    }

    // 长按正文选段：y 为页面坐标；找不到时用 -1 表示整章
    function paragraphAt(y) {
        const lines = page.pages[page.pageIndex] || []
        let acc = page.bodyTop
        for (let i = 0; i < lines.length; ++i) {
            const l = lines[i]
            const h = (l.h || 0) + (l.sb || 0)
            if (y >= acc && y <= acc + h)
                return l.p === undefined ? -1 : l.p
            acc += h
        }
        return -1
    }

    function openSelection(paragraph) {
        const ps = app.chapterParagraphs()
        let text = ""
        if (paragraph >= 0 && paragraph < ps.length)
            text = ps[paragraph]
        if (!text || text.length === 0)
            text = app.currentContent
        if (!text || text.length === 0)
            return
        page.selectParagraph = text
        selectDialog.open()
    }

    function openEditor() {
        if (!app.currentContent || app.currentContent.length === 0) {
            app.clearStatus()
            return
        }
        page.editOpen = true
        editDialog.open()
    }

    // ---- 首次点击区域引导 ----
    // 只返回 Android/Windows 字体都稳定支持的箭头；其余动作仅显示文字，
    // 避免 ☰ / 🔖 / ✎ / ▤ / ⌕ / ▶ 在 Android 上变成方框。
    function actionIcon(a) {
        switch (a) {
        case 1: return "→"
        case 2: return "←"
        case 3: return "↓"
        case 4: return "↑"
        default: return ""
        }
    }

    function actionLabel(a) {
        const names = rc.actionNames()
        return names[a + 1] || "无动作"
    }

    function showGuide() { guideVisible = true; menuVisible = false; menuSheet = 0 }
    function dismissGuide() { guideVisible = false; rc.guideShown = true }

    // Android 返回键：先关掉当前打开的面板/弹窗，都没有时才交回 Main 回书架。
    function handleBack() {
        if (guideVisible) { dismissGuide(); return true }
        if (changeSourceDialog.visible) {
            // 换源加载中不允许关闭：否则弹窗没了，后台却已经换了书，状态对不上。
            if (!app.changeSourcePending)
                changeSourceDialog.close()
            return true
        }
        if (searchPopup.visible) { searchPopup.close(); return true }
        if (moreMenu.visible) { moreMenu.close(); return true }
        if (zoneActionMenu.visible) { zoneActionMenu.close(); return true }
        if (menuSheet !== 0) { menuSheet = 0; return true }
        if (menuVisible) { menuVisible = false; return true }
        return false
    }
    // 引导层点击即执行真实动作，与正文九宫格完全一致
    function guideAction(a) {
        dismissGuide()
        page.doAction(a)
    }

    function zoneAt(x, y) {
        const col = x < width / 3 ? 0 : (x < width * 2 / 3 ? 1 : 2)
        const row = y < height / 3 ? 0 : (y < height * 2 / 3 ? 1 : 2)
        return row * 3 + col
    }

    function toggleMenu() {
        if (menuSheet !== 0) { menuSheet = 0; return }
        menuVisible = !menuVisible
    }

    // 全面屏：阅读页占满窗口 + Android 隐藏底部导航栏（顶部状态栏保留）；桌面同时切换原生全屏。
    function toggleFullScreen() {
        const on = !rc.immersive
        rc.immersive = on
        rc.fullScreen = on
        menuVisible = false
        menuSheet = 0
        platform.setImmersive(on && page.visible)
        platform.setStatusBarHidden(on && page.visible)
        syncStatusBar()
        if (nav && nav.setWindowFullScreen)
            nav.setWindowFullScreen(on)
        app.setStatus(on ? "已进入全面屏" : "已退出全面屏")
    }

    function toggleAutoRead() {
        autoReading = !autoReading
        if (autoReading) app.setStatus("自动翻页已开启")
        else app.setStatus("自动翻页已关闭")
    }

    // 章节变化 / 尺寸变化 → 重新分页
    Connections {
        target: app
        onReaderChanged: repaginateTimer.restart()
    }
    Timer { id: repaginateTimer; interval: 80; onTriggered: page.repaginate() }

    onWidthChanged: repaginateTimer.restart()
    onHeightChanged: repaginateTimer.restart()

    Connections {
        target: rc
        onChanged: {
            repaginateTimer.restart()
            page.syncStatusBar()
        }
    }

    // 朗读进度 → 跳到段落所在页
    Connections {
        target: app.tts
        function onParagraphChanged(p) {
            const idx = page.pageForParagraph(p)
            if (idx >= 0 && idx !== page.pageIndex) {
                page.pageIndex = idx
                page.updateProgress()
            }
        }
    }

    // 自动翻页（滚动/翻页通吃）
    Timer {
        id: autoReadTimer
        interval: Math.max(100, 2200 - rc.autoReadSpeed * 55)
        running: autoReading && menuSheet === 0 && !menuVisible
        repeat: true
        onTriggered: {
            if (page.scrollMode) {
                const maxY = Math.max(0, scrollFlick.contentHeight - scrollFlick.height)
                if (scrollFlick.contentY >= maxY) page.turnNext()
                else scrollFlick.contentY = Math.min(maxY, scrollFlick.contentY + 12)
            } else {
                if (page.pageIndex >= page.pageCount - 1
                    && app.currentChapterIndex >= app.chapterCount - 1)
                    page.toggleAutoRead()
                else
                    page.turnNext()
            }
        }
    }

    // ---- 正文区 ----
    Item {
        id: pageArea
        anchors.fill: parent
        visible: app.currentBookType === 0

        // 滚动模式：连续文本（拖拽由手势区统一接管，interactive 关闭）
        Flickable {
            id: scrollFlick
            anchors.fill: parent
            visible: page.scrollMode
            interactive: false
            clip: true
            contentWidth: width
            contentHeight: scrollBody.implicitHeight + rc.paddingB + rc.paddingT
            Text {
                id: scrollBody
                x: rc.paddingH
                width: pageArea.width - rc.paddingH * 2
                y: page.bodyTop
                text: app.currentContent
                color: rc.textColor
                font.pixelSize: rc.textSize
                font.weight: rc.textBold === 1 ? Font.Bold
                             : rc.textBold === 2 ? Font.Light : Font.Normal
                textFormat: Text.PlainText
                font.family: rc.fontName !== "" ? rc.fontName : ""
                font.letterSpacing: rc.letterSpacing
                lineHeight: 1.35 + rc.lineSpacingExtra / 60.0
                lineHeightMode: Text.ProportionalHeight
                wrapMode: Text.WrapAnywhere
            }
            ScrollIndicator.vertical: ScrollIndicator {}
        }

        // 分页模式：静态当前页 + 翻页动画层
        Item {
            id: staticPage
            anchors.fill: parent
            visible: !page.scrollMode && !page.flipping
            PageItem { lines: page.pages[page.pageIndex] || [] }
        }

        // 翻页动画层
        //   cover:    当前页跟随手指滑出，目标页静止在下层（对应 legado CoverPageDelegate）
        //   slide:    两页一起平移，目标页从另一侧进入（对应 legado SlidePageDelegate）
        //   simulate: 当前页从右下/左下角卷起，Canvas 绘制卷曲的纸张背面/折痕/投影
        //             （对应 legado SimulationPageDelegate 的翻角模型）
        Item {
            id: flipLayer
            anchors.fill: parent
            visible: page.flipping
            z: 5

            readonly property bool simulate: rc.pageAnim === "simulate"
            readonly property bool slide: rc.pageAnim === "slide"
            readonly property bool cover: rc.pageAnim === "cover"
            // 向前翻：当前页向左滑出；向后翻的 cover 对照 legado：
            // 上一页从左侧滑入盖住当前页（当前页不动）。
            readonly property bool coverBack: cover && !page.flipForward
            readonly property real fromX: page.flipForward
                                          ? -page.width * page.flipProgress
                                          : page.width * page.flipProgress
            readonly property real toX: page.flipForward
                                        ? page.width * (1 - page.flipProgress)
                                        : -page.width * (1 - page.flipProgress)

            // 目标页：卷页时是底页；cover 向前时静止，cover 向后时从左侧滑入；slide 一起平移
            PageItem {
                id: toPage
                z: flipLayer.coverBack ? 1 : 0
                lines: page.pages[page.flipTo >= 0 ? page.flipTo : page.pageIndex] || []
                x: flipLayer.slide || flipLayer.coverBack ? flipLayer.toX : 0
            }

            // 当前页（cover/slide 用真实文本；simulate 在卷页位图绘制完成前兜底）
            PageItem {
                id: fromPage
                visible: !flipLayer.simulate || !page.curlPainted
                lines: page.pages[page.flipFrom >= 0 ? page.flipFrom : page.pageIndex] || []
                x: flipLayer.simulate || flipLayer.coverBack ? 0 : flipLayer.fromX
            }

            // 移动页边缘投在目标页上的阴影（对照 legado CoverPageDelegate，slide 无阴影）
            Rectangle {
                visible: flipLayer.cover && page.flipProgress > 0.01
                         && page.flipProgress < 0.995
                width: 28
                height: parent.height
                x: page.flipForward ? flipLayer.fromX + page.width
                                    : flipLayer.toX + page.width
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    // 阴影紧贴移动页的边缘：向前翻在右缘，向后 cover 也在右缘；
                    // 只有向后 slide 的移动页在左侧（但 slide 不显示阴影）。
                    GradientStop {
                        position: 0
                        color: page.flipForward || flipLayer.coverBack ? "#4A000000" : "#00000000"
                    }
                    GradientStop {
                        position: 1
                        color: page.flipForward || flipLayer.coverBack ? "#00000000" : "#4A000000"
                    }
                }
            }

            // 仿真卷页：按手指位置折起页角，露出下层目标页
            Canvas {
                id: curlCanvas
                anchors.fill: parent
                visible: flipLayer.simulate
                onPaint: {
                    page.paintCurl(getContext("2d"), width, height)
                    // 只有快照真的画上去了才隐藏兜底页，否则会闪出下层页面
                    if (page.flipping && flipLayer.simulate && page.flipSnapReady)
                        page.curlPainted = true
                }
            }
            Connections {
                target: page
                function onFlipProgressChanged() {
                    if (flipLayer.simulate)
                        curlCanvas.requestPaint()
                }
            }
        }
    }

    // 仿真卷页用的当前页位图（隐藏的 Item 也能 grabToImage，不参与布局）
    Image {
        id: flipSnapshot
        visible: false
        cache: false
        onStatusChanged: page.handleSnapshotStatus()
    }
    Timer {
        id: snapshotTimer
        interval: 240
        onTriggered: page.requestFlipSnapshot()
    }
    // 快照抓取失败/超时兜底：直接翻页而不是把界面卡在"等待中"
    Timer {
        id: flipPrepareTimer
        interval: 500
        onTriggered: {
            if (!page.flipPrepare)
                return
            page.flipPrepare = false
            page.curlPainted = false
            page.flipping = false
            if (page.flipTo >= 0 && page.flipTo < page.pageCount)
                page.pageIndex = page.flipTo
            page.flipProgress = 0
            page.updateProgress()
            page.scheduleSnapshot()
        }
    }

    // 单页渲染组件：按 Paginator 行数据绘制；朗读时高亮当前段落
    component PageItem: Item {
        id: pageItem
        property var lines: []
        readonly property int ttsParagraph:
            app.tts.speaking || app.tts.paused ? app.tts.currentParagraph : -1
        width: page.width
        height: page.height
        // 不透明底色：翻页动画时遮住底层页面，避免两页文字重叠
        Rectangle {
            anchors.fill: parent
            color: rc.bgColor
        }
        Image {
            anchors.fill: parent
            visible: rc.bgImage !== "" && !rc.nightMode
            source: rc.bgImage === "" ? "" : "file:///" + rc.bgImage.replace(/\\/g, "/")
            fillMode: Image.PreserveAspectCrop
            cache: true
        }
        Column {
            x: rc.paddingH
            y: page.bodyTop
            spacing: 0
            Repeater {
                model: pageItem.lines
                Item {
                    width: page.width - rc.paddingH * 2
                    // 行盒高度 + 段间距（Paginator 计算的 spaceBefore），保证画面上
                    // 的填充与分页判断完全一致，否则底部会凭空少一到两行。
                    height: modelData.h + (modelData.sb || 0)
                    // 朗读段落高亮底色（legado 朗读段浅蓝底）
                    Rectangle {
                        visible: modelData.p === pageItem.ttsParagraph
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        height: modelData.h
                        color: "#334285F4"
                    }
                    Text {
                        anchors.left: parent.left
                        anchors.bottom: parent.bottom
                        // 行宽与换行位置完全由 Paginator 决定。这里不再设置 width：
                        // Text 按自身排版宽度绘制，行末字形的侧边距永远不会被行盒裁掉
                        //（之前固定 width + 6px 容差只是掩盖测量误差）。
                        wrapMode: Text.NoWrap
                        textFormat: Text.PlainText
                        height: modelData.h
                        verticalAlignment: Text.AlignVCenter
                        text: modelData.t
                        color: rc.textColor
                        font.pixelSize: modelData.sz
                        font.weight: modelData.title || rc.textBold === 1
                                     ? Font.Bold
                                     : rc.textBold === 2 ? Font.Light : Font.Normal
                        font.family: rc.fontName !== "" ? rc.fontName : ""
                        font.letterSpacing: rc.letterSpacing
                    }
                }
            }
        }
    }

    // 选中文本/编辑弹窗里的小按钮（阅读主题配色）
    component ActionChip: Rectangle {
        property string label: ""
        signal clicked()
        implicitWidth: 84
        implicitHeight: 34
        radius: 6
        color: page.menuChip
        Text { anchors.centerIn: parent; text: parent.label; color: page.menuFg; font.pixelSize: 13 }
        MouseArea { anchors.fill: parent; onClicked: parent.clicked() }
    }

    // 排版滑条（字号/字距/行距/段距/边距通用，- 滑条 + 值）
    component TypesetSlider: RowLayout {
        id: tsSlider
        property string label: ""
        property real min: 0
        property real max: 100
        property real step: 1
        property int decimals: 0
        property real value: 0
        signal applied(real v)
        Layout.fillWidth: true
        Layout.preferredHeight: 30
        spacing: 8
        Text { text: tsSlider.label; color: page.menuFgSub; font.pixelSize: 12; Layout.preferredWidth: 48; elide: Text.ElideRight }
        Rectangle {
            width: 30; height: 26; radius: 4; color: page.menuChip
            Text { anchors.centerIn: parent; text: "−"; color: page.menuFg; font.pixelSize: 14 }
            MouseArea { anchors.fill: parent; onClicked: tsSlider.applied(Math.max(tsSlider.min, tsSlider.value - tsSlider.step)) }
        }
        Slider {
            Layout.fillWidth: true
            from: tsSlider.min; to: tsSlider.max
            stepSize: tsSlider.step
            value: tsSlider.value
            onMoved: tsSlider.applied(value)
        }
        Rectangle {
            width: 30; height: 26; radius: 4; color: page.menuChip
            Text { anchors.centerIn: parent; text: "+"; color: page.menuFg; font.pixelSize: 14 }
            MouseArea { anchors.fill: parent; onClicked: tsSlider.applied(Math.min(tsSlider.max, tsSlider.value + tsSlider.step)) }
        }
        Label {
            text: tsSlider.decimals > 0 ? tsSlider.value.toFixed(tsSlider.decimals) : tsSlider.value
            color: page.menuFg; font.pixelSize: 12; Layout.preferredWidth: 34
            horizontalAlignment: Text.AlignRight
        }
    }

    // ---- 翻页动画 ----
    NumberAnimation {
        id: flipAnim
        target: page
        property: "flipProgress"
        from: 0; to: 1
        duration: 240
        // 仿真卷页对照 legado 的 LinearInterpolator：匀速收纸；
        // 其余动画保持 OutCubic 的轻快手感。
        easing.type: rc.pageAnim === "simulate" ? Easing.Linear : Easing.OutCubic
        onStopped: {
            // stop() 也会触发 stopped，只有真正跑完的动画才提交/回弹
            if (!page.flipAnimLive)
                return
            page.flipAnimLive = false
            page.finishFlipAnimation()
        }
    }

    // ---- 手势：点击（九宫格） + 拖拽翻页/滚动 + 滚轮 ----
    MouseArea {
        id: gesture
        anchors.fill: parent
        property real dragStartY: 0
        property real pressContentY: 0
        // Android 手势导航（mandatorySystemGestures）在屏幕左右边缘保留了返回手势区：
        // 从这里开始的横滑会出现系统橡皮筋反馈，并被判定为"返回上一步"（回书架）。
        // 参考 legado ReadView 对系统手势 insets 的避让：应用侧不能再把这段滑动
        // 解释成翻页，否则翻页与系统返回会同时生效。
        readonly property real systemEdgeWidth: Qt.platform.os === "android"
                                                ? Math.min(24, Math.max(16, page.width * 0.06)) : 0
        property bool fromSystemEdge: false
        property bool longPressFired: false
        property bool blocked: false
        property real pressX: 0
        property real pressY: 0
        property real pressTime: 0
        Timer {
            id: longPressTimer
            interval: 520
            repeat: false
            onTriggered: {
                if (page.menuVisible || page.menuSheet !== 0 || page.flipping)
                    return
                gesture.longPressFired = true
                page.dragging = false
                page.dragDelta = 0
                if (page.scrollMode)
                    page.openSelection(-1)
                else
                    page.openSelection(page.paragraphAt(gesture.pressY))
            }
        }
        onPressed: {
            page.dragStartX = mouse.x
            dragStartY = mouse.y
            pressContentY = scrollFlick.contentY
            pressX = mouse.x
            pressY = mouse.y
            page.dragDelta = 0
            longPressFired = false
            // 翻页动画进行中按下不处理，避免动画结束时误触九宫格
            blocked = page.flipping
            if (blocked) {
                page.dragging = false
                return
            }
            pressTime = Date.now()
            page.dragging = true
            longPressTimer.restart()
            fromSystemEdge = systemEdgeWidth > 0
                && (mouse.x <= systemEdgeWidth || mouse.x >= page.width - systemEdgeWidth)
        }
        onPositionChanged: {
            if (!page.dragging) return
            if (Math.abs(mouse.x - pressX) > 8 || Math.abs(mouse.y - pressY) > 8)
                longPressTimer.stop()
            page.dragDelta = mouse.x - page.dragStartX
            if (page.scrollMode && page.menuSheet === 0 && !page.menuVisible) {
                const maxY = Math.max(0, scrollFlick.contentHeight - scrollFlick.height)
                scrollFlick.contentY = page.qBound2(0, pressContentY - (mouse.y - dragStartY), maxY)
                return
            }
            if (page.scrollMode || page.menuSheet !== 0 || page.menuVisible)
                return
            // 边缘起点交给系统返回手势，不做应用内翻页
            if (fromSystemEdge) return
            const dx = page.dragDelta
            const dy = mouse.y - pressY
            if (page.dragFlip) {
                // 已经进入翻页：进度直接跟手，反向拖回则进度归零
                const travel = page.flipForward ? -dx : dx
                page.flipProgress = Math.max(0, Math.min(0.96,
                                                      travel / Math.max(1, page.width * 0.8)))
                return
            }
            if (page.flipping) return
            // 横向位移要明显大于纵向，避免上下滑动误触发翻页
            if (Math.abs(dx) < 12 || Math.abs(dx) <= Math.abs(dy))
                return
            const forward = dx < 0             // 左滑下一页，右滑上一页
            const target = page.pageIndex + (forward ? 1 : -1)
            if (target < 0 || target >= page.pageCount)
                return                        // 章边界：松手后交给 turnNext/turnPrev
            page.beginDragFlip(target, forward)
            if (!page.dragFlip)
                return
            const travel = forward ? -dx : dx
            page.flipProgress = Math.max(0, Math.min(0.96,
                                                  travel / Math.max(1, page.width * 0.8)))
        }
        onReleased: {
            longPressTimer.stop()
            page.dragDelta = mouse.x - page.dragStartX
            const moved = Math.abs(page.dragDelta)
            if (blocked) {
                blocked = false
                page.dragging = false
                page.dragDelta = 0
                return
            }
            if (longPressFired) {
                longPressFired = false
                page.dragging = false
                page.dragDelta = 0
                return
            }
            page.dragging = false
            if (page.scrollMode) {
                if (moved < 12) {
                    if (page.menuVisible || page.menuSheet !== 0)
                        page.toggleMenu()
                    else
                        page.doAction(rc.clickAction(page.zoneAt(mouse.x, mouse.y)))
                } else {
                    const maxY = Math.max(1, scrollFlick.contentHeight - scrollFlick.height)
                    app.setProgress(Math.round(scrollFlick.contentY * 100 / maxY))
                }
                page.dragDelta = 0
                return
            }
            // 边缘起点：横滑已由系统返回手势（橡皮筋 → 返回上一步/书架）接管，
            // 应用侧不再翻页；短距离仍按九宫格点击处理。
            if (fromSystemEdge && moved > 30) {
                page.dragDelta = 0
                return
            }
            // 拖拽翻页：从当前位置补完或弹回，不再从 0 重新开始（避免跳帧）
            if (page.dragFlip) {
                const quick = Date.now() - pressTime < 280
                const commit = page.flipProgress > 0.22
                        || (quick && page.flipProgress > 0.06)
                page.settleFlip(commit)
                page.dragDelta = 0
                return
            }
            // 点击翻页动画进行中，忽略这次松手
            if (page.flipping) {
                page.dragDelta = 0
                return
            }
            // 从当前章首/章尾继续往外滑：交给 turnNext/turnPrev 做跨章处理
            if (moved > 30) {
                if (page.dragDelta < 0) page.turnNext()
                else page.turnPrev()
                page.dragDelta = 0
                return
            }
            if (moved < 12) {
                if (page.menuVisible || page.menuSheet !== 0) {
                    page.toggleMenu()
                    page.menuSheet = 0
                } else {
                    page.doAction(rc.clickAction(page.zoneAt(mouse.x, mouse.y)))
                }
            }
            page.dragDelta = 0
        }
        // 系统返回手势接管边缘滑动时会发 cancel 而不是 release，需要清掉拖拽态，
        // 否则下次按下前的 dragging 残留会让点击/翻页判断出错。
        onCanceled: {
            longPressTimer.stop()
            longPressFired = false
            blocked = false
            page.dragging = false
            page.dragDelta = 0
            fromSystemEdge = false
            if (page.dragFlip)
                page.settleFlip(false)
        }
        onWheel: {
            if (wheel.angleDelta.y < 0) page.turnNext()
            else page.turnPrev()
        }
    }

    function qBound2(lo, v, hi) { return Math.max(lo, Math.min(hi, v)) }

    // 键盘翻页（桌面端；对应 legado PageKey）。Back / Esc 返回键统一由
    // Main.handleAndroidBack 在 key release 阶段分发，避免同一次按键处理两次。
    Keys.onPressed: {
        if (page.guideVisible) {
            // 引导显示时拦截翻页；Android Back / Esc 留给统一返回链路关闭引导。
            if (event.key === Qt.Key_Backspace
                || (event.key === Qt.Key_Escape && Qt.platform.os !== "android")) {
                page.dismissGuide()
                event.accepted = true
            } else if (event.key !== Qt.Key_Back && event.key !== Qt.Key_Escape) {
                event.accepted = true
            }
            return
        }
        // 音频 / 图片模式由 MediaReader 接管按键（翻章按钮 / 播放控件）
        if (app.currentBookType !== 0)
            return
        if (event.key === Qt.Key_Right || event.key === Qt.Key_PageDown
            || event.key === Qt.Key_Space) page.turnNext()
        else if (event.key === Qt.Key_Left || event.key === Qt.Key_PageUp) page.turnPrev()
        else if (event.key === Qt.Key_Escape && Qt.platform.os !== "android"
                 && page.menuVisible) page.toggleMenu()
        else if (event.key === Qt.Key_F11 && nav && nav.toggleWindowFullScreen) nav.toggleWindowFullScreen()
        else if (event.key === Qt.Key_Menu) page.toggleMenu()
    }
    focus: true

    // ---- 页脚（legado footer：章节名 | 页码/总页数 + 时间 + 电量） ----
    Item {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: Math.max(rc.paddingB, 16)
        visible: app.currentBookType === 0 && !page.menuVisible && page.menuSheet === 0
        Rectangle {
            visible: rc.showFooterLine
            anchors.top: parent.top
            width: parent.width; height: 1
            color: rc.textColor
            opacity: 0.2
        }
        Label {
            visible: rc.showFooterChapterName
            anchors.left: parent.left; anchors.leftMargin: rc.paddingH
            anchors.right: footerInfo.left
            anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            text: app.currentChapterTitle
            color: rc.textColor; opacity: 0.55; font.pixelSize: 11
            elide: Text.ElideRight
        }
        Label {
            id: footerInfo
            anchors.right: parent.right; anchors.rightMargin: rc.paddingH
            anchors.verticalCenter: parent.verticalCenter
            text: {
                let parts = []
                if (rc.showFooterProgress) {
                    parts.push((page.pageIndex + 1) + "/" + Math.max(1, page.pageCount))
                    // 本章阅读百分比（顶部已有系统时间，页脚不再重复显示时间）
                    parts.push((page.pageCount > 1
                                ? Math.round(page.pageIndex * 100 / (page.pageCount - 1)) : 0) + "%")
                }
                if (rc.showFooterBattery)
                    parts.push(platform.batteryLevel >= 0 ? platform.batteryLevel + "%" : "")
                return parts.filter(function(s){ return s !== "" }).join("  ")
            }
            color: rc.textColor; opacity: 0.55; font.pixelSize: 11
        }
    }

    // ---- 页眉（仅保留分隔线，不在顶部重复显示章节名） ----
    Item {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: Math.max(rc.paddingT, 16)
        visible: app.currentBookType === 0 && !page.menuVisible && page.menuSheet === 0 && rc.showHeaderLine
        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width; height: 1
            color: rc.textColor; opacity: 0.2
        }
    }

    // ---- 亮度压暗层 ----
    // 纯视觉层，不能放 MouseArea：否则亮度 < 100% 时整页点击都会被吞掉。
    Rectangle {
        anchors.fill: parent
        color: "#241A0E"
        opacity: (100 - app.brightness) / 100 * 0.62
        visible: app.brightness < 100
    }

    // ---- 左侧亮度调节（复刻 legado：仅菜单展开时显示，自动亮度 + 竖向滑条） ----
    Column {
        id: brightnessBar
        z: 10
        anchors.left: parent.left
        // 竖向亮度条放在正文左边距内（正文默认左边距 24dp），避免滑条压住首列文字。
        anchors.leftMargin: 2
        anchors.top: topBar.bottom
        anchors.bottom: bottomBar.top
        anchors.topMargin: 12
        anchors.bottomMargin: 12
        width: 22
        spacing: 6
        visible: page.menuVisible && page.menuSheet === 0
        opacity: visible ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 120 } }

        Item {
            width: parent.width
            height: 30
            GlyphIcon {
                anchors.centerIn: parent
                name: "sun"
                size: 20
                color: page.brightnessFollow ? uiPalette.primary : page.topFg
                opacity: page.brightnessFollow ? 1 : 0.7
            }
            MouseArea {
                anchors.fill: parent
                onClicked: page.brightnessFollow = !page.brightnessFollow
            }
        }
        Slider {
            id: brightnessSlider
            width: parent.width
            height: Math.max(60, brightnessBar.height - 46)
            orientation: Qt.Vertical
            from: 0
            to: 100
            stepSize: 1
            value: app.brightness
            enabled: !page.brightnessFollow
            onMoved: app.brightness = value
        }
    }
    property bool brightnessFollow: false   // 亮度跟随系统（桌面无系统亮度接口，仅记忆开关）

    // ---- scrim ----
    Rectangle {
        anchors.fill: parent
        visible: page.menuVisible
        color: "#1B1B1B"
        opacity: 0.32
        Behavior on opacity { NumberAnimation { duration: 140 } }
        MouseArea {
            anchors.fill: parent
            onClicked: { page.menuVisible = false; page.menuSheet = 0 }
        }
    }

    // ---- 顶部菜单 ----
    Rectangle {
        id: topBar
        anchors.left: parent.left
        anchors.right: parent.right
        height: 92
        color: page.menuBg
        y: page.menuVisible && page.menuSheet === 0 ? 0 : -height
        Behavior on y { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }

        // 与正文的细分隔线（同底色时仍能看出菜单边界）
        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: 1
            color: page.menuChip
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 0
            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: 52
                anchors.leftMargin: 4
                anchors.rightMargin: 8
                spacing: 0
                Item {
                    width: 44; height: 44
                    GlyphIcon { anchors.centerIn: parent; name: "back"; size: 20; color: page.topFg }
                    MouseArea { anchors.fill: parent; onClicked: nav.back() }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    Label {
                        text: app.currentBookName
                        color: page.topFg; font.pixelSize: 15; font.bold: true
                        elide: Text.ElideRight; Layout.fillWidth: true
                    }
                }
                // 换源
                Item {
                    width: 44; height: 44
                    Text { anchors.centerIn: parent; text: "⇄"; color: page.topFg; font.pixelSize: 17 }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            page.menuVisible = false
                            // 先弹窗再搜索：搜索请求的准备已改为分帧执行，
                            // 弹窗立即出现，不会像以前那样卡住几秒。
                            changeSourceDialog.open()
                            app.searchForChangeSource()
                        }
                    }
                }
                // 全面屏
                Item {
                    width: 44; height: 44
                    GlyphIcon {
                        anchors.centerIn: parent
                        name: rc.immersive ? "fullscreen_exit" : "fullscreen"
                        size: 20
                        color: page.topFg
                    }
                    MouseArea { anchors.fill: parent; onClicked: page.toggleFullScreen() }
                }
                // 更多（书签等）
                Item {
                    id: moreBtn
                    width: 44; height: 44
                    Text { anchors.centerIn: parent; text: "⋮"; color: page.topFg; font.pixelSize: 18 }
                    MouseArea { anchors.fill: parent; onClicked: moreMenu.open() }

                    // 菜单挂在按钮内部：打开时贴着 ⋮ 弹出，而不是跑到窗口左上角。
                    Menu {
                        id: moreMenu
                        y: moreBtn.height
                        x: moreBtn.width - width
                        MenuItem { text: "添加书签"; onTriggered: app.addBookmark(app.currentChapterTitle) }
                        MenuItem { text: "编辑正文"; onTriggered: page.openEditor() }
                        MenuItem { text: "跳转到本章开头"; onTriggered: { page.pageIndex = 0; page.updateProgress() } }
                        MenuItem { text: "全文搜索"; onTriggered: page.searchOpen = true }
                        MenuItem { text: "界面设置"; onTriggered: page.menuSheet = 1 }
                        MenuItem {
                            text: app.downloading ? "取消缓存" : "缓存全书"
                            onTriggered: app.downloading ? app.cancelDownload() : app.downloadAllChapters()
                        }
                        MenuItem { text: "导出 TXT"; onTriggered: app.exportBookTxt() }
                    }
                }
            }
            Label {
                Layout.preferredHeight: 36
                leftPadding: 56
                text: app.currentChapterTitle
                color: page.topFgSub; font.pixelSize: 12
                elide: Text.ElideRight; Layout.fillWidth: true
            }
        }
    }

    // ---- 底部菜单（legado：4 圆钮 + 页面进度 + 目录/朗读/界面/设置） ----
    Rectangle {
        id: bottomBar
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: page.menuSheet !== 0 || !page.menuVisible ? 0 : 168
        visible: page.menuSheet === 0 && page.menuVisible
        color: page.menuBg
        Behavior on height { NumberAnimation { duration: 160 } }

        // 与正文的细分隔线
        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            height: 1
            color: page.menuChip
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.leftMargin: 20
            anchors.rightMargin: 20
            spacing: 2

            // 行 1：4 个圆形按钮（全文搜索 / 自动翻页 / 替换净化 / 夜间模式）
            // 用「等分 Item + 居中圆底 + 居中矢量图标」实现，避免 RoundButton 的
            // contentItem 被控件尺寸挤压导致图标偏移、按钮挤在左侧。
            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: 64
                spacing: 0
                Repeater {
                    model: [
                        { icon: "search", active: false,
                          act: function() { page.menuVisible = false; page.searchOpen = true } },
                        { icon: "play", active: page.autoReading,
                          act: function() { page.toggleAutoRead() } },
                        { icon: "swap", active: false,
                          act: function() { page.menuVisible = false; nav.openReplaceRules() } },
                        { icon: "moon", active: rc.nightMode,
                          act: function() { rc.nightMode = !rc.nightMode } }
                    ]
                    Item {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 64
                        Rectangle {
                            anchors.centerIn: parent
                            width: 46
                            height: 46
                            radius: 23
                            color: modelData.active ? uiPalette.primary : page.menuChip
                            GlyphIcon {
                                anchors.centerIn: parent
                                name: modelData.icon
                                size: 20
                                color: modelData.active ? "#FFFFFF" : page.menuFg
                            }
                        }
                        MouseArea { anchors.fill: parent; onClicked: modelData.act() }
                    }
                }
            }

            // 行 2：上一章 | 页面进度滑条 | 下一章
            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: 44
                spacing: 10
                Text {
                    text: "上一章"
                    color: app.currentChapterIndex > 0 ? page.topFg : page.topFgSub
                    font.pixelSize: 13
                    MouseArea { anchors.fill: parent; onClicked: { page.menuVisible = false; page.jumpLastPage = true; app.prevChapter() } }
                }
                Slider {
                    id: pageSlider
                    Layout.fillWidth: true
                    from: 0
                    to: Math.max(0, page.pageCount - 1)
                    value: Math.min(page.pageIndex, to)
                    enabled: page.pageCount > 1
                    onMoved: {
                        page.pageIndex = value
                        page.updateProgress()
                    }
                }
                Text {
                    text: "下一章"
                    color: app.currentChapterIndex < app.chapterCount - 1 ? page.topFg : page.topFgSub
                    font.pixelSize: 13
                    MouseArea { anchors.fill: parent; onClicked: { page.menuVisible = false; page.jumpFirstPage = true; app.nextChapter() } }
                }
            }

            // 行 3：目录 | 朗读 | 界面 | 设置
            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: 52
                spacing: 0
                Repeater {
                    model: [
                        { icon: "list", label: "目录", act: function(){ page.menuVisible = false; nav.openToc() } },
                        { icon: "read", label: "朗读", act: function(){ page.menuSheet = 2 } },
                        { icon: "Aa", label: "界面", act: function(){ page.menuSheet = 1 } },
                        { icon: "gear", label: "设置", act: function(){ page.menuSheet = 3 } }
                    ]
                    Item {
                        Layout.fillWidth: true
                        height: 50
                        Column {
                            anchors.centerIn: parent
                            spacing: 2
                            Text { anchors.horizontalCenter: parent.horizontalCenter
                                   text: modelData.icon === "list" ? "▤"
                                                         : modelData.icon === "read" ? "▷"
                                                         : modelData.icon === "gear" ? "⚙"
                                                         : modelData.icon
                                   color: page.topFg; font.pixelSize: 15 }
                            Text { anchors.horizontalCenter: parent.horizontalCenter
                                   text: modelData.label; color: page.topFg; font.pixelSize: 11 }
                        }
                        MouseArea { anchors.fill: parent; onClicked: modelData.act() }
                    }
                }
            }
        }
    }

    // ---- 界面面板（对照 legado 新版 ReadStyleDialog） ----
    Rectangle {
        id: interfaceSheet
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        // 面板高度按屏幕比例给足：固定 340dp 时排版页放不下全部选项，
        // 底部「亮度」一行会被裁掉；内容仍超出时可在内容区上下滚动。
        height: Math.min(parent.height * 0.66, 430)
        visible: page.menuSheet === 1
        color: page.menuBg
        // 背景点击拦截：防止点中面板空白处时穿透到正文层关闭面板
        MouseArea { anchors.fill: parent; onClicked: { } }

        ColumnLayout {
            id: interfaceContent
            property int styleTab: 0
            anchors.fill: parent
            anchors.leftMargin: 16
            anchors.rightMargin: 16
            anchors.topMargin: 8
            anchors.bottomMargin: 8
            spacing: 4

            // 标签行：字重 | 字体 | 缩进 | 简/繁 | 边距 | 信息
            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: 34
                spacing: 4
                Repeater {
                    model: [
                        { label: "排版" },
                        { label: "字体" },
                        { label: "缩进" },
                        { label: "简繁" },
                        { label: "边距" },
                        { label: "信息" }
                    ]
                    Rectangle {
                        // 等分宽度：固定 62dp × 6 会超出 360dp 手机屏幕，
                        // 把右侧的「+」和数值一起挤出屏幕。
                        Layout.fillWidth: true
                        Layout.preferredHeight: 28
                        radius: 4
                        color: interfaceContent.styleTab === index ? uiPalette.primary : page.menuChip
                        Text { anchors.centerIn: parent; text: modelData.label
                               color: interfaceContent.styleTab === index ? "#FFFFFF" : page.menuFg
                               font.pixelSize: 11; elide: Text.ElideRight; width: parent.width - 6
                               horizontalAlignment: Text.AlignHCenter }
                        MouseArea { anchors.fill: parent; onClicked: interfaceContent.styleTab = index }
                    }
                }
                Item { Layout.fillWidth: true }
            }

            // 内容区随标签切换；超出面板高度时可上下滚动
            Flickable {
                id: styleFlick
                Layout.fillWidth: true
                Layout.fillHeight: true
                contentWidth: width
                contentHeight: styleStack.implicitHeight
                boundsBehavior: Flickable.StopAtBounds
                clip: true

                StackLayout {
                    id: styleStack
                    width: styleFlick.width
                    height: Math.max(implicitHeight, styleFlick.height)
                    currentIndex: interfaceContent.styleTab

                // ---- 排版主面板（始终显示核心滑条） ----
                ColumnLayout {
                    spacing: 0
                    // 字重
                    RowLayout {
                        Layout.fillWidth: true; spacing: 8
                        Text { text: "字重"; color: page.menuFgSub; font.pixelSize: 12; Layout.preferredWidth: 36 }
                        Repeater {
                            model: [{ label: "细", v: 2 }, { label: "中", v: 0 }, { label: "粗", v: 1 }]
                            Rectangle {
                                width: 34; height: 26; radius: 4
                                color: rc.textBold === modelData.v ? uiPalette.primary : page.menuChip
                                Text { anchors.centerIn: parent; text: modelData.label
                                       color: rc.textBold === modelData.v ? "#FFF" : page.menuFg; font.pixelSize: 12 }
                                MouseArea { anchors.fill: parent; onClicked: rc.textBold = modelData.v }
                            }
                        }
                        Item { Layout.fillWidth: true }
                    }
                    // 字号
                    TypesetSlider { label: "字号"; min: 12; max: 42; step: 1
                                    value: rc.textSize; onApplied: rc.textSize = v }
                    // 字距
                    TypesetSlider { label: "字距"; min: 0; max: 5; step: 0.1; decimals: 1
                                    value: rc.letterSpacing; onApplied: rc.letterSpacing = v }
                    // 行距
                    TypesetSlider { label: "行距"; min: 0; max: 30; step: 1
                                    value: rc.lineSpacingExtra; onApplied: rc.lineSpacingExtra = v }
                    // 段距
                    TypesetSlider { label: "段距"; min: 0; max: 40; step: 1
                                    value: rc.paragraphSpacing; onApplied: rc.paragraphSpacing = v }
                    // 缩进
                    RowLayout {
                        visible: interfaceContent.styleTab === 2 || interfaceContent.styleTab === 0
                        Layout.fillWidth: true; spacing: 8
                        Text { text: "缩进"; color: page.menuFgSub; font.pixelSize: 12; Layout.preferredWidth: 36 }
                        Repeater {
                            model: [0, 1, 2, 3, 4]
                            Rectangle {
                                width: 28; height: 26; radius: 4
                                color: rc.paragraphIndent === modelData ? uiPalette.primary : page.menuChip
                                Text { anchors.centerIn: parent; text: modelData
                                       color: rc.paragraphIndent === modelData ? "#FFF" : page.menuFg; font.pixelSize: 12 }
                                MouseArea { anchors.fill: parent; onClicked: rc.paragraphIndent = modelData }
                            }
                        }
                        Item { Layout.fillWidth: true }
                    }

                    // 翻页动画
                    ColumnLayout {
                        Layout.fillWidth: true; spacing: 4
                        Text { text: "翻页动画"; color: page.menuFgSub; font.pixelSize: 11 }
                        RowLayout {
                            Layout.fillWidth: true; spacing: 8
                            Repeater {
                                model: [
                                    { k: "cover", label: "覆盖" }, { k: "slide", label: "滑动" },
                                    { k: "simulate", label: "仿真" }, { k: "scroll", label: "滚动" },
                                    { k: "none", label: "无动画" }
                                ]
                                Rectangle {
                                    // 5 个动画选项等分宽度：固定 64dp × 5 会超出 360dp 屏幕，
                                    // 把右侧「无动画」和下面的亮度滑条一起挤出屏幕。
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 56
                                    Layout.preferredHeight: 30; radius: 4
                                    color: rc.pageAnim === modelData.k ? uiPalette.primary : page.menuChip
                                    Text { anchors.centerIn: parent; text: modelData.label
                                           color: rc.pageAnim === modelData.k ? "#FFF" : page.menuFg
                                           font.pixelSize: 12; elide: Text.ElideRight; width: parent.width - 4
                                           horizontalAlignment: Text.AlignHCenter }
                                    MouseArea { anchors.fill: parent; onClicked: rc.pageAnim = modelData.k }
                                }
                            }
                            Item { Layout.fillWidth: true }
                        }
                    }

                    // 主题预设圆块（对齐 legado：微信读书浅绿 + 预设1-5，各自带夜间配色）
                    ColumnLayout {
                        Layout.fillWidth: true; spacing: 6
                        Text { text: "文字颜色和背景（长按自定义）"; color: page.menuFgSub; font.pixelSize: 11 }
                        Flickable {
                            id: themeFlick
                            Layout.fillWidth: true
                            Layout.preferredHeight: 56
                            contentWidth: themeRow.implicitWidth
                            contentHeight: 56
                            clip: true
                            boundsBehavior: Flickable.StopAtBounds
                            flickableDirection: Flickable.HorizontalFlick
                            Row {
                                id: themeRow
                                spacing: 2
                            Repeater {
                                model: rc.presets
                                Item {
                                    width: 38; height: 46
                                    Column {
                                        anchors.centerIn: parent
                                        spacing: 2
                                        Rectangle {
                                            anchors.horizontalCenter: parent.horizontalCenter
                                            width: 34; height: 34; radius: 17
                                            color: modelData.bg
                                            border.color: rc.themeName === modelData.name && !rc.nightMode
                                                          ? uiPalette.accent : uiPalette.borderStrong
                                            border.width: rc.themeName === modelData.name && !rc.nightMode ? 3 : 1
                                            Text {
                                                anchors.centerIn: parent
                                                text: "A"
                                                color: modelData.text
                                                font.pixelSize: 15; font.bold: true
                                            }
                                            // 选中勾
                                            Rectangle {
                                                visible: rc.themeName === modelData.name && !rc.nightMode
                                                anchors.right: parent.right
                                                anchors.bottom: parent.bottom
                                                width: 12; height: 12; radius: 6
                                                color: uiPalette.accent
                                                GlyphIcon { anchors.centerIn: parent; name: "check"; size: 8; color: "#FFF" }
                                            }
                                        }
                                        Text {
                                            anchors.horizontalCenter: parent.horizontalCenter
                                            text: modelData.name === "微信读书" ? "微信" : modelData.name.replace("预设", "")
                                            color: rc.themeName === modelData.name && !rc.nightMode
                                                   ? uiPalette.accent : page.menuFgSub
                                            font.pixelSize: 9
                                        }
                                    }
                                    MouseArea {
                                        anchors.fill: parent
                                        onClicked: { rc.presetIndex = index; rc.nightMode = false }
                                    }
                                }
                            }
                            // 夜间圆块（用当前预设的夜间底色）
                            Item {
                                width: 38; height: 46
                                Column {
                                    anchors.centerIn: parent
                                    spacing: 2
                                    Rectangle {
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        width: 34; height: 34; radius: 17
                                        color: rc.presets.length > 0
                                               ? rc.presets[Math.max(0, Math.min(rc.presetIndex, rc.presets.length - 1))].nightBg
                                               : "#000000"
                                        border.color: rc.nightMode ? uiPalette.accent : uiPalette.borderStrong
                                        border.width: rc.nightMode ? 3 : 1
                                        Text {
                                            anchors.centerIn: parent
                                            text: "A"
                                            color: rc.presets.length > 0
                                                   ? rc.presets[Math.max(0, Math.min(rc.presetIndex, rc.presets.length - 1))].nightText
                                                   : "#ADADAD"
                                            font.pixelSize: 15; font.bold: true
                                        }
                                        Rectangle {
                                            visible: rc.nightMode
                                            anchors.right: parent.right
                                            anchors.bottom: parent.bottom
                                            width: 12; height: 12; radius: 6
                                            color: uiPalette.accent
                                            GlyphIcon { anchors.centerIn: parent; name: "check"; size: 8; color: "#FFF" }
                                        }
                                    }
                                    Text {
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        text: "夜间"; color: rc.nightMode ? uiPalette.accent : page.menuFgSub
                                        font.pixelSize: 9
                                    }
                                }
                                MouseArea { anchors.fill: parent; onClicked: rc.nightMode = true }
                            }
                            // 自定义背景图
                            Item {
                                width: 38; height: 46
                                Column {
                                    anchors.centerIn: parent
                                    spacing: 2
                                    Rectangle {
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        width: 34; height: 34; radius: 17
                                        color: page.menuChip
                                        border.color: rc.bgImage !== "" ? uiPalette.accent : uiPalette.borderStrong
                                        border.width: rc.bgImage !== "" ? 2 : 1
                                        Text { anchors.centerIn: parent; text: rc.bgImage !== "" ? "图" : "+"
                                               color: page.menuFg; font.pixelSize: 15 }
                                    }
                                    Text {
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        text: "背景图"; color: page.menuFgSub; font.pixelSize: 9
                                    }
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    onClicked: {
                                        if (rc.bgImage !== "") {
                                            rc.bgImage = ""
                                            app.setStatus("已恢复纯色背景")
                                        } else {
                                            imageDialog.open()
                                        }
                                    }
                                }
                            }
                        }
                    }
                    }

                    // 主题导入导出：单个 JSON 文件，含日/夜间配色与排版参数。
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        Text { text: "主题文件"; color: page.menuFgSub; font.pixelSize: 11 }
                        Item { Layout.fillWidth: true }
                        Rectangle {
                            width: 84; height: 28; radius: 4; color: page.menuChip
                            Text { anchors.centerIn: parent; text: "导入主题"; color: page.menuFg; font.pixelSize: 12 }
                            MouseArea { anchors.fill: parent; onClicked: themeDialog.open() }
                        }
                        Rectangle {
                            width: 84; height: 28; radius: 4; color: page.menuChip
                            Text { anchors.centerIn: parent; text: "导出主题"; color: page.menuFg; font.pixelSize: 12 }
                            MouseArea {
                                anchors.fill: parent
                                onClicked: {
                                    var ok = platform.shareText(rc.exportTheme(), "FuruiReader 主题")
                                    app.setStatus(ok ? "主题 JSON 已复制/分享" : "主题导出失败")
                                }
                            }
                        }
                    }

                    // 亮度
                    RowLayout {
                        Layout.fillWidth: true; spacing: 8
                        Text { text: "亮度"; color: page.menuFgSub; font.pixelSize: 12; Layout.preferredWidth: 36 }
                        Rectangle {
                            width: 76; height: 26; radius: 13
                            color: page.brightnessFollow ? uiPalette.primary : page.menuChip
                            Text { anchors.centerIn: parent; text: "跟随系统"
                                   color: page.brightnessFollow ? "#FFF" : page.menuFg; font.pixelSize: 11 }
                            MouseArea { anchors.fill: parent; onClicked: page.brightnessFollow = !page.brightnessFollow }
                        }
                        Slider {
                            Layout.fillWidth: true
                            from: 20; to: 100
                            value: app.brightness
                            enabled: !page.brightnessFollow
                            onMoved: app.brightness = value
                        }
                        Label { text: app.brightness + "%"; color: page.menuFg; font.pixelSize: 12; Layout.preferredWidth: 40 }
                    }
                    Item { Layout.preferredHeight: 8 }
                }

                // ---- 字体面板 ----
                ColumnLayout {
                    spacing: 4
                    RowLayout {
                        Layout.fillWidth: true
                        Text { text: "选择字体"; color: page.menuFg; font.pixelSize: 13 }
                        Item { Layout.fillWidth: true }
                        Rectangle {
                            width: 72; height: 28; radius: 4; color: page.menuChip
                            Text { anchors.centerIn: parent; text: "导入字体"; color: page.menuFg; font.pixelSize: 12 }
                            MouseArea {
                                anchors.fill: parent
                                onClicked: fontDialog.open()
                            }
                        }
                    }
                    // 字体按钮换行排布：字体列表变长时不会横向溢出屏幕。
                    Flow {
                        Layout.fillWidth: true
                        spacing: 6
                        Repeater {
                            model: rc.fontList
                            Rectangle {
                                width: 100; height: 30; radius: 4
                                color: rc.fontPath === modelData.path ? uiPalette.primary : page.menuChip
                                Text { anchors.centerIn: parent; text: modelData.name
                                       elide: Text.ElideRight; width: 92
                                       color: rc.fontPath === modelData.path ? "#FFF" : page.menuFg
                                       font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter }
                                MouseArea { anchors.fill: parent; onClicked: rc.fontPath = modelData.path }
                            }
                        }
                    }
                    Rectangle {
                        width: 100; height: 30; radius: 4; color: page.menuChip
                        visible: rc.fontPath !== ""
                        Text { anchors.centerIn: parent; text: "默认字体"; color: page.menuFg; font.pixelSize: 12 }
                        MouseArea { anchors.fill: parent; onClicked: rc.fontPath = "" }
                    }
                    Item { Layout.fillHeight: true }
                }

                // ---- 缩进面板 ----
                ColumnLayout {
                    spacing: 8
                    Text { text: "首行缩进（字符数）"; color: page.menuFg; font.pixelSize: 13 }
                    RowLayout {
                        Repeater {
                            model: [0, 1, 2, 3, 4]
                            Rectangle {
                                width: 34; height: 28; radius: 4
                                color: rc.paragraphIndent === modelData ? uiPalette.primary : page.menuChip
                                Text { anchors.centerIn: parent; text: modelData
                                       color: rc.paragraphIndent === modelData ? "#FFF" : page.menuFg }
                                MouseArea { anchors.fill: parent; onClicked: rc.paragraphIndent = modelData }
                            }
                        }
                        Item { Layout.fillWidth: true }
                    }
                    Item { Layout.fillHeight: true }
                }

                // ---- 简繁面板 ----
                ColumnLayout {
                    spacing: 8
                    Text { text: "简繁转换"; color: page.menuFg; font.pixelSize: 13 }
                    RowLayout {
                        Repeater {
                            model: [
                                { label: "关闭", v: 0 }, { label: "繁→简", v: 1 }, { label: "简→繁", v: 2 }
                            ]
                            Rectangle {
                                width: 72; height: 30; radius: 4
                                color: rc.convertMode === modelData.v ? uiPalette.primary : page.menuChip
                                Text { anchors.centerIn: parent; text: modelData.label
                                       color: rc.convertMode === modelData.v ? "#FFF" : page.menuFg; font.pixelSize: 12 }
                                MouseArea {
                                    anchors.fill: parent
                                    onClicked: {
                                        if (rc.convertMode !== modelData.v) {
                                            rc.convertMode = modelData.v
                                            app.refreshReadingContent()
                                        }
                                    }
                                }
                            }
                        }
                        Item { Layout.fillWidth: true }
                    }
                    Text { text: "基于 OpenCC 字级映射（3881 对），切换后当前章节立即重新应用"
                           color: page.menuFgSub; font.pixelSize: 11; wrapMode: Text.WrapAnywhere
                           Layout.fillWidth: true }
                    Item { Layout.fillHeight: true }
                }

                // ---- 边距面板 ----
                ColumnLayout {
                    spacing: 4
                    TypesetSlider { label: "左右边距"; min: 0; max: 80; step: 1
                                    value: rc.paddingH; onApplied: rc.paddingH = v }
                    TypesetSlider { label: "上边距"; min: 0; max: 120; step: 1
                                    value: rc.paddingT; onApplied: rc.paddingT = v }
                    TypesetSlider { label: "下边距"; min: 0; max: 120; step: 1
                                    value: rc.paddingB; onApplied: rc.paddingB = v }
                    RowLayout {
                        Text { text: "页眉分隔线"; color: page.menuFg; font.pixelSize: 12 }
                        Switch { checked: rc.showHeaderLine; onToggled: rc.showHeaderLine = checked }
                        Text { text: "页脚分隔线"; color: page.menuFg; font.pixelSize: 12 }
                        Switch { checked: rc.showFooterLine; onToggled: rc.showFooterLine = checked }
                        Item { Layout.fillWidth: true }
                    }
                    RowLayout {
                        Text { text: "页脚显示"; color: page.menuFg; font.pixelSize: 12 }
                        Repeater {
                            model: [
                                { label: "章节名", k: "chapter" }, { label: "页码/进度", k: "progress" },
                                { label: "电量", k: "battery" }
                            ]
                            Rectangle {
                                width: 50; height: 26; radius: 4
                                property bool on: {
                                    switch (modelData.k) {
                                    case "chapter": return rc.showFooterChapterName
                                    case "progress": return rc.showFooterProgress
                                    case "battery": return rc.showFooterBattery
                                    }
                                    return false
                                }
                                color: on ? uiPalette.primary : page.menuChip
                                Text { anchors.centerIn: parent; text: modelData.label
                                       color: parent.on ? "#FFF" : page.menuFg; font.pixelSize: 11 }
                                MouseArea {
                                    anchors.fill: parent
                                    onClicked: {
                                        switch (modelData.k) {
                                        case "chapter": rc.showFooterChapterName = !rc.showFooterChapterName; break
                                        case "progress": rc.showFooterProgress = !rc.showFooterProgress; break
                                        case "battery": rc.showFooterBattery = !rc.showFooterBattery; break
                                        }
                                    }
                                }
                            }
                        }
                        Item { Layout.fillWidth: true }
                    }
                    Item { Layout.fillHeight: true }
                }

                // ---- 信息面板 ----
                ColumnLayout {
                    spacing: 6
                    Label { text: "书名：" + app.currentBookName; color: page.menuFg; font.pixelSize: 13 }
                    Label { text: "章节：" + app.currentChapterTitle; color: page.menuFg; font.pixelSize: 13; elide: Text.ElideRight; Layout.fillWidth: true }
                    Label { text: "进度：第 " + (app.currentChapterIndex + 1) + " / " + app.chapterCount + " 章"; color: page.menuFg; font.pixelSize: 13 }
                    Label { text: "总页数：" + page.pageCount; color: page.menuFg; font.pixelSize: 13 }
                    Item { Layout.fillHeight: true }
                }
            }
            }
        }
    }

    // ---- 朗读面板（对照 legado ReadAloudDialog） ----
    Rectangle {
        id: aloudSheet
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: Math.min(page.height * 0.46, 360)
        visible: page.menuSheet === 2
        color: page.menuBg
        // 背景点击拦截：防止点中面板空白处时穿透到正文层关闭面板
        MouseArea { anchors.fill: parent; onClicked: { } }

        Flickable {
            id: aloudFlick
            anchors.fill: parent
            contentHeight: aloudCol.implicitHeight + 20
            clip: true
            boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: aloudCol
            x: 24
            y: 10
            width: aloudFlick.width - 48
            spacing: 8

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                // 引擎模式切换（对应 legado 系统/在线朗读）：auto 本机优先 / local 仅本机 / edge 仅在线
                Repeater {
                    model: [
                        { key: "auto",  name: "自动（本机优先）" },
                        { key: "local", name: "本机引擎" },
                        { key: "edge",  name: "在线语音" }
                    ]
                    delegate: Rectangle {
                        property bool active: app.tts.ttsMode === modelData.key
                        width: modeText.implicitWidth + 24; height: 28; radius: 6
                        color: active ? uiPalette.primary : "transparent"
                        border.color: active ? uiPalette.primary : uiPalette.border
                        Text { id: modeText; anchors.centerIn: parent; text: modelData.name
                               color: parent.active ? "#FFF" : page.menuFg; font.pixelSize: 12 }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: {
                                app.tts.stop()
                                app.tts.ttsMode = modelData.key
                            }
                        }
                    }
                }
                Item { Layout.fillWidth: true }
            }

            Text {
                text: {
                    if (!app.tts.localAvailable && !app.tts.edgeAvailable)
                        return "当前环境没有可用的 TTS 引擎"
                    if (app.tts.ttsMode === "edge")
                        return "在线引擎: Edge 神经语音（" + app.tts.edgeVoiceName() + "）"
                    if (app.tts.ttsMode === "local" && !app.tts.localAvailable)
                        return "本机无引擎，请改用在线语音"
                    return "朗读引擎: " + app.tts.engineName
                }
                color: page.menuFgSub; font.pixelSize: 12
                elide: Text.ElideRight; Layout.fillWidth: true
            }

            // 播放控制
            RowLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignHCenter
                spacing: 20
                Item {
                    width: 52; height: 52
                    Rectangle { anchors.centerIn: parent; width: 46; height: 46; radius: 23; color: page.menuChip
                                Text { anchors.centerIn: parent; text: "上段"; color: page.menuFg; font.pixelSize: 12 } }
                    MouseArea { anchors.fill: parent; onClicked: app.tts.prevParagraph() }
                }
                Item {
                    width: 52; height: 52
                    Rectangle { anchors.centerIn: parent; width: 46; height: 46; radius: 23
                                color: uiPalette.primary
                                Text { anchors.centerIn: parent
                                       text: app.tts.speaking ? "暂停" : "▶"
                                       color: "#FFF"; font.pixelSize: app.tts.speaking ? 12 : 17 } }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            if (app.tts.speaking) app.tts.pause()
                            else if (app.tts.paused) app.tts.resume()
                            else app.tts.speakParagraphs(app.chapterParagraphs(),
                                                         Math.max(0, page.currentParagraphOfPage()))
                        }
                    }
                }
                Item {
                    width: 52; height: 52
                    Rectangle { anchors.centerIn: parent; width: 46; height: 46; radius: 23; color: page.menuChip
                                Text { anchors.centerIn: parent; text: "下段"; color: page.menuFg; font.pixelSize: 12 } }
                    MouseArea { anchors.fill: parent; onClicked: app.tts.nextParagraph() }
                }
                Item {
                    width: 52; height: 52
                    Rectangle { anchors.centerIn: parent; width: 46; height: 46; radius: 23; color: page.menuChip
                                Text { anchors.centerIn: parent; text: "停止"; color: page.menuFg; font.pixelSize: 12 } }
                    MouseArea { anchors.fill: parent; onClicked: app.tts.stop() }
                }
            }

            // 语速
            RowLayout {
                Layout.fillWidth: true; spacing: 8
                Text { text: "语速"; color: page.menuFgSub; font.pixelSize: 12; Layout.preferredWidth: 36 }
                Slider {
                    Layout.fillWidth: true
                    from: 0.5; to: 2.5; stepSize: 0.1
                    value: app.tts.speed
                    onMoved: app.tts.speed = value
                }
                Label { text: app.tts.speed.toFixed(1) + "x"; color: page.menuFg; font.pixelSize: 12; Layout.preferredWidth: 40 }
            }

            // 定时关闭：窄屏自动换行，避免最右一颗被裁掉
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 4
                RowLayout {
                    Layout.fillWidth: true
                    Text { text: "定时"; color: page.menuFgSub; font.pixelSize: 12; Layout.preferredWidth: 36 }
                    Item { Layout.fillWidth: true }
                    Label { id: aloudTimerLabel; text: "关闭"; color: uiPalette.primary; font.pixelSize: 11 }
                }
                Flow {
                    Layout.fillWidth: true
                    spacing: 6
                    Repeater {
                        model: ["关闭", "10分钟", "20分钟", "30分钟", "60分钟"]
                        Rectangle {
                            width: 54; height: 26; radius: 4
                            color: aloudTimerLabel.text === modelData ? uiPalette.primary : page.menuChip
                            Text { anchors.centerIn: parent; text: modelData
                                   color: aloudTimerLabel.text === modelData ? "#FFF" : page.menuFg; font.pixelSize: 11 }
                            MouseArea {
                                anchors.fill: parent
                                onClicked: {
                                    aloudTimerLabel.text = modelData
                                    const minutes = modelData === "关闭" ? 0 : parseInt(modelData)
                                    if (minutes > 0) {
                                        aloudStopTimer.interval = minutes * 60000
                                        aloudStopTimer.restart()
                                        app.setStatus("朗读将在 " + minutes + " 分钟后停止")
                                    } else {
                                        aloudStopTimer.stop()
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        }
        Timer {
            id: aloudStopTimer
            interval: 60000; repeat: false
            onTriggered: { app.tts.stop(); app.setStatus("朗读定时结束") }
        }
    }

    function currentParagraphOfPage() {
        const pg = pages[pageIndex] || []
        for (let j = 0; j < pg.length; ++j)
            if (pg[j].p >= 0) return pg[j].p
        return 0
    }

    // ---- 设置面板（点击区域 / 音量键 / 自动翻页速度） ----
    Rectangle {
        id: settingSheet
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: Math.min(480, page.height * 0.86)
        visible: page.menuSheet === 3
        color: page.menuBg
        // 背景点击拦截：防止点中面板空白处时穿透到正文层关闭面板
        MouseArea { anchors.fill: parent; onClicked: { } }

        ColumnLayout {
            anchors.fill: parent
            anchors.leftMargin: 20
            anchors.rightMargin: 20
            anchors.topMargin: 10
            spacing: 6

            RowLayout {
                Layout.fillWidth: true
                Text { text: "阅读设置"; color: page.menuFg; font.pixelSize: 14; font.bold: true }
                Item { Layout.fillWidth: true }
            }
            RowLayout {
                Layout.fillWidth: true
                Text { text: "全面屏阅读"; color: page.menuFg; font.pixelSize: 13 }
                Label { text: "隐藏导航栏 / 应用外框"; color: page.menuFgSub; font.pixelSize: 11 }
                Item { Layout.fillWidth: true }
                Switch {
                    checked: rc.immersive
                    onToggled: {
                        rc.immersive = checked
                        rc.fullScreen = checked
                        platform.setImmersive(checked && page.visible)
                        platform.setStatusBarHidden(checked && page.visible)
                        page.syncStatusBar()
                        if (nav && nav.setWindowFullScreen)
                            nav.setWindowFullScreen(checked && page.visible)
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Text { text: "音量键翻页"; color: page.menuFg; font.pixelSize: 13 }
                Switch { checked: rc.volumeKeyPage; onToggled: rc.volumeKeyPage = checked }
                Item { Layout.fillWidth: true }
            }
            RowLayout {
                Layout.fillWidth: true
                Text { text: "屏幕方向"; color: page.menuFg; font.pixelSize: 13 }
                Item { Layout.fillWidth: true }
                ComboBox {
                    Layout.preferredWidth: 132
                    Layout.preferredHeight: 34
                    font.pixelSize: 12
                    model: ["跟随系统", "竖屏", "横屏", "自动旋转", "反向竖屏"]
                    currentIndex: rc.screenOrientation
                    onActivated: rc.screenOrientation = index
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Text { text: "保持亮屏"; color: page.menuFg; font.pixelSize: 13 }
                Item { Layout.fillWidth: true }
                ComboBox {
                    Layout.preferredWidth: 132
                    Layout.preferredHeight: 34
                    font.pixelSize: 12
                    model: ["默认", "1 分钟", "2 分钟", "3 分钟", "常亮"]
                    currentIndex: rc.keepLight
                    onActivated: rc.keepLight = index
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Text { text: "点击区域引导"; color: page.menuFg; font.pixelSize: 13 }
                Label { text: "首次进入自动显示"; color: page.menuFgSub; font.pixelSize: 11 }
                Item { Layout.fillWidth: true }
                Rectangle {
                    Layout.preferredWidth: 64; Layout.preferredHeight: 28; radius: 14; color: uiPalette.primary
                    Text { anchors.centerIn: parent; text: "查看"; color: "#FFF"; font.pixelSize: 12 }
                    MouseArea { anchors.fill: parent; onClicked: page.showGuide() }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Text { text: "自动翻页速度"; color: page.menuFg; font.pixelSize: 13 }
                Slider {
                    id: autoSpeedSlider
                    Layout.fillWidth: true
                    from: 1; to: 40; stepSize: 1
                    value: rc.autoReadSpeed
                    onMoved: rc.autoReadSpeed = value
                }
                Label { text: rc.autoReadSpeed; color: page.menuFg; Layout.preferredWidth: 30 }
            }
            Text { text: "点击区域设置（点击格子切换动作）"; color: page.menuFgSub; font.pixelSize: 12 }
            // 九宫格
            GridLayout {
                Layout.fillWidth: true
                columns: 3
                rows: 3
                columnSpacing: 4; rowSpacing: 4
                Repeater {
                    model: 9
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 44
                        color: page.menuChip
                        radius: 4
                        border.color: settingSheet.zoneActionEditing === index ? uiPalette.primary : "transparent"
                        border.width: settingSheet.zoneActionEditing === index ? 2 : 0
                        Text {
                            anchors.centerIn: parent
                            text: rc.actionNames()[rc.clickActions[index] + 1] || "无"
                            color: page.menuFg; font.pixelSize: 12
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: {
                                settingSheet.zoneActionEditing = index
                                zoneActionMenu.popup()
                            }
                        }
                    }
                }
            }
            property int zoneActionEditing: -1
            Menu {
                id: zoneActionMenu
                Repeater {
                    model: rc.actionNames()
                    MenuItem {
                        text: modelData
                        onTriggered: {
                            if (settingSheet.zoneActionEditing >= 0)
                                rc.setClickAction(settingSheet.zoneActionEditing, index - 1)
                        }
                    }
                }
            }
            Item { Layout.fillHeight: true }
        }
    }

    // ---- 长按选段 / 正文编辑（对应 legado TextSelectedDialog + 正文编辑） ----
    Dialog {
        id: selectDialog
        modal: true
        title: "选择文本"
        width: Math.min(560, page.width - 32)
        background: Rectangle {
            color: page.menuBg
            radius: 10
            border.color: page.menuChip
            border.width: 1
        }
        contentItem: ColumnLayout {
            spacing: 10
            TextArea {
                id: selArea
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(220, page.height * 0.32)
                readOnly: true
                selectByMouse: true
                persistentSelection: true
                wrapMode: TextEdit.WrapAnywhere
                color: page.menuFg
                font.pixelSize: 15
                background: Rectangle { color: page.menuChip; radius: 6 }
            }
            GridLayout {
                Layout.fillWidth: true
                columns: 3
                columnSpacing: 8
                rowSpacing: 8
                ActionChip {
                    label: "复制"; Layout.fillWidth: true
                    onClicked: {
                        const t = selArea.selectedText || selArea.text
                        selArea.copy()
                        page.selectParagraph = ""
                        selectDialog.close()
                        app.setStatus(t.length > 0 ? "已复制" : "没有选中文本")
                    }
                }
                ActionChip {
                    label: "分享"; Layout.fillWidth: true
                    onClicked: {
                        const t = selArea.selectedText || selArea.text
                        if (platform.shareText(t, app.currentBookName))
                            app.setStatus("已打开分享")
                        selectDialog.close()
                    }
                }
                ActionChip {
                    label: "查词"; Layout.fillWidth: true
                    onClicked: {
                        const t = (selArea.selectedText || selArea.text).trim()
                        if (t.length > 0)
                            platform.openExternal("https://www.baidu.com/s?wd="
                                                   + encodeURIComponent(t))
                        selectDialog.close()
                    }
                }
                ActionChip {
                    label: "本书搜索"; Layout.fillWidth: true
                    onClicked: {
                        page.pendingSearchText = (selArea.selectedText || selArea.text).trim()
                        selectDialog.close()
                        page.searchOpen = true
                    }
                }
                ActionChip {
                    label: "编辑本章"; Layout.fillWidth: true
                    onClicked: { selectDialog.close(); page.openEditor() }
                }
                ActionChip {
                    label: "关闭"; Layout.fillWidth: true
                    onClicked: selectDialog.close()
                }
            }
        }
        onOpened: {
            selArea.text = page.selectParagraph
            selArea.selectAll()
            selArea.forceActiveFocus()
        }
    }

    Dialog {
        id: editDialog
        modal: true
        title: "编辑正文 · " + app.currentChapterTitle
        width: Math.min(620, page.width - 24)
        background: Rectangle {
            color: page.menuBg
            radius: 10
            border.color: page.menuChip
            border.width: 1
        }
        contentItem: ColumnLayout {
            spacing: 10
            TextArea {
                id: editArea
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(420, page.height * 0.52)
                wrapMode: TextEdit.WrapAnywhere
                selectByMouse: true
                color: page.menuFg
                font.pixelSize: 15
                background: Rectangle { color: page.menuChip; radius: 6 }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Item { Layout.fillWidth: true }
                ActionChip {
                    label: "取消"; implicitWidth: 72
                    onClicked: editDialog.close()
                }
                ActionChip {
                    label: "保存"; implicitWidth: 72
                    onClicked: {
                        if (app.saveCurrentChapterContent(editArea.text)) {
                            editDialog.close()
                            page.repaginateTimer.restart()
                        }
                    }
                }
            }
        }
        onOpened: {
            editArea.text = app.currentRawContent()
            editArea.forceActiveFocus()
        }
        onClosed: page.editOpen = false
    }

    // ---- 全文搜索 ----
    Popup {
        id: searchPopup
        anchors.centerIn: parent
        width: Math.min(560, page.width - 40)
        height: Math.min(420, page.height - 80)
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        function runSearch() {
            if (searchField.text.trim().length === 0)
                return
            resultList.model = app.searchInBook(searchField.text.trim())
            resultList.searched = true
        }
        onOpened: {
            searchField.text = page.pendingSearchText || ""
            resultList.searched = false
            resultList.model = []
            if (searchField.text.length > 0)
                runSearch()
            page.pendingSearchText = ""
        }
        onClosed: page.searchOpen = false
        background: Rectangle { color: page.menuBg; radius: 8 }
        contentItem: ColumnLayout {
            spacing: 8
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                TextField {
                    id: searchField
                    Layout.fillWidth: true
                    // 与右侧按钮同高、同基线垂直居中
                    Layout.preferredHeight: 38
                    Layout.alignment: Qt.AlignVCenter
                    placeholderText: "搜索本书全文…"
                    color: page.menuFg
                    onAccepted: searchPopup.runSearch()
                }
                Rectangle {
                    Layout.preferredWidth: 64
                    Layout.preferredHeight: 38
                    Layout.alignment: Qt.AlignVCenter
                    radius: 4
                    color: uiPalette.primary
                    Text { anchors.centerIn: parent; text: "搜索"; color: "#FFF"; font.pixelSize: 13 }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: searchPopup.runSearch()
                    }
                }
            }
            ListView {
                id: resultList
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: []
                property bool searched: false
                delegate: ItemDelegate {
                    width: resultList.width
                    height: 56
                    contentItem: ColumnLayout {
                        spacing: 2
                        Label { text: modelData.title; color: uiPalette.primary; font.pixelSize: 12 }
                        Label { text: modelData.excerpt; color: page.menuFg; font.pixelSize: 12
                                elide: Text.ElideRight; Layout.fillWidth: true }
                    }
                    onClicked: {
                        page.searchOpen = false
                        app.loadChapter(modelData.chapterIndex)
                    }
                }
                Text {
                    anchors.centerIn: parent
                    width: resultList.width - 40
                    z: 2
                    visible: resultList.searched && resultList.count === 0
                    text: "没有找到「" + searchField.text.trim() + "」"
                    color: page.menuFgSub; font.pixelSize: 13
                    horizontalAlignment: Text.AlignHCenter
                }
            }
        }
    }

    // ---- 字体导入 ----
    FileDialog {
        id: fontDialog
        title: "选择字体文件 (ttf/otf)"
        nameFilters: ["字体文件 (*.ttf *.otf *.ttc)"]
        onAccepted: {
            var p = ""
            if (fontDialog.selectedFiles && fontDialog.selectedFiles.length > 0)
                p = fontDialog.selectedFiles[0].toString()
            else if (fontDialog.fileUrls && fontDialog.fileUrls.length > 0)
                p = fontDialog.fileUrls[0].toString()
            rc.importFont(p.replace("file:///", "").replace("file://", ""))
        }
    }

    // ---- 主题导入 ----
    FileDialog {
        id: themeDialog
        title: "选择主题 JSON 文件"
        nameFilters: ["主题文件 (*.json)", "所有文件 (*)"]
        onAccepted: {
            var p = ""
            if (themeDialog.selectedFiles && themeDialog.selectedFiles.length > 0)
                p = themeDialog.selectedFiles[0].toString()
            else if (themeDialog.fileUrls && themeDialog.fileUrls.length > 0)
                p = themeDialog.fileUrls[0].toString()
            p = p.replace(/^file:\/\/\//, "").replace(/^file:\/\//, "")
            app.setStatus(rc.importThemeFile(p) ? "主题已导入" : "主题导入失败：不是有效的主题文件")
        }
    }

    // ---- 背景图导入 ----
    FileDialog {
        id: imageDialog
        title: "选择背景图片"
        nameFilters: ["图片文件 (*.png *.jpg *.jpeg *.webp *.bmp)"]
        onAccepted: {
            var p = ""
            if (imageDialog.selectedFiles && imageDialog.selectedFiles.length > 0)
                p = imageDialog.selectedFiles[0].toString()
            else if (imageDialog.fileUrls && imageDialog.fileUrls.length > 0)
                p = imageDialog.fileUrls[0].toString()
            var norm = rc.normalizeBackgroundImage(p)
            if (norm !== "")
                rc.bgImage = norm
            else
                app.setStatus("背景图导入失败")
            app.setStatus("背景图已设置，再次点击图块可恢复纯色")
        }
    }

    // 换源候选弹窗（对应 legado ChangeBookSourceDialog）
    Popup {
        id: changeSourceDialog
        parent: Overlay.overlay
        width: Math.min(parent.width * 0.92, 520)
        height: Math.min(parent.height * 0.75, 640)
        anchors.centerIn: parent
        modal: true
        // 等待新书源加载时禁止点外部/按 Esc 关闭，避免后台换书而弹窗已消失。
        closePolicy: app.changeSourcePending
                      ? Popup.NoAutoClose
                      : Popup.CloseOnEscape | Popup.CloseOnPressOutside
        // 换源结果提示；换源成功后弹窗保持打开，方便解析效果不好时立刻换下一个源。
        property string csMessage: ""
        property bool csError: false
        background: Rectangle { color: page.menuBg; radius: 12 }
        // 重新打开时清掉上一次的结果提示。
        onOpened: { csMessage = ""; csError = false }
        // 关闭弹窗只退出换源过滤，候选列表保留，下次打开直接复用。
        onClosed: app.endChangeSourceSearch()
        // 等新书源目录 + 正文加载完成：失败保留候选让用户换下一个源；
        // 成功也不关闭（legado 的换源列表可以连续换），只在列表里标出当前源。
        Connections {
            target: app
            function onChangeSourceFinished(success, message) {
                if (!changeSourceDialog.visible)
                    return
                changeSourceDialog.csError = !success
                changeSourceDialog.csMessage = message
            }
        }
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 16
            spacing: 8
            RowLayout {
                Layout.fillWidth: true
                Label {
                    text: "换源 · " + app.currentBookName
                    color: page.menuFg; font.pixelSize: 16; font.bold: true
                    Layout.fillWidth: true
                }
                Text {
                    text: app.changeSourcePending ? "正在加载…"
                          : app.busy ? "搜索中…"
                          : app.searchResults.count + " 个候选"
                    color: page.menuFgSub; font.pixelSize: 12
                }
                Item {
                    width: 20; height: 20
                    visible: !app.changeSourcePending
                    GlyphIcon { anchors.centerIn: parent; name: "refresh"; size: 16; color: page.menuFg }
                    MouseArea {
                        anchors.fill: parent; anchors.margins: -8
                        onClicked: {
                            changeSourceDialog.csMessage = ""
                            app.searchForChangeSource(true)
                        }
                    }
                }
                Item {
                    width: 20; height: 20
                    GlyphIcon { anchors.centerIn: parent; name: "close"; size: 16; color: page.menuFg }
                    MouseArea { anchors.fill: parent; anchors.margins: -8; onClicked: changeSourceDialog.close() }
                }
            }
            Label {
                visible: changeSourceDialog.csMessage !== ""
                Layout.fillWidth: true
                text: changeSourceDialog.csMessage
                color: changeSourceDialog.csError ? "#E57373" : uiPalette.primary
                font.pixelSize: 12
                wrapMode: Text.Wrap
            }
            Label {
                visible: !app.busy && !app.changeSourcePending && app.searchResults.count === 0
                text: "没有其他书源提供这本书\n（可在书源页启用更多书源后重试）"
                color: page.menuFgSub; font.pixelSize: 13
                horizontalAlignment: Text.AlignHCenter
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: 32
            }
            ListView {
                id: csList
                Layout.fillWidth: true; Layout.fillHeight: true
                clip: true
                spacing: 8
                model: app.searchResults
                // 搜索结果是逐源追加的；增量插入 + 复用委托，滚动时不再反复重建整表。
                boundsBehavior: Flickable.StopAtBounds
                reuseItems: true
                cacheBuffer: 600
                delegate: Rectangle {
                    id: csItem
                    width: csList.width
                    height: 62
                    radius: 10
                    color: csMa.pressed ? page.menuFgSub : page.menuChip
                    border.color: page.menuChip
                    // 固定行高 + 轻量 Text，避免每个委托都跑一遍 ColumnLayout 布局。
                    Column {
                        anchors.left: parent.left
                        anchors.right: csBadge.left
                        anchors.leftMargin: 10
                        anchors.rightMargin: 10
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 4
                        Text {
                            width: parent.width
                            text: model.originName
                            color: page.menuFg; font.pixelSize: 14; font.bold: true
                            elide: Text.ElideRight
                        }
                        Text {
                            width: parent.width
                            text: (model.author || "佚名") + (model.latest ? " · 最新：" + model.latest : "")
                            color: page.menuFgSub; font.pixelSize: 12
                            elide: Text.ElideRight
                        }
                    }
                    Rectangle {
                        id: csBadge
                        anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter
                        anchors.rightMargin: 12
                        width: 44; height: 24; radius: 12
                        // 只把正在阅读的源标成「当前」；其他已入书架的同名源仍可换。
                        readonly property bool isCurrent: model.url === app.currentBookUrl
                        color: isCurrent ? uiPalette.primary : "transparent"
                        border.color: uiPalette.primary
                        Text {
                            anchors.centerIn: parent
                            text: app.changeSourcePending ? "…" : (isCurrent ? "当前" : "换源")
                            color: isCurrent ? "white" : uiPalette.primary
                            font.pixelSize: 11
                        }
                    }
                    MouseArea {
                        id: csMa
                        anchors.fill: parent
                        enabled: !app.changeSourcePending && model.url !== app.currentBookUrl
                        onClicked: {
                            // 弹窗全程保持打开：加载成功后可继续换下一个源。
                            changeSourceDialog.csMessage = ""
                            app.changeSource(index)
                        }
                    }
                }
            }
            // 等新源加载时挡住列表点击，避免连续切换导致状态错乱。
            Rectangle {
                parent: changeSourceDialog.contentItem
                anchors.fill: parent
                visible: app.changeSourcePending
                color: "#33000000"
                radius: 12
                Column {
                    anchors.centerIn: parent
                    spacing: 10
                    BusyIndicator {
                        anchors.horizontalCenter: parent.horizontalCenter
                        running: app.changeSourcePending; width: 36; height: 36
                    }
                    Text {
                        text: "正在加载新书源…"
                        color: page.menuFg; font.pixelSize: 13
                    }
                }
            }
        }
    }

    // ---- 首次点击区域引导（对照 legado ClickActionConfigDialog）----
    // 全屏半透明 3×3 区域，显示当前九宫格动作；点击任一区域会关闭引导并执行真实动作。
    Rectangle {
        id: guideOverlay
        anchors.fill: parent
        visible: page.guideVisible
        z: 60
        color: "#99343434"
        opacity: visible ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 150 } }
        // 拦截底层手势
        MouseArea { anchors.fill: parent; onClicked: { } }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 6
            spacing: 6

            // 标题栏（legado：半透明卡片 + 关闭图标）
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 42
                radius: 4
                color: "#99343434"
                border.color: "#22FFFFFF"
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 16
                    anchors.rightMargin: 8
                    Label {
                        text: "点击区域引导"
                        color: "#FFFFFF"
                        font.pixelSize: 15
                        Layout.fillWidth: true
                    }
                    Item {
                        Layout.preferredWidth: 40; Layout.preferredHeight: 40
                        GlyphIcon { anchors.centerIn: parent; name: "close"; size: 18; color: "#FFFFFF" }
                        MouseArea { anchors.fill: parent; onClicked: page.dismissGuide() }
                    }
                }
            }

            // 3×3 九宫格：标签与真实点击区域一一对应
            GridLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                columns: 3
                rows: 3
                columnSpacing: 6
                rowSpacing: 6
                Repeater {
                    model: 9
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        radius: 4
                        color: index === 4 ? "#B3343434" : "#99343434"
                        border.color: index === 4 ? "#55FFFFFF" : "#22FFFFFF"
                        border.width: 1
                        Column {
                            anchors.centerIn: parent
                            spacing: 6
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: page.actionIcon(rc.clickActions[index])
                                visible: text !== ""
                                height: visible ? implicitHeight : 0
                                color: "#FFFFFF"
                                font.pixelSize: 24
                            }
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: page.actionLabel(rc.clickActions[index])
                                color: "#FFFFFF"
                                font.pixelSize: 14
                            }
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: page.guideAction(rc.clickActions[index])
                        }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: 34
                Label {
                    text: "点击任意区域立即生效 · 仅首次显示"
                    color: "#CCFFFFFF"
                    font.pixelSize: 11
                    Layout.fillWidth: true
                }
                Rectangle {
                    Layout.preferredWidth: 76; Layout.preferredHeight: 30; radius: 15
                    color: "#E6FFFFFF"
                    Text { anchors.centerIn: parent; text: "知道了"; color: "#343434"; font.pixelSize: 13 }
                    MouseArea { anchors.fill: parent; onClicked: page.dismissGuide() }
                }
            }
        }
    }

    // 音频 / 图片书源：独立界面覆盖正文区
    Loader {
        id: mediaReader
        anchors.fill: parent
        active: app.currentBookType !== 0
        visible: active
        source: "MediaReader.qml"
        onLoaded: item.nav = page.nav
    }
    Connections {
        target: page
        function onNavChanged() { if (mediaReader.item) mediaReader.item.nav = page.nav }
    }

    readonly property color topFg: page.menuFg
    readonly property color topFgSub: page.menuFgSub
}
