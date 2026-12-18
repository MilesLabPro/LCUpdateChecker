#pragma once
#import "LCUCThemeSnapshot.h"

// ---------- 贴边与探头几何计算（文档 2.3 & 2.4） ----------
typedef struct {
    double offsetPt;
    double delayMs;
    double durationMs;
} LCUCThemeResolvedPeekMotion;

// Hash 缺省规则（用户已拍板方案 A）：
// 逐字段按 睡眠配置(仅睡眠时) -> 清醒配置 -> 默认值(固定 25pt 封顶于隐藏宽度 W*offsetRatio、0ms 延迟、200ms 移动) 回退；
// 绝不套用鲸鱼比例（0.096774 / 375ms / 125ms）。
static inline LCUCThemeResolvedPeekMotion LCUCThemeResolvePeekMotion(LCUCThemeSnapshot *snap,
                                                                     CGFloat canvasWidthPt,
                                                                     BOOL sleeping) {
    LCUCThemeResolvedPeekMotion m = {0, 0, 200.0};
    if (!snap || canvasWidthPt <= 0) return m;
    LCUCThemePeekSpec wake = snap.peekSpec;
    LCUCThemePeekSpec slp = snap.sleepPeekSpec;

    BOOL hasRatio = NO; double ratio = 0;
    if (sleeping && slp.hasOffsetRatio) { hasRatio = YES; ratio = slp.offsetRatio; }
    else if (wake.hasOffsetRatio) { hasRatio = YES; ratio = wake.offsetRatio; }

    double hiddenWidth = (double)canvasWidthPt * snap.miniOffsetRatio;
    if (hasRatio) {
        m.offsetPt = (double)canvasWidthPt * ratio;
    } else {
        m.offsetPt = 25.0; // 方案 A：Clawd PEEK_OFFSET 25pt
    }
    if (m.offsetPt > hiddenWidth) m.offsetPt = hiddenWidth; // 封顶于隐藏宽度，小尺寸不越过完全展开位置
    if (m.offsetPt < 0.0) m.offsetPt = 0.0;

    if (sleeping && slp.hasDelayMs) m.delayMs = slp.delayMs;
    else if (wake.hasDelayMs) m.delayMs = wake.delayMs;
    else m.delayMs = 0.0;

    if (sleeping && slp.hasDurationMs) m.durationMs = slp.durationMs;
    else if (wake.hasDurationMs) m.durationMs = wake.durationMs;
    else m.durationMs = 200.0;
    return m;
}

static inline CGFloat LCUCPixelAlign(CGFloat v, CGFloat scale) {
    if (scale <= 0.0) return v;
    return round(v * scale) / scale;
}

// 贴边基点中心 X：左边 L + W*(0.5 - r)，右边 R - W*(0.5 - r)
static inline CGFloat LCUCThemeMiniDockedCenterX(CGFloat leftEdge,
                                                 CGFloat rightEdge,
                                                 CGFloat canvasWidthPt,
                                                 double offsetRatio,
                                                 BOOL onLeft,
                                                 CGFloat screenScale) {
    CGFloat delta = canvasWidthPt * (CGFloat)(0.5 - offsetRatio);
    CGFloat raw = onLeft ? (leftEdge + delta) : (rightEdge - delta);
    return LCUCPixelAlign(raw, screenScale);
}

// 探头中心 X：左边 +d，右边 -d（每次从贴边基点绝对计算，无往返累积误差）
static inline CGFloat LCUCThemeMiniPeekCenterX(CGFloat leftEdge,
                                               CGFloat rightEdge,
                                               CGFloat canvasWidthPt,
                                               double offsetRatio,
                                               double peekOffsetPt,
                                               BOOL onLeft,
                                               CGFloat screenScale) {
    CGFloat delta = canvasWidthPt * (CGFloat)(0.5 - offsetRatio);
    CGFloat base = onLeft ? (leftEdge + delta) : (rightEdge - delta);
    CGFloat raw = onLeft ? (base + (CGFloat)peekOffsetPt) : (base - (CGFloat)peekOffsetPt);
    return LCUCPixelAlign(raw, screenScale);
}

// 普通展开态画布尺寸与角色中心对齐（文档 2.3）：
// 若文件 viewBox 与 960 基准不同（如鲸鱼根框 1169.8、Hash juggling 1504），按 viewBox/960 等比放大按钮画布，
// 使角色本体像素尺度与普通 idle (960x960) 保持一致，纵向锚点在展开/贴边切换时平滑限位。
static inline CGSize LCUCThemeCanvasSizeForViewBox(CGRect vb, CGFloat baseFloatSize, BOOL mini, CGRect miniVB) {
    CGFloat ref = mini ? (miniVB.size.width > 0 ? miniVB.size.width : 960.0) : 960.0;
    if (ref <= 0) ref = 960.0;
    CGFloat w = baseFloatSize * (vb.size.width / ref);
    CGFloat h = baseFloatSize * (vb.size.height / ref);
    // 安全上限防止超大异常 viewBox 撑满全屏
    CGFloat cap = baseFloatSize * 2.2;
    if (w > cap) { CGFloat k = cap / w; w = cap; h *= k; }
    if (h > cap) { CGFloat k = cap / h; h = cap; w *= k; }
    return CGSizeMake(MAX(16.0, w), MAX(16.0, h));
}

// 热区投影与窗口内补足（文档 2.3）：
// 左侧横坐标在 viewBox 坐标系内镜像一次：mirroredX = vb.width - relX - hb.width，
// 投影到按钮局部坐标后与窗口可见区求交，并向窗口内侧补足至少 44x44 pt 可触范围，不沿整条屏边外扩拦截宿主返回手势。
static inline CGRect LCUCThemeProjectHitRectInButton(CGRect buttonFrameInWindow,
                                                     CGRect windowBounds,
                                                     CGRect viewBox,
                                                     CGRect hitBox,
                                                     BOOL flipLeft,
                                                     CGFloat minTouchPt) {
    CGSize btnSize = buttonFrameInWindow.size;
    if (btnSize.width <= 0 || btnSize.height <= 0 || viewBox.size.width <= 0 || viewBox.size.height <= 0) {
        return CGRectMake(0, 0, btnSize.width, btnSize.height);
    }
    CGFloat relX = hitBox.origin.x - viewBox.origin.x;
    CGFloat relY = hitBox.origin.y - viewBox.origin.y;
    if (flipLeft) {
        relX = viewBox.size.width - relX - hitBox.size.width;
    }
    CGFloat sx = btnSize.width / viewBox.size.width;
    CGFloat sy = btnSize.height / viewBox.size.height;
    CGRect local = CGRectMake(relX * sx, relY * sy, hitBox.size.width * sx, hitBox.size.height * sy);
    CGRect inWin = CGRectOffset(local, buttonFrameInWindow.origin.x, buttonFrameInWindow.origin.y);
    CGRect vis = CGRectIntersection(inWin, windowBounds);
    if (CGRectIsNull(vis) || vis.size.width <= 0 || vis.size.height <= 0) {
        // 极端兜底：仅在按钮自身纵向范围内取屏边向内 44pt
        CGFloat y0 = MAX(windowBounds.origin.y, CGRectGetMidY(buttonFrameInWindow) - minTouchPt * 0.5);
        CGFloat x0 = (CGRectGetMidX(buttonFrameInWindow) < CGRectGetMidX(windowBounds))
                     ? windowBounds.origin.x : (CGRectGetMaxX(windowBounds) - minTouchPt);
        vis = CGRectMake(x0, y0, minTouchPt, minTouchPt);
    } else {
        // 向窗口内侧补足到 >= minTouchPt (44pt)
        if (vis.size.width < minTouchPt) {
            CGFloat need = minTouchPt - vis.size.width;
            BOOL atLeft = (CGRectGetMidX(buttonFrameInWindow) < CGRectGetMidX(windowBounds));
            if (atLeft) vis.size.width += need;
            else { vis.origin.x -= need; vis.size.width += need; }
        }
        if (vis.size.height < minTouchPt) {
            CGFloat need = minTouchPt - vis.size.height;
            vis.origin.y -= need * 0.5;
            vis.size.height += need;
        }
        // 严格裁在窗口边界内，纵向绝不超出按钮高度+12pt，避免整条屏幕边缘吞掉系统侧滑返回手势
        vis = CGRectIntersection(vis, windowBounds);
    }
    return CGRectOffset(vis, -buttonFrameInWindow.origin.x, -buttonFrameInWindow.origin.y);
}

// ---------- 镜像变体选择（文档 2.3） ----------
// 左侧先查 mirroredFiles，命中取变体；若已声明变体但尚未下载就绪，返回 fallback 待机图避免反字；
// 无论是否使用左侧变体，左侧一律对图像层水平翻转一次（imageMirrored = onLeft）。
static inline NSString *LCUCThemeResolveAssetFile(LCUCThemeSnapshot *snap,
                                                  NSString *origFile,
                                                  BOOL onLeft,
                                                  BOOL mini,
                                                  BOOL (^isFileReady)(NSString *fileName),
                                                  BOOL *outUsedFallback) {
    if (outUsedFallback) *outUsedFallback = NO;
    if (!snap || !origFile.length) return nil;
    NSString *candidate = origFile;
    BOOL hasDeclaredMirror = NO;
    if (onLeft && snap.mirroredFiles[origFile].length) {
        candidate = snap.mirroredFiles[origFile];
        hasDeclaredMirror = YES;
    }
    if (!isFileReady || isFileReady(candidate)) return candidate;
    // 已声明的文字变体未就绪，或目标非核心片段缺失 -> 回退同侧安全待机图
    if (outUsedFallback) *outUsedFallback = YES;
    NSString *safeOrig = [snap primaryFileForState:(mini ? @"mini-idle" : @"idle") mini:mini];
    if (!safeOrig.length) return hasDeclaredMirror ? nil : origFile;
    NSString *safeCand = (onLeft && snap.mirroredFiles[safeOrig].length) ? snap.mirroredFiles[safeOrig] : safeOrig;
    if (!isFileReady || isFileReady(safeCand)) return safeCand;
    return isFileReady(safeOrig) ? safeOrig : nil;
}
