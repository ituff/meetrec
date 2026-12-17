// Virtual Screen Recorder - aspect-ratio preserving fit for captured frames.
//
// The encoder always produces the preset frame size (16:9), but the recorded
// window is whatever size the user gave it (a 4:3 meeting window, a portrait
// dialog, an ultrawide browser). Stretching the capture to fill the frame
// distorts text and faces, so the capture is fitted with its own aspect ratio
// preserved and centred; the leftover area is filled with black (letterbox /
// pillarbox). This header holds the pure geometry so it can be unit-tested
// without a D3D device.
#pragma once

#include <cstdint>

namespace vsr::encoder {

struct FitRect {
    std::uint32_t x = 0;
    std::uint32_t y = 0;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
};

// Largest rect with the source aspect ratio that fits inside dstWidth x
// dstHeight, centred. The constraining axis fills the frame; the other is
// scaled to match (effective content area is maximised). Rect edges are
// rounded to even values because NV12 is 4:2:0 subsampled and odd boundaries
// would misalign chroma. Degenerate inputs fall back to the full frame.
inline FitRect FitAspectRect(std::uint32_t srcWidth, std::uint32_t srcHeight,
                             std::uint32_t dstWidth, std::uint32_t dstHeight) noexcept {
    if (dstWidth == 0 || dstHeight == 0) return FitRect{};
    const FitRect full{0, 0, dstWidth, dstHeight};
    if (srcWidth == 0 || srcHeight == 0) return full;

    const std::uint64_t srcW = srcWidth;
    const std::uint64_t srcH = srcHeight;
    const std::uint64_t dstW = dstWidth;
    const std::uint64_t dstH = dstHeight;

    std::uint64_t fitW = 0;
    std::uint64_t fitH = 0;
    if (srcW * dstH >= dstW * srcH) {
        // Source is wider than the frame (or equal): width is the limiting
        // axis, bars go top/bottom.
        fitW = dstW;
        fitH = (srcH * dstW + srcW / 2) / srcW;
    } else {
        // Source is taller than the frame: height is the limiting axis, bars
        // go left/right.
        fitH = dstH;
        fitW = (srcW * dstH + srcH / 2) / srcH;
    }
    if (fitW > dstW) fitW = dstW;
    if (fitH > dstH) fitH = dstH;

    std::uint32_t w = static_cast<std::uint32_t>(fitW);
    std::uint32_t h = static_cast<std::uint32_t>(fitH);
    if (w >= 2) w &= ~1u;
    if (h >= 2) h &= ~1u;
    if (w == 0) w = 1;
    if (h == 0) h = 1;

    FitRect rect;
    rect.width = w;
    rect.height = h;
    rect.x = ((dstWidth - w) / 2) & ~1u;
    rect.y = ((dstHeight - h) / 2) & ~1u;
    return rect;
}

} // namespace vsr::encoder
