#pragma once
#import <Foundation/Foundation.h>
#include <stdlib.h>

@interface NSUserDefaults (LCUCStorageAccess)
+ (NSUserDefaults *)lcUserDefaults;
+ (NSUserDefaults *)lcSharedDefaults;
+ (NSString *)lcAppGroupPath;
+ (bool)isLiveProcess;
@end

static inline NSString *LCUCHostHome(void) {
    const char *value = getenv("LC_HOME_PATH");
    NSString *home = value ? [NSString stringWithUTF8String:value] : nil;
    return home.isAbsolutePath ? home : nil;
}

static inline NSString *LCUCDocuments(void) {
    NSString *home = LCUCHostHome();
    if (home) return [home stringByAppendingPathComponent:@"Documents"];
    return NSSearchPathForDirectoriesInDomains(NSDocumentDirectory, NSUserDomainMask, YES).firstObject;
}

static inline NSUserDefaults *LCUCHostDefaults(void) {
    if ([NSUserDefaults respondsToSelector:@selector(isLiveProcess)] && NSUserDefaults.isLiveProcess) return nil;
    NSUserDefaults *host = [NSUserDefaults respondsToSelector:@selector(lcUserDefaults)] ? NSUserDefaults.lcUserDefaults : nil;
    if (host) return host;
    NSString *home = LCUCHostHome();
    if (home && ![home.stringByStandardizingPath isEqual:NSHomeDirectory().stringByStandardizingPath]) return nil;
    return NSUserDefaults.standardUserDefaults;
}

static inline void LCUCMigrateLegacyPreferences(NSUserDefaults *legacy, NSUserDefaults *shared) {
    NSString *marker = @"LCUC.legacyMigration.v2";
    if (!legacy || !shared || legacy == shared || [shared boolForKey:marker]) return;
    NSDictionary *values = legacy.dictionaryRepresentation;
    for (NSString *key in values) {
        if (![key hasPrefix:@"LCUC."] || [key isEqual:@"LCUC.starting"] ||
            [key isEqual:@"LCUC.bannerClass"] || [key isEqual:@"LCUC.lastDiag"] ||
            [key.lowercaseString containsString:@"token"]) continue;
        if (![shared objectForKey:key]) [shared setObject:values[key] forKey:key];
    }
    [shared setBool:YES forKey:marker];
}

static inline NSUserDefaults *UD(void) {
    static NSUserDefaults *shared;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        NSUserDefaults *legacy = NSUserDefaults.standardUserDefaults;
        if ([NSUserDefaults respondsToSelector:@selector(lcSharedDefaults)]) shared = NSUserDefaults.lcSharedDefaults;
        if (!shared) shared = LCUCHostDefaults();
        LCUCMigrateLegacyPreferences(legacy, shared);
    });
    return shared;
}

static inline id LCUCHostSources(void) {
    NSUserDefaults *host = LCUCHostDefaults();
    NSString *key = @"LCUC.hostSources";
    if (!host) return [UD() objectForKey:key];
    id sources = [host objectForKey:@"LCAltStoreSourceURLs"] ?: @[];
    if (![sources isEqual:[UD() objectForKey:key]]) [UD() setObject:sources forKey:key];
    return sources;
}
