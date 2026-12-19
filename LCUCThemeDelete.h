#pragma once
#import "LCUCThemeResource.h"

static BOOL LCUCDeleteThemeFolder(LCUCThemeCacheStore *store, NSString *directory, NSDictionary *entry,
                                  NSArray<NSString *> *protectedDirectories, NSError **error) {
    NSString *folder = entry[@"folder"];
    NSString *name = folder.lastPathComponent;
    if (!LCUCThemeIsPermitted(name.lowercaseString) ||
        ![folder isEqual:[directory stringByAppendingPathComponent:name]]) return NO;
    NSString *root = [store directoryPath:directory];
    NSString *path = [store directoryPath:folder];
    if (!root || ![protectedDirectories containsObject:root] || !path ||
        ![path isEqual:[root stringByAppendingPathComponent:name]]) return NO;
    NSString *target = path.stringByResolvingSymlinksInPath;
    if (![target.stringByDeletingLastPathComponent isEqual:root.stringByResolvingSymlinksInPath]) return NO;
    NSString *prefix = [target stringByAppendingString:@"/"];
    NSString *cache = store.animCacheRootDir.stringByResolvingSymlinksInPath;
    if ([cache isEqual:target] || [cache hasPrefix:prefix]) return NO;
    for (NSString *protectedPath in protectedDirectories) {
        NSString *resolved = protectedPath.stringByResolvingSymlinksInPath;
        if ([resolved hasPrefix:prefix]) return NO;
        if ([resolved isEqual:target] && ![store.localEntry[@"folder"] isEqual:folder]) return NO;
    }
    NSData *manifest = entry[@"manifest"];
    if (!manifest.length ||
        (![LCUCReadThemeFile([path stringByAppendingPathComponent:@"theme.json"], 1024 * 1024) isEqual:manifest] &&
         ![LCUCReadThemeFile([path stringByAppendingPathComponent:@"pet.json"], 65536) isEqual:manifest])) return NO;
    return [NSFileManager.defaultManager removeItemAtPath:path error:error];
}

static BOOL LCUCClearDeletedThemeSelection(NSUserDefaults *defaults, NSString *folder) {
    NSString *saved = [defaults stringForKey:kLCUCThemeFolder] ?: [defaults stringForKey:@"LCUC.theme.selectedFolder"];
    if (![saved isEqual:folder]) return NO;
    [defaults removeObjectForKey:kLCUCThemeFolder];
    [defaults removeObjectForKey:@"LCUC.theme.selectedFolder"];
    [defaults removeObjectForKey:kLCUCSelectedThemeId];
    if (![[defaults stringForKey:kLCUCStyle8Mode] isEqual:@"theme"]) return NO;
    [defaults removeObjectForKey:kLCUCStyle8Mode];
    if ([defaults integerForKey:@"LCUC.floatStyle"] != 8) return NO;
    [defaults setInteger:9 forKey:@"LCUC.floatStyle"];
    return YES;
}
