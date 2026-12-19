// SPDX-License-Identifier: MIT
// Host ASan/UBSan unit test for macOS 27.3 IOMFB swap record translation and '&BGA' classification.
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "X1EDpu10Bit.h"
#include "X1EIomfbSwapCompat.h"

int main()
{
    uint8_t src[x1e_iomfb::kIomfbSwapRecSize273];
    uint8_t dst[x1e_iomfb::kIomfbSwapRecSize272];

    for (uint32_t i = 0; i < sizeof(src); i++)
        src[i] = static_cast<uint8_t>((i * 37u + 13u) & 0xFFu);
    memset(dst, 0xAA, sizeof(dst));

    assert(!x1e_iomfb::x1eTranslateSwapRec2096To1760(nullptr, dst));
    assert(!x1e_iomfb::x1eTranslateSwapRec2096To1760(src, nullptr));
    assert(x1e_iomfb::x1eTranslateSwapRec2096To1760(src, dst));

    // Verify all three ranges: [0..152), [216..780)->[152..716), [812..1856)->[716..1760).
    assert(memcmp(dst + 0, src + 0, 152u) == 0);
    assert(memcmp(dst + 152, src + 216, 564u) == 0);
    assert(memcmp(dst + 716, src + 812, 1044u) == 0);

    // Check critical boundary offsets (swapID +144/+148, plane/surface offsets in middle & tail).
    assert(dst[144] == src[144]);
    assert(dst[151] == src[151]);
    assert(dst[152] == src[216]);
    assert(dst[715] == src[779]);
    assert(dst[716] == src[812]);
    assert(dst[1759] == src[1855]);

    const x1e_10bit::ScanoutFormatInfo lossInfo =
        x1e_10bit::classifyFormat(x1e_10bit::kFourccLosslessBGRA, true);
    assert(lossInfo.kind == x1e_10bit::kScanBgra8);
    assert(lossInfo.srcFmt == x1e_10bit::kSrcFmtBgra8);
    assert(lossInfo.unpack == x1e_10bit::kUnpackBgra);
    assert(lossInfo.bpp == 4u);

    const x1e_10bit::ScanoutFormatInfo bgraInfo =
        x1e_10bit::classifyFormat(x1e_10bit::kFourccBGRA, false);
    assert(bgraInfo.kind == x1e_10bit::kScanBgra8);
    assert(bgraInfo.bpp == 4u);

    // '&b38' (0x26623338): NativeAdrenoMetalV2 renders full-range [0..1023] Bgr10A2Unorm,
    // so classifyFormat must select kScan10Bit (no DSPP PCC XR10 2x stretch) while leaving
    // uncompressed 'b3a8' and 'w30r' on kScanXr10.
    const x1e_10bit::ScanoutFormatInfo lossB3a8Off =
        x1e_10bit::classifyFormat(x1e_10bit::kFourccLosslessB3A8, false);
    assert(lossB3a8Off.kind == x1e_10bit::kScanUnsupported);

    const x1e_10bit::ScanoutFormatInfo lossB3a8On =
        x1e_10bit::classifyFormat(x1e_10bit::kFourccLosslessB3A8, true);
    assert(lossB3a8On.kind == x1e_10bit::kScan10Bit);
    assert(lossB3a8On.srcFmt == x1e_10bit::kSrcFmtAr30);
    assert(lossB3a8On.unpack == x1e_10bit::kUnpackBgra);
    assert(lossB3a8On.bpp == 4u);

    const x1e_10bit::ScanoutFormatInfo b3a8On =
        x1e_10bit::classifyFormat(x1e_10bit::kFourccB3A8, true);
    assert(b3a8On.kind == x1e_10bit::kScanXr10);
    assert(b3a8On.srcFmt == x1e_10bit::kSrcFmtXr30);
    assert(b3a8On.unpack == x1e_10bit::kUnpackBgra);

    const x1e_10bit::ScanoutFormatInfo w30rOn =
        x1e_10bit::classifyFormat(x1e_10bit::kFourccW30R, true);
    assert(w30rOn.kind == x1e_10bit::kScanXr10);
    assert(w30rOn.srcFmt == x1e_10bit::kSrcFmtXr30);

    // Pure-integer full-range BGR10A2 UNORM -> BGRA8 conversion (scaled/shadow copy path).
    assert(x1e_10bit::bgr10UnormToBgra8(0x00000000u) == 0xFF000000u);
    assert(x1e_10bit::bgr10UnormToBgra8(0xFFFFFFFFu) == 0xFFFFFFFFu);
    assert(x1e_10bit::bgr10UnormToBgra8(0x3FFu << 20) == 0xFFFF0000u); // pure red
    assert(x1e_10bit::bgr10UnormToBgra8(0x3FFu << 10) == 0xFF00FF00u); // pure green
    assert(x1e_10bit::bgr10UnormToBgra8(0x3FFu) == 0xFF0000FFu);       // pure blue
    // Mid-gray (512 -> 0x80) and low-gray (256 -> 0x40, below XR10 black floor 384) must not crush.
    assert(x1e_10bit::bgr10UnormToBgra8((512u << 20) | (512u << 10) | 512u) == 0xFF808080u);
    assert(x1e_10bit::bgr10UnormToBgra8((256u << 20) | (256u << 10) | 256u) == 0xFF404040u);

    printf("test_iomfb_swap_compat: PASS\n");
    return 0;
}
