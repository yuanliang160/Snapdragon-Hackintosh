/* SPDX-License-Identifier: MIT */
/*
 * X1EDpu10Bit.h: Clean-room Qualcomm DPU 9.2 (X1E80100) SSPP VIG0/VIG1
 * 10-bit (BGR10A2 / RGB10A2), XR10 (b3a8 / w30r + DSPP PCC affine decode),
 * and RGBA16Float (RGhA -> 10-bit BGR10A2 double-buffered) hardware scanout helpers.
 *
 * Register bitfields verified against Linux 7.3 drm/msm/disp/dpu1 (dpu_hw_sspp.c & mdp_format.c):
 *   SSPP_SRC_FORMAT (+0x30):
 *     BGRA8888 (AR24): 0x000237FF  (BPC=3/3/3/3, C3_ALPHA=1, BPP=4, UNPACK_COUNT=4, TIGHT=1)
 *     BGR10A2  (AR30): 0x000277FF  (AR24 | BIT(14) MSM_FORMAT_FLAG_DX -> 10-10-10-2)
 *     RGB10A2  (AB30): 0x000277FF  (with UNPACK_PATTERN = 0x03010002)
 *     BGR10_XR (XR30): 0x000276FF  (AR30 with C3_ALPHA=0 opaque; XR10 [384..894] decoded via DSPP PCC)
 */
#pragma once
#include <stdint.h>

namespace x1e_10bit {

static constexpr uint32_t kSrcFmtBgra8 = 0x000237FFu;
static constexpr uint32_t kSrcFmtAr30  = 0x000277FFu;
static constexpr uint32_t kSrcFmtXr30  = 0x000276FFu;

static constexpr uint32_t kUnpackBgra  = 0x03020001u; // B, G, R, A (BGRA8 / l10r / AR30 / b3a8 / w30r)
static constexpr uint32_t kUnpackRgba  = 0x03010002u; // R, G, B, A (R10b / AB30)

static constexpr uint32_t kFourccBGRA  = 0x42475241u; // 'BGRA'
static constexpr uint32_t kFourccLosslessBGRA = 0x26424741u; // '&BGA' (kFormatLosslessBGRA)
static constexpr uint32_t kFourccL10R  = 0x6C313072u; // 'l10r' (BGR10A2Unorm)
static constexpr uint32_t kFourccAR30  = 0x41523330u; // 'AR30'
static constexpr uint32_t kFourccR10B  = 0x52313062u; // 'R10b' (RGB10A2Unorm)
static constexpr uint32_t kFourccAB30  = 0x41423330u; // 'AB30'
static constexpr uint32_t kFourccB3A8  = 0x62336138u; // 'b3a8' (2-plane RGB10A8_2P_XR10)
static constexpr uint32_t kFourccLosslessB3A8 = 0x26623338u; // '&b38' (lossless-compressed 2-plane RGB10A8_2P_XR10)
static constexpr uint32_t kFourccW30R  = 0x77333072u; // 'w30r' (1-plane BGR10_XR)
static constexpr uint32_t kFourccRGhA  = 0x52476841u; // 'RGhA' (RGBA16Float)

enum ScanoutKind : uint8_t {
    kScanUnsupported = 0,
    kScanBgra8       = 1,
    kScan10Bit       = 2,
    kScanXr10        = 3,
    kScanFp16To10    = 4,
};

struct ScanoutFormatInfo {
    ScanoutKind kind   = kScanUnsupported;
    uint32_t    srcFmt = kSrcFmtBgra8;
    uint32_t    unpack = kUnpackBgra;
    uint32_t    bpp    = 4u;
};

static inline ScanoutFormatInfo classifyFormat(uint32_t fourcc, bool enable10Bit)
{
    ScanoutFormatInfo info;
    if (fourcc == kFourccBGRA || fourcc == kFourccLosslessBGRA) {
        info.kind = kScanBgra8;
        info.srcFmt = kSrcFmtBgra8;
        info.unpack = kUnpackBgra;
        info.bpp = 4u;
        return info;
    }
    if (!enable10Bit)
        return info;
    if (fourcc == kFourccL10R || fourcc == kFourccAR30 || fourcc == kFourccLosslessB3A8) {
        // '&b38' (kFourccLosslessB3A8) is rendered as full-range [0..1023] Bgr10A2Unorm by NativeAdrenoMetalV2;
        // classifying as kScan10Bit avoids DSPP PCC XR10 2x contrast stretch & shadow/highlight clipping.
        info.kind = kScan10Bit;
        info.srcFmt = kSrcFmtAr30;
        info.unpack = kUnpackBgra;
        info.bpp = 4u;
    } else if (fourcc == kFourccR10B || fourcc == kFourccAB30) {
        info.kind = kScan10Bit;
        info.srcFmt = kSrcFmtAr30;
        info.unpack = kUnpackRgba;
        info.bpp = 4u;
    } else if (fourcc == kFourccB3A8 || fourcc == kFourccW30R) {
        info.kind = kScanXr10;
        info.srcFmt = kSrcFmtXr30;
        info.unpack = kUnpackBgra;
        info.bpp = 4u;
    } else if (fourcc == kFourccRGhA) {
        info.kind = kScanFp16To10;
        info.srcFmt = kSrcFmtAr30;
        info.unpack = kUnpackBgra;
        info.bpp = 8u;
    }
    return info;
}

// Convert 10-bit full-range BGR10A2 UNORM [0..1023] into opaque 8-bit BGRA (zero FP/NEON in kernel).
static inline uint32_t bgr10UnormToBgra8(uint32_t bgr)
{
    return 0xFF000000u | (((bgr >> 22) & 0xFFu) << 16) | (((bgr >> 12) & 0xFFu) << 8) | ((bgr >> 2) & 0xFFu);
}

// Pure-integer IEEE-754 binary16 -> 10-bit unsigned [0..1023] (zero FP/NEON instructions in kernel).
static inline uint32_t halfTo10Bit(uint16_t h)
{
    if (h & 0x8000u) return 0u;           // negative -> 0
    uint32_t exp = (h >> 10) & 0x1Fu;
    uint32_t frac = h & 0x3FFu;
    if (exp >= 15u) return 1023u;         // >= 1.0 or Inf/NaN -> 1023
    if (exp == 0u) return 0u;             // subnormal (< 2^-14) -> 0
    uint32_t shift = 15u - exp;           // 1..14
    if (shift >= 12u) return 0u;
    // val_q10 = (1024 + frac) >> shift, scaled by 1023/1024 with rounding
    uint32_t sig = 1024u + frac;
    uint32_t v = (sig + (1u << (shift - 1u))) >> shift;
    if (v > 1023u) v = 1023u;
    return v;
}

// Convert RGBA16Float ('RGhA') surface into 10-bit BGR10A2 ('l10r') scanout buffer.
static inline void convertRghaToL10r(const uint8_t *srcBase, uint32_t srcStride,
                                     uint8_t *dstBase, uint32_t dstStride,
                                     uint32_t width, uint32_t height)
{
    for (uint32_t y = 0; y < height; ++y) {
        const uint16_t *s = reinterpret_cast<const uint16_t *>(srcBase + static_cast<size_t>(y) * srcStride);
        uint32_t *d = reinterpret_cast<uint32_t *>(dstBase + static_cast<size_t>(y) * dstStride);
        for (uint32_t x = 0; x < width; ++x) {
            uint32_t r = halfTo10Bit(s[x * 4u + 0u]);
            uint32_t g = halfTo10Bit(s[x * 4u + 1u]);
            uint32_t b = halfTo10Bit(s[x * 4u + 2u]);
            d[x] = 0xC0000000u | (r << 20) | (g << 10) | b;
        }
    }
}

} // namespace x1e_10bit
