// test_self_update_verify.m — 本体自更新完整性校验离线测试（纯 C，macOS/Linux 均可编）
// 覆盖：正常 thin/fat、截断、size 不符、digest 不符/缺失/格式、segment 越界、
// 代码签名越界、32 位与无 arm64 切片拒绝、带版本号旧文件名判定、SHA-256 向量。
// 可选 argv[1]=真实 LCUpdateChecker.dylib 路径，额外验真实产物能过校验。
#import "LCUCSelfUpdateVerify.h"
#include <stdio.h>
#include <stdlib.h>

static int pass = 0, fail = 0;
#define CHECK(c, m) do { if (c) pass++; else { fail++; fprintf(stderr, "[FAIL] %s\n", m); } } while (0)

static void Put32LE(uint8_t *p, uint32_t v) { p[0]=v; p[1]=v>>8; p[2]=v>>16; p[3]=v>>24; }
static void Put64LE(uint8_t *p, uint64_t v) { Put32LE(p, (uint32_t)v); Put32LE(p+4, (uint32_t)(v>>32)); }
static void Put32BE(uint8_t *p, uint32_t v) { p[0]=v>>24; p[1]=v>>16; p[2]=v>>8; p[3]=v; }

// 构造最小合法 arm64 dylib：header + __TEXT(fileoff0) + __LINKEDIT + LC_CODE_SIGNATURE，
// 总长 total，segment/签名范围都落在 total 内。返回实际写入长度（=total）。
static size_t BuildThin(uint8_t *b, size_t total) {
    memset(b, 0, total);
    b[0]=0xcf; b[1]=0xfa; b[2]=0xed; b[3]=0xfe;          // MH_MAGIC_64
    Put32LE(b+4, 0x0100000c);                            // CPU_TYPE_ARM64
    Put32LE(b+8, 0);                                     // cpusubtype
    Put32LE(b+12, 6);                                    // MH_DYLIB
    Put32LE(b+16, 3);                                    // ncmds
    Put32LE(b+20, 72+72+16);                             // sizeofcmds
    uint8_t *seg = b + 32;                               // __TEXT
    Put32LE(seg, 0x19); Put32LE(seg+4, 72);
    memcpy(seg+8, "__TEXT", 6);
    Put64LE(seg+24, 0); Put64LE(seg+32, total);          // vmaddr/vmsize
    Put64LE(seg+40, 0); Put64LE(seg+48, total - 256);    // fileoff/filesize
    seg += 72;                                           // __LINKEDIT
    Put32LE(seg, 0x19); Put32LE(seg+4, 72);
    memcpy(seg+8, "__LINKEDIT", 10);
    Put64LE(seg+24, total); Put64LE(seg+32, 256);
    Put64LE(seg+40, total - 256); Put64LE(seg+48, 256);
    seg += 72;                                           // LC_CODE_SIGNATURE
    Put32LE(seg, 0x1d); Put32LE(seg+4, 16);
    Put32LE(seg+8, (uint32_t)(total - 128));             // dataoff
    Put32LE(seg+12, 128);                                // datasize
    return total;
}

int main(int argc, char **argv) {
    // ---- SHA-256 已知向量 ----
    char hex[65];
    LCUCSha256Hex((const uint8_t *)"", 0, hex);
    CHECK(strcmp(hex, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855") == 0, "sha256 empty");
    LCUCSha256Hex((const uint8_t *)"abc", 3, hex);
    CHECK(strcmp(hex, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") == 0, "sha256 abc");
    {   // 100 万个 'a'（跨多块+填充边界）
        uint8_t *buf = malloc(1000000); memset(buf, 'a', 1000000);
        LCUCSha256Hex(buf, 1000000, hex); free(buf);
        CHECK(strcmp(hex, "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0") == 0, "sha256 1M a");
    }

    static uint8_t thin[8192];
    size_t thinLen = BuildThin(thin, 4096);
    char thinHex[65]; LCUCSha256Hex(thin, thinLen, thinHex);
    char digest[80]; snprintf(digest, sizeof(digest), "sha256:%s", thinHex);
    int checked = -1;

    // ---- 正常文件：size+digest 全对 ----
    CHECK(LCUCVerifySelfDylib(thin, thinLen, thinLen, digest, &checked) == LCUCVerifyOK && checked == 1,
          "thin ok size+digest");
    // digest 缺失/不可解析：跳过但结构校验照常，checked=0 供调用方记日志
    checked = -1;
    CHECK(LCUCVerifySelfDylib(thin, thinLen, thinLen, NULL, &checked) == LCUCVerifyOK && checked == 0,
          "thin ok no digest");
    checked = -1;
    CHECK(LCUCVerifySelfDylib(thin, thinLen, 0, "sha512:abcd", &checked) == LCUCVerifyOK && checked == 0,
          "thin ok unknown digest format skipped");
    // 裸 hex + 大写
    char upper[65]; for (int i = 0; i < 64; i++) upper[i] = thinHex[i] >= 'a' ? thinHex[i] - 32 : thinHex[i]; upper[64] = 0;
    CHECK(LCUCVerifySelfDylib(thin, thinLen, thinLen, upper, NULL) == LCUCVerifyOK, "thin ok bare upper digest");

    // ---- size 不符（截断下载先在这里暴露）----
    CHECK(LCUCVerifySelfDylib(thin, thinLen - 100, thinLen, NULL, NULL) == LCUCVerifySizeMismatch,
          "truncated vs exact size");
    CHECK(LCUCVerifySelfDylib(thin, thinLen, thinLen + 1, NULL, NULL) == LCUCVerifySizeMismatch,
          "size mismatch larger expected");

    // ---- digest 不符（同 size 内容被换/损坏）----
    static uint8_t mutated[8192]; memcpy(mutated, thin, thinLen); mutated[2000] ^= 0xff;
    CHECK(LCUCVerifySelfDylib(mutated, thinLen, thinLen, digest, NULL) == LCUCVerifyDigestMismatch,
          "digest mismatch");

    // ---- 截断且无 size/digest 可比：靠 segment 范围暴露 ----
    CHECK(LCUCVerifySelfDylib(thin, thinLen - 100, 0, NULL, NULL) == LCUCVerifySegmentOutOfRange,
          "truncated segment out of range");
    CHECK(LCUCVerifySelfDylib(thin, 100, 0, NULL, NULL) == LCUCVerifyTruncated,
          "truncated load commands");
    CHECK(LCUCVerifySelfDylib(thin, 16, 0, NULL, NULL) == LCUCVerifyTruncated, "truncated header");

    // ---- segment 越界变体 ----
    memcpy(mutated, thin, thinLen);
    Put64LE(mutated + 32 + 48, thinLen + 4096);          // __TEXT filesize 超文件（且 >vmsize）
    CHECK(LCUCVerifySelfDylib(mutated, thinLen, 0, NULL, NULL) == LCUCVerifySegmentOutOfRange,
          "segment filesize beyond eof");
    memcpy(mutated, thin, thinLen);
    Put64LE(mutated + 32 + 72 + 40, 0xfffffffffffff000ULL); // __LINKEDIT fileoff 溢出型越界
    Put64LE(mutated + 32 + 72 + 48, 0x2000);
    Put64LE(mutated + 32 + 72 + 32, 0x2000);
    CHECK(LCUCVerifySelfDylib(mutated, thinLen, 0, NULL, NULL) == LCUCVerifySegmentOutOfRange,
          "segment fileoff overflow");
    memcpy(mutated, thin, thinLen);
    Put32LE(mutated + 32 + 144 + 12, 4096);              // 代码签名 datasize 越界
    CHECK(LCUCVerifySelfDylib(mutated, thinLen, 0, NULL, NULL) == LCUCVerifySegmentOutOfRange,
          "code signature out of range");

    // ---- 不认识/不接受的格式明确拒绝 ----
    memcpy(mutated, thin, thinLen); mutated[0] = 0xce;   // 32 位 MH_MAGIC
    CHECK(LCUCVerifySelfDylib(mutated, thinLen, 0, NULL, NULL) == LCUCVerifyUnsupportedFormat, "32bit rejected");
    memcpy(mutated, thin, thinLen);                      // 反字节序 MH_CIGAM_64
    mutated[0]=0xfe; mutated[1]=0xed; mutated[2]=0xfa; mutated[3]=0xcf;
    CHECK(LCUCVerifySelfDylib(mutated, thinLen, 0, NULL, NULL) == LCUCVerifyUnsupportedFormat, "cigam rejected");
    memcpy(mutated, thin, thinLen); Put32LE(mutated + 4, 0x01000007);  // x86_64 thin
    CHECK(LCUCVerifySelfDylib(mutated, thinLen, 0, NULL, NULL) == LCUCVerifyUnsupportedFormat, "x86_64 thin rejected");
    memcpy(mutated, thin, thinLen); Put32LE(mutated + 12, 2);          // MH_EXECUTE
    CHECK(LCUCVerifySelfDylib(mutated, thinLen, 0, NULL, NULL) == LCUCVerifyNotDylib, "execute rejected");
    memset(mutated, 0, 4096); memcpy(mutated, "<html>not a dylib</html>", 24);
    CHECK(LCUCVerifySelfDylib(mutated, 4096, 0, NULL, NULL) == LCUCVerifyUnsupportedFormat, "html rejected");

    // ---- fat：arm64 + x86_64 双切片正常；无 arm64 拒绝；切片截断拒绝 ----
    static uint8_t fat[16384];
    size_t sliceOff = 8 + 2 * 20;
    sliceOff = (sliceOff + 4095) & ~(size_t)4095;        // 4K 对齐
    memset(fat, 0, sizeof(fat));
    fat[0]=0xca; fat[1]=0xfe; fat[2]=0xba; fat[3]=0xbe;
    Put32BE(fat + 4, 2);
    Put32BE(fat + 8, 0x01000007);                        // x86_64 切片（只验范围）
    Put32BE(fat + 16, (uint32_t)(sliceOff + thinLen));
    Put32BE(fat + 20, 2048);
    Put32BE(fat + 28, 0x0100000c);                       // arm64 切片
    Put32BE(fat + 36, (uint32_t)sliceOff);
    Put32BE(fat + 40, (uint32_t)thinLen);
    memcpy(fat + sliceOff, thin, thinLen);
    size_t fatLen = sliceOff + thinLen + 2048;
    CHECK(LCUCVerifySelfDylib(fat, fatLen, fatLen, NULL, NULL) == LCUCVerifyOK, "fat arm64+x86_64 ok");
    CHECK(LCUCVerifySelfDylib(fat, fatLen - 1024, 0, NULL, NULL) == LCUCVerifySegmentOutOfRange,
          "fat truncated slice");
    Put32BE(fat + 28, 0x01000007);                       // 两片都不是 arm64
    CHECK(LCUCVerifySelfDylib(fat, fatLen, 0, NULL, NULL) == LCUCVerifyNoArm64Slice, "fat no arm64 rejected");
    Put32BE(fat + 28, 0x0100000c);
    fat[sliceOff + 2000] ^= 0xff;                        // arm64 切片内容损坏但结构未坏：
    char fatHex[65]; LCUCSha256Hex(fat, fatLen, fatHex); // 靠 digest 抓
    char fatDigest[80]; snprintf(fatDigest, sizeof(fatDigest), "sha256:%s", fatHex);
    fat[sliceOff + 2000] ^= 0xff;
    CHECK(LCUCVerifySelfDylib(fat, fatLen, fatLen, fatDigest, NULL) == LCUCVerifyDigestMismatch,
          "fat digest mismatch");

    // ---- 带版本号旧文件名判定（清理共存残留，宁可漏删不可误删）----
    CHECK(LCUCIsVersionedSelfDylibName("LCUpdateChecker-0.9.7.dylib") == 1, "versioned 0.9.7");
    CHECK(LCUCIsVersionedSelfDylibName("LCUpdateChecker-v0.9.dylib") == 1, "versioned v0.9");
    CHECK(LCUCIsVersionedSelfDylibName("LCUpdateChecker-1.0.0.1.dylib") == 1, "versioned 4 parts");
    CHECK(LCUCIsVersionedSelfDylibName("LCUpdateChecker.dylib") == 0, "fixed name kept");
    CHECK(LCUCIsVersionedSelfDylibName("LCUpdateChecker-backup.dylib") == 0, "backup kept");
    CHECK(LCUCIsVersionedSelfDylibName("LCUpdateChecker-0.9.7-backup.dylib") == 0, "versioned backup kept");
    CHECK(LCUCIsVersionedSelfDylibName("LCUpdateChecker-1.dylib") == 0, "single number kept");
    CHECK(LCUCIsVersionedSelfDylibName("OtherTweak-1.2.3.dylib") == 0, "other tweak kept");
    CHECK(LCUCIsVersionedSelfDylibName("LCUpdateChecker-0.9.7.dylib.bak") == 0, "bak kept");
    CHECK(LCUCIsVersionedSelfDylibName(NULL) == 0, "null kept");

    // ---- 可选：真实产物 ----
    if (argc > 1) {
        FILE *f = fopen(argv[1], "rb");
        if (!f) { fprintf(stderr, "[FAIL] cannot open %s\n", argv[1]); fail++; }
        else {
            fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
            uint8_t *buf = malloc(n);
            if (fread(buf, 1, n, f) != (size_t)n) { fprintf(stderr, "[FAIL] read %s\n", argv[1]); fail++; }
            else {
                char realHex[65]; LCUCSha256Hex(buf, n, realHex);
                char realDigest[80]; snprintf(realDigest, sizeof(realDigest), "sha256:%s", realHex);
                CHECK(LCUCVerifySelfDylib(buf, n, n, realDigest, NULL) == LCUCVerifyOK, "real dylib ok");
                CHECK(LCUCVerifySelfDylib(buf, n - 4096, 0, NULL, NULL) != LCUCVerifyOK, "real dylib truncated rejected");
                printf("real dylib: %ld bytes sha256=%s\n", n, realHex);
            }
            free(buf); fclose(f);
        }
    }

    printf("self_update_verify: %d passed, %d failed\n", pass, fail);
    return fail ? 1 : 0;
}
