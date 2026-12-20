#pragma once
#import <Foundation/Foundation.h>

// guest 延迟检测判定（0.9.16）：打开 App 后等 30 秒，距最新一次检测
// 已超过设置间隔才异步检一次，补上「一直在 guest 里玩、本体没机会检」的漏洞。
typedef NS_ENUM(NSInteger, LCUCGuestCheckDecision) {
    LCUCGuestCheckRun = 0,
    LCUCGuestCheckSkipNotGuest,
    LCUCGuestCheckSkipNotActive,
    LCUCGuestCheckSkipDisabled,
    LCUCGuestCheckSkipManualInterval,
    LCUCGuestCheckSkipNotDue,
};

static inline LCUCGuestCheckDecision LCUCGuestCheckDecisionForState(
    BOOL isGuest, BOOL isSideStore, BOOL isLiveProcess, BOOL isExtension,
    BOOL isActive, BOOL enabled, NSInteger intervalHours,
    NSTimeInterval lastCheck, NSTimeInterval now) {
    // guest UI 本身由 LiveProcess 承载，不能因 isLiveProcess 排除；
    // 只排除 SideStore 进程与普通扩展（调用方传 extension&&!liveProcess）。
    (void)isLiveProcess;
    if (!isGuest || isSideStore || isExtension)
        return LCUCGuestCheckSkipNotGuest;
    if (!isActive) return LCUCGuestCheckSkipNotActive;
    if (!enabled) return LCUCGuestCheckSkipDisabled;
    if (intervalHours <= 0) return LCUCGuestCheckSkipManualInterval;
    if (lastCheck > 0 && now - lastCheck < intervalHours * 3600.0)
        return LCUCGuestCheckSkipNotDue;
    return LCUCGuestCheckRun;
}

static inline NSString *LCUCGuestCheckDecisionName(LCUCGuestCheckDecision d) {
    switch (d) {
        case LCUCGuestCheckRun: return @"run";
        case LCUCGuestCheckSkipNotGuest: return @"not-guest";
        case LCUCGuestCheckSkipNotActive: return @"not-active";
        case LCUCGuestCheckSkipDisabled: return @"disabled";
        case LCUCGuestCheckSkipManualInterval: return @"manual-interval";
        case LCUCGuestCheckSkipNotDue: return @"not-due";
    }
    return @"unknown";
}
