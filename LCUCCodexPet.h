#pragma once
#import "LCUCThemeRollingClip.h"

static NSString *const kLCUCCodexPetsURL = @"https://codex-pets.net";

static NSDictionary *LCUCParseCodexManifest(NSData *data, NSString *themeId) {
    if (!LCUCThemeIsPermitted(themeId) || !data.length || data.length > 65536) return nil;
    NSDictionary *pet = [NSJSONSerialization JSONObjectWithData:data options:0 error:NULL];
    if (![pet isKindOfClass:NSDictionary.class] || ![pet[@"id"] isEqual:themeId] ||
        ![pet[@"spritesheetPath"] isEqual:@"spritesheet.webp"] ||
        ![pet[@"displayName"] isKindOfClass:NSString.class] || ![pet[@"displayName"] length] ||
        [pet[@"displayName"] length] > 256) return nil;
    double version = 1;
    if (pet[@"spriteVersionNumber"] &&
        (!LCUCThemeParseFiniteNumber(pet[@"spriteVersionNumber"], &version) || (version != 1 && version != 2))) return nil;
    NSMutableDictionary *validated = [pet mutableCopy];
    validated[@"spriteVersionNumber"] = @(version);
    return validated;
}

static NSDictionary *LCUCParseCodexPage(NSData *data) {
    if (!data.length || data.length > 2 * 1024 * 1024) return nil;
    NSDictionary *page = [NSJSONSerialization JSONObjectWithData:data options:0 error:NULL];
    double number = 0, pages = 0;
    if (![page isKindOfClass:NSDictionary.class] || ![page[@"pets"] isKindOfClass:NSArray.class] ||
        [page[@"pets"] count] > 100 || !LCUCThemeParseFiniteNumber(page[@"page"], &number) ||
        !LCUCThemeParseFiniteNumber(page[@"totalPages"], &pages) || number < 1 || pages < 0 ||
        number != floor(number) || pages != floor(pages) || pages > 100000) return nil;
    NSMutableArray *entries = [NSMutableArray array];
    NSMutableSet *seen = [NSMutableSet set];
    for (NSDictionary *pet in page[@"pets"]) {
        if (![pet isKindOfClass:NSDictionary.class]) return nil;
        NSString *themeId = pet[@"id"], *name = pet[@"displayName"], *relative = pet[@"downloadUrl"];
        if (!LCUCThemeIsPermitted(themeId) || [seen containsObject:themeId] ||
            ![name isKindOfClass:NSString.class] || !name.length || name.length > 256 ||
            ![relative isKindOfClass:NSString.class]) return nil;
        [seen addObject:themeId];
        NSURLComponents *url = [NSURLComponents componentsWithString:[kLCUCCodexPetsURL stringByAppendingString:relative]];
        NSString *path = [NSString stringWithFormat:@"/api/pets/%@/download", themeId];
        NSArray<NSURLQueryItem *> *query = url.queryItems;
        if (![relative hasPrefix:[path stringByAppendingString:@"?v="]] || ![url.path isEqual:path] ||
            ![url.scheme isEqual:@"https"] || ![url.host isEqual:@"codex-pets.net"] ||
            query.count != 1 || ![[query[0] name] isEqual:@"v"] || ![[query[0] value] length] || url.fragment) return nil;
        NSString *owner = pet[@"ownerHandle"];
        if (![owner isKindOfClass:NSString.class]) owner = @"";
        // 列表缩略图用 poster（单帧 192×208）；previewUrl 是 8 列整条精灵带（7008×104），只作回退
        NSString *preview = nil;
        for (NSString *candidate in @[pet[@"posterUrl"] ?: @"", pet[@"previewUrl"] ?: @""]) {
            if (![candidate isKindOfClass:NSString.class] || !candidate.length) continue;
            NSURL *u = [NSURL URLWithString:candidate];
            if ([u.scheme isEqual:@"https"] && [u.host isEqual:@"codex-pets.net"]) { preview = candidate; break; }
        }
        if (!preview.length) preview = @"";
        [entries addObject:@{@"id":themeId, @"name":name, @"url":url.URL.absoluteString,
            @"preview":preview, @"license":owner.length ? [@"@" stringByAppendingString:owner] : @"Codex Pets",
            @"version":@"", @"codex":@YES}];
    }
    return @{@"entries":entries, @"page":@(number), @"totalPages":@(pages)};
}

static NSString *LCUCCodexRowFile(NSUInteger row) {
    return [NSString stringWithFormat:@"codex-row-%lu.webp", (unsigned long)row];
}

static NSInteger LCUCCodexRow(NSString *file) {
    if ([file hasPrefix:@"codex-pet-"]) {
        NSDictionary *rows = @{@"codex-pet-idle-loop.svg":@0, @"codex-pet-idle-static.svg":@0,
            @"codex-pet-drag-directional-loop.svg":@1, @"codex-pet-waving-loop.svg":@3,
            @"codex-pet-waving-once.svg":@3, @"codex-pet-jumping-loop.svg":@4,
            @"codex-pet-jumping-once.svg":@4, @"codex-pet-failed-loop.svg":@5,
            @"codex-pet-waiting-loop.svg":@6, @"codex-pet-running-loop.svg":@7,
            @"codex-pet-review-loop.svg":@8};
        return rows[file] ? [rows[file] integerValue] : -1;
    }
    for (NSInteger row = 0; row < 9; row++) if ([file isEqual:LCUCCodexRowFile(row)]) return row;
    return -1;
}

static NSArray<NSNumber *> *LCUCCodexDelays(NSUInteger row) {
    NSArray *rows = @[@[@280,@110,@110,@140,@140,@320], @[@120,@120,@120,@120,@120,@120,@120,@220],
        @[@120,@120,@120,@120,@120,@120,@120,@220], @[@140,@140,@140,@280], @[@140,@140,@140,@140,@280],
        @[@140,@140,@140,@140,@140,@140,@140,@240], @[@150,@150,@150,@150,@150,@260],
        @[@120,@120,@120,@120,@120,@220], @[@150,@150,@150,@150,@150,@280]];
    return row < rows.count ? rows[row] : nil;
}

static CGImageRef LCUCCopyCodexSheet(NSData *data, NSUInteger version) CF_RETURNS_RETAINED;
static CGImageRef LCUCCopyCodexSheet(NSData *data, NSUInteger version) {
    if (!data.length || data.length > 16 * 1024 * 1024 || (version != 1 && version != 2)) return NULL;
    CGImageSourceRef source = CGImageSourceCreateWithData((__bridge CFDataRef)data, NULL);
    if (!source) return NULL;
    NSDictionary *props = (__bridge_transfer NSDictionary *)CGImageSourceCopyPropertiesAtIndex(source, 0, NULL);
    BOOL valid = [props[(id)kCGImagePropertyPixelWidth] unsignedIntegerValue] == 1536 &&
        [props[(id)kCGImagePropertyPixelHeight] unsignedIntegerValue] == (version == 2 ? 2288 : 1872) &&
        CGImageSourceGetCount(source) == 1 && CGImageSourceGetType(source) &&
        CFEqual(CGImageSourceGetType(source), CFSTR("org.webmproject.webp"));
    CGImageRef image = valid ? CGImageSourceCreateImageAtIndex(source, 0, NULL) : NULL;
    CFRelease(source);
    return image;
}

static LCUCThemeSnapshot *LCUCCodexSnapshot(NSDictionary *pet) {
    NSDictionary *box = @{@"x":@0,@"y":@0,@"width":@192,@"height":@208};
    NSMutableDictionary *states = [NSMutableDictionary dictionary];
    NSDictionary *mapping = @{@"idle":@0, @"working":@7, @"notification":@6, @"error":@5,
        @"attention":@4, @"sleeping":@0, @"waking":@3};
    for (NSString *state in mapping) states[state] = @[LCUCCodexRowFile([mapping[state] unsignedIntegerValue])];
    NSDictionary *mini = @{@"mini-idle":@[LCUCCodexRowFile(0)], @"mini-working":@[LCUCCodexRowFile(7)],
        @"mini-alert":@[LCUCCodexRowFile(5)], @"mini-happy":@[LCUCCodexRowFile(4)],
        @"mini-peek":@[LCUCCodexRowFile(3)], @"mini-sleep":@[LCUCCodexRowFile(0)]};
    NSDictionary *root = @{@"schemaVersion":@1, @"name":pet[@"displayName"], @"version":[pet[@"spriteVersionNumber"] stringValue],
        @"author":@"Codex Pets", @"license":@"作者及使用条款请查看 codex-pets.net 上的作品页面。",
        @"viewBox":box, @"states":states, @"reactions":@{@"drag":@{@"file":LCUCCodexRowFile(1)}},
        @"layout":@{@"contentBox":box}, @"miniMode":@{@"supported":@YES,@"offsetRatio":@0.6,@"viewBox":box,@"states":mini}};
    LCUCThemeSnapshot *snapshot = [LCUCThemeSnapshot snapshotWithThemeId:pet[@"id"]
        jsonData:[NSJSONSerialization dataWithJSONObject:root options:0 error:NULL] error:NULL];
    snapshot.miniUsesExpandedScale = YES;
    return snapshot;
}

@interface LCUCCodexClip : LCUCThemeRollingClip
+ (instancetype)clipWithSheet:(CGImageRef)sheet row:(NSUInteger)row still:(BOOL)still;
@end

@implementation LCUCCodexClip {
    CGImageRef _sheet;
    NSUInteger _row;
    NSArray<NSNumber *> *_delays;
    double _duration;
}
+ (instancetype)clipWithSheet:(CGImageRef)sheet row:(NSUInteger)row still:(BOOL)still {
    if (!sheet || row >= 9) return nil;
    LCUCCodexClip *clip = [self new];
    clip->_sheet = CGImageRetain(sheet);
    clip->_row = row;
    clip->_delays = still ? @[@1000] : LCUCCodexDelays(row);
    for (NSNumber *delay in clip->_delays) clip->_duration += delay.doubleValue;
    return clip;
}
- (void)dealloc { if (_sheet) CGImageRelease(_sheet); }
- (NSUInteger)frameCount { return _delays.count; }
- (double)totalDurationMs { return _duration; }
- (NSArray *)frameDelaysMs { return _delays; }
- (NSUInteger)frameIndexForElapsedMs:(double)elapsed loop:(BOOL)loop didFinishOneShot:(BOOL *)finished {
    if (finished) *finished = !loop && elapsed >= _duration;
    if (!loop && elapsed >= _duration) return _delays.count - 1;
    double time = fmod(fmax(0, elapsed), _duration);
    for (NSUInteger column = 0; column < _delays.count; column++) {
        if (time < _delays[column].doubleValue) return column;
        time -= _delays[column].doubleValue;
    }
    return 0;
}
- (CGImageRef)copyFrameCGImageAtIndex:(NSUInteger)index {
    return index < _delays.count ? CGImageCreateWithImageInRect(_sheet, CGRectMake(index * 192, _row * 208, 192, 208)) : NULL;
}
- (void)prefetchWindowFromIndex:(NSUInteger)index windowSize:(NSUInteger)size {}
- (void)purgeNonCurrentFramesExceptIndex:(NSUInteger)index {}
- (NSUInteger)residentFrameCount { return 0; }
@end

static LCUCThemeRollingClip *LCUCOpenThemeClip(NSString *path, NSString *file, CGFloat maxPx) {
    if (![path.lastPathComponent isEqual:@"spritesheet.webp"]) return [LCUCThemeRollingClip clipWithFilePath:path maxPixelSize:maxPx];
    NSInteger row = LCUCCodexRow(file);
    if (row < 0) return nil;
    NSData *data = [NSData dataWithContentsOfFile:path options:NSDataReadingMappedIfSafe error:NULL];
    CGImageRef sheet = LCUCCopyCodexSheet(data, 1);
    if (!sheet) sheet = LCUCCopyCodexSheet(data, 2);
    LCUCCodexClip *clip = [LCUCCodexClip clipWithSheet:sheet row:row still:[file isEqual:@"codex-pet-idle-static.svg"]];
    if (sheet) CGImageRelease(sheet);
    return clip;
}
