#import <Foundation/Foundation.h>

// 进程启动策略纯逻辑：不依赖 UIKit，可离线测试。
// appState: 0=Active，1=Inactive，2=Background，-1=未知/UIApplication 尚未就绪。
// 核心原则：任何进程都只在真正 Active 后初始化。快捷指令/AppIntent 后台拉起
// LiveContainer 主进程、LiveProcess 里的 SideStore 刷新进程，在 Active 前
// 只注册一个 DidBecomeActive 观察者，不装宠物、不起 timer、不联网、不扫 UI、
// 不替换通知 delegate、不做文件迁移，避免抢后台执行预算与 SideStore 刷新竞态。
typedef NS_ENUM(NSInteger, LCUCInitDecision) {
    LCUCInitInert = 0,              // 扩展等非交互进程：永不初始化
    LCUCInitDeferUntilActive = 1,   // 等 DidBecomeActive 再初始化
    LCUCInitNow = 2,                // 已 Active：立即初始化
};

static inline LCUCInitDecision LCUCInitDecisionForSignals(BOOL isGuest,
                                                           BOOL isSideStore,
                                                           BOOL isLiveProcess,
                                                           BOOL isExtension,
                                                           BOOL hasLCSignal,
                                                           NSInteger appState) {
    // SideStore 与普通扩展一律 inert：不装宠物、不写认领、不联网。
    // LiveProcess 本身是 .appex，但它承载 guest 的真实 UI，前台 Active
    // 时仍要显示宠物；承载 SideStore 时按 SideStore inert。
    if (isSideStore) return LCUCInitInert;
    if (isExtension && !isLiveProcess)
        return LCUCInitInert;
    // 未知进程（无 LC 宿主信号、也不是 guest/SideStore/LiveProcess，
    // 如独立版 SideStore 或其他 App 误加载本 dylib）：永不初始化，
    // 不劫持其通知 delegate、不装宠物、不联网。
    if (!isGuest && !isSideStore && !isLiveProcess && !hasLCSignal)
        return LCUCInitInert;
    if (appState == 0)
        return LCUCInitNow;
    return LCUCInitDeferUntilActive;
}

static inline NSString *LCUCInitDecisionName(LCUCInitDecision d) {
    switch (d) {
        case LCUCInitNow: return @"now";
        case LCUCInitDeferUntilActive: return @"defer-until-active";
        default: return @"inert";
    }
}
