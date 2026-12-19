#pragma once
// LCUCThemeCore.h — clawd-on-desk miniMode 主题清单快照、状态机、几何与命中核心
// 仅依赖 Foundation + CoreGraphics（macOS CLI 单测与 iOS dylib 共用同一份源码，杜绝逻辑双写漂移）
#import <Foundation/Foundation.h>
#import "LCUCStrings.h"
#import <CoreGraphics/CoreGraphics.h>
#import <CommonCrypto/CommonDigest.h>
#include <math.h>

static NSString *const kLCUCThemeIdWhale = @"whale-chan";
static NSString *const kLCUCThemeIdHash  = @"hash-sage";
static NSString *const kLCUCThemeCatalogURL = @"https://raw.githubusercontent.com/rullerzhou-afk/clawd-themes/main/catalog-v1.json";

static inline BOOL LCUCThemeIsWhitelisted(NSString *themeId) {
    if (![themeId isKindOfClass:NSString.class] || themeId.length < 1 || themeId.length > 64) return NO;
    for (NSUInteger i = 0; i < themeId.length; i++) {
        unichar c = [themeId characterAtIndex:i];
        BOOL ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
        if (!ok) return NO;
    }
    return YES;
}
static inline BOOL LCUCThemeIsPermitted(NSString *themeId) {
    return LCUCThemeIsWhitelisted(themeId);
}
static inline NSString *LCUCThemeExpectedExtension(NSString *fileName) {
    if (![fileName isKindOfClass:NSString.class]) return nil;
    NSString *ext = fileName.pathExtension.lowercaseString;
    return [@[@"webp", @"apng", @"png", @"svg"] containsObject:ext] ? ext : nil;
}

// 批准的下载源与可信摘要（仅 HTTPS，锁定版本与 theme.json SHA-256）
typedef struct {
    __unsafe_unretained NSString *themeId;
    __unsafe_unretained NSString *version;
    __unsafe_unretained NSString *manifestURL;
    __unsafe_unretained NSString *manifestSHA256;
    __unsafe_unretained NSString *licenseURL;
    __unsafe_unretained NSString *licenseSHA256;
    __unsafe_unretained NSString *assetsBaseURL;
} LCUCThemeApprovedSource;

static inline BOOL LCUCThemeGetApprovedSource(NSString *themeId, LCUCThemeApprovedSource *outSrc) {
    if (!LCUCThemeIsPermitted(themeId)) return NO;
    if ([themeId isEqualToString:kLCUCThemeIdWhale]) {
        if (outSrc) {
            outSrc->themeId = kLCUCThemeIdWhale;
            outSrc->version = @"1.0.2";
            outSrc->manifestURL = @"https://raw.githubusercontent.com/rullerzhou-afk/clawd-on-desk/f48a5cdfefdd362cea83ee22d69ddc4247ac6950/themes/whale-chan/theme.json";
            outSrc->manifestSHA256 = @"b4386dc1bb2a182a29df6257dd80c1a7db7bb53b13240041e5b4b671f82957bf";
            outSrc->licenseURL = @"https://raw.githubusercontent.com/rullerzhou-afk/clawd-themes/d9b6cbb959841dbaedb06d42a96de50a179b1c5d/themes/whale-chan/LICENSE";
            outSrc->licenseSHA256 = @"e2526d71e87dbd593777f59bb0f77efce97e74142ebb5730499076b25aa3a96d";
            outSrc->assetsBaseURL = @"https://raw.githubusercontent.com/rullerzhou-afk/clawd-on-desk/f48a5cdfefdd362cea83ee22d69ddc4247ac6950/themes/whale-chan/assets/";
        }
        return YES;
    }
    return NO;
}

static inline NSString *LCUCSHA256Hex(NSData *data) {
    if (!data) return nil;
    unsigned char digest[CC_SHA256_DIGEST_LENGTH];
    CC_SHA256(data.bytes, (CC_LONG)data.length, digest);
    NSMutableString *hex = [NSMutableString stringWithCapacity:CC_SHA256_DIGEST_LENGTH * 2];
    for (int i = 0; i < CC_SHA256_DIGEST_LENGTH; i++) [hex appendFormat:@"%02x", digest[i]];
    return hex;
}

// ---------- 安全文件名与数值校验 ----------
static inline BOOL LCUCThemeIsSafeAssetFileName(NSString *name, NSString *expectedExt) {
    if (![name isKindOfClass:NSString.class] || name.length < 3 || name.length > 128) return NO;
    if ([name hasPrefix:@"."] || [name containsString:@".."] || [name containsString:@"/"] ||
        [name containsString:@"\\"] || [name containsString:@":"]) return NO;
    for (NSUInteger i = 0; i < name.length; i++) {
        unichar c = [name characterAtIndex:i];
        BOOL ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                  c == '-' || c == '_' || c == '.';
        if (!ok) return NO;
    }
    NSString *ext = LCUCThemeExpectedExtension(name);
    if (!ext) return NO;
    if (expectedExt.length && ![ext isEqualToString:expectedExt.lowercaseString]) return NO;
    return YES;
}

static inline BOOL LCUCThemeParseFiniteNumber(id v, double *outVal) {
    if (![v isKindOfClass:NSNumber.class]) return NO;
    // 排除 NSBoolean（JSON true/false 不当数字用）
    if (CFGetTypeID((__bridge CFTypeRef)v) == CFBooleanGetTypeID()) return NO;
    double d = [(NSNumber *)v doubleValue];
    if (!isfinite(d)) return NO;
    if (outVal) *outVal = d;
    return YES;
}

static NSArray<NSDictionary *> *LCUCParseThemeCatalog(NSData *data) {
    if (!data.length || data.length > 1024 * 1024) return nil;
    NSDictionary *root = [NSJSONSerialization JSONObjectWithData:data options:0 error:NULL];
    double schema = 0;
    if (![root isKindOfClass:NSDictionary.class] ||
        !LCUCThemeParseFiniteNumber(root[@"schemaVersion"], &schema) || schema != 1) return nil;
    NSArray *themes = root[@"themes"];
    if (![themes isKindOfClass:NSArray.class] || !themes.count || themes.count > 512) return nil;

    NSMutableArray *entries = [NSMutableArray arrayWithCapacity:themes.count];
    NSMutableSet *seen = [NSMutableSet set];
    NSCharacterSet *invalidVersion = [NSCharacterSet characterSetWithCharactersInString:@"0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ.-_+"].invertedSet;
    NSCharacterSet *invalidDigest = [NSCharacterSet characterSetWithCharactersInString:@"0123456789abcdefABCDEF"].invertedSet;
    for (NSDictionary *theme in themes) {
        if (![theme isKindOfClass:NSDictionary.class]) return nil;
        NSString *themeId = theme[@"id"], *version = theme[@"version"];
        if (!LCUCThemeIsPermitted(themeId) || [seen containsObject:themeId] ||
            ![version isKindOfClass:NSString.class] || !version.length || version.length > 64 ||
            [version hasPrefix:@"."] || [version containsString:@".."] ||
            [version rangeOfCharacterFromSet:invalidVersion].location != NSNotFound) return nil;
        [seen addObject:themeId];

        NSDictionary *names = theme[@"name"], *archive = theme[@"archive"];
        NSDictionary *preview = theme[@"preview"], *license = theme[@"license"];
        if (![names isKindOfClass:NSDictionary.class] || ![archive isKindOfClass:NSDictionary.class] ||
            ![preview isKindOfClass:NSDictionary.class] || ![license isKindOfClass:NSDictionary.class]) return nil;
        NSString *name = names[@"zh"], *spdx = license[@"spdx"];
        if (![name isKindOfClass:NSString.class] || !name.length) name = names[@"en"];
        if (![name isKindOfClass:NSString.class] || !name.length || name.length > 128 ||
            ![spdx isKindOfClass:NSString.class] || !spdx.length || spdx.length > 256) return nil;

        double bytes = 0;
        NSString *digest = archive[@"sha256"];
        if (!LCUCThemeParseFiniteNumber(archive[@"bytes"], &bytes) || bytes < 1 ||
            bytes > 256 * 1024 * 1024 || floor(bytes) != bytes ||
            ![digest isKindOfClass:NSString.class] || digest.length != 64 ||
            [digest rangeOfCharacterFromSet:invalidDigest].location != NSNotFound) return nil;
        NSString *base = [NSString stringWithFormat:@"https://github.com/rullerzhou-afk/clawd-themes/releases/download/%@-v%@/%@-%@",
                          themeId, version, themeId, version];
        if (![archive[@"url"] isEqual:[base stringByAppendingString:@".clawd-theme.zip"]] ||
            ![preview[@"url"] isEqual:[base stringByAppendingString:@".preview.webp"]]) return nil;
        [entries addObject:@{@"id":themeId, @"name":name, @"version":version, @"url":archive[@"url"],
                             @"bytes":archive[@"bytes"], @"sha256":digest.lowercaseString,
                             @"preview":preview[@"url"], @"license":spdx}];
    }
    return entries;
}

// 矩形同时识别 width/height 与 w/h，保留负原点，拒绝非有限值和非正尺寸
static inline BOOL LCUCThemeParseBox(id raw, CGRect *outRect) {
    if (![raw isKindOfClass:NSDictionary.class]) return NO;
    NSDictionary *d = (NSDictionary *)raw;
    double x = 0, y = 0, w = 0, h = 0;
    if (!LCUCThemeParseFiniteNumber(d[@"x"], &x)) return NO;
    if (!LCUCThemeParseFiniteNumber(d[@"y"], &y)) return NO;
    id wObj = d[@"width"] ?: d[@"w"];
    id hObj = d[@"height"] ?: d[@"h"];
    if (!LCUCThemeParseFiniteNumber(wObj, &w) || !LCUCThemeParseFiniteNumber(hObj, &h)) return NO;
    if (w <= 0.0 || h <= 0.0) return NO;
    if (outRect) *outRect = CGRectMake((CGFloat)x, (CGFloat)y, (CGFloat)w, (CGFloat)h);
    return YES;
}

// ---------- Peek 与 Layout 结构体 ----------
typedef struct {
    BOOL hasOffsetRatio;
    double offsetRatio;
    BOOL hasDelayMs;
    double delayMs;
    BOOL hasDurationMs;
    double durationMs;
} LCUCThemePeekSpec;

typedef struct {
    BOOL hasContentBox;
    CGRect contentBox;
    BOOL hasCenterX;
    double centerX;
    double centerXRatio;
    BOOL hasBaselineY;
    double baselineY;
    BOOL hasVisibleHeightRatio;
    double visibleHeightRatio;
    BOOL hasBaselineBottomRatio;
    double baselineBottomRatio;
} LCUCThemeLayoutSpec;

// ---------- 只读主题清单快照 ----------
@interface LCUCThemeSnapshot : NSObject
@property (readonly, copy) NSString *themeId;
@property (readonly, copy) NSString *version;
@property (readonly, copy) NSString *displayName;
@property (readonly, copy) NSString *author;
@property (readonly, copy) NSString *license;
@property (readonly, copy) NSString *expectedExtension;

@property (readonly) CGRect viewBox;
@property (readonly) CGRect miniViewBox;
@property (readonly) BOOL miniSupported;
@property (readonly) double miniOffsetRatio;
@property (readonly) LCUCThemeLayoutSpec layout;
@property (readonly, copy) NSDictionary<NSString *, NSNumber *> *fileScales;

@property (readonly, copy) NSDictionary<NSString *, NSArray<NSString *> *> *states;
@property (readonly, copy) NSDictionary<NSString *, NSArray<NSString *> *> *miniStates;
@property (readonly, copy) NSString *dragReactionFile;
@property (readonly, copy) NSDictionary<NSString *, NSArray<NSString *> *> *reactionFiles;
@property (readonly, copy) NSDictionary<NSString *, NSNumber *> *reactionDurationsMs;
@property (readonly, copy) NSArray<NSString *> *activityStates;
@property (readonly, copy) NSArray<NSString *> *miniActivityStates;
@property (readonly, copy) NSString *dndSleepTransitionFile;
@property (readonly, copy) NSString *sleepSequenceMode;
@property (readonly, copy) NSArray<NSDictionary *> *idleAnimations;

@property (readonly, copy) NSDictionary<NSString *, NSValue *> *fileViewBoxes;
@property (readonly, copy) NSDictionary<NSString *, NSValue *> *hitBoxes;
@property (readonly, copy) NSDictionary<NSString *, NSValue *> *fileHitBoxes;
@property (readonly, copy) NSSet<NSString *> *sleepingHitboxFiles;
@property (readonly, copy) NSSet<NSString *> *wideHitboxFiles;
@property (readonly, copy) NSDictionary<NSString *, NSString *> *mirroredFiles;

// 时序统一毫秒（NSNumber double），仅存入显式配置的键，区分显式 0 与未填写
@property (readonly, copy) NSDictionary<NSString *, NSNumber *> *minDisplayMs;
@property (readonly, copy) NSDictionary<NSString *, NSNumber *> *autoReturnMs;
@property (readonly, copy) NSDictionary<NSString *, NSNumber *> *miniMinDisplayMs;
@property (readonly, copy) NSDictionary<NSString *, NSNumber *> *miniAutoReturnMs;

@property (readonly) double yawnDurationMs;
@property (readonly) double collapseDurationMs;
@property (readonly) double wakeDurationMs;
@property (readonly) double dndSleepTransitionDurationMs;
@property (readonly) double mouseIdleTimeoutMs;
@property (readonly) double mouseSleepTimeoutMs;
@property (readonly) double deepSleepTimeoutMs;

@property (readonly) LCUCThemePeekSpec peekSpec;
@property (readonly) LCUCThemePeekSpec sleepPeekSpec;

+ (instancetype)snapshotWithThemeId:(NSString *)themeId
                           jsonData:(NSData *)data
                              error:(NSString **)outError;
+ (instancetype)localSnapshotWithData:(NSData *)data folderName:(NSString *)folderName;

- (NSString *)primaryFileForState:(NSString *)state mini:(BOOL)mini;
- (NSArray<NSString *> *)allReferencedFiles;
- (NSArray<NSString *> *)coreBootstrapFiles;
- (NSArray<NSString *> *)prefetchFilesForLeftSide:(BOOL)onLeft;
- (CGRect)resolvedViewBoxForOriginalFile:(NSString *)origFile
                              actualFile:(NSString *)actualFile
                                    mini:(BOOL)mini;
- (CGRect)resolvedHitBoxForOriginalFile:(NSString *)origFile
                             actualFile:(NSString *)actualFile
                             isSleeping:(BOOL)isSleeping;
@end

static BOOL LCUCThemeParseTimingMap(id raw, NSDictionary<NSString *, NSNumber *> **outMap, NSString **outErr) {
    if (!raw || raw == NSNull.null) { *outMap = @{}; return YES; }
    if (![raw isKindOfClass:NSDictionary.class]) {
        if (outErr) *outErr = LCUC_L(@"timings 子表结构无效");
        return NO;
    }
    NSMutableDictionary *m = [NSMutableDictionary dictionary];
    NSDictionary *dict = (NSDictionary *)raw;
    for (id k in dict) {
        if (![k isKindOfClass:NSString.class]) continue;
        double v = 0;
        if (!LCUCThemeParseFiniteNumber(dict[k], &v) || v < 0.0) {
            if (outErr) *outErr = [NSString stringWithFormat:LCUC_L(@"负延时或非法时序：%@"), k];
            return NO;
        }
        m[k] = @(v); // 显式 0 原样写入 @(0.0)，与 nil（未填写）严格区分
    }
    *outMap = [m copy];
    return YES;
}

static BOOL LCUCThemeParsePeekSpec(id raw, LCUCThemePeekSpec *outSpec, NSString **outErr) {
    LCUCThemePeekSpec s = {0};
    if (!raw || raw == NSNull.null) { *outSpec = s; return YES; }
    if (![raw isKindOfClass:NSDictionary.class]) {
        if (outErr) *outErr = LCUC_L(@"peek 结构无效");
        return NO;
    }
    NSDictionary *d = (NSDictionary *)raw;
    if (d[@"offsetRatio"] && d[@"offsetRatio"] != NSNull.null) {
        double r = 0;
        if (!LCUCThemeParseFiniteNumber(d[@"offsetRatio"], &r) || r < 0.0 || r > 0.95) {
            if (outErr) *outErr = LCUC_L(@"peek.offsetRatio 越界或无效");
            return NO;
        }
        s.hasOffsetRatio = YES; s.offsetRatio = r;
    }
    if (d[@"delayMs"] && d[@"delayMs"] != NSNull.null) {
        double ms = 0;
        if (!LCUCThemeParseFiniteNumber(d[@"delayMs"], &ms) || ms < 0.0) {
            if (outErr) *outErr = LCUC_L(@"peek.delayMs 为负或无效");
            return NO;
        }
        s.hasDelayMs = YES; s.delayMs = ms;
    }
    if (d[@"durationMs"] && d[@"durationMs"] != NSNull.null) {
        double ms = 0;
        if (!LCUCThemeParseFiniteNumber(d[@"durationMs"], &ms) || ms < 0.0) {
            if (outErr) *outErr = LCUC_L(@"peek.durationMs 为负或无效");
            return NO;
        }
        s.hasDurationMs = YES; s.durationMs = ms;
    }
    *outSpec = s;
    return YES;
}

static BOOL LCUCThemeParseStateFilesMap(id raw,
                                        NSString *expectedExt,
                                        NSDictionary<NSString *, NSArray<NSString *> *> **outMap,
                                        NSString **outErr) {
    if (![raw isKindOfClass:NSDictionary.class]) {
        if (outErr) *outErr = LCUC_L(@"states 必须是字典");
        return NO;
    }
    NSDictionary *d = (NSDictionary *)raw;
    NSMutableDictionary *res = [NSMutableDictionary dictionaryWithCapacity:d.count];
    for (id key in d) {
        if (![key isKindOfClass:NSString.class]) continue;
        id arrObj = d[key];
        if (![arrObj isKindOfClass:NSArray.class]) {
            if (outErr) *outErr = [NSString stringWithFormat:LCUC_L(@"状态 %@ 文件列表不是数组"), key];
            return NO;
        }
        NSMutableArray *clean = [NSMutableArray array];
        for (id item in (NSArray *)arrObj) {
            if (![item isKindOfClass:NSString.class] || !LCUCThemeIsSafeAssetFileName(item, expectedExt)) {
                if (outErr) *outErr = [NSString stringWithFormat:LCUC_L(@"状态 %@ 含非法或格式不符文件名：%@"), key, item];
                return NO;
            }
            [clean addObject:item];
        }
        if (clean.count) res[key] = [clean copy];
    }
    *outMap = [res copy];
    return YES;
}

