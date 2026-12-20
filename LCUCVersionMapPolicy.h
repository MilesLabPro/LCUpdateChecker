#import <Foundation/Foundation.h>

// 源版本 <-> IPA Info.plist 版本映射纯逻辑（0.9.11）：不依赖 UIKit，可离线测试。
// iCTRL 类死循环：源/GitHub tag 是 1.98.16，IPA 内 CFBundleShortVersionString
// 恒为 1.0.0，更新后已安装版本不变，插件每轮都再提示同一更新。
// 插件下载/检查 IPA 时实测到不一致就记录映射 {src, plist, build}；之后同一
// 源版本（或更低）且已安装 plist 版本/build 与记录一致 -> 判定已是该版，不再
// 提示；源发更高版本、已安装 plist/build 变了 -> 仍提示（真更新不吞）。

static inline NSString *LCUCVMSafeString(id v) {
    return [v isKindOfClass:NSString.class] ? v
         : ([v isKindOfClass:NSNumber.class] ? [v stringValue] : nil);
}
// 核心段数字比较（剥 v 前缀、+build、-预发布后缀只作同核心时预发布更低）。
static inline NSComparisonResult LCUCVMCompareVersions(NSString *a, NSString *b) {
    NSString *sa = [LCUCVMSafeString(a) stringByTrimmingCharactersInSet:
                    NSCharacterSet.whitespaceCharacterSet] ?: @"";
    NSString *sb = [LCUCVMSafeString(b) stringByTrimmingCharactersInSet:
                    NSCharacterSet.whitespaceCharacterSet] ?: @"";
    if ([sa hasPrefix:@"v"] || [sa hasPrefix:@"V"]) sa = [sa substringFromIndex:1];
    if ([sb hasPrefix:@"v"] || [sb hasPrefix:@"V"]) sb = [sb substringFromIndex:1];
    BOOL preA = [sa containsString:@"-"], preB = [sb containsString:@"-"];
    for (NSString *sep in @[@"+", @"-"]) {
        NSRange ra = [sa rangeOfString:sep];
        if (ra.location != NSNotFound) sa = [sa substringToIndex:ra.location];
        NSRange rb = [sb rangeOfString:sep];
        if (rb.location != NSNotFound) sb = [sb substringToIndex:rb.location];
    }
    NSArray *pa = [sa componentsSeparatedByString:@"."];
    NSArray *pb = [sb componentsSeparatedByString:@"."];
    BOOL anyNum = NO;
    for (NSUInteger i = 0; i < MAX(pa.count, pb.count); i++) {
        NSString *xa = i < pa.count ? pa[i] : @"0";
        NSString *xb = i < pb.count ? pb[i] : @"0";
        NSScanner *sca = [NSScanner scannerWithString:xa];
        NSScanner *scb = [NSScanner scannerWithString:xb];
        NSInteger na = 0, nb = 0;
        BOOL oka = [sca scanInteger:&na], okb = [scb scanInteger:&nb];
        if (oka || okb) anyNum = YES;
        if (!oka && !okb) {
            NSComparisonResult c = [xa.lowercaseString compare:xb.lowercaseString];
            if (c != NSOrderedSame) return c;
            continue;
        }
        if (na != nb) return na > nb ? NSOrderedDescending : NSOrderedAscending;
    }
    if (!anyNum) return [sa compare:sb];
    if (preA && !preB) return NSOrderedAscending;
    if (!preA && preB) return NSOrderedDescending;
    return NSOrderedSame;
}
// 只在源版本高于 plist 版本时记录：plist 更高/相等不会死循环，不记。
static inline BOOL LCUCVMShouldRecord(NSString *srcVer, NSString *plistVer) {
    if (!LCUCVMSafeString(srcVer).length || !LCUCVMSafeString(plistVer).length)
        return NO;
    return LCUCVMCompareVersions(srcVer, plistVer) == NSOrderedDescending;
}
// 判定抑制：源版本未超过记录、已安装 plist 与记录一致、build 未变（任一未知
// 不作差异证据）。源再升版 / plist 变了 / build 变了 -> NO，照常提示。
static inline BOOL LCUCVMIsSuppressed(NSDictionary *entry, NSString *srcVer,
                                      NSString *installedVer, NSString *installedBuild) {
    if (![entry isKindOfClass:NSDictionary.class]) return NO;
    NSString *recSrc = LCUCVMSafeString(entry[@"src"]);
    NSString *recPlist = LCUCVMSafeString(entry[@"plist"]);
    NSString *recBuild = LCUCVMSafeString(entry[@"build"]);
    if (!recSrc.length || !recPlist.length) return NO;
    if (!LCUCVMSafeString(srcVer).length || !LCUCVMSafeString(installedVer).length)
        return NO;
    if (LCUCVMCompareVersions(srcVer, recSrc) == NSOrderedDescending) return NO;
    if (LCUCVMCompareVersions(installedVer, recPlist) != NSOrderedSame) return NO;
    NSString *ib = LCUCVMSafeString(installedBuild);
    if (recBuild.length && ib.length && ![recBuild isEqualToString:ib]) return NO;
    return YES;
}
// 新记录是否值得写入：无旧记录、源版本更高、或同源但 plist/build 变了。
static inline BOOL LCUCVMShouldStore(NSDictionary *old, NSString *srcVer,
                                     NSString *plistVer, NSString *build) {
    if (!LCUCVMShouldRecord(srcVer, plistVer)) return NO;
    if (![old isKindOfClass:NSDictionary.class]) return YES;
    NSString *oldSrc = LCUCVMSafeString(old[@"src"]);
    if (!oldSrc.length) return YES;
    NSComparisonResult c = LCUCVMCompareVersions(srcVer, oldSrc);
    if (c == NSOrderedDescending) return YES;
    if (c == NSOrderedAscending) return NO; // 旧映射对应更高源版本，保留
    if (LCUCVMCompareVersions(plistVer, LCUCVMSafeString(old[@"plist"]) ?: @"")
            != NSOrderedSame) return YES;
    NSString *ob = LCUCVMSafeString(old[@"build"]) ?: @"";
    return ![ob isEqualToString:(LCUCVMSafeString(build) ?: @"")];
}
