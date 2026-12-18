/***************************************************************************
 *   Project TupiTube Desk                                                 *
 *   Project Contact: info@tupitube.com                                    *
 *   Project Website: http://www.tupitube.com                              * 
 *                                                                         *
 *   Developers:                                                           *
 *   2025:                                                                 *
 *    Utopian Lab Development Team                                         *
 *   2010:                                                                 *
 *    Gustav Gonzalez                                                      *
 *   ---                                                                   *
 *   KTooN's versions:                                                     *
 *   2006:                                                                 *
 *    David Cuadrado                                                       *
 *    Jorge Cuadrado                                                       *
 *   2003:                                                                 *
 *    Fernado Roldan                                                       *
 *    Simena Dinas                                                         *
 *                                                                         *
 *   License:                                                              *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program.  If not, see <http://www.gnu.org/licenses/>. *
 ***************************************************************************/

#include "tupvideocutter.h"

#include <libavutil/rational.h>
#include <QtMath>

TupVideoCutter::TupVideoCutter()
{
}

TupVideoCutter::~TupVideoCutter()
{
    delete formatContext;
    delete inputVideoCodecContext;
    delete inputFrame;
    delete inputPacket;
}

bool TupVideoCutter::loadFile(const QString &videoFile, const QString &outputPath)
{
    estimatedTotalFrames = 0;    
    outputFolder = outputPath;

    #ifdef TUP_DEBUG
        qDebug() << "[TupVideoCutter::loadFile()] - Initializing all the containers, codecs and protocols...";
    #endif

    // AVFormatContext holds the header information from the format (Container)
    // Allocating memory for this component
    // http://ffmpeg.org/doxygen/trunk/structAVFormatContext.html
    formatContext = avformat_alloc_context();
    if (!formatContext) {
        #ifdef TUP_DEBUG
            qWarning() << "[TupVideoCutter::loadFile()] - ERROR could not allocate memory for Format Context";
        #endif

        return false;
    }

    #ifdef TUP_DEBUG
        qDebug() << "[TupVideoCutter::loadFile()] - Opening the input file and loading format (container) header - File ->" << videoFile;
    #endif

    // Open the file and read its header. The codecs are not opened.
    // The function arguments are:
    // AVFormatContext (the component we allocated memory for),
    // url (filename),
    // AVInputFormat (if you pass nullptr it'll do the auto detect)
    // and AVDictionary (which are options to the demuxer)
    // http://ffmpeg.org/doxygen/trunk/group__lavf__decoding.html
    QByteArray bytes = videoFile.toLocal8Bit();
    const char *inputFile = bytes.data();
    if (avformat_open_input(&formatContext, inputFile, nullptr, nullptr) != 0) {
        #ifdef TUP_DEBUG
            qWarning() << "[TupVideoCutter::loadFile()] - ERROR could not open the file";
        #endif

        return false;
    }

    // Read Packets from the Format to get stream information
    // this function populates pFormatContext->streams
    // (of size equals to pFormatContext->nb_streams)
    // the arguments are:
    // the AVFormatContext
    // and options contains options for codec corresponding to i-th stream.
    // On return each dictionary will be filled with options that were not found.
    // https://ffmpeg.org/doxygen/trunk/group__lavf__decoding.html

    if (avformat_find_stream_info(formatContext, nullptr) < 0) {
        #ifdef TUP_DEBUG
            qWarning() << "[TupVideoCutter::loadFile()] - ERROR could not get the stream info";
        #endif

        return false;
    }

    // Now we have access to some information about our file
    // since we read its header we can say what format (container) it's
    // and some other information related to the format itself.
    #ifdef TUP_DEBUG
        double duration = -1;
        if (duration != AV_NOPTS_VALUE)
            duration = formatContext->duration / (double)AV_TIME_BASE;

        qDebug() << "[TupVideoCutter::loadFile()] - Format ->" << formatContext->iformat->name
                 << ", Duration ->" << duration
                 << ", Bitrate ->" << formatContext->bit_rate;
        qDebug() << "[TupVideoCutter::loadFile()] - Finding stream info from format...";
    #endif

    // The component that knows how to enCOde and DECode the stream
    // it's the codec (audio or video)
    // http://ffmpeg.org/doxygen/trunk/structAVCodec.html
    const AVCodec *videoInputCodec = nullptr;

    // this component describes the properties of a codec used by the stream i
    // https://ffmpeg.org/doxygen/trunk/structAVCodecParameters.html
    AVCodecParameters *videoCodecParameters = nullptr;
    videoStreamIndex = -1;

    const AVCodec *codec = nullptr;
    AVCodecParameters *codecParameters = nullptr;

    // Loop though all the streams and print its main information
    int streamsTotal = (int) formatContext->nb_streams;
    for (int i = 0; i < streamsTotal; i++) {
        codecParameters = formatContext->streams[i]->codecpar;
        #ifdef TUP_DEBUG
            qDebug() << "[TupVideoCutter::loadFile()] - AVStream->time_base before the codec is opened ->"
                     << formatContext->streams[i]->time_base.num << "/" << formatContext->streams[i]->time_base.den;
            qDebug() << "[TupVideoCutter::loadFile()] - AVStream->r_frame_rate before the codec is opened ->"
                     << formatContext->streams[i]->r_frame_rate.num << "/" << formatContext->streams[i]->r_frame_rate.den;
            qDebug() << "[TupVideoCutter::loadFile()] - AVStream->start_time ->" << formatContext->streams[i]->start_time;
            qDebug() << "[TupVideoCutter::loadFile()] - AVStream->duration ->" << formatContext->streams[i]->duration;
            qDebug() << "[TupVideoCutter::loadFile()] - Finding the proper decoder (CODEC)";
            qDebug() << "---";
        #endif

        // Finds the registered decoder for a codec ID
        // https://ffmpeg.org/doxygen/trunk/group__lavc__decoding.html
        codec = avcodec_find_decoder(codecParameters->codec_id);

        if (codec == nullptr) {
            #ifdef TUP_DEBUG
                qWarning() << "[TupVideoCutter::loadFile()] - ERROR unsupported codec!";
            #endif
            avformat_close_input(&formatContext);

            return false;
        }

        // When the stream is a video we store its index, codec parameters and codec
        if (codecParameters->codec_type == AVMEDIA_TYPE_VIDEO) {
            if (videoStreamIndex == -1) {
                videoStreamIndex = i;
                videoInputCodec = codec;
                videoCodecParameters = codecParameters;
            }

            #ifdef TUP_DEBUG
                qDebug() << "[TupVideoCutter::loadFile()] - Video Codec: resolution ->"
                         << codecParameters->width
                         << " x " << codecParameters->height;
                // Print its name, id and bitrate
                qDebug() << "[TupVideoCutter::loadFile()] - Video Codec ->" << codec->name
                         << ", ID " << codec->id << ", bit_rate " << codecParameters->bit_rate;
            #endif
        } else if (codecParameters->codec_type == AVMEDIA_TYPE_AUDIO) {
            #ifdef TUP_DEBUG
                qDebug() << "[TupVideoCutter::loadFile()] -  Audio Codec ->" << codecParameters->ch_layout.nb_channels
                         << " channels, sample rate -> " << codecParameters->sample_rate;
                // Print its name, id and bitrate
                qDebug() << "[TupVideoCutter::loadFile()] - Audio Codec ->" << codec->name
                         << ", ID " << codec->id << ", bit_rate " << codecParameters->bit_rate;
            #endif
        }
    }

    if (videoStreamIndex == -1) {
        #ifdef TUP_DEBUG
            qWarning() << "[TupVideoCutter::loadFile()] - File does not contain a video stream! ->" << videoFile;
        #endif            
        avformat_close_input(&formatContext);

        return false;
    }

    AVStream *videoStream = formatContext->streams[videoStreamIndex];
    // Frames total estimation logic
    if (videoStream->nb_frames > 0) {
        // Method 1: Container already knows the exact frame count (e.g., MP4, MKV)
        estimatedTotalFrames = videoStream->nb_frames;
    } else if (videoStream->duration > 0) {
        // Method 2: Calculate from Duration and FPS
        AVRational fps = videoStream->avg_frame_rate;
        if (fps.num == 0 || fps.den == 0) {
            fps = videoStream->r_frame_rate; // Fallback to raw frame rate
        }

        if (fps.num > 0 && fps.den > 0) {
            // Convert stream duration (in time_base units) to frame count using FFmpeg's robust math
            estimatedTotalFrames = av_rescale_q(videoStream->duration, videoStream->time_base, av_inv_q(fps));

            // Fallback to basic floating-point math if av_rescale_q yields 0
            if (estimatedTotalFrames <= 0) {
                double durationSec = (double)videoStream->duration * videoStream->time_base.num / videoStream->time_base.den;
                double fpsValue = (double)fps.num / fps.den;
                estimatedTotalFrames = qRound(durationSec * fpsValue);
            }
        }
    }

    #ifdef TUP_DEBUG
        qDebug() << "[TupVideoCutter::loadFile()] - Estimated total frames ->" << estimatedTotalFrames;
    #endif

    // https://ffmpeg.org/doxygen/trunk/structAVCodecContext.html
    inputVideoCodecContext = avcodec_alloc_context3(videoInputCodec);
    if (!inputVideoCodecContext) {
        #ifdef TUP_DEBUG
            qWarning() << "[TupVideoCutter::loadFile()] - Failed to allocated memory for AVCodecContext";
        #endif
        avformat_close_input(&formatContext);

        return false;
    }

    // Fill the codec context based on the values from the supplied codec parameters
    // https://ffmpeg.org/doxygen/trunk/group__lavc__core.html
    if (avcodec_parameters_to_context(inputVideoCodecContext, videoCodecParameters) < 0) {
        #ifdef TUP_DEBUG
            qWarning() << "[TupVideoCutter::loadFile()] - Failed to copy codec params to codec context";
        #endif            
        avcodec_free_context(&inputVideoCodecContext);
        avformat_close_input(&formatContext);

        return false;
    }

    // Initialize the AVCodecContext to use the given AVCodec.
    // https://ffmpeg.org/doxygen/trunk/group__lavc__core.html
    if (avcodec_open2(inputVideoCodecContext, videoInputCodec, nullptr) < 0) {
        #ifdef TUP_DEBUG
            qWarning() << "[TupVideoCutter::loadFile()] - Failed to open codec through avcodec_open2";
        #endif            
        avcodec_free_context(&inputVideoCodecContext);
        avformat_close_input(&formatContext);

        return false;
    }

    videoSize = QSize(inputVideoCodecContext->width, inputVideoCodecContext->height);

    return true;
}

void TupVideoCutter::setExtractionParams(int frames)
{
    imagesTotal = frames;
}

bool TupVideoCutter::startExtraction()
{
    #ifdef TUP_DEBUG
        qDebug() << "[TupVideoCutter::startExtraction()] - Getting" << imagesTotal << "photograms...";
    #endif

    // https://ffmpeg.org/doxygen/trunk/structAVFrame.html
    inputFrame = av_frame_alloc();
    if (!inputFrame) {
        #ifdef TUP_DEBUG
            qWarning() << "[TupVideoCutter::startExtraction()] - Failed to allocate memory for AVFrame";
        #endif

        return false;
    }

    // https://ffmpeg.org/doxygen/trunk/structAVPacket.html
    inputPacket = av_packet_alloc();
    if (!inputPacket) {
        #ifdef TUP_DEBUG
            qWarning() << "[TupVideoCutter::startExtraction()] - Failed to allocate memory for AVPacket";
        #endif

        return false;
    }

    int ret = 0;
    int counter = 0;
    // Fill the Packet with data from the Stream
    // https://ffmpeg.org/doxygen/trunk/group__lavf__decoding.html
    while (av_read_frame(formatContext, inputPacket) >= 0) {
        // If it's the video stream
        if (inputPacket->stream_index == videoStreamIndex) {
            #ifdef TUP_DEBUG
                qDebug() << "---";
                qDebug() << "[TupVideoCutter::startExtraction()] - AVPacket->pts ->" << inputPacket->pts;
            #endif

            ret = decodeVideoPacket(inputPacket, inputVideoCodecContext, inputFrame);
            #ifdef TUP_DEBUG
                qDebug() << "[TupVideoCutter::startExtraction()] - ret ->" << ret;
            #endif
            if (ret < 0)
                break;

            // Stop it, otherwise we'll be saving hundreds of frames
            if (counter > imagesTotal)
                break;
            counter++;
        }

        // https://ffmpeg.org/doxygen/trunk/group__lavc__packet.html
        av_packet_unref(inputPacket);
    }

    #ifdef TUP_DEBUG
        qDebug() << "[TupVideoCutter::startExtraction()] - Process is done. Images extracted ->" << counter;
    #endif
    emit imageExtractionIsDone();

    return true;
}

int TupVideoCutter::decodeVideoPacket(AVPacket *packet, AVCodecContext *codecContext, AVFrame *frame)
{
    // Supply raw packet data as input to a decoder
    int ret = avcodec_send_packet(codecContext, packet);
    if (ret < 0) {
        #ifdef TUP_DEBUG
            qWarning() << "[TupVideoCutter::decodeVideoPacket()] - Error while sending a packet to the decoder ->" << ret;
        #endif
        return ret;
    }

    // Initialize swsContext once per decode session
    struct SwsContext *swsContext = nullptr;

    while (ret >= 0) {
        // Return decoded output data (into a frame) from a decoder
        ret = avcodec_receive_frame(codecContext, frame);
        if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) {
            break;
        } else if (ret < 0) {
            #ifdef TUP_DEBUG
                qWarning() << "[TupVideoCutter::decodeVideoPacket()] - Error while receiving a frame from the decoder ->" << ret;
            #endif
            if (swsContext) sws_freeContext(swsContext); // Clean up on error
            return ret;
        }

        if (ret >= 0) {
            #ifdef TUP_DEBUG
                // int isKeyFrame = frame->flags & AV_FRAME_FLAG_KEY;
                #if LIBAVUTIL_VERSION_INT >= AV_VERSION_INT(58, 7, 100)
                    int isKeyFrame = (frame->flags & AV_FRAME_FLAG_KEY) != 0;
                #else
                    int isKeyFrame = frame->key_frame;
                #endif

                // qDebug() << "[TupVideoCutter::decodeVideoPacket()] - Frame ->" << codecContext->frame_num

                #if LIBAVCODEC_VERSION_INT >= AV_VERSION_INT(60, 3, 100)
                    qDebug() << "[TupVideoCutter::decodeVideoPacket()] - Frame ->" << codecContext->frame_num;
                #else
                    qDebug() << "[TupVideoCutter::decodeVideoPacket()] - Frame ->" << codecContext->frame_number;
                #endif
                qDebug() << "(type=" << av_get_picture_type_char(frame->pict_type)
                         << ", size=" << packet->size << " bytes, format=" << frame->format
                         << ") pts " << frame->pts << " key_frame " << isKeyFrame;
            #endif

            // int photogram = codecContext->frame_num;
            #if LIBAVCODEC_VERSION_INT >= AV_VERSION_INT(60, 3, 100)
                #define GET_FRAME_NUM(ctx) ((ctx)->frame_num)
            #else
                #define GET_FRAME_NUM(ctx) ((ctx)->frame_number)
            #endif
            int photogram = GET_FRAME_NUM(codecContext);
            QString frameFilename = outputFolder + "frame" + QString::number(photogram) + ".png";

            // Dynamically use the actual frame format
            AVPixelFormat srcFormat = (AVPixelFormat)frame->format;
            if (srcFormat != AV_PIX_FMT_YUV420P) {
                #ifdef TUP_DEBUG
                    qWarning() << "[TupVideoCutter::decodeVideoPacket()] - Warning: Video format is"
                               << av_get_pix_fmt_name(srcFormat) << "(not YUV420P). Converting dynamically.";
                #endif
            }

            // Initialize swsContext if not already done
            if (!swsContext) {
                swsContext = sws_getContext(
                    frame->width, frame->height, srcFormat,
                    frame->width, frame->height, AV_PIX_FMT_RGB24,
                    SWS_BILINEAR, nullptr, nullptr, nullptr);

                if (!swsContext) {
                    qWarning() << "[TupVideoCutter::decodeVideoPacket()] - Failed to initialize swsContext";
                    return -1;
                }
            }

            // Allocate a new AVFrame for the output RGB24 image
            AVFrame* rgbFrame = av_frame_alloc();
            if (!rgbFrame) {
                if (swsContext) sws_freeContext(swsContext); // Clean up on error
                return -1;
            }

            rgbFrame->format = AV_PIX_FMT_RGB24;
            rgbFrame->width = frame->width;
            rgbFrame->height = frame->height;

            int allocRet = av_frame_get_buffer(rgbFrame, 0);
            if (allocRet < 0) {
                #ifdef TUP_DEBUG
                    qWarning() << "[TupVideoCutter::decodeVideoPacket()] - Error while preparing RGB frame ->" << allocRet;
                #endif
                av_frame_free(&rgbFrame);
                if (swsContext) sws_freeContext(swsContext); // Clean up on error
                return allocRet;
            }

            int scaleRet = sws_scale(swsContext, frame->data, frame->linesize, 0, frame->height, rgbFrame->data, rgbFrame->linesize);
            if (scaleRet < 0) {
                #ifdef TUP_DEBUG
                    qWarning() << "[TupVideoCutter::decodeVideoPacket()] - Error while translating the frame format ->" << scaleRet;
                #endif
                av_frame_free(&rgbFrame);
                if (swsContext) sws_freeContext(swsContext); // Clean up on error
                return scaleRet;
            }

            int saveRet = saveVideoFrameToPng(rgbFrame, frameFilename);

            // Always free the rgbFrame after we are done with it, regardless of save success
            av_frame_free(&rgbFrame);

            if (saveRet < 0) {
                #ifdef TUP_DEBUG
                    qWarning() << "[TupVideoCutter::decodeVideoPacket()] - Failed to write PNG file";
                #endif
                if (swsContext) sws_freeContext(swsContext); // Clean up on error
                return -1;
            }

            emit imageExtracted(Video, photogram);
        }
    }

    // Clean up swsContext at the very end of the function
    if (swsContext)
        sws_freeContext(swsContext);

    return 0;
}

// Function to save an AVFrame to a PNG file
int TupVideoCutter::saveVideoFrameToPng(AVFrame *frame, const QString &outputFilename)
{
    int ret = 0;

    #ifdef TUP_DEBUG
        qDebug() << "[TupVideoCutter::saveFrameToPng()] - Creating PNG file ->" << outputFilename;
    #endif

    QByteArray bytes = outputFilename.toLocal8Bit();
    const char *pngFile = bytes.data();
    // Open the PNG file for writing
    FILE *fp = fopen(pngFile, "wb");
    if (!fp) {
        #ifdef TUP_DEBUG
            qWarning() << "[TupVideoCutter::saveFrameToPng()] - Failed to open file ->" << outputFilename;
        #endif

        return -1;
    }

    // Create the PNG write struct and info struct
    png_structp png_ptr = png_create_write_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
    if (!png_ptr) {
        #ifdef TUP_DEBUG
            qWarning() << "[TupVideoCutter::saveFrameToPng()] - Failed to create PNG write struct";
        #endif
        fclose(fp);

        return -1;
    }

    png_infop info_ptr = png_create_info_struct(png_ptr);
    if (!info_ptr) {
        #ifdef TUP_DEBUG
            qWarning() << "[TupVideoCutter::saveFrameToPng()] - Failed to create PNG info struct";
        #endif
        png_destroy_write_struct(&png_ptr, nullptr);
        fclose(fp);

        return -1;
    }

    // Set up error handling for libpng
    if (setjmp(png_jmpbuf(png_ptr))) {
        #ifdef TUP_DEBUG
            qWarning() << "[TupVideoCutter::saveFrameToPng()] - Error writing PNG file";
        #endif
        png_destroy_write_struct(&png_ptr, &info_ptr);
        fclose(fp);

        return -1;
    }

    // Set the PNG file as the output for libpng
    png_init_io(png_ptr, fp);

    // Set the PNG image attributes
    png_set_IHDR(png_ptr, info_ptr, frame->width, frame->height, 8, PNG_COLOR_TYPE_RGB,
                 PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_BASE, PNG_FILTER_TYPE_BASE);

    // Allocate memory for the row pointers and fill them with the AVFrame data
    png_bytep *row_pointers = (png_bytep *) malloc(sizeof(png_bytep) * frame->height);
    for (int y = 0; y < frame->height; y++) {
        row_pointers[y] = (png_bytep) (frame->data[0] + y * frame->linesize[0]);
    }

    // Write the PNG file
    png_set_rows(png_ptr, info_ptr, row_pointers);
    png_write_png(png_ptr, info_ptr, PNG_TRANSFORM_IDENTITY, nullptr);

    // Clean up
    free(row_pointers);
    png_destroy_write_struct(&png_ptr, &info_ptr);
    fclose(fp);

    return ret;
}

void TupVideoCutter::releaseResources()
{
    #ifdef TUP_DEBUG
        qDebug() << "---";
        qDebug() << "[TupVideoCutter::releaseResources()] - Releasing all the resources...";
    #endif

    avformat_close_input(&formatContext);
    av_packet_free(&inputPacket);
    av_frame_free(&inputFrame);
    avcodec_free_context(&inputVideoCodecContext);
}

QSize TupVideoCutter::getVideoSize() const
{
    return videoSize;
}

int TupVideoCutter::totalFrames() const
{
    return estimatedTotalFrames;
}
