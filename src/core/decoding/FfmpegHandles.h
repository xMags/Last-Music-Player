#pragma once

// Internal to src/core/decoding: FFmpeg's headers, and owners for its objects.

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/opt.h>
#include <libswresample/swresample.h>
}

#include <memory>

namespace lmp::core::decoding {

struct FormatContextCloser {
    void operator()(AVFormatContext* context) const { avformat_close_input(&context); }
};
struct IoContextCloser {
    void operator()(AVIOContext* context) const
    {
        // FFmpeg may have put a buffer of its own in place of the first one.
        av_freep(&context->buffer);
        avio_context_free(&context);
    }
};
struct CodecContextCloser {
    void operator()(AVCodecContext* context) const { avcodec_free_context(&context); }
};
struct PacketCloser {
    void operator()(AVPacket* packet) const { av_packet_free(&packet); }
};
struct FrameCloser {
    void operator()(AVFrame* frame) const { av_frame_free(&frame); }
};
struct ResamplerCloser {
    void operator()(SwrContext* context) const { swr_free(&context); }
};

using FormatContextHandle = std::unique_ptr<AVFormatContext, FormatContextCloser>;
using IoContextHandle = std::unique_ptr<AVIOContext, IoContextCloser>;
using CodecContextHandle = std::unique_ptr<AVCodecContext, CodecContextCloser>;
using PacketHandle = std::unique_ptr<AVPacket, PacketCloser>;
using FrameHandle = std::unique_ptr<AVFrame, FrameCloser>;
using ResamplerHandle = std::unique_ptr<SwrContext, ResamplerCloser>;

} // namespace lmp::core::decoding
