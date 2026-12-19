#pragma once
#import "LCUCThemeStateMachine.h"

@implementation LCUCThemeStateMachine (LCUCTimeline)

- (double)_activityDelayMsFirst:(BOOL)first {
    if ([_activityFrequency isEqualToString:@"low"]) {
        return first ? 30000 + arc4random_uniform(15000) : 120000 + arc4random_uniform(60000);
    }
    if ([_activityFrequency isEqualToString:@"medium"]) {
        return first ? 20000 + arc4random_uniform(10000) : 60000 + arc4random_uniform(40000);
    }
    return first ? 12000 + arc4random_uniform(6000) : 30000 + arc4random_uniform(20000);
}

- (void)_updateIdleVisualAtMs:(double)nowMs {
    BOOL docked = _positionStage == LCUCThemePosDocked;
    if (_inBackground || _taskKind != LCUCThemeTaskIdle || _sleepStage != LCUCThemeSleepAwake ||
        (!docked && _positionStage != LCUCThemePosExpanded)) return;
    if (docked && _periodicPeekEnabled && !_periodicPeekAtMs) [self _schedulePeriodicPeekFromMs:nowMs];
    if (_reactionDurationMs > 0 && !_visualEndMs) {
        _lastInteractMs = nowMs;
        _visualEndMs = nowMs + _reactionDurationMs;
        [self _scheduleDockFromMs:nowMs];
        if (_dockDeadlineMs > 0) _dockDeadlineMs = fmax(_dockDeadlineMs, _visualEndMs);
    }
    if (_visualEndMs > nowMs) return;
    if (_visualFile) {
        BOOL reaction = _reactionDurationMs > 0;
        [self _bumpGeneration];
        _activityAtMs = nowMs + [self _activityDelayMsFirst:reaction];
    }
    NSArray *states = docked ? _snapshot.miniActivityStates : _snapshot.activityStates;
    if (!states.count) return;
    if (!_activityAtMs) _activityAtMs = nowMs + [self _activityDelayMsFirst:YES];
    if (nowMs < _activityAtMs) return;

    NSString *state = states[arc4random_uniform((uint32_t)states.count)];
    NSArray *files = (docked ? _snapshot.miniStates : _snapshot.states)[state];
    [self _bumpGeneration];
    _visualFile = files[arc4random_uniform((uint32_t)files.count)];
    double base = (docked ? _snapshot.miniAutoReturnMs : _snapshot.autoReturnMs)[state].doubleValue;
    double duration = round((base > 0 ? base : 3000) * (0.85 + arc4random_uniform(3000) / 10000.0));
    _visualEndMs = nowMs + fmin(8000, fmax(2000, duration));
}

// ---------- 业务与生命周期事件 ----------
- (LCUCThemeDisplayDecision *)setChecking:(BOOL)checking nowMs:(double)nowMs {
    if (checking) {
        if (_taskKind != LCUCThemeTaskChecking) {
            [self _bumpGeneration];
            _taskKind = LCUCThemeTaskChecking;
            _minDisplayUntilMs = 0;
            _autoReturnAtMs = 0;
            // 启动检测前取消睡眠和探头（文档 2.2）
            [self _wakeIfSleepingAtMs:nowMs playWake:NO];
            if (_holdingPeek || _periodicPeekActive ||
                _positionStage == LCUCThemePosPeekWaitingMove ||
                _positionStage == LCUCThemePosPeekingOut ||
                _positionStage == LCUCThemePosPeekHolding) {
                _holdingPeek = NO;
                [self _cancelPeekTimers];
                if ([self _isMiniPosition]) _positionStage = LCUCThemePosDocked;
            }
            _lastInteractMs = nowMs;
        }
    } else {
        if (_taskKind == LCUCThemeTaskChecking) {
            [self _bumpGeneration];
            _taskKind = LCUCThemeTaskIdle;
            [self _consumePendingBatchIfReadyAtMs:nowMs];
        }
    }
    return [self currentDecisionAtMs:nowMs];
}

- (LCUCThemeDisplayDecision *)noteCheckBatch:(NSUInteger)batchId
                               hasNewUpdates:(BOOL)hasNewUpdates
                                    hadError:(BOOL)hadError
                               stillChecking:(BOOL)stillChecking
                                       nowMs:(double)nowMs {
    if (batchId != 0 && batchId == _lastConsumedBatchId) {
        return [self currentDecisionAtMs:nowMs]; // 同一批次绝不重复反馈
    }
    _hasPendingBatch = YES;
    _pendingBatchId = batchId;
    _pendingHasNew = hasNewUpdates;
    _pendingHadError = hadError;
    if (!stillChecking) {
        if (_taskKind == LCUCThemeTaskChecking) _taskKind = LCUCThemeTaskIdle;
        [self _consumePendingBatchIfReadyAtMs:nowMs];
    }
    return [self currentDecisionAtMs:nowMs];
}

- (LCUCThemeDisplayDecision *)enterBackgroundAtMs:(double)nowMs {
    [self _bumpGeneration];
    _inBackground = YES;
    _holdingPeek = NO;
    [self _cancelPeekTimers];
    _dockDeadlineMs = 0;
    if (_positionStage == LCUCThemePosDragging || _positionStage == LCUCThemePosExpanding) {
        _positionStage = LCUCThemePosExpanded;
    } else if ([self _isMiniPosition] || _positionStage == LCUCThemePosCrabwalk) {
        _positionStage = LCUCThemePosDocked;
    }
    return [self currentDecisionAtMs:nowMs];
}

- (LCUCThemeDisplayDecision *)enterForegroundAtMs:(double)nowMs isChecking:(BOOL)checking {
    [self _bumpGeneration];
    _inBackground = NO;
    // 回前台不补播过期探头，重读当前任务与计时
    if (checking) {
        _taskKind = LCUCThemeTaskChecking;
        [self _wakeIfSleepingAtMs:nowMs playWake:NO];
    } else if (_taskKind == LCUCThemeTaskChecking) {
        _taskKind = LCUCThemeTaskIdle;
    }
    [self _consumePendingBatchIfReadyAtMs:nowMs];
    if (_positionStage == LCUCThemePosExpanded) {
        _lastInteractMs = nowMs;
        [self _scheduleDockFromMs:nowMs];
    } else if (_positionStage == LCUCThemePosDocked) {
        [self _schedulePeriodicPeekFromMs:nowMs];
    }
    return [self currentDecisionAtMs:nowMs];
}

// ---------- 可控时间推进（advanceToMs） ----------
- (LCUCThemeDisplayDecision *)advanceToMs:(double)nowMs {
    if (_inBackground) return [self currentDecisionAtMs:nowMs];

    // 1. 位置过渡推进
    if (_positionStage == LCUCThemePosExpanding && _stageMoveEndMs > 0 && nowMs >= _stageMoveEndMs) {
        [self _bumpGeneration];
        _stageMoveStartMs = _stageMoveEndMs = 0;
        _positionStage = LCUCThemePosExpanded;
        [self _scheduleDockFromMs:nowMs];
        [self _consumePendingBatchIfReadyAtMs:nowMs];
    }
    if (_positionStage == LCUCThemePosCrabwalk && _clipEndMs > 0 && nowMs >= _clipEndMs) {
        [self _bumpGeneration];
        _clipEndMs = 0;
        [self _startMiniEnterClipAtMs:nowMs];
    }
    if (_positionStage == LCUCThemePosEnteringMini && _clipEndMs > 0 && nowMs >= _clipEndMs) {
        [self _bumpGeneration];
        _clipEndMs = 0;
        _stageMoveEndMs = 0;
        _positionStage = LCUCThemePosDocked;
        [self _consumePendingBatchIfReadyAtMs:nowMs];
        [self _schedulePeriodicPeekFromMs:nowMs];
    }
    if (_positionStage == LCUCThemePosPeekWaitingMove && _stageMoveStartMs > 0 && nowMs >= _stageMoveStartMs) {
        if (_holdingPeek || _periodicPeekActive) {
            [self _bumpGeneration];
            _positionStage = (_stageMoveEndMs > nowMs) ? LCUCThemePosPeekingOut : LCUCThemePosPeekHolding;
        }
    }
    if (_positionStage == LCUCThemePosPeekingOut && _stageMoveEndMs > 0 && nowMs >= _stageMoveEndMs) {
        if (_holdingPeek || _periodicPeekActive) {
            [self _bumpGeneration];
            _positionStage = LCUCThemePosPeekHolding;
        }
    }
    // 探头动作片段一轮到期（如鲸鱼 1292ms 切 mini-peek-hold，Hash 无 hold 回 mini-idle 但保持探出坐标）
    if ((_positionStage == LCUCThemePosPeekWaitingMove ||
         _positionStage == LCUCThemePosPeekingOut ||
         _positionStage == LCUCThemePosPeekHolding) &&
        !_peekClipFinished && _clipEndMs > 0 && nowMs >= _clipEndMs) {
        [self _bumpGeneration];
        _peekClipFinished = YES;
        _clipEndMs = 0;
        if (_periodicPeekActive && !_holdingPeek) {
            return [self endHoldPeekAtMs:nowMs];
        }
    }
    if (_positionStage == LCUCThemePosPeekingBack && _stageMoveEndMs > 0 && nowMs >= _stageMoveEndMs) {
        [self _bumpGeneration];
        _activityAtMs = _activityAfterPeekMs;
        _activityAfterPeekMs = 0;
        _stageMoveStartMs = 0;
        _stageMoveEndMs = 0;
        _positionStage = LCUCThemePosDocked;
        [self _consumePendingBatchIfReadyAtMs:nowMs];
        [self _schedulePeriodicPeekFromMs:nowMs];
    }

    // 2. 一次性结果反馈到期回落（同时遵守 minDisplay 与 autoReturn）
    if ((_taskKind == LCUCThemeTaskResultNewUpdate ||
         _taskKind == LCUCThemeTaskResultNoUpdate ||
         _taskKind == LCUCThemeTaskResultError) &&
        _autoReturnAtMs > 0 && nowMs >= _autoReturnAtMs &&
        (_minDisplayUntilMs <= 0 || nowMs >= _minDisplayUntilMs)) {
        [self _bumpGeneration];
        _taskKind = LCUCThemeTaskIdle;
        _minDisplayUntilMs = 0;
        _autoReturnAtMs = 0;
        _lastInteractMs = nowMs;
        if (_positionStage == LCUCThemePosDocked) [self _schedulePeriodicPeekFromMs:nowMs];
    }

    // 3. 挂起批次消费
    [self _consumePendingBatchIfReadyAtMs:nowMs];

    // 4. 自动靠边入边（关闭靠边时睡眠也不强制入边，文档 2.1）
    if (_positionStage == LCUCThemePosExpanded && _dockDelayMs > 0 && _dockDeadlineMs > 0 && nowMs >= _dockDeadlineMs) {
        _dockDeadlineMs = 0;
        return [self enterMiniNowAtMs:nowMs skipCrabwalk:YES];
    }

    // 5. 睡眠状态演进（20s 打盹，60s 无任务睡眠；普通模式按 sleepSequence 演进，mini 模式走 mini-enter-sleep -> mini-sleep）
    if (_taskKind == LCUCThemeTaskIdle && !_holdingPeek && !_periodicPeekActive && ![self _isInTransition]) {
        if (_sleepStage == LCUCThemeSleepWaking && _sleepStageEndMs > 0 && nowMs >= _sleepStageEndMs) {
            [self _bumpGeneration];
            _sleepStage = LCUCThemeSleepAwake;
            _sleepStageEndMs = 0;
        }
        double idleElapsed = nowMs - _lastInteractMs;
        if (![self _isMiniPosition]) {
            if (_sleepStage == LCUCThemeSleepAwake && _snapshot.mouseIdleTimeoutMs > 0 &&
                idleElapsed >= _snapshot.mouseIdleTimeoutMs) {
                if ([_snapshot primaryFileForState:@"yawning" mini:NO]) {
                    [self _bumpGeneration];
                    _sleepStage = LCUCThemeSleepYawning;
                    _sleepStageEndMs = nowMs + (_snapshot.yawnDurationMs > 0 ? _snapshot.yawnDurationMs : 5000.0);
                } else if ([_snapshot primaryFileForState:@"dozing" mini:NO]) {
                    [self _bumpGeneration];
                    _sleepStage = LCUCThemeSleepDozing;
                }
            } else if (_sleepStage == LCUCThemeSleepYawning && _sleepStageEndMs > 0 && nowMs >= _sleepStageEndMs) {
                [self _bumpGeneration];
                _sleepStage = LCUCThemeSleepDozing;
                _sleepStageEndMs = 0;
            } else if ((_sleepStage == LCUCThemeSleepDozing || _sleepStage == LCUCThemeSleepAwake) &&
                       _snapshot.mouseSleepTimeoutMs > 0 && idleElapsed >= _snapshot.mouseSleepTimeoutMs) {
                if ([_snapshot primaryFileForState:@"collapsing" mini:NO]) {
                    [self _bumpGeneration];
                    _sleepStage = LCUCThemeSleepCollapsing;
                    _sleepStageEndMs = nowMs + (_snapshot.collapseDurationMs > 0 ? _snapshot.collapseDurationMs : 5000.0);
                } else if ([_snapshot primaryFileForState:@"sleeping" mini:NO]) {
                    [self _bumpGeneration];
                    _sleepStage = LCUCThemeSleepSleeping;
                }
            } else if (_sleepStage == LCUCThemeSleepCollapsing && _sleepStageEndMs > 0 && nowMs >= _sleepStageEndMs) {
                [self _bumpGeneration];
                _sleepStage = LCUCThemeSleepSleeping;
                _sleepStageEndMs = 0;
            }
        } else if (_positionStage == LCUCThemePosDocked) {
            // 贴边态空闲满 mouseSleepTimeout (60s) 进入 mini-enter-sleep -> mini-sleep
            if (_sleepStage != LCUCThemeSleepSleeping && _snapshot.mouseSleepTimeoutMs > 0 &&
                idleElapsed >= _snapshot.mouseSleepTimeoutMs &&
                [_snapshot primaryFileForState:@"mini-sleep" mini:YES]) {
                [self _bumpGeneration];
                _sleepStage = LCUCThemeSleepSleeping;
                _periodicPeekAtMs = 0;
                NSString *es = [_snapshot primaryFileForState:@"mini-enter-sleep" mini:YES];
                if (es) {
                    _positionStage = LCUCThemePosEnteringMini;
                    _clipEndMs = nowMs + [self _clipOneShotDurationMsForFile:es fallbackMs:2000.0];
                }
            }
        }
    }

    // 6. 可选周期探头开关（默认关闭，仅空闲清醒贴边时触发）
    if (_periodicPeekEnabled && !_holdingPeek && !_periodicPeekActive &&
        _positionStage == LCUCThemePosDocked && _taskKind == LCUCThemeTaskIdle &&
        _sleepStage == LCUCThemeSleepAwake && _periodicPeekAtMs > 0 && nowMs >= _periodicPeekAtMs) {
        if (_visualFile || (_activityAtMs > 0 && _activityAtMs <= nowMs)) {
            [self _schedulePeriodicPeekFromMs:nowMs];
            return [self currentDecisionAtMs:nowMs];
        }
        _periodicPeekAtMs = 0;
        double nextActivity = _activityAtMs;
        double lastInteraction = _lastInteractMs;
        [self beginHoldPeekAtMs:nowMs];
        _activityAfterPeekMs = nextActivity;
        _lastInteractMs = lastInteraction;
        _holdingPeek = NO;
        _periodicPeekActive = YES;
        if (_clipEndMs <= 0) _clipEndMs = nowMs + 1800.0;
    }

    return [self currentDecisionAtMs:nowMs];
}

// ---------- 输出唯一显示决定 ----------
- (LCUCThemeDisplayDecision *)currentDecisionAtMs:(double)nowMs {
    [self _updateIdleVisualAtMs:nowMs];
    LCUCThemeDisplayDecision *d = [LCUCThemeDisplayDecision new];
    d.generation = _generation;
    d.themeId = _snapshot.themeId;
    d.themeVersion = _snapshot.version;
    d.positionStage = _positionStage;
    d.taskKind = _taskKind;
    d.sleepStage = _sleepStage;
    d.onLeft = _onLeft;
    d.imageMirrored = _onLeft; // 左侧始终仅对图像层水平翻转一次（文档 2.3）
    d.showErrorIndicator = _hasErrorHint;

    BOOL mini = [self _isMiniPosition];
    d.miniMode = mini;

    NSString *logical = nil;
    NSString *origFile = nil;

    if (_positionStage == LCUCThemePosDragging) {
        logical = @"drag";
        origFile = _snapshot.dragReactionFile ?: [_snapshot primaryFileForState:@"idle" mini:NO];
    } else if (_positionStage == LCUCThemePosCrabwalk) {
        logical = @"mini-crabwalk";
        origFile = [_snapshot primaryFileForState:@"mini-crabwalk" mini:YES] ?: [_snapshot primaryFileForState:@"idle" mini:NO];
    } else if (mini) {
        if (_positionStage == LCUCThemePosEnteringMini) {
            BOOL slp = (_sleepStage == LCUCThemeSleepSleeping);
            logical = (slp && [_snapshot primaryFileForState:@"mini-enter-sleep" mini:YES]) ? @"mini-enter-sleep" : @"mini-enter";
        } else if (_positionStage == LCUCThemePosPeekWaitingMove ||
                   _positionStage == LCUCThemePosPeekingOut ||
                   _positionStage == LCUCThemePosPeekHolding) {
            if (_peekWasSleeping) {
                if ([_snapshot primaryFileForState:@"mini-sleep-peek" mini:YES]) logical = @"mini-sleep-peek";
                else logical = @"mini-sleep"; // Hash 无 mini-sleep-peek：保持 mini-sleep 仅平移
            } else if (!_peekClipFinished) {
                logical = @"mini-peek";
            } else {
                // 探头动作一轮结束仍按住：鲸鱼切 mini-peek-hold，Hash 无 hold 回 mini-idle（位置继续保持探出）
                logical = [_snapshot primaryFileForState:@"mini-peek-hold" mini:YES] ? @"mini-peek-hold" : @"mini-idle";
            }
        } else if (_positionStage == LCUCThemePosPeekingBack) {
            logical = _peekWasSleeping ? @"mini-sleep" : @"mini-idle";
        } else {
            // Docked
            if (_taskKind == LCUCThemeTaskChecking) logical = @"mini-working";
            else if (_taskKind == LCUCThemeTaskResultNewUpdate || _taskKind == LCUCThemeTaskResultError) logical = @"mini-alert";
            else if (_taskKind == LCUCThemeTaskResultNoUpdate) logical = @"mini-happy";
            else if (_sleepStage == LCUCThemeSleepSleeping) logical = @"mini-sleep";
            else logical = @"mini-idle";
        }
        origFile = [_snapshot primaryFileForState:logical mini:YES];
        if (!origFile) {
            logical = @"mini-idle";
            origFile = [_snapshot primaryFileForState:@"mini-idle" mini:YES];
        }
    } else {
        // Expanded 普通展开态
        if (_taskKind == LCUCThemeTaskChecking) logical = @"working";
        else if (_taskKind == LCUCThemeTaskResultNewUpdate) logical = @"notification";
        else if (_taskKind == LCUCThemeTaskResultNoUpdate) logical = @"attention";
        else if (_taskKind == LCUCThemeTaskResultError) logical = @"error";
        else {
            switch (_sleepStage) {
                case LCUCThemeSleepYawning:    logical = @"yawning"; break;
                case LCUCThemeSleepDozing:     logical = @"dozing"; break;
                case LCUCThemeSleepCollapsing: logical = @"collapsing"; break;
                case LCUCThemeSleepSleeping:   logical = @"sleeping"; break;
                case LCUCThemeSleepWaking:     logical = @"waking"; break;
                default:                       logical = @"idle"; break;
            }
        }
        origFile = [_snapshot primaryFileForState:logical mini:NO];
        if (!origFile) {
            logical = @"idle";
            origFile = [_snapshot primaryFileForState:@"idle" mini:NO];
        }
    }

    BOOL usedFb = NO;
    NSString *restFile = origFile;
    if (_visualFile) origFile = _visualFile;
    NSString *actual = LCUCThemeResolveAssetFile(_snapshot, origFile, _onLeft, mini, self.assetReadyLookup, &usedFb);
    if (_visualFile && usedFb) {
        _requestedFile = _visualFile;
        _visualFile = nil;
        _visualEndMs = _reactionDurationMs = 0;
        _activityAtMs = nowMs + 4000;
        origFile = restFile;
    }
    if (!actual.length) actual = origFile;
    d.logicalState = logical;
    d.originalFile = _requestedFile ?: origFile;
    d.actualFile = actual;
    d.usedFallbackAsset = usedFb || _requestedFile != nil;
    _requestedFile = nil;

    // 视图框与画布尺寸（crabwalk 按 bus/roam 的文件框处理，mini 按 miniMode.viewBox 等比缩放）
    BOOL vbMini = mini; // crabwalk 在入边前，fileViewBoxes 中有 bus/roam 覆盖，会自动命中
    CGRect vb = [_snapshot resolvedViewBoxForOriginalFile:origFile actualFile:actual mini:vbMini];
    CGPoint centerOffset;
    CGSize canvasSz = LCUCThemeCanvasSizeForViewBox(vb, _floatSizePt, mini, _snapshot, actual, &centerOffset);
    d.canvasCenterOffsetPt = centerOffset;
    d.viewBox = vb;
    d.canvasSizePt = canvasSz;

    BOOL isSlp = (_sleepStage == LCUCThemeSleepSleeping || [logical containsString:@"sleep"]);
    d.hitBox = [_snapshot resolvedHitBoxForOriginalFile:origFile actualFile:actual isSleeping:isSlp];

    // 横向坐标与透明度
    if (mini) {
        CGFloat W = canvasSz.width;
        BOOL peekOut = (_positionStage == LCUCThemePosPeekingOut || _positionStage == LCUCThemePosPeekHolding);
        LCUCThemeResolvedPeekMotion motion = LCUCThemeResolvePeekMotion(_snapshot, W, _peekWasSleeping);
        if (peekOut) {
            d.targetCenterX = LCUCThemeMiniPeekCenterX(_leftEdge, _rightEdge, W, _snapshot.miniOffsetRatio,
                                                       motion.offsetPt, _onLeft, _screenScale);
            d.alpha = 1.0;
            d.animatePosition = (_positionStage == LCUCThemePosPeekingOut && _stageMoveEndMs > nowMs);
            d.positionAnimDurationSec = d.animatePosition ? ((_stageMoveEndMs - nowMs) / 1000.0) : 0.0;
        } else {
            d.targetCenterX = LCUCThemeMiniDockedCenterX(_leftEdge, _rightEdge, W, _snapshot.miniOffsetRatio,
                                                         _onLeft, _screenScale);
            d.alpha = (_positionStage == LCUCThemePosPeekWaitingMove) ? 1.0 : _dockAlpha;
            if (_positionStage == LCUCThemePosPeekingBack && _stageMoveEndMs > nowMs) {
                d.animatePosition = YES;
                d.positionAnimDurationSec = (_stageMoveEndMs - nowMs) / 1000.0;
            } else if (_positionStage == LCUCThemePosEnteringMini && _stageMoveEndMs > nowMs) {
                d.animatePosition = YES;
                d.positionAnimDurationSec = (_stageMoveEndMs - nowMs) / 1000.0;
            } else {
                d.animatePosition = NO;
                d.positionAnimDurationSec = 0.0;
            }
        }
    } else {
        CGFloat margin = 6.0;
        CGFloat halfW = canvasSz.width * 0.5;
        CGFloat rawX = _onLeft ? (_leftEdge + halfW + margin) : (_rightEdge - halfW - margin);
        if (_freeExpanded && _expandedCenterX > 0) rawX = _expandedCenterX;
        d.targetCenterX = LCUCPixelAlign(rawX, _screenScale);
        d.alpha = 1.0;
        d.animatePosition = (_positionStage == LCUCThemePosExpanding && _stageMoveEndMs > nowMs);
        d.positionAnimDurationSec = d.animatePosition ? ((_stageMoveEndMs - nowMs) / 1000.0) : 0.0;
    }

    // 计算最早的下一次截止时间（毫秒）
    double next = 0.0;
    #define LCUC_CONSIDER_DEADLINE(t) do { \
        if ((t) > nowMs && (next <= 0.0 || (t) < next)) next = (t); \
    } while(0)
    if (!_inBackground) {
        if (_positionStage == LCUCThemePosPeekWaitingMove) LCUC_CONSIDER_DEADLINE(_stageMoveStartMs);
        if (_positionStage == LCUCThemePosPeekingOut ||
            _positionStage == LCUCThemePosPeekingBack ||
            _positionStage == LCUCThemePosExpanding ||
            _positionStage == LCUCThemePosEnteringMini) LCUC_CONSIDER_DEADLINE(_stageMoveEndMs);
        LCUC_CONSIDER_DEADLINE(_clipEndMs);
        LCUC_CONSIDER_DEADLINE(_minDisplayUntilMs);
        LCUC_CONSIDER_DEADLINE(_autoReturnAtMs);
        if (_dockDelayMs > 0) LCUC_CONSIDER_DEADLINE(_dockDeadlineMs);
        LCUC_CONSIDER_DEADLINE(_activityAtMs);
        LCUC_CONSIDER_DEADLINE(_visualEndMs);
        LCUC_CONSIDER_DEADLINE(_sleepStageEndMs);
        LCUC_CONSIDER_DEADLINE(_periodicPeekAtMs);
        if (_taskKind == LCUCThemeTaskIdle && !_holdingPeek && !_periodicPeekActive && ![self _isInTransition]) {
            if (!mini && _sleepStage == LCUCThemeSleepAwake && _snapshot.mouseIdleTimeoutMs > 0) {
                LCUC_CONSIDER_DEADLINE(_lastInteractMs + _snapshot.mouseIdleTimeoutMs);
            }
            if (_sleepStage != LCUCThemeSleepSleeping && _snapshot.mouseSleepTimeoutMs > 0) {
                LCUC_CONSIDER_DEADLINE(_lastInteractMs + _snapshot.mouseSleepTimeoutMs);
            }
        }
    }
    #undef LCUC_CONSIDER_DEADLINE
    d.nextDeadlineMs = next;
    return d;
}

@end
