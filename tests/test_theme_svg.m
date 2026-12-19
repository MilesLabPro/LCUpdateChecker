#import "LCUCThemeResource.h"

static int passed, failed;
#define CHECK(condition) do { if (condition) passed++; else { failed++; fprintf(stderr, "SVG line %d failed: %s\n", __LINE__, #condition); } } while (0)

static NSData *Pixels(CGImageRef image) {
    return image ? CFBridgingRelease(CGDataProviderCopyData(CGImageGetDataProvider(image))) : nil;
}

static void CheckTheme(NSString *folder) {
    LCUCThemeCacheStore *store = [[LCUCThemeCacheStore alloc] initWithAnimCacheRootDir:nil];
    NSDictionary *entry = [store entryForFolder:folder];
    LCUCThemeSnapshot *snapshot = entry[@"snapshot"];
    CHECK(snapshot != nil);
    CGImageRef preview = [store copyPreviewForSnapshot:snapshot folder:folder];
    CHECK(preview && CGImageGetWidth(preview) <= 144);
    if (preview) CGImageRelease(preview);
    NSString *assets = [folder stringByAppendingPathComponent:@"assets"];
    NSUInteger animated = 0, total = 0;
    for (NSString *name in [NSFileManager.defaultManager contentsOfDirectoryAtPath:assets error:NULL]) {
        if (![name.pathExtension isEqual:@"svg"]) continue;
        @autoreleasepool {
            total++;
            NSString *path = [assets stringByAppendingPathComponent:name];
            LCUCThemeRollingClip *clip = [LCUCThemeRollingClip clipWithFilePath:path maxPixelSize:144];
            CGImageRef first = [clip copyFrameCGImageAtIndex:0];
            CHECK(first);
            if (!first) NSLog(@"Failed: %@", path);
            if (clip.frameCount > 1) {
                NSData *initial = Pixels(first);
                for (NSUInteger tick = clip.frameCount / 3; tick < clip.frameCount; tick += 3) {
                    CGImageRef later = [clip copyFrameCGImageAtIndex:tick];
                    CHECK(later);
                    BOOL changed = later && ![initial isEqual:Pixels(later)];
                    if (later) CGImageRelease(later);
                    if (changed) { animated++; break; }
                }
            }
            if (first) CGImageRelease(first);
        }
    }
    CHECK(animated > 0);
    NSLog(@"%@, %lu of %lu changed during playback", folder, animated, total);
}

int main(int argc, char **argv) {
    @autoreleasepool {
        NSString *svg = @"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 64 32'>"
            "<style><![CDATA[#pet .body rect[fill='#ff0000'] {animation: move 2s linear infinite; transform-origin: 4px 4px;}"
            "@keyframes move {from {transform: translateX(0);opacity:1} to {transform: translateX(32px);opacity:0}}]]></style>"
            "<g id='pet'><g class='other body'><g><rect width='8' height='8' fill='#ff0000'/></g></g></g></svg>";
        NSData *data = [svg dataUsingEncoding:NSUTF8StringEncoding];
        size_t count = 0;
        CGImageRef preview = LCUCThemeCopyFirstFrame(data, @"SVG", 64, &count);
        CHECK(preview && count == 48 && CGImageGetWidth(preview) == 64 && CGImageGetHeight(preview) == 32);
        NSData *first = Pixels(preview);
        if (preview) {
            const uint8_t *bytes = first.bytes;
            CHECK(bytes[4 * CGImageGetBytesPerRow(preview) + 19] == 255);
            CGImageRelease(preview);
        }
        CHECK(!LCUCThemeValidateAssetData(data, @"png", NULL));
        for (NSString *invalid in @[@"<html><rect width='5'/></html>", @"<svg><rect width='4'></svg>",
                                     @"<svg><script>alert(1)</script><rect/></svg>",
                                     @"<svg><image href='file:///private/foo'/></svg>",
                                     @"<svg><rect fill='url(https://example.org/gradient)'/></svg>",
                                     @"<!DOCTYPE svg><svg><rect width='5'/></svg>"]) {
            CHECK(!LCUCThemeValidateAssetData([invalid dataUsingEncoding:NSUTF8StringEncoding], @"svg", NULL));
        }
        NSString *path = [NSTemporaryDirectory() stringByAppendingPathComponent:[NSUUID.UUID.UUIDString stringByAppendingString:@".svg"]];
        CHECK([data writeToFile:path atomically:YES]);
        LCUCThemeRollingClip *clip = [LCUCThemeRollingClip clipWithFilePath:path maxPixelSize:64];
        CHECK([NSFileManager.defaultManager removeItemAtPath:path error:NULL]);
        CHECK(clip.frameCount == count && fabs(clip.totalDurationMs - 2000) < .001);
        CHECK([clip frameIndexForElapsedMs:2500 loop:YES didFinishOneShot:NULL] == 60);
        CHECK([clip frameIndexForElapsedMs:2500 loop:NO didFinishOneShot:NULL] == 47);
        CGImageRef halfway = [clip copyFrameCGImageAtIndex:24];
        NSData *later = Pixels(halfway);
        CHECK(halfway && ![first isEqual:later]);
        if (halfway) {
            const uint8_t *bytes = later.bytes;
            size_t row = 4 * CGImageGetBytesPerRow(halfway);
            CHECK(bytes[row + 19] == 0 && abs(bytes[row + 83] - 128) <= 1);
            CGImageRelease(halfway);
        }
        NSMutableDictionary *root = [@{@"schemaVersion":@1, @"version":@"1", @"author":@"test", @"states":@{@"idle":@[@"idle.svg"]},
            @"viewBox":@{@"x":@0,@"y":@0,@"width":@64,@"height":@32}} mutableCopy];
        NSFileManager *manager = NSFileManager.defaultManager;
        NSString *folder = [NSTemporaryDirectory() stringByAppendingPathComponent:NSUUID.UUID.UUIDString.lowercaseString];
        NSString *assets = [folder stringByAppendingPathComponent:@"assets"];
        CHECK([manager createDirectoryAtPath:assets withIntermediateDirectories:YES attributes:nil error:NULL]);
        CHECK([data writeToFile:[assets stringByAppendingPathComponent:@"idle.svg"] atomically:YES]);
        LCUCThemeCacheStore *store = [[LCUCThemeCacheStore alloc] initWithAnimCacheRootDir:nil];
        for (NSDictionary *mini in @[@{}, @{@"supported":@YES}, @{@"supported":@NO}]) {
            if (mini.count) root[@"miniMode"] = mini;
            NSData *manifest = [NSJSONSerialization dataWithJSONObject:root options:0 error:NULL];
            CHECK([manifest writeToFile:[folder stringByAppendingPathComponent:@"theme.json"] atomically:YES]);
            LCUCThemeSnapshot *snapshot = [store entryForFolder:folder][@"snapshot"];
            CGImageRef thumbnail = [store copyPreviewForSnapshot:snapshot folder:folder];
            CHECK(thumbnail && CGImageGetWidth(thumbnail) == 144 && !store.localEntry);
            if (thumbnail) CGImageRelease(thumbnail);
            BOOL supported = ![mini[@"supported"] isEqual:@NO];
            CHECK(snapshot && snapshot.miniSupported == supported);
            CHECK([[snapshot primaryFileForState:@"mini-idle" mini:YES] isEqual:@"idle.svg"] == supported);
            LCUCThemeStateMachine *machine = [[LCUCThemeStateMachine alloc] initWithSnapshot:snapshot nowMs:0];
            CHECK([machine dockOnEnterAtMs:1].miniMode == supported);
        }
        CHECK([@"<html>not an SVG document</html>" writeToFile:[assets stringByAppendingPathComponent:@"idle.svg"]
            atomically:YES encoding:NSUTF8StringEncoding error:NULL]);
        CHECK(![store entryForFolder:folder]);
        CHECK([manager removeItemAtPath:folder error:NULL]);
        for (int index = 1; index < argc; index++) CheckTheme(@(argv[index]));
        fprintf(stderr, "ThemeSVG unit tests finished: %d passed, %d failed\n", passed, failed);
        return failed != 0;
    }
}
