/**
 ****************************************************************************************
 * @file   VideoFrameUtil.hpp
 * @brief  QVideoFrame -> QImage via map()+raw bytes (toImage replacement)
 *
 * @author Patrik Neunteufel
 * @date   August 2026
 * @version 1.0.0
 *
 * @details
 * FINDING S70: `QVideoFrame::toImage()` delivers BLACK images with correct
 * timestamps under Qt 6.10.1 (FFmpeg backend, Windows) — the
 * raw data, however, is completely there via `map()` (probe: testvideo.avi,
 * background 0x20/0x20/0x30 arrives in bits(0), toImage = 0/0/0).
 * This helper therefore builds the QImage itself from the mapped bytes.
 * Used by VideoFrameCache (frame step) and LiveVideoFeed
 * (camera/streaming) — ONE place for the workaround (SSOT).
 ****************************************************************************************
 */

#pragma once

#include <QImage>
#include <QVideoFrame>
#include <QVideoFrameFormat>

namespace lumi::services {

/**
 * @brief Convert a video frame to RGBX8888 (top-down), without toImage()
 * @return Null image if the frame cannot be mapped/represented
 */
inline QImage videoFrameToImage(const QVideoFrame& frame)
{
    if (!frame.isValid()) return {};
    QVideoFrame copy = frame;  // map() needs a non-const handle
    if (!copy.map(QVideoFrame::ReadOnly)) return {};
    QImage result;
    const QImage::Format qfmt =
        QVideoFrameFormat::imageFormatFromPixelFormat(copy.pixelFormat());
    if (qfmt != QImage::Format_Invalid && copy.bits(0) != nullptr)
    {
        const QImage envelope(copy.bits(0), copy.width(), copy.height(),
                            copy.bytesPerLine(0), qfmt);
        // Deep copy BEFORE unmap(): with the same format convertToFormat shares
        // the buffer — which dies with unmap().
        result = qfmt == QImage::Format_RGBX8888
                       ? envelope.copy()
                       : envelope.convertToFormat(QImage::Format_RGBX8888);
    }
    copy.unmap();
    if (result.isNull())
    {
        // Fallback for non-RGB formats (e.g. planar YUV): toImage may
        // still be right there — better than no image at all.
        result = frame.toImage().convertToFormat(QImage::Format_RGBX8888);
    }
    return result;
}

} // namespace lumi::services
