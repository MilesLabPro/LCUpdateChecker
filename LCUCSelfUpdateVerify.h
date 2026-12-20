// LCUCSelfUpdateVerify.h — 本体自更新下载完整性校验（纯 C，无 Foundation/UIKit 依赖，可离线测试）
//
// 背景：旧版自更新只验 HTTP 状态、大小范围与 Mach-O magic，截断/损坏的下载
// 也可能覆盖 Tweaks 里的旧版，导致重启后插件加载失败。本头提供落盘前校验：
//   1. GitHub asset 精确 size（API 给了就必须逐字节相等）
//   2. GitHub asset digest sha256（API 给了就验；没给/格式不认识则跳过并由调用方记日志）
//   3. Mach-O 结构：thin arm64 dylib 或含 arm64 切片的 fat；逐条 load command
//      校验 LC_SEGMENT_64 的 fileoff+filesize、LC_CODE_SIGNATURE 的 dataoff+datasize
//      都落在文件范围内；不认识的格式（32 位、字节序反转、无 arm64 切片等）明确拒绝。
// 任一失败调用方都不得覆盖旧版。
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

typedef enum {
    LCUCVerifyOK = 0,
    LCUCVerifySizeMismatch,       // 与 asset 精确 size 不符（多为截断/下错文件）
    LCUCVerifyDigestMismatch,     // sha256 与 asset digest 不符
    LCUCVerifyUnsupportedFormat,  // 不是 thin arm64 / 含 arm64 的 fat（32 位、反字节序等）
    LCUCVerifyTruncated,          // 头/load commands 本身超出文件范围
    LCUCVerifySegmentOutOfRange,  // segment/代码签名 fileoff+filesize 越界
    LCUCVerifyNotDylib,           // filetype 不是 MH_DYLIB
    LCUCVerifyNoArm64Slice,       // fat 里没有 arm64 切片
} LCUCVerifyResult;

static inline const char *LCUCVerifyResultName(LCUCVerifyResult r) {
    switch (r) {
        case LCUCVerifyOK: return "ok";
        case LCUCVerifySizeMismatch: return "size-mismatch";
        case LCUCVerifyDigestMismatch: return "digest-mismatch";
        case LCUCVerifyUnsupportedFormat: return "unsupported-format";
        case LCUCVerifyTruncated: return "truncated";
        case LCUCVerifySegmentOutOfRange: return "segment-out-of-range";
        case LCUCVerifyNotDylib: return "not-dylib";
        case LCUCVerifyNoArm64Slice: return "no-arm64-slice";
    }
    return "unknown";
}

// ---------- SHA-256（自带实现，避免依赖 CommonCrypto 才能离线测） ----------
typedef struct {
    uint32_t h[8];
    uint64_t total;
    uint8_t buf[64];
    size_t buflen;
} LCUCSha256;

static inline uint32_t LCUC_ROR32(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }

static inline void LCUCSha256Block(LCUCSha256 *s, const uint8_t *p) {
    static const uint32_t K[64] = {
        0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
        0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
        0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
        0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
        0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
        0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
        0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
        0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
    uint32_t w[64];
    for (int i = 0; i < 16; i++)
        w[i] = ((uint32_t)p[i*4] << 24) | ((uint32_t)p[i*4+1] << 16) | ((uint32_t)p[i*4+2] << 8) | p[i*4+3];
    for (int i = 16; i < 64; i++) {
        uint32_t s0 = LCUC_ROR32(w[i-15],7) ^ LCUC_ROR32(w[i-15],18) ^ (w[i-15] >> 3);
        uint32_t s1 = LCUC_ROR32(w[i-2],17) ^ LCUC_ROR32(w[i-2],19) ^ (w[i-2] >> 10);
        w[i] = w[i-16] + s0 + w[i-7] + s1;
    }
    uint32_t a=s->h[0],b=s->h[1],c=s->h[2],d=s->h[3],e=s->h[4],f=s->h[5],g=s->h[6],h=s->h[7];
    for (int i = 0; i < 64; i++) {
        uint32_t S1 = LCUC_ROR32(e,6) ^ LCUC_ROR32(e,11) ^ LCUC_ROR32(e,25);
        uint32_t ch = (e & f) ^ (~e & g);
        uint32_t t1 = h + S1 + ch + K[i] + w[i];
        uint32_t S0 = LCUC_ROR32(a,2) ^ LCUC_ROR32(a,13) ^ LCUC_ROR32(a,22);
        uint32_t mj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t t2 = S0 + mj;
        h=g; g=f; f=e; e=d+t1; d=c; c=b; b=a; a=t1+t2;
    }
    s->h[0]+=a; s->h[1]+=b; s->h[2]+=c; s->h[3]+=d; s->h[4]+=e; s->h[5]+=f; s->h[6]+=g; s->h[7]+=h;
}

static inline void LCUCSha256Init(LCUCSha256 *s) {
    s->h[0]=0x6a09e667; s->h[1]=0xbb67ae85; s->h[2]=0x3c6ef372; s->h[3]=0xa54ff53a;
    s->h[4]=0x510e527f; s->h[5]=0x9b05688c; s->h[6]=0x1f83d9ab; s->h[7]=0x5be0cd19;
    s->total = 0; s->buflen = 0;
}

static inline void LCUCSha256Update(LCUCSha256 *s, const uint8_t *p, size_t n) {
    s->total += n;
    while (n) {
        size_t take = 64 - s->buflen;
        if (take > n) take = n;
        memcpy(s->buf + s->buflen, p, take);
        s->buflen += take; p += take; n -= take;
        if (s->buflen == 64) { LCUCSha256Block(s, s->buf); s->buflen = 0; }
    }
}

static inline void LCUCSha256Final(LCUCSha256 *s, uint8_t out[32]) {
    uint64_t bits = s->total * 8;
    uint8_t pad = 0x80;
    LCUCSha256Update(s, &pad, 1);
    uint8_t zero = 0;
    while (s->buflen != 56) LCUCSha256Update(s, &zero, 1);
    uint8_t lenbuf[8];
    for (int i = 0; i < 8; i++) lenbuf[i] = (uint8_t)(bits >> (56 - 8*i));
    // 直接喂长度块，绕过 total 累计
    memcpy(s->buf + 56, lenbuf, 8);
    LCUCSha256Block(s, s->buf);
    for (int i = 0; i < 8; i++) {
        out[i*4]   = (uint8_t)(s->h[i] >> 24);
        out[i*4+1] = (uint8_t)(s->h[i] >> 16);
        out[i*4+2] = (uint8_t)(s->h[i] >> 8);
        out[i*4+3] = (uint8_t)s->h[i];
    }
}

// 输出 64 字符小写 hex + NUL
static inline void LCUCSha256Hex(const uint8_t *p, size_t n, char out[65]) {
    LCUCSha256 s; LCUCSha256Init(&s); LCUCSha256Update(&s, p, n);
    uint8_t dig[32]; LCUCSha256Final(&s, dig);
    static const char *hex = "0123456789abcdef";
    for (int i = 0; i < 32; i++) { out[i*2] = hex[dig[i] >> 4]; out[i*2+1] = hex[dig[i] & 15]; }
    out[64] = 0;
}

// ---------- 小端/大端读取（不依赖宿主字节序与对齐） ----------
static inline uint32_t LCUC_RD32LE(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static inline uint64_t LCUC_RD64LE(const uint8_t *p) {
    return (uint64_t)LCUC_RD32LE(p) | ((uint64_t)LCUC_RD32LE(p + 4) << 32);
}
static inline uint32_t LCUC_RD32BE(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}
static inline uint64_t LCUC_RD64BE(const uint8_t *p) {
    return ((uint64_t)LCUC_RD32BE(p) << 32) | LCUC_RD32BE(p + 4);
}
// [off, off+size) 是否完整落在 [0,len) 内（防溢出）
static inline int LCUC_RangeOK(uint64_t off, uint64_t size, uint64_t len) {
    return off <= len && size <= len - off;
}

// ---------- thin arm64 Mach-O 校验 ----------
#define LCUC_CPU_TYPE_ARM64 0x0100000Cu
#define LCUC_MH_DYLIB 6u
#define LCUC_LC_SEGMENT_64 0x19u
#define LCUC_LC_CODE_SIGNATURE 0x1du

static inline LCUCVerifyResult LCUCVerifyThinArm64(const uint8_t *b, size_t len) {
    if (len < 32) return LCUCVerifyTruncated;              // mach_header_64
    // magic 小端存储 cf fa ed fe；其余（32 位 ce fa ed fe、反字节序 fe ed fa cf）明确拒绝
    if (!(b[0]==0xcf && b[1]==0xfa && b[2]==0xed && b[3]==0xfe))
        return LCUCVerifyUnsupportedFormat;
    if (LCUC_RD32LE(b + 4) != LCUC_CPU_TYPE_ARM64)
        return LCUCVerifyUnsupportedFormat;                 // 非 arm64（如 x86_64 thin）
    if (LCUC_RD32LE(b + 12) != LCUC_MH_DYLIB)
        return LCUCVerifyNotDylib;
    uint32_t ncmds = LCUC_RD32LE(b + 16);
    uint32_t sizeofcmds = LCUC_RD32LE(b + 20);
    if (ncmds > 1024) return LCUCVerifyTruncated;
    if (!LCUC_RangeOK(32, sizeofcmds, len)) return LCUCVerifyTruncated;
    size_t cursor = 32, cmdsEnd = 32 + (size_t)sizeofcmds;
    int sawText = 0;
    for (uint32_t i = 0; i < ncmds; i++) {
        if (cursor + 8 > cmdsEnd) return LCUCVerifyTruncated;
        uint32_t cmd = LCUC_RD32LE(b + cursor);
        uint32_t cmdsize = LCUC_RD32LE(b + cursor + 4);
        if (cmdsize < 8 || (cmdsize & 7) || cursor + cmdsize > cmdsEnd)
            return LCUCVerifyTruncated;
        if (cmd == LCUC_LC_SEGMENT_64) {
            if (cmdsize < 72) return LCUCVerifyTruncated;   // segment_command_64
            const uint8_t *seg = b + cursor;
            uint64_t vmsize = LCUC_RD64LE(seg + 32);
            uint64_t fileoff = LCUC_RD64LE(seg + 40);
            uint64_t filesize = LCUC_RD64LE(seg + 48);
            if (filesize > vmsize) return LCUCVerifySegmentOutOfRange;
            if (!LCUC_RangeOK(fileoff, filesize, len))
                return LCUCVerifySegmentOutOfRange;         // 截断下载最常见的暴露点
            if (memcmp(seg + 8, "__TEXT\0\0\0\0\0\0\0\0\0\0", 16) == 0) sawText = 1;
        } else if (cmd == LCUC_LC_CODE_SIGNATURE) {
            if (cmdsize < 16) return LCUCVerifyTruncated;
            uint32_t dataoff = LCUC_RD32LE(b + cursor + 8);
            uint32_t datasize = LCUC_RD32LE(b + cursor + 12);
            if (!LCUC_RangeOK(dataoff, datasize, len))
                return LCUCVerifySegmentOutOfRange;
        }
        cursor += cmdsize;
    }
    if (!sawText) return LCUCVerifyUnsupportedFormat;       // 无 __TEXT 不是正常 dylib
    return LCUCVerifyOK;
}

// ---------- fat 校验：每片范围都要合法，且至少一片 arm64 并通过 thin 校验 ----------
static inline LCUCVerifyResult LCUCVerifyFat(const uint8_t *b, size_t len, int is64) {
    if (len < 8) return LCUCVerifyTruncated;
    uint32_t narch = LCUC_RD32BE(b + 4);
    size_t entrySize = is64 ? 32 : 20;
    if (narch == 0 || narch > 16) return LCUCVerifyUnsupportedFormat;
    if (!LCUC_RangeOK(8, (uint64_t)narch * entrySize, len)) return LCUCVerifyTruncated;
    int sawArm64 = 0;
    for (uint32_t i = 0; i < narch; i++) {
        const uint8_t *e = b + 8 + (size_t)i * entrySize;
        uint32_t cputype = LCUC_RD32BE(e);
        uint64_t off = is64 ? LCUC_RD64BE(e + 8) : LCUC_RD32BE(e + 8);
        uint64_t size = is64 ? LCUC_RD64BE(e + 16) : LCUC_RD32BE(e + 12);
        if (!LCUC_RangeOK(off, size, len) || size < 32)
            return LCUCVerifySegmentOutOfRange;             // 切片本身被截断
        if (cputype == LCUC_CPU_TYPE_ARM64) {
            sawArm64 = 1;
            LCUCVerifyResult r = LCUCVerifyThinArm64(b + off, (size_t)size);
            if (r != LCUCVerifyOK) return r;
        }
        // 非 arm64 切片只验范围，不解析其内部（可能是别的字节序/位数）
    }
    if (!sawArm64) return LCUCVerifyNoArm64Slice;
    return LCUCVerifyOK;
}

// digest 字符串是否可解析为 sha256（"sha256:<64hex>" 或裸 64hex，大小写不敏感）。
// 可解析时把规范化小写 hex 写入 outHex[65] 并返回 1。
static inline int LCUCParseSha256Digest(const char *digest, char outHex[65]) {
    if (!digest) return 0;
    const char *p = digest;
    // 可选 "sha256:" 前缀
    const char *prefix = "sha256:";
    int hasPrefix = 1;
    for (int i = 0; i < 7; i++) {
        char c = p[i];
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        if (c != prefix[i]) { hasPrefix = 0; break; }
    }
    if (hasPrefix) p += 7;
    if (strlen(p) != 64) return 0;
    for (int i = 0; i < 64; i++) {
        char c = p[i];
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return 0;
        outHex[i] = c;
    }
    outHex[64] = 0;
    return 1;
}

// 主入口：expectedSize=0 表示 API 未给 size（跳过精确校验）；
// expectedDigest 为 NULL/空/不可解析表示跳过 digest 校验。
// digestCheckedOut（可为 NULL）：1=实际验了 digest，0=跳过（调用方据此记日志）。
static inline LCUCVerifyResult LCUCVerifySelfDylib(const uint8_t *b, size_t len,
                                                   uint64_t expectedSize,
                                                   const char *expectedDigest,
                                                   int *digestCheckedOut) {
    if (digestCheckedOut) *digestCheckedOut = 0;
    if (!b || len < 32) return LCUCVerifyTruncated;
    if (expectedSize > 0 && (uint64_t)len != expectedSize)
        return LCUCVerifySizeMismatch;
    char wantHex[65];
    if (LCUCParseSha256Digest(expectedDigest, wantHex)) {
        char gotHex[65];
        LCUCSha256Hex(b, len, gotHex);
        if (digestCheckedOut) *digestCheckedOut = 1;
        if (strcmp(gotHex, wantHex) != 0) return LCUCVerifyDigestMismatch;
    }
    if (b[0]==0xca && b[1]==0xfe && b[2]==0xba && b[3]==0xbe)
        return LCUCVerifyFat(b, len, 0);
    if (b[0]==0xca && b[1]==0xfe && b[2]==0xba && b[3]==0xbf)
        return LCUCVerifyFat(b, len, 1);
    return LCUCVerifyThinArm64(b, len);
}

// ---------- 带版本号的旧本体文件名判定（清理共存残留用，宁可漏删不可误删） ----------
// 只认 LCUpdateChecker-<数字(.数字)+>.dylib（版本号前可带 v），如
// LCUpdateChecker-0.9.7.dylib / LCUpdateChecker-v0.9.dylib。
// 固定名 LCUpdateChecker.dylib、LCUpdateChecker-backup.dylib、其他 tweak 一律不认。
static inline int LCUCIsVersionedSelfDylibName(const char *name) {
    if (!name) return 0;
    const char *prefix = "LCUpdateChecker-";
    size_t plen = strlen(prefix);
    if (strncmp(name, prefix, plen) != 0) return 0;
    const char *p = name + plen;
    if (*p == 'v' || *p == 'V') p++;
    int digits = 0, dots = 0, digitAfterDot = 1;
    while (*p) {
        if (*p >= '0' && *p <= '9') { digits++; digitAfterDot = 1; p++; }
        else if (*p == '.' && digits > 0 && digitAfterDot && p[1] >= '0' && p[1] <= '9') { dots++; digitAfterDot = 0; p++; }
        else break;
    }
    if (digits == 0 || dots == 0 || !digitAfterDot) return 0;
    // 剩余必须正好是 .dylib（大小写不敏感）
    const char *ext = ".dylib";
    for (int i = 0; i < 6; i++) {
        char c = p[i];
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        if (c != ext[i]) return 0;
    }
    return p[6] == 0;
}
