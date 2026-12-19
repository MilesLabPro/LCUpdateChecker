#pragma once
// LCUCThemeResource.h — 主题版本化下载缓存（隔离旧 AnimLRU）与逐帧流式滚动解码引擎
#import "LCUCThemeCore.h"
#import <ImageIO/ImageIO.h>
#import "LCUCSVGDocument.h"
#include <string.h>

// 复用的帧时长提取（优先 ImageIO WebP/PNG/GIF 字典 UnclampedDelayTime -> DelayTime，缺失时回退 APNG fcTL 块）
static inline double LCUCThemeExtractFrameDelaySec(CGImageSourceRef src, size_t idx) {
    NSDictionary *props = (__bridge_transfer NSDictionary *)CGImageSourceCopyPropertiesAtIndex(src, idx, NULL);
    if (![props isKindOfClass:NSDictionary.class]) return 0.0;
    NSArray *keys = @[(NSString *)kCGImagePropertyWebPDictionary,
                      (NSString *)kCGImagePropertyPNGDictionary,
                      (NSString *)kCGImagePropertyGIFDictionary];
    for (NSString *k in keys) {
        NSDictionary *d = [props[k] isKindOfClass:NSDictionary.class] ? props[k] : nil;
        if (!d) continue;
        NSNumber *v = d[(NSString *)kCGImagePropertyGIFUnclampedDelayTime] ?: d[@"UnclampedDelayTime"]
                   ?: d[(NSString *)kCGImagePropertyGIFDelayTime] ?: d[@"DelayTime"] ?: d[@"delayTime"];
        if ([v isKindOfClass:NSNumber.class] && v.doubleValue > 0.005) return v.doubleValue;
    }
    return 0.0;
}

static inline NSArray<NSNumber *> *LCUCThemeParseAPNGDelaysSec(NSData *data) {
    const uint8_t *b = data.bytes;
    NSUInteger n = data.length;
    if (n < 8 || memcmp(b, "\x89PNG\r\n\x1a\n", 8) != 0) return nil;
    NSMutableArray<NSNumber *> *out = [NSMutableArray array];
    NSUInteger off = 8;
    while (off + 12 <= n) {
        uint32_t len = ((uint32_t)b[off] << 24) | ((uint32_t)b[off + 1] << 16) |
                       ((uint32_t)b[off + 2] << 8) | b[off + 3];
        if (off + 12 + (NSUInteger)len > n) break;
        if (memcmp(b + off + 4, "fcTL", 4) == 0 && len >= 26) {
            const uint8_t *f = b + off + 8;
            uint16_t num = ((uint16_t)f[20] << 8) | f[21];
            uint16_t den = ((uint16_t)f[22] << 8) | f[23];
            double d = den ? ((double)num / (double)den) : ((double)num / 100.0);
            [out addObject:@(d > 0.005 ? d : 0.08)];
        }
        if (memcmp(b + off + 4, "IEND", 4) == 0) break;
        off += 12 + (NSUInteger)len;
    }
    return out.count ? out : nil;
}

// 魔数与首帧可解码性校验（防 SPA HTML 兜底页、损坏包、错误格式混入缓存）
static inline CGImageRef LCUCThemeCopyFirstFrame(NSData *data, NSString *expectedExt, size_t pixels, size_t *outFrameCount) {
    if (!data || data.length < 24 || data.length > 48 * 1024 * 1024) return NULL;
    const uint8_t *b = data.bytes;
    NSString *ext = expectedExt.lowercaseString;
    if ([ext isEqualToString:@"svg"]) {
        LCUCSVGDocument *document = [[LCUCSVGDocument alloc] initWithData:data];
        CGImageRef first = [document copyImageAtTime:0 pixels:pixels];
        if (first && outFrameCount) *outFrameCount = document.frameCount;
        return first;
    } else if ([ext isEqualToString:@"webp"]) {
        if (memcmp(b, "RIFF", 4) != 0 || memcmp(b + 8, "WEBP", 4) != 0) return NULL;
    } else if ([ext isEqualToString:@"apng"] || [ext isEqualToString:@"png"]) {
        if (memcmp(b, "\x89PNG\r\n\x1a\n", 8) != 0) return NULL;
    } else {
        return NULL;
    }
    CGImageSourceRef src = CGImageSourceCreateWithData((__bridge CFDataRef)data, NULL);
    if (!src) return NULL;
    size_t cnt = CGImageSourceGetCount(src);
    if (cnt < 1) { CFRelease(src); return NULL; }
    NSDictionary *opts = @{(id)kCGImageSourceCreateThumbnailFromImageAlways: @YES,
                           (id)kCGImageSourceThumbnailMaxPixelSize: @(pixels),
                           (id)kCGImageSourceShouldCacheImmediately: @YES,
                           (id)kCGImageSourceCreateThumbnailWithTransform: @YES};
    CGImageRef first = CGImageSourceCreateThumbnailAtIndex(src, 0, (__bridge CFDictionaryRef)opts);
    if (!first) first = CGImageSourceCreateImageAtIndex(src, 0, NULL);
    CFRelease(src);
    if (!first) return NULL;
    if (!CGImageGetWidth(first) || !CGImageGetHeight(first)) {
        CGImageRelease(first);
        return NULL;
    }
    if (outFrameCount) *outFrameCount = cnt;
    return first;
}

static inline BOOL LCUCThemeValidateAssetData(NSData *data, NSString *expectedExt, size_t *outFrameCount) {
    CGImageRef first = LCUCThemeCopyFirstFrame(data, expectedExt, 64, outFrameCount);
    if (!first) return NO;
    CGImageRelease(first);
    return YES;
}

static inline void LCUCExcludePathFromBackup(NSString *path) {
    if (!path.length) return;
    NSURL *u = [NSURL fileURLWithPath:path];
    [u setResourceValue:@YES forKey:NSURLIsExcludedFromBackupKey error:nil];
}

// ---------- 逐帧时间轴与滚动窗口解码器（文档 2.5 第 5 条 & 3.2 内存控制） ----------
// 不归并平均帧间隔，不把 120~453 帧整组常驻内存；只保留当前帧 + 后续 windowSize(默认 4) 帧的降采样位图。
@interface LCUCThemeRollingClip : NSObject
@property (readonly, copy) NSString *filePath;
@property (readonly) NSUInteger frameCount;
@property (readonly) double totalDurationMs;
@property (readonly) CGFloat maxPixelSize;
@property (readonly, copy) NSArray<NSNumber *> *frameDelaysMs;
@property (readonly, copy) NSArray<NSNumber *> *cumulativeEndsMs; // 第 i 帧结束累计毫秒

+ (instancetype)clipWithFilePath:(NSString *)path maxPixelSize:(CGFloat)maxPx;
- (NSUInteger)frameIndexForElapsedMs:(double)elapsedMs loop:(BOOL)loop didFinishOneShot:(BOOL *)outFinished;
- (CGImageRef)copyFrameCGImageAtIndex:(NSUInteger)idx; // 调用方负责 CGImageRelease（或立即包成 UIImage）
- (void)prefetchWindowFromIndex:(NSUInteger)idx windowSize:(NSUInteger)winSize;
- (void)purgeNonCurrentFramesExceptIndex:(NSUInteger)keepIdx;
- (NSUInteger)residentFrameCount;
@end

@implementation LCUCThemeRollingClip {
    NSData *_mappedData;
    CGImageSourceRef _imgSource;
    LCUCSVGDocument *_svg;
    NSMutableDictionary<NSNumber *, id> *_ringCache; // @(idx) -> (__bridge id)CGImageRef
    dispatch_queue_t _decodeQueue;
    BOOL _prefetching;
}

- (void)dealloc {
    if (_imgSource) CFRelease(_imgSource);
}

+ (instancetype)clipWithFilePath:(NSString *)path maxPixelSize:(CGFloat)maxPx {
    if (!path.length) return nil;
    NSData *data = [NSData dataWithContentsOfFile:path options:NSDataReadingMappedIfSafe error:nil];
    if (!data.length) return nil;
    BOOL vector = [path.pathExtension.lowercaseString isEqual:@"svg"];
    LCUCSVGDocument *svg = vector ? [[LCUCSVGDocument alloc] initWithData:data] : nil;
    CGImageSourceRef src = vector ? NULL : CGImageSourceCreateWithData((__bridge CFDataRef)data, NULL);
    if (!src && !svg) return nil;
    size_t cnt = svg ? svg.frameCount : CGImageSourceGetCount(src);
    if (cnt == 0) { if (src) CFRelease(src); return nil; }

    NSArray<NSNumber *> *apngDelays = LCUCThemeParseAPNGDelaysSec(data);
    NSMutableArray<NSNumber *> *delays = [NSMutableArray arrayWithCapacity:cnt];
    NSMutableArray<NSNumber *> *cumEnds = [NSMutableArray arrayWithCapacity:cnt];
    double acc = 0.0;
    for (size_t i = 0; i < cnt; i++) {
        double sec = svg ? 1.0 / 24.0 : LCUCThemeExtractFrameDelaySec(src, i);
        if (sec <= 0.0 && i < apngDelays.count) sec = apngDelays[i].doubleValue;
        if (sec <= 0.005) sec = (1.0 / 24.0);
        double ms = sec * 1000.0;
        acc += ms;
        [delays addObject:@(ms)];
        [cumEnds addObject:@(acc)];
    }

    LCUCThemeRollingClip *c = [LCUCThemeRollingClip new];
    c->_filePath = [path copy];
    c->_svg = svg;
    c->_mappedData = svg ? nil : data;
    c->_imgSource = src; // transfer ownership
    c->_frameCount = (NSUInteger)cnt;
    c->_totalDurationMs = acc;
    c->_maxPixelSize = MAX(64.0, MIN(720.0, maxPx));
    c->_frameDelaysMs = [delays copy];
    c->_cumulativeEndsMs = [cumEnds copy];
    c->_ringCache = [NSMutableDictionary dictionaryWithCapacity:8];
    c->_decodeQueue = dispatch_queue_create("LCUC.theme.rollingDecode", DISPATCH_QUEUE_SERIAL);
    return c;
}

- (NSUInteger)frameIndexForElapsedMs:(double)elapsedMs loop:(BOOL)loop didFinishOneShot:(BOOL *)outFinished {
    if (outFinished) *outFinished = NO;
    if (_frameCount <= 1 || _totalDurationMs <= 0.0) return 0;
    double t = fmax(0, elapsedMs);
    if (_svg && loop) return (NSUInteger)floor(fmin(t, 1e15) * 24.0 / 1000.0);
    if (!loop && t >= _totalDurationMs) {
        if (outFinished) *outFinished = YES;
        return _frameCount - 1;
    }
    t = fmod(t, _totalDurationMs);
    // 二分查找累计帧结束时间
    NSUInteger lo = 0, hi = _frameCount - 1;
    while (lo < hi) {
        NSUInteger mid = lo + (hi - lo) / 2;
        if (t < _cumulativeEndsMs[mid].doubleValue) hi = mid;
        else lo = mid + 1;
    }
    return lo;
}

- (CGImageRef)_decodeCGImageAtIndexLocked:(NSUInteger)idx {
    if (_svg) return [_svg copyImageAtTime:idx / 24.0 pixels:lround(_maxPixelSize)];
    if (!_imgSource || idx >= _frameCount) return NULL;
    NSDictionary *opts = @{(id)kCGImageSourceCreateThumbnailFromImageAlways: @YES,
                           (id)kCGImageSourceThumbnailMaxPixelSize: @(lround(_maxPixelSize)),
                           (id)kCGImageSourceCreateThumbnailWithTransform: @YES,
                           (id)kCGImageSourceShouldCacheImmediately: @YES};
    CGImageRef thumb = CGImageSourceCreateThumbnailAtIndex(_imgSource, idx, (__bridge CFDictionaryRef)opts);
    if (!thumb) thumb = CGImageSourceCreateImageAtIndex(_imgSource, idx, NULL);
    if (!thumb) return NULL;
    // 预渲染到预乘 RGBA 位图，主线程上屏零二次解码
    size_t w = CGImageGetWidth(thumb), h = CGImageGetHeight(thumb);
    if (w == 0 || h == 0) { CGImageRelease(thumb); return NULL; }
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGContextRef ctx = CGBitmapContextCreate(NULL, w, h, 8, 0, cs, (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
    CGColorSpaceRelease(cs);
    if (!ctx) return thumb;
    CGContextDrawImage(ctx, CGRectMake(0, 0, w, h), thumb);
    CGImageRelease(thumb);
    CGImageRef bmp = CGBitmapContextCreateImage(ctx);
    CGContextRelease(ctx);
    return bmp;
}

- (CGImageRef)copyFrameCGImageAtIndex:(NSUInteger)idx {
    if (!_svg && idx >= _frameCount) return NULL;
    @synchronized (_ringCache) {
        id hit = _ringCache[@(idx)];
        if (hit) return CGImageRetain((__bridge CGImageRef)hit);
    }
    // 缓存未命中时同步解单帧（仅首帧或极端跳帧发生，单帧 240px < 2ms）
    __block CGImageRef decoded = NULL;
    dispatch_sync(_decodeQueue, ^{
        @synchronized (self->_ringCache) {
            id hit2 = self->_ringCache[@(idx)];
            if (hit2) { decoded = CGImageRetain((__bridge CGImageRef)hit2); return; }
        }
        CGImageRef img = [self _decodeCGImageAtIndexLocked:idx];
        if (img) {
            @synchronized (self->_ringCache) {
                self->_ringCache[@(idx)] = (__bridge id)img;
            }
            decoded = img; // 转移调用方持有权（字典桥接亦持有 1 份）
        }
    });
    return decoded;
}

- (void)prefetchWindowFromIndex:(NSUInteger)idx windowSize:(NSUInteger)winSize {
    if (_frameCount <= 1) return;
    NSUInteger win = MAX(1, MIN(6, winSize));
    @synchronized (_ringCache) {
        if (_prefetching) return;
        _prefetching = YES;
    }
    dispatch_async(_decodeQueue, ^{
        NSMutableSet<NSNumber *> *keep = [NSMutableSet setWithCapacity:win + 2];
        [keep addObject:@0]; // 首帧常留方便瞬切不空帧
        for (NSUInteger k = 0; k <= win; k++) {
            NSUInteger target = self->_svg ? idx + k : (idx + k) % self->_frameCount;
            [keep addObject:@(target)];
            BOOL exists = NO;
            @synchronized (self->_ringCache) { exists = (self->_ringCache[@(target)] != nil); }
            if (!exists) {
                @autoreleasepool {
                    CGImageRef img = [self _decodeCGImageAtIndexLocked:target];
                    if (img) {
                        @synchronized (self->_ringCache) { self->_ringCache[@(target)] = (__bridge id)img; }
                        CGImageRelease(img);
                    }
                }
            }
        }
        // 淘汰窗口外的旧帧，杜绝整组帧驻留内存
        @synchronized (self->_ringCache) {
            for (NSNumber *k in [self->_ringCache.allKeys copy]) {
                if (![keep containsObject:k]) [self->_ringCache removeObjectForKey:k];
            }
            self->_prefetching = NO;
        }
    });
}

- (void)purgeNonCurrentFramesExceptIndex:(NSUInteger)keepIdx {
    @synchronized (_ringCache) {
        for (NSNumber *k in [_ringCache.allKeys copy]) {
            if (k.unsignedIntegerValue != keepIdx) [_ringCache removeObjectForKey:k];
        }
    }
}

- (NSUInteger)residentFrameCount {
    @synchronized (_ringCache) { return _ringCache.count; }
}

@end
