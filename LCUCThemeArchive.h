#pragma once
#import "LCUCThemeTypes.h"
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
                               BOOL (^cancelled)(void), NSError **error) {
    const uint8_t *bytes = data.bytes;
    NSString *invalid = @"主题压缩包格式错误或不受支持。";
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
        if (cancelled && cancelled()) return LCUCArchiveFailure(error, @"已取消下载。");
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
        if (size > 48 * 1024 * 1024 || (total += size) > 512 * 1024 * 1024)
            return LCUCArchiveFailure(error, @"主题解压后超过大小限制。");

        const uint8_t *local = bytes + offset;
        NSUInteger start = offset + 30 + nameLength + LCUCZip16(local + 28);
        if (LCUCZip32(local) != 0x04034b50 || LCUCZip16(local + 8) != method ||
            LCUCZip16(local + 6) != LCUCZip16(record + 8) || LCUCZip16(local + 26) != nameLength ||
            start + compressed > central || memcmp(local + 30, record + 46, nameLength))
            return LCUCArchiveFailure(error, invalid);
        NSString *name = [[NSString alloc] initWithBytes:record + 46 length:nameLength encoding:NSUTF8StringEncoding];
        BOOL folder = [name hasSuffix:@"/"];
        if (folder) name = [name substringToIndex:name.length - 1];
        NSArray *parts = [name componentsSeparatedByString:@"/"];
        if (![parts.firstObject isEqual:themeId] || (!folder && parts.count < 2) ||
            [parts containsObject:@""] || [parts containsObject:@".."] || [parts containsObject:@"."] ||
            [name containsString:@"\\"] || [name containsString:@":"] ||
            [name rangeOfCharacterFromSet:NSCharacterSet.controlCharacterSet].location != NSNotFound)
            return LCUCArchiveFailure(error, @"主题压缩包包含不安全的路径。");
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

static BOOL LCUCInstallThemeArchive(NSURL *zip, NSString *directory, NSDictionary *entry,
                                   BOOL (^cancelled)(void), NSError **error) {
    NSFileManager *manager = NSFileManager.defaultManager;
    NSString *themeId = entry[@"id"];
    if (!LCUCThemeIsPermitted(themeId) || !directory.isAbsolutePath || !zip.isFileURL ||
        ![[manager attributesOfItemAtPath:directory error:NULL].fileType isEqual:NSFileTypeDirectory])
        return LCUCArchiveFailure(error, @"主题目录不可用。");
    NSString *target = [directory stringByAppendingPathComponent:themeId];
    if ([manager attributesOfItemAtPath:target error:NULL])
        return LCUCArchiveFailure(error, @"已有同名文件夹，请先移走原文件夹。");
    if (cancelled && cancelled()) return LCUCArchiveFailure(error, @"已取消下载。");
    NSDictionary *info = [manager attributesOfItemAtPath:zip.path error:error];
    if (!info) return NO;
    if (![info.fileType isEqual:NSFileTypeRegular] || info.fileSize > 256 * 1024 * 1024 ||
        info.fileSize != [entry[@"bytes"] unsignedLongLongValue])
        return LCUCArchiveFailure(error, @"主题压缩包大小异常。");
    NSData *data = [NSData dataWithContentsOfURL:zip options:NSDataReadingMappedAlways error:error];
    if (!data) return NO;
    if (data.length != info.fileSize || ![LCUCSHA256Hex(data) isEqual:entry[@"sha256"]])
        return LCUCArchiveFailure(error, @"主题压缩包校验失败，请重新下载。");
    NSString *stage = [directory stringByAppendingPathComponent:[@".lcuc-" stringByAppendingString:NSUUID.UUID.UUIDString]];
    if (![manager createDirectoryAtPath:stage withIntermediateDirectories:NO attributes:nil error:error]) return NO;
    @try {
        if (!LCUCExtractArchive(data, stage, themeId, cancelled, error)) return NO;
        NSString *folder = [stage stringByAppendingPathComponent:themeId];
        NSString *assets = [folder stringByAppendingPathComponent:@"assets"];
        NSString *path = [folder stringByAppendingPathComponent:@"theme.json"];
        NSDictionary *attrs = [manager attributesOfItemAtPath:path error:NULL];
        if (![attrs.fileType isEqual:NSFileTypeRegular] || attrs.fileSize > 1024 * 1024 ||
            ![manager contentsOfDirectoryAtPath:assets error:NULL].count)
            return LCUCArchiveFailure(error, @"主题缺少有效的清单或素材。");
        NSData *json = [NSData dataWithContentsOfFile:path options:0 error:error];
        if (!json) return NO;
        NSDictionary *manifest = [NSJSONSerialization JSONObjectWithData:json options:0 error:NULL];
        if (![manifest isKindOfClass:NSDictionary.class] || ![manifest[@"version"] isEqual:entry[@"version"]] ||
            ![manifest[@"id"] ?: themeId isEqual:themeId] || ![manifest[@"themeId"] ?: themeId isEqual:themeId])
            return LCUCArchiveFailure(error, @"主题清单与下载目录不匹配。");
        if (cancelled && cancelled()) return LCUCArchiveFailure(error, @"已取消下载。");
        return [manager moveItemAtPath:folder toPath:target error:error];
    } @finally {
        [manager removeItemAtPath:stage error:NULL];
    }
}
