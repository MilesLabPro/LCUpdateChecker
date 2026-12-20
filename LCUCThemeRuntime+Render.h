#pragma once
#import "LCUCThemeRuntime.h"

@implementation LCUCThemeRuntimeController (LCUCRenderAndGesture)

// ---------- 渲染决策落地 ----------
- (void)_applyDecision:(LCUCThemeDisplayDecision *)dec {
    UIButton *btn = _button;
    UIImageView *iv = _imageView;
    UIWindow *w = [self _hostWindow];
    if (!dec || !btn || !iv || !w) return;
    _lastDecision = dec;

    // 1. 仅对图像层水平翻转一次；按钮、角标、手势坐标系保持不变（文档 2.3）
    BOOL codex = [_activeStore.localEntry[@"codex"] boolValue];
    CGPoint offset = dec.canvasCenterOffsetPt;
    if (dec.imageMirrored && !codex) offset.x = -offset.x;
    CGAffineTransform imgTf = dec.imageMirrored && !codex ? CGAffineTransformMakeScale(-1.0, 1.0) : CGAffineTransformIdentity;
    if (!CGAffineTransformEqualToTransform(iv.transform, imgTf)) {
        iv.transform = imgTf;
    }

    // 2. 更新按钮画布尺寸与坐标（拖拽过程中位置由跟手 pan 直接控制）
    if (dec.positionStage != LCUCThemePosDragging) {
        CGSize targetSz = dec.canvasSizePt;
        CGRect targetBounds = CGRectMake(0, 0, targetSz.width, targetSz.height);
        CGFloat clampedY = [self _clampCenterY:btn.center.y forCanvasHeight:targetSz.height];
        CGPoint targetCenter = CGPointMake(dec.targetCenterX, clampedY);
        CGPoint imageCenter = CGPointMake(targetSz.width * 0.5 + offset.x, targetSz.height * 0.5 + offset.y);
        BOOL geometryChanged = !CGRectEqualToRect(btn.bounds, targetBounds) ||
                               !CGPointEqualToPoint(iv.center, imageCenter) ||
                               !CGPointEqualToPoint(btn.center, targetCenter) ||
                               !CGAffineTransformIsIdentity(btn.transform) ||
                               fabs(btn.alpha - dec.alpha) > 0.0001;
        void (^applyGeometry)(void) = ^{
            btn.transform = CGAffineTransformIdentity;
            btn.bounds = targetBounds;
            iv.bounds = targetBounds;
            iv.center = imageCenter;
            btn.center = targetCenter;
            btn.alpha = dec.alpha;
        };
        // The model layer already holds the destination while UIKit animates.
        // Reapplying an asset/checking refresh must not cancel that animation.
        BOOL reduceMotion = UIAccessibilityIsReduceMotionEnabled();
        if (geometryChanged && dec.animatePosition && dec.positionAnimDurationSec > 0.01 && !reduceMotion) {
            [UIView animateWithDuration:dec.positionAnimDurationSec
                                  delay:0
                                options:UIViewAnimationOptionBeginFromCurrentState |
                                        UIViewAnimationOptionAllowUserInteraction |
                                        UIViewAnimationOptionCurveEaseInOut
                             animations:applyGeometry completion:nil];
        } else if (geometryChanged) {
            [btn.layer removeAnimationForKey:@"position"];
            [btn.layer removeAnimationForKey:@"opacity"];
            [btn.layer removeAnimationForKey:@"bounds"];
            applyGeometry();
        }
    }

    // 3. 计算贴边/展开精准热区（至少 44x44 pt，裁在窗口内，避免整条屏幕边吞宿主手势）
    CGRect projectedFrame = CGRectMake(dec.targetCenterX - dec.canvasSizePt.width * 0.5,
                                       btn.center.y - dec.canvasSizePt.height * 0.5,
                                       dec.canvasSizePt.width,
                                       dec.canvasSizePt.height);
    CGRect imageFrame = CGRectOffset(projectedFrame, offset.x, offset.y);
    CGRect imageHit = LCUCThemeProjectHitRectInButton(imageFrame, w.bounds, dec.viewBox, dec.hitBox,
                                                       dec.onLeft && !codex, 44.0);
    _activeHitRectInButton = CGRectOffset(imageHit, offset.x, offset.y);

    // 4. 加载或按需下载目标动画片段（回调严格校验代次、主题版本、按钮实例）
    [self _ensureAndPlayAssetForDecision:dec];
    [self _refreshBadgesAndGlow];
    [self _scheduleNextDeadlineForDecision:dec];
}

- (void)_ensureAndPlayAssetForDecision:(LCUCThemeDisplayDecision *)dec {
    if (!_activeSnapshot) return;
    // 若原始文件（或左侧镜像变体）尚未下载，触发后台按需下载，就绪后核对代次刷新
    if (dec.usedFallbackAsset && dec.originalFile.length) {
        NSString *wantFile = (dec.onLeft && _activeSnapshot.mirroredFiles[dec.originalFile].length)
                             ? _activeSnapshot.mirroredFiles[dec.originalFile] : dec.originalFile;
        LCUCThemeSnapshot *snapshot = _activeSnapshot;
        NSUInteger generation = dec.generation;
        __weak UIButton *expectBtn = _button;
        __weak typeof(self) weakSelf = self;
        [LCUCSharedThemeStore() ensureAsset:wantFile snapshot:_activeSnapshot completion:^(BOOL ok, NSString *path) {
            __strong typeof(weakSelf) self = weakSelf;
            if (!ok || !self || !self->_isControllingButton || self->_button != expectBtn) return;
            if (self->_activeSnapshot != snapshot || self->_stateMachine.generation != generation) return;
            [self _applyDecision:[self->_stateMachine currentDecisionAtMs:LCUCNowMs()]];
        }];
    }

    if (!dec.actualFile.length) return;
    NSString *file = dec.actualFile;
    if ([_activeStore.localEntry[@"codex"] boolValue] && [dec.logicalState isEqual:@"drag"])
        file = LCUCCodexRowFile(dec.onLeft ? 2 : 1);
    if ([_currentClipFile isEqualToString:file] && _currentClip) {
        [self _ensureDisplayLinkRunning];
        return;
    }

    NSString *path = [LCUCSharedThemeStore() assetPathForFile:file
                                                      themeId:_activeSnapshot.themeId
                                                      version:_activeSnapshot.version];
    if (!path || ![NSFileManager.defaultManager fileExistsAtPath:path]) {
        NSString *expectTid = [dec.themeId copy];
        NSString *expectVer = [dec.themeVersion copy];
        NSUInteger expectGen = dec.generation;
        __weak UIButton *expectBtn = _button;
        __weak typeof(self) weakSelf = self;
        [LCUCSharedThemeStore() ensureAsset:dec.actualFile snapshot:_activeSnapshot completion:^(BOOL ok, NSString *dlPath) {
            __strong typeof(weakSelf) self = weakSelf;
            if (!ok || !self || !self->_isControllingButton || self->_button != expectBtn) return;
            if (self->_stateMachine.generation != expectGen) return;
            if (![self->_activeSnapshot.themeId isEqualToString:expectTid] ||
                ![self->_activeSnapshot.version isEqualToString:expectVer]) return;
            [self _applyDecision:[self->_stateMachine currentDecisionAtMs:LCUCNowMs()]];
        }];
        return;
    }

    CGFloat scale = [self _hostWindow].screen.scale ?: UIScreen.mainScreen.scale;
    CGFloat maxPx = MAX(192.0, MIN(480.0, MAX(dec.canvasSizePt.width, dec.canvasSizePt.height) * scale));
    LCUCThemeRollingClip *clip = LCUCOpenThemeClip(path, file, maxPx);
    if (!clip) return;
    if (clip.totalDurationMs > 0) {
        _knownClipDurationsMs[dec.actualFile] = @(clip.totalDurationMs);
        if (dec.originalFile.length) _knownClipDurationsMs[dec.originalFile] = @(clip.totalDurationMs);
    }

    _currentClip = clip;
    _currentClipFile = [file copy];
    _currentClipStartMs = LCUCNowMs();
    _currentFrameIdx = 0;
    _currentClipIsOneShot = ([dec.logicalState isEqualToString:@"mini-enter"] ||
                             [dec.logicalState isEqualToString:@"mini-enter-sleep"] ||
                             [dec.logicalState isEqualToString:@"mini-peek"] ||
                             [dec.logicalState isEqualToString:@"yawning"] ||
                             [dec.logicalState isEqualToString:@"collapsing"] ||
                             [dec.logicalState isEqualToString:@"waking"]);

    CGImageRef first = [clip copyFrameCGImageAtIndex:0];
    if (first) {
        _imageView.image = [UIImage imageWithCGImage:first];
        CGImageRelease(first);
    }
    [clip prefetchWindowFromIndex:0 windowSize:4];
    [self _ensureDisplayLinkRunning];
}

- (void)suspendForSettings {
    // 设置打开：贴边主题动画/状态机全停，不与列表滚动抢主线程
    _suspendedForSettings = YES;
    _frameLink.paused = YES;
    [_deadlineTimer invalidate]; _deadlineTimer = nil;
}
- (void)resumeAfterSettings {
    if (!_suspendedForSettings) return;
    _suspendedForSettings = NO;
    if (!_isControllingButton || !_stateMachine) return;
    _currentClipStartMs = LCUCNowMs(); // 从当前帧续播，不跳帧追赶
    _frameLink.paused = NO;
    [self _applyDecision:[_stateMachine advanceToMs:LCUCNowMs()]]; // 消费设置期间过期过渡，防冻在靠边帧
}
- (void)_ensureDisplayLinkRunning {
    if (_suspendedForSettings) return;
    if (!_currentClip || _currentClip.frameCount <= 1) {
        [_frameLink invalidate]; _frameLink = nil;
        return;
    }
    if (_frameLink) return;
    _frameLink = [CADisplayLink displayLinkWithTarget:self selector:@selector(_onDisplayLink:)];
    if (@available(iOS 15.0, *)) {
        _frameLink.preferredFrameRateRange = CAFrameRateRangeMake(12, 30, 24);
    } else {
        _frameLink.preferredFramesPerSecond = 24;
    }
    [_frameLink addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
}

- (void)_onDisplayLink:(CADisplayLink *)link {
    if (_suspendedForSettings || !_isControllingButton || !_currentClip || !_imageView) return;
    double elapsed = LCUCNowMs() - _currentClipStartMs;
    BOOL fin = NO;
    NSUInteger idx = [_currentClip frameIndexForElapsedMs:elapsed loop:!_currentClipIsOneShot didFinishOneShot:&fin];
    if (idx != _currentFrameIdx) {
        _currentFrameIdx = idx;
        CGImageRef cg = [_currentClip copyFrameCGImageAtIndex:idx];
        if (cg) {
            _imageView.image = [UIImage imageWithCGImage:cg];
            CGImageRelease(cg);
        }
        [_currentClip prefetchWindowFromIndex:idx windowSize:4];
    }
}

- (void)_scheduleNextDeadlineForDecision:(LCUCThemeDisplayDecision *)dec {
    [_deadlineTimer invalidate]; _deadlineTimer = nil;
    if (_suspendedForSettings) return;
    if (!dec || dec.nextDeadlineMs <= 0.0) return;
    double waitSec = MAX(0.01, (dec.nextDeadlineMs - LCUCNowMs()) / 1000.0);
    NSUInteger expectGen = dec.generation;
    __weak typeof(self) weakSelf = self;
    _deadlineTimer = [NSTimer timerWithTimeInterval:waitSec repeats:NO block:^(NSTimer *t) {
        __strong typeof(weakSelf) self = weakSelf;
        if (!self || !self->_isControllingButton || !self->_stateMachine) return;
        if (self->_stateMachine.generation != expectGen) return;
        [self _applyDecision:[self->_stateMachine advanceToMs:LCUCNowMs()]];
    }];
    [NSRunLoop.mainRunLoop addTimer:_deadlineTimer forMode:NSRunLoopCommonModes];
}

// ---------- 手势与交互实现（文档 2.2） ----------
- (void)handleTapReaction:(NSString *)name openSettings:(dispatch_block_t)openSettings {
    if (!_isControllingButton || !_stateMachine) return;
    BOOL open = NO;
    double now = LCUCNowMs();
    LCUCThemeDisplayDecision *decision = [_stateMachine tapAtMs:now didOpenSettings:&open];
    if (!open) {
        [self _applyDecision:decision];
        return;
    }
    [self _applyDecision:decision]; // 靠边点按展开动画与开设置同时进行，不吞点击
    // 点卡通立即开设置：先开设置，反应片段后台/下一 runloop 再播。
    // 旧版先同步开片段（逐帧读属性）再开设置，主线程被挡=点卡通慢一拍。
    openSettings();
    dispatch_async(dispatch_get_main_queue(), ^{
        if (self->_suspendedForSettings) return; // 设置已开，不播反应片段抢主线程
        if (!self->_isControllingButton || !self->_stateMachine) return;
        [self->_stateMachine playReaction:name];
        [self _applyDecision:[self->_stateMachine currentDecisionAtMs:LCUCNowMs()]];
    });
}

- (void)handleHoldPressBegan {
    if (!_isControllingButton || !_stateMachine) return;
    [self _applyDecision:[_stateMachine beginHoldPeekAtMs:LCUCNowMs()]];
}

- (void)handleHoldPressEnded {
    if (!_isControllingButton || !_stateMachine) return;
    [self _applyDecision:[_stateMachine endHoldPeekAtMs:LCUCNowMs()]];
}

- (void)handlePan:(UIPanGestureRecognizer *)gr
         inWindow:(UIWindow *)w
      clampYBlock:(CGFloat (^)(CGFloat y, CGFloat h))clampY {
    UIButton *v = _button;
    if (!_isControllingButton || !_stateMachine || !v || !w) return;
    double now = LCUCNowMs();
    if (gr.state == UIGestureRecognizerStateBegan) {
        // 中途拖动从屏幕当前 presentationLayer 呈现位置接手，防止跳到动画终点（文档 2.2）
        CALayer *pres = v.layer.presentationLayer;
        CGPoint curCenter = pres ? pres.position : v.center;
        [v.layer removeAllAnimations];
        v.center = curCenter;
        v.alpha = 1.0;
        _dragStartCenter = curCenter;
        LCUCThemeDisplayDecision *dec = [_stateMachine beginDragOnLeft:(curCenter.x < w.bounds.size.width * 0.5) nowMs:now];
        [self _applyDecision:dec];
    } else if (gr.state == UIGestureRecognizerStateChanged) {
        CGPoint t = [gr translationInView:w];
        v.center = CGPointMake(MIN(MAX(_dragStartCenter.x + t.x, 10.0), w.bounds.size.width - 10.0),
                               MIN(MAX(_dragStartCenter.y + t.y, 50.0), w.bounds.size.height - 50.0));
        BOOL curLeft = (v.center.x < w.bounds.size.width * 0.5);
        if (_imageView) {
            CGAffineTransform tf = curLeft ? CGAffineTransformMakeScale(-1.0, 1.0) : CGAffineTransformIdentity;
            if (!CGAffineTransformEqualToTransform(_imageView.transform, tf)) _imageView.transform = tf;
        }
    } else if (gr.state == UIGestureRecognizerStateEnded || gr.state == UIGestureRecognizerStateCancelled || gr.state == UIGestureRecognizerStateFailed) {
        CGPoint vel = [gr velocityInView:w];
        // 自由落点：按甩动方向预测中心，只有贴近左右侧边才收起，其它位置停住
        CGFloat projected = MIN(MAX(v.center.x + vel.x * 0.18, 10.0), w.bounds.size.width - 10.0);
        BOOL toLeft = (projected < w.bounds.size.width * 0.5);
        CGFloat size = _lastDecision ? _lastDecision.canvasSizePt.width : v.bounds.size.width;
        CGFloat edgeZone = round(size * 0.25) + 30.0; // 参考 clawd：窗宽 25% + 30pt 容差
        CGFloat leftGap = projected - size * 0.5;                  // 窗口左边距屏边距离
        CGFloat rightGap = w.bounds.size.width - (projected + size * 0.5); // 窗口右边距屏边距离
        BOOL nearEdge = (leftGap <= edgeZone) || (rightGap <= edgeZone);
        LCUCThemeDisplayDecision *dec = [_stateMachine endDragAtCenterX:projected nearEdge:nearEdge nowMs:now];
        CGFloat targetY = clampY ? clampY(v.center.y, dec.canvasSizePt.height)
                                 : [self _clampCenterY:v.center.y forCanvasHeight:dec.canvasSizePt.height];
        CGPoint target = CGPointMake(dec.targetCenterX, targetY);
        CGFloat dist = MAX(fabs(target.x - v.center.x), 1.0);
        CGFloat springVel = MIN(MAX(fabs(vel.x) / dist, 0.0), 2.0);
        [UIView animateWithDuration:0.42
                              delay:0
             usingSpringWithDamping:0.78
              initialSpringVelocity:springVel
                            options:UIViewAnimationOptionBeginFromCurrentState | UIViewAnimationOptionCurveEaseOut
                         animations:^{
            v.center = target;
            v.transform = CGAffineTransformIdentity;
            v.alpha = 1.0;
        } completion:nil];
        [UD() setObject:NSStringFromCGPoint(target) forKey:@"LCUC.floatPos"];
        [LCUCSharedThemeStore() prefetchForSnapshot:_activeSnapshot onLeft:toLeft];
        [self _applyDecision:dec];
    }
}

- (void)handleDidEnterBackground {
    [_deadlineTimer invalidate]; _deadlineTimer = nil;
    [_frameLink invalidate]; _frameLink = nil;
    if (_currentClip) [_currentClip purgeNonCurrentFramesExceptIndex:_currentFrameIdx];
    if (_isControllingButton && _stateMachine) {
        _lastDecision = [_stateMachine enterBackgroundAtMs:LCUCNowMs()];
    }
}

- (void)handleDidBecomeActiveWithChecking:(BOOL)checking {
    if (!_isControllingButton || !_stateMachine) return;
    [self _syncMachineWindowMetrics];
    LCUCThemeDisplayDecision *dec = [_stateMachine enterForegroundAtMs:LCUCNowMs() isChecking:checking];
    [self _applyDecision:dec];
}

@end
