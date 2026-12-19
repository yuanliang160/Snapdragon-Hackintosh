/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/*
 * x1e_isp.h: a small software ISP for the X1E front camera (OV02C10, 1928x1092 MIPI RAW10, SGRBG), plain C, header only.
 *
 *   statistics  black-level-corrected R/G/B means over a sparse grid (for gray-world white balance)
 *   process     unpack 10-bit -> black level -> bilinear demosaic -> white balance -> colour matrix -> sRGB gamma (LUT)
 *               into BGRA (or RGB) at the crop's size, optionally mirrored; an optional 2x box down-scale on the way
 *
 * Written for this project from the MIPI CSI-2 RAW10 layout and textbook bilinear demosaicing; no camera vendor code.
 */
#ifndef X1E_ISP_H
#define X1E_ISP_H
#include <math.h>
#include <stdint.h>
#include <string.h>

#define X1E_ISP_MAX_WIDTH 2048

struct x1e_isp {
    uint32_t black;            /* 10-bit black level (64) */
    float wb[3];               /* R, G, B gains (G = 1) */
    float ccm[9];              /* row-major, applied to linear white-balanced RGB */
    uint32_t pink_in, pink_out; /* aggregate highlight counts for this frame */
    float exposure;            /* extra digital gain */
    uint8_t lut[4096];         /* linear 12-bit -> sRGB 8-bit */
    uint16_t rows[3][X1E_ISP_MAX_WIDTH + 4];
};

/* A mild saturation matrix (rows sum to 1); the sensor's own matrix is unknown, tuned by eye on this machine. */
static inline void x1e_isp_init(struct x1e_isp *isp, uint32_t black)
{
    static const float ccm[9] = { 1.55f, -0.40f, -0.15f, -0.30f, 1.55f, -0.25f, -0.05f, -0.50f, 1.55f };
    memset(isp, 0, sizeof(*isp));
    isp->black = black;
    isp->wb[0] = isp->wb[1] = isp->wb[2] = 1.0f;
    memcpy(isp->ccm, ccm, sizeof(ccm));
    isp->exposure = 1.0f;
    for (int i = 0; i < 4096; ++i) {
        const float l = (float)i / 4095.0f;
        const float s = l <= 0.0031308f ? 12.92f * l : 1.055f * powf(l, 1.0f / 2.4f) - 0.055f;
        int v = (int)(s * 255.0f + 0.5f);
        isp->lut[i] = (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
    }
}

static inline uint16_t x1e_raw10_px(const uint8_t *line, uint32_t x)
{
    const uint8_t *g = line + (x >> 2) * 5u;
    const uint32_t k = x & 3u;
    return (uint16_t)((uint16_t)g[k] << 2 | ((g[4] >> (2u * k)) & 3u));
}

static inline void x1e_unpack_row(const uint8_t *line, uint32_t width, uint16_t *out)
{
    /* out[0..1] and out[width+2..3] mirror the edge with the same Bayer phase */
    for (uint32_t x = 0; x + 3u < width; x += 4u) {
        const uint8_t *g = line + (x >> 2) * 5u;
        const uint8_t lo = g[4];
        out[x + 2] = (uint16_t)(g[0] << 2 | (lo & 3u));
        out[x + 3] = (uint16_t)(g[1] << 2 | ((lo >> 2) & 3u));
        out[x + 4] = (uint16_t)(g[2] << 2 | ((lo >> 4) & 3u));
        out[x + 5] = (uint16_t)(g[3] << 2 | ((lo >> 6) & 3u));
    }
    out[0] = out[4];
    out[1] = out[3];
    out[width + 2] = out[width];
    out[width + 3] = out[width - 1u];
}

/* Black-corrected channel means (10-bit units) over every 8th row pair and every 8th pixel pair; SGRBG. */
static inline void x1e_isp_means(const uint8_t *raw, uint32_t stride, uint32_t width, uint32_t height, uint32_t black,
                                 float mean[3])
{
    double sum[3] = { 0, 0, 0 };
    uint32_t n[3] = { 0, 0, 0 };
    for (uint32_t y = 4; y + 1u < height; y += 8u) {
        const uint8_t *l0 = raw + (size_t)y * stride, *l1 = l0 + stride;
        for (uint32_t x = 4; x + 1u < width; x += 8u) {
            const int g0 = x1e_raw10_px(l0, x), r = x1e_raw10_px(l0, x + 1u);
            const int b = x1e_raw10_px(l1, x), g1 = x1e_raw10_px(l1, x + 1u);
            if (g0 >= 1000 || r >= 1000 || b >= 1000 || g1 >= 1000) continue; /* clipped: says nothing about colour */
            sum[0] += r - (int)black;
            sum[1] += (g0 + g1) * 0.5 - (int)black;
            sum[2] += b - (int)black;
            ++n[0]; ++n[1]; ++n[2];
        }
    }
    for (int c = 0; c < 3; ++c) mean[c] = n[c] ? (float)(sum[c] / n[c]) : 0.0f;
}

/* Gray world, clamped to plausible daylight..tungsten gains, blended with the previous gains (alpha 0..1). */
static inline void x1e_isp_gray_world(struct x1e_isp *isp, const float mean[3], float alpha)
{
    if (mean[0] < 2.0f || mean[1] < 2.0f || mean[2] < 2.0f) return;
    float r = mean[1] / mean[0], b = mean[1] / mean[2];
    if (r < 0.8f) r = 0.8f;
    if (r > 3.0f) r = 3.0f;
    if (b < 0.8f) b = 0.8f;
    if (b > 3.0f) b = 3.0f;
    isp->wb[0] += (r - isp->wb[0]) * alpha;
    isp->wb[2] += (b - isp->wb[2]) * alpha;
    isp->wb[1] = 1.0f;
}

enum { X1E_ISP_BGRA = 0, X1E_ISP_RGB = 1 };

/*
 * Demosaics the window (x0, y0, outW, outH) of the frame (x0, y0 even so that the Bayer phase stays GRBG) into out
 * (pitch bytes per row). mirror flips left/right. format X1E_ISP_BGRA (4 bytes, A = 255) or X1E_ISP_RGB (3 bytes).
 */
static inline void x1e_isp_process(struct x1e_isp *isp, const uint8_t *raw, uint32_t stride, uint32_t width,
                                   uint32_t height, uint32_t x0, uint32_t y0, uint32_t outW, uint32_t outH, uint8_t *out,
                                   uint32_t pitch, int format, int mirror)
{
    if (width > X1E_ISP_MAX_WIDTH || x0 + outW > width || y0 + outH > height || (x0 | y0) & 1u) return;
    isp->pink_in = isp->pink_out = 0;
    /* scale 10-bit (minus black) to the LUT's 12 bits, with white balance and the matrix folded into one 3x3 */
    const float range = 1023.0f - (float)isp->black;
    const float k = 4095.0f / range * isp->exposure;
    float m[9];
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 3; ++c) m[r * 3 + c] = isp->ccm[r * 3 + c] * isp->wb[c] * k;
    const int bl = (int)isp->black;
    const uint32_t bpp = format == X1E_ISP_RGB ? 3u : 4u;
    uint16_t *rows[3] = { isp->rows[0], isp->rows[1], isp->rows[2] };
    for (uint32_t oy = 0; oy < outH; ++oy) {
        const uint32_t y = y0 + oy;
        const uint32_t ys[3] = { y == 0 ? 1u : y - 1u, y, y + 1u >= height ? y - 1u : y + 1u };
        for (int i = 0; i < 3; ++i) x1e_unpack_row(raw + (size_t)ys[i] * stride, width, rows[i]);
        const uint16_t *up = rows[0] + 2, *mid = rows[1] + 2, *dn = rows[2] + 2;
        uint8_t *o = out + (size_t)oy * pitch;
        const int oddRow = (int)(y & 1u);
        for (uint32_t ox = 0; ox < outW; ++ox) {
            const int x = (int)(x0 + ox);
            const int oddCol = x & 1;
            int R, G, B;
            const int c = mid[x];
            if (!oddRow && !oddCol) {            /* G on an R row */
                G = c; R = (mid[x - 1] + mid[x + 1]) >> 1; B = (up[x] + dn[x]) >> 1;
            } else if (!oddRow) {                /* R */
                R = c; G = (mid[x - 1] + mid[x + 1] + up[x] + dn[x]) >> 2;
                B = (up[x - 1] + up[x + 1] + dn[x - 1] + dn[x + 1]) >> 2;
            } else if (!oddCol) {                /* B */
                B = c; G = (mid[x - 1] + mid[x + 1] + up[x] + dn[x]) >> 2;
                R = (up[x - 1] + up[x + 1] + dn[x - 1] + dn[x + 1]) >> 2;
            } else {                             /* G on a B row */
                G = c; B = (mid[x - 1] + mid[x + 1]) >> 1; R = (up[x] + dn[x]) >> 1;
            }
            const float fr = (float)(R - bl), fg = (float)(G - bl), fb = (float)(B - bl);
            int vr = (int)(m[0] * fr + m[1] * fg + m[2] * fb);
            int vg = (int)(m[3] * fr + m[4] * fg + m[5] * fb);
            int vb = (int)(m[6] * fr + m[7] * fg + m[8] * fb);
            /* Near sensor white the clipped channels no longer carry reliable
             * chroma. Fade the WB/CCM result to neutral only when all three
             * raw channels approach saturation. Preserve single-channel colours. */
            if (G > 800 && R > 800 && B > 800) {
                int floorRaw = R < G ? R : G;
                if (B < floorRaw) floorRaw = B;
                const float u = floorRaw >= 992 ? 1.0f : (floorRaw - 800) / 192.0f;
                const float mix = u * u * (3.0f - 2.0f * u);
                const int white = (int)((G - bl) * k);
                vr += (int)((white - vr) * mix);
                vg += (int)((white - vg) * mix);
                vb += (int)((white - vb) * mix);
            }
            /* Green can reach its ceiling before the lower-sensitivity red
             * and blue sites. WB pushes those sites past white and the CCM
             * then subtracts too much green. Use the original green level as
             * confidence, and require both corrected colour channels to be bright. */
            if (G > 650 && vr > 3200 && vb > 3200 && vg < 4095) {
                const int rb = vr < vb ? vr : vb;
                const int limit = rb < 4095 ? rb : 4095;
                if (vg < limit) {
                    const float g = G >= 940 ? 1.0f : (G-650) / 290.0f;
                    const float c = rb >= 4000 ? 1.0f : (rb-3200) / 800.0f;
                    const float w = (g*g*(3.0f-2.0f*g)) * (c*c*(3.0f-2.0f*c));
                    const int white = (int)(fg*k);
                    const int target = white > limit ? white : limit;
                    const int pink = limit >= 3900 && (limit-vg) >= 480;
                    isp->pink_in += pink;
                    vg += (int)((target-vg)*w);
                    isp->pink_out += pink && (limit-vg) >= 480;
                }
            }
            vr = vr < 0 ? 0 : vr > 4095 ? 4095 : vr;
            vg = vg < 0 ? 0 : vg > 4095 ? 4095 : vg;
            vb = vb < 0 ? 0 : vb > 4095 ? 4095 : vb;
            uint8_t *p = o + (size_t)(mirror ? outW - 1u - ox : ox) * bpp;
            if (format == X1E_ISP_RGB) {
                p[0] = isp->lut[vr]; p[1] = isp->lut[vg]; p[2] = isp->lut[vb];
            } else {
                p[0] = isp->lut[vb]; p[1] = isp->lut[vg]; p[2] = isp->lut[vr]; p[3] = 255;
            }
        }
    }
}

/* Temporal noise filter for dark scenes: acc += (cur - acc) * keep256 / 256 per byte (keep256 = 256: off). */
static inline void x1e_isp_temporal(uint8_t *acc, const uint8_t *cur, size_t n, uint32_t weight256)
{
    if (weight256 >= 256u) { memcpy(acc, cur, n); return; }
    for (size_t i = 0; i < n; ++i) {
        const int a = acc[i], d = (int)cur[i] - a;
        acc[i] = (uint8_t)(a + ((d * (int)weight256 + (d < 0 ? -128 : 128)) >> 8));
    }
}

#endif
