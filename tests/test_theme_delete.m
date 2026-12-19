#import <Foundation/Foundation.h>
static NSString *const kLCUCThemeFolder = @"LCUC.theme.manualFolder";
static NSString *const kLCUCSelectedThemeId = @"LCUC.selectedThemeId";
static NSString *const kLCUCStyle8Mode = @"LCUC.style8Mode";
#import "LCUCThemeDelete.h"

static int passed, failed;
#define CHECK(condition) do { if (condition) passed++; else { failed++; fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #condition); } } while (0)

int main(void) {
    @autoreleasepool {
        NSFileManager *manager = NSFileManager.defaultManager;
        NSString *suite = NSUUID.UUID.UUIDString;
        NSString *docs = [NSTemporaryDirectory() stringByAppendingPathComponent:suite];
        NSString *root = [docs stringByAppendingPathComponent:@"pets"];
        NSString *target = [root stringByAppendingPathComponent:@"cat"];
        NSString *other = [docs stringByAppendingPathComponent:@"outside"];
        NSString *nested = [target stringByAppendingPathComponent:@"assets"];
        NSData *manifest = [@"{\"miniMode\":{\"supported\":false}}" dataUsingEncoding:NSUTF8StringEncoding];
        for (NSString *path in @[root, target, nested, other]) {
            CHECK([manager createDirectoryAtPath:path withIntermediateDirectories:YES attributes:nil error:NULL]);
            CHECK([manifest writeToFile:[path stringByAppendingPathComponent:@"theme.json"] atomically:YES]);
        }
        LCUCThemeCacheStore *store = [[LCUCThemeCacheStore alloc] initWithAnimCacheRootDir:
            [docs stringByAppendingPathComponent:@"cache"]];
        NSDictionary *entry = @{@"folder":@"pets/cat", @"manifest":manifest, @"codex":@YES};
        NSArray *protected = @[root, other];
        CHECK([manager createSymbolicLinkAtPath:[root stringByAppendingPathComponent:@"link"]
                            withDestinationPath:other error:NULL]);
        for (NSString *folder in @[@"pets", @"pets/../outside", @"pets/cat/assets", @"pets/link", other]) {
            NSDictionary *invalid = @{@"folder":folder, @"manifest":manifest};
            CHECK(!LCUCDeleteThemeFolder(store, @"pets", invalid, protected, NULL));
        }
        CHECK(!LCUCDeleteThemeFolder(store, @"pets", @{}, protected, NULL));
        CHECK(!LCUCDeleteThemeFolder(store, @"pets", entry, @[other], NULL));
        NSArray *locked = @[root, target];
        CHECK(!LCUCDeleteThemeFolder(store, @"pets", entry, locked, NULL));
        LCUCThemeCacheStore *overlap = [[LCUCThemeCacheStore alloc] initWithAnimCacheRootDir:nested];
        overlap.documentsDirectory = docs;
        CHECK(!LCUCDeleteThemeFolder(overlap, @"pets", entry, protected, NULL));
        NSDictionary *stale = @{@"folder":@"pets/cat", @"manifest":[@"{}" dataUsingEncoding:NSUTF8StringEncoding]};
        CHECK(!LCUCDeleteThemeFolder(store, @"pets", stale, protected, NULL));
        CHECK(LCUCThemeIsDirectory(target) && LCUCThemeIsDirectory(other));
        store.localEntry = entry;
        CHECK(LCUCDeleteThemeFolder(store, @"pets", entry, locked, NULL));
        CHECK(!LCUCThemeIsDirectory(target) && LCUCThemeIsDirectory(root) && LCUCThemeIsDirectory(other));
        NSString *pet = [root stringByAppendingPathComponent:@"pet"];
        CHECK([manager createDirectoryAtPath:pet withIntermediateDirectories:NO attributes:nil error:NULL]);
        CHECK([manifest writeToFile:[pet stringByAppendingPathComponent:@"pet.json"] atomically:YES]);
        NSDictionary *unsupported = @{@"folder":pet, @"manifest":manifest, @"unsupported":@YES};
        CHECK(LCUCDeleteThemeFolder(store, root, unsupported, protected, NULL));
        CHECK(!LCUCThemeIsDirectory(pet));

        NSString *modern = [docs stringByAppendingPathComponent:LCUCDefaultPetsRelative()];
        NSString *modernPet = [modern stringByAppendingPathComponent:@"cat"];
        for (NSString *copyPath in @[modernPet, target]) {
            CHECK([manager createDirectoryAtPath:copyPath withIntermediateDirectories:YES attributes:nil error:NULL]);
            CHECK([manifest writeToFile:[copyPath stringByAppendingPathComponent:@"pet.json"] atomically:YES]);
        }
        NSDictionary *modernEntry = @{@"folder":[LCUCDefaultPetsRelative() stringByAppendingPathComponent:@"cat"],
                                      @"manifest":manifest, @"codex":@YES};
        NSArray *roots = @[root, modern];
        CHECK(!LCUCDeleteThemeFolder(store, @"pets", modernEntry, roots, NULL));
        CHECK(LCUCDeleteThemeFolder(store, LCUCDefaultPetsRelative(), modernEntry, roots, NULL));
        CHECK(!LCUCThemeIsDirectory(modernPet) && LCUCThemeIsDirectory(target));

        NSUserDefaults *defaults = [[NSUserDefaults alloc] initWithSuiteName:suite];
        [defaults setObject:@"pets/cat" forKey:kLCUCThemeFolder];
        [defaults setObject:@"cat" forKey:kLCUCSelectedThemeId];
        [defaults setObject:@"theme" forKey:kLCUCStyle8Mode];
        [defaults setInteger:8 forKey:@"LCUC.floatStyle"];
        CHECK(!LCUCClearDeletedThemeSelection(defaults, @"other/cat"));
        CHECK([[defaults stringForKey:kLCUCSelectedThemeId] isEqual:@"cat"]);
        CHECK(LCUCClearDeletedThemeSelection(defaults, @"pets/cat"));
        CHECK([defaults integerForKey:@"LCUC.floatStyle"] == 9);
        CHECK(![defaults objectForKey:kLCUCSelectedThemeId] && ![defaults objectForKey:kLCUCThemeFolder] &&
              ![defaults objectForKey:kLCUCStyle8Mode]);
        [defaults setObject:pet forKey:@"LCUC.theme.selectedFolder"];
        [defaults setInteger:5 forKey:@"LCUC.floatStyle"];
        CHECK(!LCUCClearDeletedThemeSelection(defaults, pet));
        CHECK([defaults integerForKey:@"LCUC.floatStyle"] == 5 && ![defaults objectForKey:@"LCUC.theme.selectedFolder"]);
        [defaults removePersistentDomainForName:suite];
        CHECK([manager removeItemAtPath:docs error:NULL]);
        printf("ThemeDelete unit tests finished: %d passed, %d failed\n", passed, failed);
        return failed != 0;
    }
}
