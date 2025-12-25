#include "MyPlayer.h"
#include <iostream>
#include "Config.h"

MyPlayer::MyPlayer() {}
MyPlayer::~MyPlayer()
{
    demuxer_thread_.join();
    audio_decoder_thread_.join();
    video_decoder_thread_.join();
    vedio_sync_thread_.join();
    audio_output_thread_.join();

}
int MyPlayer::open(const std::string& filename, AudioOutputALSA* audio_output_p, VideoWidget* video_widget_p)
{
    video_packet_q_ = std::make_shared<PacketQueue>(120);
    audio_packet_q_ = std::make_shared<PacketQueue>(120);

    video_frame_q_ = std::make_shared<FrameQueue>(30);
    audio_frame_q_ = std::make_shared<FrameQueue>(30);

    audio_output_p_ = audio_output_p;
    video_widget_p_= video_widget_p;

    demuxer_p_ = std::make_unique<Demuxer>();

    audio_decoder_p_ = std::make_unique<AudioDecoder>();
    video_decoder_p_ = std::make_unique<VideoDecoder>();

    video_sync_p_ = std::make_unique<VedioSync>();

    if(demuxer_p_->init(filename,video_packet_q_.get(),audio_packet_q_.get()) < 0)
    {
        std::cout << "MyPlayer::open in " << __LINE__ << std::endl;
        return -1;
    }

    AVStream* audio_stream =  demuxer_p_->getAudioStream();
    AVCodecParameters* audio_codec = demuxer_p_->getAudioCodecPar();

    if(!audio_stream || !audio_codec)
    {
        std::cout << "no audio stream " << __LINE__ << std::endl;
        return -1;
    }

    if(audio_decoder_p_->init(audio_packet_q_.get(),audio_frame_q_.get(), audio_stream, audio_codec) < 0)
    {
        std::cout << "audio_decoder_p_->init " << __LINE__ << std::endl;
        return -1;
    }

    AVStream* video_stream =  demuxer_p_->getVideoStream();
    AVCodecParameters* video_codec = demuxer_p_->getVideoCodecPar();

    if(!video_stream || !video_codec)
    {
        std::cout << "no vedio stream " << __LINE__ << std::endl;
        return -1;
    }

    if(video_decoder_p_->init(video_packet_q_.get(),video_frame_q_.get(), video_stream, video_codec) < 0)
    {
        std::cout << "MyPlayer::open in " << __LINE__ << std::endl;
        return -1;
    }

    if(video_sync_p_->init(video_frame_q_.get(), video_widget_p_, audio_output_p_) < 0)
    {
        std::cout << "MyPlayer::open in " << __LINE__ << std::endl;
        return -1;
    }

    if(audio_output_p_->init(audio_frame_q_.get(),AUDIO_SAMPLE_RATE,AUDIO_CHANNELS) < 0)
    {
        std::cout << "MyPlayer::open in " << __LINE__ << std::endl;
        return -1;
    }
    return 0;
}

int MyPlayer::start()
{
    demuxer_thread_ = std::thread(std::bind(&Demuxer::run,demuxer_p_.get()));
    audio_decoder_thread_ = std::thread(std::bind(&AudioDecoder::run,audio_decoder_p_.get()));
    video_decoder_thread_ = std::thread(std::bind(&VideoDecoder::run,video_decoder_p_.get()));
    vedio_sync_thread_ = std::thread(std::bind(&VedioSync::run,video_sync_p_.get()));
    audio_output_thread_ = std::thread(std::bind(&AudioOutputALSA::run,audio_output_p_));

    return 0;
}
