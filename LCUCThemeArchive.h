#pragma once
#import "LCUCThemeTypes.h"
#import "LCUCCodexPet.h"
#import <compression.h>
#include <sys/stat.h>

static NSData *LCUCInflateRawBuffer(NSData *input, NSUInteger capacity) {
    NSMutableData *output = [NSMutableData dataWithLength:capacity];
    size_t length = compression_decode_buffer(output.mutableBytes, capacity, input.bytes, input.length,
                                             NULL, COMPRESSION_ZLIB);
    if (!length) return nil;
    output.length = length;
    return output;
}

static NSData *InflateRaw(NSData *input, NSUInteger outSize) {
    if (outSize > 16 * 1024 * 1024) return nil;
    if (!outSize) outSize = MIN(input.length * 4 + 65536, 16 * 1024 * 1024);
    return LCUCInflateRawBuffer(input, outSize);
}

static uint16_t LCUCZip16(const uint8_t *bytes) {
    return bytes[0] | (bytes[1] << 8);
}

static uint32_t LCUCZip32(const uint8_t *bytes) {
    return LCUCZip16(bytes) | ((uint32_t)LCUCZip16(bytes + 2) << 16);
}

static BOOL LCUCArchiveFailure(NSError **error, NSString *message) {
    if (error) *error = [NSError errorWithDomain:@"LCUCThemeArchive" code:1
                                        userInfo:@{NSLocalizedDescriptionKey:message}];
    return NO;
}

static BOOL LCUCExtractArchive(NSData *data, NSString *stage, NSString *themeId,
                               BOOL codex, BOOL (^cancelled)(void), NSError **error) {
    const uint8_t *bytes = data.bytes;
    NSString *invalid = LCUC_L(@"主题压缩包格式错误或不受支持。");
    NSInteger end = (NSInteger)data.length - 22;
    NSInteger minimum = MAX(0, (NSInteger)data.length - 65557);
    while (end >= minimum && (LCUCZip32(bytes + end) != 0x06054b50 ||
           end + 22 + LCUCZip16(bytes + end + 20) != data.length)) end--;
    if (end < minimum) return LCUCArchiveFailure(error, invalid);
    NSUInteger count = LCUCZip16(bytes + end + 10);
    NSUInteger central = LCUCZip32(bytes + end + 16);
    if (!count || count > 4096 || LCUCZip32(bytes + end + 4) ||
        LCUCZip16(bytes + end + 8) != count || central + LCUCZip32(bytes + end + 12) != end)
        return LCUCArchiveFailure(error, invalid);

    NSFileManager *manager = NSFileManager.defaultManager;
    NSUInteger cursor = central, total = 0;
    for (NSUInteger index = 0; index < count; index++) {
        if (cancelled && cancelled()) return LCUCArchiveFailure(error, LCUC_L(@"已取消下载。"));
        if (cursor + 46 > end || LCUCZip32(bytes + cursor) != 0x02014b50)
            return LCUCArchiveFailure(error, invalid);
        const uint8_t *record = bytes + cursor;
        NSUInteger method = LCUCZip16(record + 10);
        NSUInteger compressed = LCUCZip32(record + 20), size = LCUCZip32(record + 24);
        NSUInteger nameLength = LCUCZip16(record + 28);
        NSUInteger offset = LCUCZip32(record + 42);
        cursor += 46 + nameLength + LCUCZip16(record + 30) + LCUCZip16(record + 32);
        if (cursor > end || !nameLength || nameLength > 1024 || LCUCZip16(record + 34))
            return LCUCArchiveFailure(error, invalid);
        mode_t kind = LCUCZip16(record + 40) & S_IFMT;
        if (kind == S_IFLNK) continue;
        if ((kind && kind != S_IFDIR && kind != S_IFREG) || (method != 0 && method != 8) ||
            (LCUCZip16(record + 8) & 1) || offset + 30 > central)
            return LCUCArchiveFailure(error, invalid);
        if (size > (codex ? 16 : 48) * 1024 * 1024 || (total += size) > (codex ? 17 : 512) * 1024 * 1024)
            return LCUCArchiveFailure(error, LCUC_L(@"主题解压后超过大小限制。"));

        const uint8_t *local = bytes + offset;
        NSUInteger start = offset + 30 + nameLength + LCUCZip16(local + 28);
        if (LCUCZip32(local) != 0x04034b50 || LCUCZip16(local + 8) != method ||
            LCUCZip16(local + 6) != LCUCZip16(record + 8) || LCUCZip16(local + 26) != nameLength ||
            start + compressed > central || memcmp(local + 30, record + 46, nameLength))
            return LCUCArchiveFailure(error, invalid);
        NSString *name = [[NSString alloc] initWithBytes:record + 46 length:nameLength encoding:NSUTF8StringEncoding];
        if (!name.length) return LCUCArchiveFailure(error, invalid); // 非法 UTF-8 名为 nil，containsObject:nil 崩
        if (codex) {
            if (![@[@"pet.json", @"spritesheet.webp"] containsObject:name])
                return LCUCArchiveFailure(error, LCUC_L(@"Codex Pet 压缩包只能包含 pet.json 和 spritesheet.webp。"));
            if ([name isEqual:@"pet.json"] && size > 65536) return LCUCArchiveFailure(error, invalid);
            name = [themeId stringByAppendingPathComponent:name];
        }
        BOOL folder = [name hasSuffix:@"/"];
        if (folder) name = [name substringToIndex:name.length - 1];
        NSArray *parts = [name componentsSeparatedByString:@"/"];
        if (![parts.firstObject isEqual:themeId] || (!folder && parts.count < 2) ||
            [parts containsObject:@""] || [parts containsObject:@".."] || [parts containsObject:@"."] ||
            [name containsString:@"\\"] || [name containsString:@":"] ||
            [name rangeOfCharacterFromSet:NSCharacterSet.controlCharacterSet].location != NSNotFound)
            return LCUCArchiveFailure(error, LCUC_L(@"主题压缩包包含不安全的路径。"));
        NSString *path = [stage stringByAppendingPathComponent:name];
        if (![manager createDirectoryAtPath:folder ? path : path.stringByDeletingLastPathComponent
                withIntermediateDirectories:YES attributes:nil error:error]) return NO;
        if (folder) continue;
        NSError *writeError = nil;
        BOOL written = NO;
        @autoreleasepool {
            NSData *payload = [NSData dataWithBytesNoCopy:(void *)(bytes + start) length:compressed freeWhenDone:NO];
            if (method == 8) {
                if (!size && compressed == 2 && bytes[start] == 3 && bytes[start + 1] == 0) payload = NSData.data;
                else payload = LCUCInflateRawBuffer(payload, size + 1);
            }
            if (payload && payload.length == size && codex) {
                uint32_t crc = UINT32_MAX;
                static uint32_t table[256];
                static dispatch_once_t once;
                dispatch_once(&once, ^{
                    for (uint32_t value = 0; value < 256; value++) {
                        uint32_t next = value;
                        for (NSUInteger bit = 0; bit < 8; bit++) next = (next >> 1) ^ ((next & 1) ? 0xedb88320U : 0);
                        table[value] = next;
                    }
                });
                const uint8_t *content = payload.bytes;
                for (NSUInteger position = 0; position < payload.length; position++) crc = table[(crc ^ content[position]) & 255] ^ (crc >> 8);
                if ((crc ^ UINT32_MAX) != LCUCZip32(record + 16)) payload = nil;
            }
            if (payload && payload.length == size)
                written = [payload writeToFile:path options:NSDataWritingWithoutOverwriting error:&writeError];
        }
        if (!written) {
            if (!writeError) return LCUCArchiveFailure(error, invalid);
            if (error) *error = writeError;
            return NO;
        }
    }
    return cursor == end || LCUCArchiveFailure(error, invalid);
}

static int64_t LCUCThemeDownloadLimit(NSDictionary *entry) {
    if (![entry isKindOfClass:NSDictionary.class]) return 0;
    NSNumber *codex = entry[@"codex"];
    if (codex && ![codex isKindOfClass:NSNumber.class]) return 0;
    if (codex.boolValue) return 20 * 1024 * 1024;
    double bytes = 0;
    if (!LCUCThemeParseFiniteNumber(entry[@"bytes"], &bytes) || bytes < 1 ||
        bytes > 256 * 1024 * 1024 || floor(bytes) != bytes) return 0;
    return (int64_t)bytes;
}

static BOOL LCUCInstallThemeArchive(NSURL *zip, NSString *directory, NSDictionary *entry,
                                   BOOL (^cancelled)(void), NSError **error) {
    NSFileManager *manager = NSFileManager.defaultManager;
    int64_t limit = LCUCThemeDownloadLimit(entry);
    if (!limit) return LCUCArchiveFailure(error, LCUC_L(@"主题压缩包大小异常。"));
    NSString *themeId = entry[@"id"];
    BOOL codex = [entry[@"codex"] boolValue];
    if (!LCUCThemeIsPermitted(themeId) || !directory.isAbsolutePath || !zip.isFileURL ||
        ![[manager attributesOfItemAtPath:directory error:NULL].fileType isEqual:NSFileTypeDirectory])
        return LCUCArchiveFailure(error, LCUC_L(@"主题目录不可用。"));
    NSString *target = [directory stringByAppendingPathComponent:themeId];
    if ([manager attributesOfItemAtPath:target error:NULL])
        return LCUCArchiveFailure(error, LCUC_L(@"已有同名文件夹，请先移走原文件夹。"));
    if (cancelled && cancelled()) return LCUCArchiveFailure(error, LCUC_L(@"已取消下载。"));
    NSDictionary *info = [manager attributesOfItemAtPath:zip.path error:error];
    if (!info) return NO;
    if (![info.fileType isEqual:NSFileTypeRegular] || !info.fileSize ||
        (codex ? info.fileSize > (uint64_t)limit : info.fileSize != (uint64_t)limit))
        return LCUCArchiveFailure(error, LCUC_L(@"主题压缩包大小异常。"));
    NSData *data = [NSData dataWithContentsOfURL:zip options:NSDataReadingMappedAlways error:error];
    if (!data) return NO;
    if (data.length != info.fileSize || (!codex && ![LCUCSHA256Hex(data) isEqual:entry[@"sha256"]]))
        return LCUCArchiveFailure(error, LCUC_L(@"主题压缩包校验失败，请重新下载。"));
    NSString *stage = [directory stringByAppendingPathComponent:[@".lcuc-" stringByAppendingString:NSUUID.UUID.UUIDString]];
    if (![manager createDirectoryAtPath:stage withIntermediateDirectories:NO attributes:nil error:error]) return NO;
    @try {
        if (!LCUCExtractArchive(data, stage, themeId, codex, cancelled, error)) return NO;
        NSString *folder = [stage stringByAppendingPathComponent:themeId];
        if (codex) {
            NSData *json = [NSData dataWithContentsOfFile:[folder stringByAppendingPathComponent:@"pet.json"]];
            NSDictionary *pet = LCUCParseCodexManifest(json, themeId);
            NSData *sheetData = [NSData dataWithContentsOfFile:[folder stringByAppendingPathComponent:@"spritesheet.webp"]];
            CGImageRef sheet = pet ? LCUCCopyCodexSheet(sheetData, [pet[@"spriteVersionNumber"] unsignedIntegerValue]) : NULL;
            if (!sheet) return LCUCArchiveFailure(error, LCUC_L(@"Codex Pet 清单或精灵图尺寸无效。"));
            CGImageRelease(sheet);
            if (cancelled && cancelled()) return LCUCArchiveFailure(error, LCUC_L(@"已取消下载。"));
            return [manager moveItemAtPath:folder toPath:target error:error];
        }
        NSString *assets = [folder stringByAppendingPathComponent:@"assets"];
        NSString *path = [folder stringByAppendingPathComponent:@"theme.json"];
        NSDictionary *attrs = [manager attributesOfItemAtPath:path error:NULL];
        if (![attrs.fileType isEqual:NSFileTypeRegular] || attrs.fileSize > 1024 * 1024 ||
            ![manager contentsOfDirectoryAtPath:assets error:NULL].count)
            return LCUCArchiveFailure(error, LCUC_L(@"主题缺少有效的清单或素材。"));
        NSData *json = [NSData dataWithContentsOfFile:path options:0 error:error];
        if (!json) return NO;
        NSDictionary *manifest = [NSJSONSerialization JSONObjectWithData:json options:0 error:NULL];
        if (![manifest isKindOfClass:NSDictionary.class] || ![manifest[@"version"] isEqual:entry[@"version"]] ||
            ![manifest[@"id"] ?: themeId isEqual:themeId] || ![manifest[@"themeId"] ?: themeId isEqual:themeId])
            return LCUCArchiveFailure(error, LCUC_L(@"主题清单与下载目录不匹配。"));
        LCUCThemeSnapshot *snapshot = [LCUCThemeSnapshot localSnapshotWithData:json folderName:themeId];
        NSArray<NSString *> *core = snapshot.coreBootstrapFiles;
        if (!core.count)
            return LCUCArchiveFailure(error, LCUC_L(@"主题清单无效，已取消安装。"));
        for (NSString *file in core) {
            if (cancelled && cancelled()) return LCUCArchiveFailure(error, LCUC_L(@"已取消下载。"));
            BOOL valid = NO;
            @autoreleasepool {
                NSString *asset = [assets stringByAppendingPathComponent:file];
                NSData *content = [NSData dataWithContentsOfFile:asset options:NSDataReadingMappedIfSafe error:NULL];
                valid = LCUCThemeValidateAssetData(content, LCUCThemeExpectedExtension(file), NULL);
            }
            if (!valid) return LCUCArchiveFailure(error, LCUC_L(@"主题缺少有效的清单或素材。"));
        }
        if (cancelled && cancelled()) return LCUCArchiveFailure(error, LCUC_L(@"已取消下载。"));
        return [manager moveItemAtPath:folder toPath:target error:error];
    } @finally {
        [manager removeItemAtPath:stage error:NULL];
    }
}
