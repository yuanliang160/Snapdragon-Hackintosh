/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/*
 * X1ECameraExtension: the CoreMediaIO camera extension (C5) that makes the X1E front camera a system camera for
 * FaceTime / Photo Booth / QuickTime / browsers.
 *
 *   frames   the X1ECamera kext's level 4 stream (X1ECameraABI.h) through its read-only sysctls: reading
 *            debug.x1e_camera_next starts the stream and returns the next RAW10 frame, reading debug.x1e_camera_release
 *            stops it. The system runs CMIO extensions under the "cmioextension" sandbox, which denies sysctl writes.
 *   ISP      x1e_isp.h (gray-world white balance, demosaic, colour matrix, sRGB) into a 1920x1080 BGRA scratch,
 *            then vImage scales / crops it into the client's format
 *   formats  BGRA 1280x720 (default), 1920x1080, 640x480 (centre 4:3 crop); 30 fps max, 15 fps min
 *
 * Written for this project from Apple's CMIOExtension headers; no code from other camera extensions.
 */
#import <Accelerate/Accelerate.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreMediaIO/CoreMediaIO.h>
#import <CoreVideo/CoreVideo.h>
#import <Foundation/Foundation.h>
#include <errno.h>
#include <mach/mach_time.h>
#include <os/log.h>
#include <stdatomic.h>
#include <sys/sysctl.h>

#include "../../stage1-kc/native-camera/X1ECameraABI.h"
#include "../x1e_isp.h"

enum { SW = 1920, SH = 1080 };  /* ISP scratch: the sensor's centred 16:9 window */

static os_log_t gLog;

static const struct { int32_t w, h; } kFormats[] = { { 1280, 720 }, { 1920, 1080 }, { 640, 480 } };
#define NFORMATS (sizeof(kFormats) / sizeof(kFormats[0]))

static void releaseStream(void)
{
    int v = 0;
    size_t len = sizeof(v);
    (void)sysctlbyname("debug.x1e_camera_release", &v, &len, NULL, 0);
}

static NSDictionary *timeDict(CMTime t) { return CFBridgingRelease(CMTimeCopyAsDictionary(t, kCFAllocatorDefault)); }

/* ------------------------------------------------------------------------------------------------------------ */

@interface X1EStreamSource : NSObject <CMIOExtensionStreamSource>
@property(nonatomic, strong) CMIOExtensionStream *stream;
@end

@implementation X1EStreamSource {
    NSArray<CMIOExtensionStreamFormat *> *_formats;
    CMVideoFormatDescriptionRef _desc[NFORMATS];
    CVPixelBufferPoolRef _pool[NFORMATS];
    NSUInteger _active;
    CMTime _duration;
    NSThread *_worker;
    atomic_bool _running;
    _Atomic uint64_t _gen;  /* bumped per start: a worker left over from a quick stop/start exits quietly */
}

- (instancetype)init
{
    if (!(self = [super init])) return nil;
    NSMutableArray *formats = [NSMutableArray array];
    for (NSUInteger i = 0; i < NFORMATS; ++i) {
        CMVideoFormatDescriptionCreate(kCFAllocatorDefault, kCVPixelFormatType_32BGRA, kFormats[i].w, kFormats[i].h,
                                       NULL, &_desc[i]);
        NSDictionary *attrs = @{
            (id)kCVPixelBufferWidthKey : @(kFormats[i].w),
            (id)kCVPixelBufferHeightKey : @(kFormats[i].h),
            (id)kCVPixelBufferPixelFormatTypeKey : @(kCVPixelFormatType_32BGRA),
            (id)kCVPixelBufferIOSurfacePropertiesKey : @{},
        };
        CVPixelBufferPoolCreate(kCFAllocatorDefault, NULL, (__bridge CFDictionaryRef)attrs, &_pool[i]);
        [formats addObject:[CMIOExtensionStreamFormat streamFormatWithFormatDescription:_desc[i]
                                                                       maxFrameDuration:CMTimeMake(1, 15)
                                                                       minFrameDuration:CMTimeMake(1, 30)
                                                            validFrameDurations:nil]];
    }
    _formats = formats;
    _duration = CMTimeMake(1, 30);
    return self;
}

- (NSArray<CMIOExtensionStreamFormat *> *)formats { return _formats; }

- (NSSet<CMIOExtensionProperty> *)availableProperties
{
    return [NSSet setWithObjects:CMIOExtensionPropertyStreamActiveFormatIndex, CMIOExtensionPropertyStreamFrameDuration,
                                 CMIOExtensionPropertyStreamMaxFrameDuration, nil];
}

- (CMIOExtensionStreamProperties *)streamPropertiesForProperties:(NSSet<CMIOExtensionProperty> *)properties
                                                           error:(NSError **)outError
{
    (void)outError;
    CMIOExtensionStreamProperties *p = [CMIOExtensionStreamProperties streamPropertiesWithDictionary:@{}];
    if ([properties containsObject:CMIOExtensionPropertyStreamActiveFormatIndex]) p.activeFormatIndex = @(_active);
    if ([properties containsObject:CMIOExtensionPropertyStreamFrameDuration]) p.frameDuration = timeDict(_duration);
    if ([properties containsObject:CMIOExtensionPropertyStreamMaxFrameDuration])
        p.maxFrameDuration = timeDict(CMTimeMake(1, 15));
    return p;
}

- (BOOL)setStreamProperties:(CMIOExtensionStreamProperties *)p error:(NSError **)outError
{
    (void)outError;
    if (p.activeFormatIndex && p.activeFormatIndex.unsignedIntegerValue < NFORMATS) {
        _active = p.activeFormatIndex.unsignedIntegerValue;
        os_log(gLog, "active format %lu (%dx%d)", (unsigned long)_active, kFormats[_active].w, kFormats[_active].h);
    }
    if (p.frameDuration) {
        CMTime t = CMTimeMakeFromDictionary((__bridge CFDictionaryRef)p.frameDuration);
        if (CMTIME_IS_VALID(t)) _duration = t;  /* the sensor's AE sets the real rate; this is advisory */
    }
    return YES;
}

- (BOOL)authorizedToStartStreamForClient:(CMIOExtensionClient *)client
{
    (void)client;
    return YES;
}

- (BOOL)startStreamAndReturnError:(NSError **)outError
{
    size_t cap = 0;
    if (sysctlbyname("debug.x1e_camera_next", NULL, &cap, NULL, 0) != 0) {
        const int err = errno;
        os_log_error(gLog, "debug.x1e_camera_next unavailable: %{public}s", strerror(err));
        if (outError) *outError = [NSError errorWithDomain:NSPOSIXErrorDomain code:err userInfo:nil];
        return NO;
    }
    atomic_store(&_running, true);
    const uint64_t gen = atomic_fetch_add(&_gen, 1) + 1;
    _worker = [[NSThread alloc] initWithTarget:self selector:@selector(loop:) object:@(gen)];
    _worker.qualityOfService = NSQualityOfServiceUserInteractive;
    _worker.name = @"x1e-camera";
    [_worker start];
    os_log(gLog, "stream started (%dx%d)", kFormats[_active].w, kFormats[_active].h);
    return YES;
}

- (BOOL)stopStreamAndReturnError:(NSError **)outError
{
    (void)outError;
    atomic_store(&_running, false);
    _worker = nil;  /* the loop stops the sensor on its way out */
    os_log(gLog, "stream stop requested");
    return YES;
}

/* scale the 16:9 scratch (or its centre 4:3 for 640x480) into the client's buffer */
static void scaleInto(const uint8_t *scratch, CVPixelBufferRef pb)
{
    CVPixelBufferLockBaseAddress(pb, 0);
    const size_t w = CVPixelBufferGetWidth(pb), h = CVPixelBufferGetHeight(pb);
    vImage_Buffer dst = { CVPixelBufferGetBaseAddress(pb), h, w, CVPixelBufferGetBytesPerRow(pb) };
    size_t sw = SW, sx = 0;
    if (w * SH != h * SW) {  /* other aspect: centre crop of the scratch with the destination's aspect */
        sw = (size_t)SH * w / h;
        if (sw > SW) sw = SW;
        sx = (SW - sw) / 2u;
    }
    vImage_Buffer src = { (void *)(scratch + sx * 4u), SH, sw, (size_t)SW * 4u };
    if (sw == w && h == SH)
        vImageCopyBuffer(&src, &dst, 4, kvImageNoFlags);
    else
        vImageScale_ARGB8888(&src, &dst, NULL, kvImageHighQualityResampling);
    CVPixelBufferUnlockBaseAddress(pb, 0);
}

- (void)loop:(NSNumber *)genObj
{
    const uint64_t gen = genObj.unsignedLongLongValue;
    size_t cap = 0;
    if (sysctlbyname("debug.x1e_camera_next", NULL, &cap, NULL, 0) != 0) {
        os_log_error(gLog, "debug.x1e_camera_next unavailable: %{public}s", strerror(errno));
        return;
    }
    uint8_t *buf = malloc(cap);
    uint8_t *scratch = malloc((size_t)SW * SH * 4u);
    uint8_t *acc = calloc((size_t)SW * SH, 4u);
    struct x1e_isp *isp = calloc(1, sizeof(*isp));
    x1e_isp_init(isp, 64);
    const struct x1e_cam_live_header *hd = (const struct x1e_cam_live_header *)buf;
    uint32_t seq = 0, lastSeq = 0, frames = 0, fails = 0;  /* seq: the kernel's frame counter */
    float boost = 1.0f;
    BOOL first = YES;
    BOOL shutterWasClosed = NO;
    uint64_t tick = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
    while (atomic_load(&_running) && atomic_load(&_gen) == gen) {
        size_t len = cap;
        if (sysctlbyname("debug.x1e_camera_next", buf, &len, NULL, 0) != 0) {
            if (errno == EAGAIN) continue;
            /* the next read restarts a stream that ended (stall, error) */
            os_log(gLog, "frame read failed (%{public}s), retrying", strerror(errno));
            if (++fails > 20) break;
            usleep(300000);
            continue;
        }
        fails = 0;
        if (hd->magic != X1E_CAM_LIVE_MAGIC || hd->header_bytes + hd->frame_bytes > len) break;
        seq = hd->seq;
        const BOOL closed = (hd->shutter & X1E_CAM_SHUTTER_CLOSED) != 0;
        if (closed != shutterWasClosed) {
            os_log(gLog, "camera shutter %{public}s", closed ? "closed: sending black" : "opened");
            shutterWasClosed = closed;
            first = YES;  /* white balance and smoothing start over when the picture comes back */
        }
        const uint8_t *raw = buf + hd->header_bytes;
        float mean[3] = { 0, 0, 0 };
        if (closed) {
            /* the kext already blanks the frame; skip the ISP and send plain black */
            for (size_t i = 0; i < (size_t)SW * SH; ++i) ((uint32_t *)acc)[i] = 0xFF000000u;
            goto publish;
        }
        x1e_isp_means(raw, hd->stride, hd->width, hd->height, hd->black_level, mean);
        if (hd->mode == 1) {
            x1e_isp_gray_world(isp, mean, first ? 1.0f : 0.1f);
            const float target = 0.18f * (1023.0f - (float)hd->black_level);
            float want = mean[1] > 0.5f ? target / mean[1] : 8.0f;
            want = want < 1.0f ? 1.0f : want > 6.0f ? 6.0f : want;
            if (!(hd->again_x16 >= 0xF8u && hd->ae_converged == 0u)) want = 1.0f;  /* digital boost only at max gain */
            boost += (want - boost) * 0.1f;
            isp->exposure = boost;
        } else {
            isp->wb[0] = isp->wb[1] = isp->wb[2] = 1.0f;
            isp->exposure = 1.0f;
        }
        /* not mirrored: CMIO clients (Photo Booth, FaceTime) mirror the preview themselves */
        x1e_isp_process(isp, raw, hd->stride, hd->width, hd->height, ((hd->width - SW) / 2u) & ~1u,
                        ((hd->height - SH) / 2u) & ~1u, SW, SH, scratch, SW * 4u, X1E_ISP_BGRA, 0);
        const uint32_t weight = boost > 1.5f ? (uint32_t)(256.0f / (1.0f + (boost - 1.0f) * 0.6f)) : 256u;
        x1e_isp_temporal(acc, scratch, (size_t)SW * SH * 4u, first ? 256u : weight < 64u ? 64u : weight);
        first = NO;
    publish:;
        const NSUInteger fi = _active;
        CVPixelBufferRef pb = NULL;
        if (CVPixelBufferPoolCreatePixelBuffer(kCFAllocatorDefault, _pool[fi], &pb) != kCVReturnSuccess) continue;
        scaleInto(acc, pb);
        CVBufferSetAttachment(pb, kCVImageBufferColorPrimariesKey, kCVImageBufferColorPrimaries_ITU_R_709_2,
                              kCVAttachmentMode_ShouldPropagate);
        CVBufferSetAttachment(pb, kCVImageBufferTransferFunctionKey, kCVImageBufferTransferFunction_sRGB,
                              kCVAttachmentMode_ShouldPropagate);

        const uint64_t hostNs = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
        CMSampleTimingInfo timing = { _duration, CMTimeMake((int64_t)hostNs, 1000000000), kCMTimeInvalid };
        CMSampleBufferRef sb = NULL;
        CMVideoFormatDescriptionRef desc = NULL;
        CMVideoFormatDescriptionCreateForImageBuffer(kCFAllocatorDefault, pb, &desc);
        const OSStatus st =
            CMSampleBufferCreateReadyWithImageBuffer(kCFAllocatorDefault, pb, desc, &timing, &sb);
        if (desc) CFRelease(desc);
        CVPixelBufferRelease(pb);
        if (st == noErr && sb) {
            const BOOL gap = lastSeq && seq != lastSeq + 1u;
            [self.stream sendSampleBuffer:sb
                            discontinuity:gap ? CMIOExtensionStreamDiscontinuityFlagSampleDropped
                                              : CMIOExtensionStreamDiscontinuityFlagNone
                    hostTimeInNanoseconds:hostNs];
            CFRelease(sb);
        }
        lastSeq = seq;
        ++frames;
        if (hostNs - tick >= 5000000000ull) {
            if (!closed)
                os_log(gLog, "highlight pixels before=%u after=%u raw clip permille=%u",
                       isp->pink_in, isp->pink_out, hd->clip_permille);
            os_log(gLog, "%u frames in 5 s, kernel fps %u.%02u, gain x%u/16, boost %.1f, format %lu", frames,
                   hd->fps_x100 / 100u, hd->fps_x100 % 100u, hd->again_x16, (double)boost, (unsigned long)fi);
            frames = 0;
            tick = hostNs;
        }
    }
    if (atomic_load(&_gen) == gen) releaseStream();  /* not if a newer start owns the stream */
    free(isp);
    free(acc);
    free(scratch);
    free(buf);
    os_log(gLog, "stream stopped");
}
@end

/* ------------------------------------------------------------------------------------------------------------ */

@interface X1EDeviceSource : NSObject <CMIOExtensionDeviceSource>
@property(nonatomic, strong) CMIOExtensionDevice *device;
@property(nonatomic, strong) X1EStreamSource *streamSource;
@end

@implementation X1EDeviceSource
- (instancetype)init
{
    if (!(self = [super init])) return nil;
    NSUUID *devID = [[NSUUID alloc] initWithUUIDString:@X1E_CAMERA_DEVICE];
    NSUUID *strID = [[NSUUID alloc] initWithUUIDString:@X1E_CAMERA_STREAM];
    _device = [CMIOExtensionDevice deviceWithLocalizedName:@"X1E FaceTime HD Camera"
                                                  deviceID:devID
                                            legacyDeviceID:@"x1e-ov02c10-front"
                                                    source:self];
    _streamSource = [X1EStreamSource new];
    _streamSource.stream = [CMIOExtensionStream streamWithLocalizedName:@"X1E FaceTime HD Camera"
                                                               streamID:strID
                                                              direction:CMIOExtensionStreamDirectionSource
                                                              clockType:CMIOExtensionStreamClockTypeHostTime
                                                                 source:_streamSource];
    NSError *e = nil;
    if (![_device addStream:_streamSource.stream error:&e]) os_log_error(gLog, "addStream: %{public}@", e);
    return self;
}

- (NSSet<CMIOExtensionProperty> *)availableProperties
{
    return [NSSet setWithObjects:CMIOExtensionPropertyDeviceTransportType, CMIOExtensionPropertyDeviceModel, nil];
}

- (CMIOExtensionDeviceProperties *)devicePropertiesForProperties:(NSSet<CMIOExtensionProperty> *)properties
                                                           error:(NSError **)outError
{
    (void)outError;
    CMIOExtensionDeviceProperties *p = [CMIOExtensionDeviceProperties devicePropertiesWithDictionary:@{}];
    /* not 'bltn': WindowServer draws the camera-in-use indicator for built-in cameras with the Apple Silicon secure
     * indicator (SIL, assets in the ExclaveOS cryptex), which this machine lacks; it threw in CASecureIndicatorLayer and
     * WindowServer aborted (measured, 27.3). As a USB camera the ordinary indicator is drawn. */
    if ([properties containsObject:CMIOExtensionPropertyDeviceTransportType]) p.transportType = @((uint32_t)'usb ');
    if ([properties containsObject:CMIOExtensionPropertyDeviceModel]) p.model = @"OV02C10 (Yoga Slim 7x)";
    return p;
}

- (BOOL)setDeviceProperties:(CMIOExtensionDeviceProperties *)p error:(NSError **)outError
{
    (void)p;
    (void)outError;
    return YES;
}
@end

/* ------------------------------------------------------------------------------------------------------------ */

@interface X1EProviderSource : NSObject <CMIOExtensionProviderSource>
@property(nonatomic, strong) CMIOExtensionProvider *provider;
@property(nonatomic, strong) X1EDeviceSource *deviceSource;
@end

@implementation X1EProviderSource
- (instancetype)initWithQueue:(dispatch_queue_t)q
{
    if (!(self = [super init])) return nil;
    _provider = [CMIOExtensionProvider providerWithSource:self clientQueue:q];
    _deviceSource = [X1EDeviceSource new];
    NSError *e = nil;
    if (![_provider addDevice:_deviceSource.device error:&e]) os_log_error(gLog, "addDevice: %{public}@", e);
    return self;
}

- (BOOL)connectClient:(CMIOExtensionClient *)client error:(NSError **)outError
{
    (void)outError;
    os_log(gLog, "client %{public}@ (pid %d) connected", client.clientID, client.pid);
    return YES;
}

- (void)disconnectClient:(CMIOExtensionClient *)client
{
    os_log(gLog, "client %{public}@ gone", client.clientID);
}

- (NSSet<CMIOExtensionProperty> *)availableProperties
{
    return [NSSet setWithObjects:CMIOExtensionPropertyProviderManufacturer, CMIOExtensionPropertyProviderName, nil];
}

- (CMIOExtensionProviderProperties *)providerPropertiesForProperties:(NSSet<CMIOExtensionProperty> *)properties
                                                               error:(NSError **)outError
{
    (void)outError;
    CMIOExtensionProviderProperties *p = [CMIOExtensionProviderProperties providerPropertiesWithDictionary:@{}];
    if ([properties containsObject:CMIOExtensionPropertyProviderManufacturer]) p.manufacturer = @"X1E Hackintosh";
    if ([properties containsObject:CMIOExtensionPropertyProviderName]) p.name = @"X1E Camera";
    return p;
}

- (BOOL)setProviderProperties:(CMIOExtensionProviderProperties *)p error:(NSError **)outError
{
    (void)p;
    (void)outError;
    return YES;
}
@end

int main(void)
{
    @autoreleasepool {
        gLog = os_log_create("com.x1e.camera", "extension");
        os_log(gLog, "X1E camera extension starting (pid %d)", getpid());
        /* what the cmioextension sandbox lets through (reads; writes are denied, measured) */
        static const char *const names[] = { "debug.x1e_camera_status", "debug.x1e_camera_next", "debug.x1e_camera_release" };
        for (unsigned i = 0; i < 3; ++i) {
            size_t len = 0;
            const int r = sysctlbyname(names[i], NULL, &len, NULL, 0);
            os_log(gLog, "sandbox probe: read %{public}s -> %d (%{public}s) len %zu", names[i], r, r ? strerror(errno) : "ok", len);
        }
        X1EProviderSource *src = [[X1EProviderSource alloc] initWithQueue:nil];
        [CMIOExtensionProvider startServiceWithProvider:src.provider];
        CFRunLoopRun();
    }
    return 0;
}
