#ifndef TYPES_H
#define TYPES_H

extern "C"
{
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/avutil.h>
#include <libavutil/channel_layout.h>
}

struct AudioParams
{
    int freq;
    int64_t channel_layout;
    int channels;
    enum AVSampleFormat fmt;
    int frame_size;
    int bytes_per_sec;
};

#endif // TYPES_H
