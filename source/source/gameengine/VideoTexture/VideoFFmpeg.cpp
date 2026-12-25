/*
 * ***** BEGIN GPL LICENSE BLOCK *****
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software  Foundation,
 * Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301, USA.
 *
 * Copyright (c) 2007 The Zdeno Ash Miklas
 *
 * This source file is part of VideoTexture library
 *
 * Contributor(s):
 *
 * ***** END GPL LICENSE BLOCK *****
 */

/** \file gameengine/VideoTexture/VideoFFmpeg.cpp
 *  \ingroup bgevideotex
 */


#ifdef WITH_FFMPEG

// INT64_C fix for some linux machines (C99ism)
#ifndef __STDC_CONSTANT_MACROS
#define __STDC_CONSTANT_MACROS
#ifdef  __STDC_CONSTANT_MACROS  /* quiet warning */
#endif
#endif

#include <stdint.h>


#include "MEM_guardedalloc.h"
#include "PIL_time.h"

#include <algorithm>
#include <cstdlib>
#include <limits>
#include <string>

#include "VideoFFmpeg.h"
#include "Exception.h"

// High quality colour conversion: bicubic and full chroma resolution (no SWS_ACCURATE_RND:
// it disables the SIMD paths, 0.25 -> 48 ms per 720p frame and the cache falls behind),
// so edges and gradients do not get the blocky/banded look of the fast path.
#define VIDEO_SWS_FLAGS (SWS_BICUBIC | SWS_FULL_CHR_H_INT | SWS_FULL_CHR_H_INP)

// Tell swscale the YUV matrix tagged in the stream (BT.709, BT.2020...) and its range, otherwise
// it assumes BT.601 limited range and tagged HD or full range videos get wrong colours.
static void video_set_colorspace(SwsContext *ctx, const AVCodecContext *codecCtx, AVPixelFormat pixFmt)
{
	if (ctx == nullptr) {
		return;
	}
	int space = SWS_CS_DEFAULT;
	switch (codecCtx->colorspace) {
		case AVCOL_SPC_BT709: space = SWS_CS_ITU709; break;
		case AVCOL_SPC_BT2020_NCL:
		case AVCOL_SPC_BT2020_CL: space = SWS_CS_BT2020; break;
		case AVCOL_SPC_SMPTE170M:
		case AVCOL_SPC_BT470BG: space = SWS_CS_ITU601; break;
		case AVCOL_SPC_UNSPECIFIED:
		default:
			// Untagged: BT.601, like the editor movie reader (anim_movie.c) and our own
			// encoder, so a video looks the same in the game as in the editor.
			space = SWS_CS_ITU601;
			break;
	}
	const bool fullRange = codecCtx->color_range == AVCOL_RANGE_JPEG ||
	                       pixFmt == AV_PIX_FMT_YUVJ420P ||
	                       pixFmt == AV_PIX_FMT_YUVJ422P ||
	                       pixFmt == AV_PIX_FMT_YUVJ444P;
	int *invTable, *table, srcRange, dstRange, brightness, contrast, saturation;
	if (sws_getColorspaceDetails(ctx, &invTable, &srcRange, &table, &dstRange,
	                             &brightness, &contrast, &saturation) < 0)
	{
		return;
	}
	const int *coefs = sws_getCoefficients(space);
	sws_setColorspaceDetails(ctx, coefs, fullRange ? 1 : 0, coefs, 1, brightness, contrast, saturation);
}



// default framerate
const double defFrameRate = 25.0;

// macro for exception handling and logging
#define CATCH_EXCP catch (Exception & exp) \
	{ exp.report(); m_status = SourceError; }

// Presentation timestamp of a decoded frame. The packet dts is in decode order and,
// with B-frames or frame threading, belongs to another frame.
static int64_t video_frame_ts(const AVFrame *frame, int64_t pktDts)
{
	if (frame->best_effort_timestamp != AV_NOPTS_VALUE) {
		return frame->best_effort_timestamp;
	}
	return (frame->pkt_dts != AV_NOPTS_VALUE) ? frame->pkt_dts : pktDts;
}

// frames shown before going back to the upload buffers after a script read the pixels
static const int PIXELS_HOLD_FRAMES = 120;

static void video_flip_rows(uint8_t *data, int width, int height)
{
	const size_t row = size_t(width) * 4;
	for (int y = 0; y < height / 2; ++y) {
		uint8_t *top = data + y * row;
		std::swap_ranges(top, top + row, data + (height - 1 - y) * row);
	}
}

// class RenderVideo

// constructor
VideoFFmpeg::VideoFFmpeg(HRESULT *hRslt) :VideoBase(),
	m_codec(nullptr), m_formatCtx(nullptr), m_codecCtx(nullptr),
	m_frame(nullptr), m_frameDeinterlaced(nullptr), m_frameRGB(nullptr), m_imgConvertCtx(nullptr),
	m_deinterlace(false), m_preseek(0), m_videoStream(-1), m_baseFrameRate(25.0),
	m_lastFrame(-1),  m_eof(false), m_externTime(false), m_curPosition(-1), m_startTime(0),
	m_captWidth(0), m_captHeight(0), m_captRate(0.f), m_isImage(false),
	m_isThreaded(false), m_isStreaming(false), m_stopThread(false), m_cacheStarted(false),
	m_cacheLoop(0), m_playLoop(0), m_uploadWanted(false), m_shownUpload(nullptr), m_pixelsHold(0)
{
	m_convertSize[0] = m_convertSize[1] = 0;
	m_pixFmt = AV_PIX_FMT_NONE;
#ifdef VIDEO_HWDECODE
	m_hwDevice = nullptr;
	m_hwFrame = nullptr;
	m_hwPlanar = nullptr;
	m_hwPlanarCtx = nullptr;
	m_hwLost = false;
	m_hwErrors = 0;
	m_hwRate = 0;
#endif
	// set video format
	m_format = RGB24;
	// force flip because ffmpeg always return the image in the wrong orientation for texture
	setFlip(true);
	// construction is OK
	*hRslt = S_OK;
	BLI_listbase_clear(&m_thread);
	pthread_mutex_init(&m_cacheMutex, nullptr);
	BLI_listbase_clear(&m_frameCacheFree);
	BLI_listbase_clear(&m_frameCacheBase);
	BLI_listbase_clear(&m_packetCacheFree);
	BLI_listbase_clear(&m_packetCacheBase);
}

// destructor
VideoFFmpeg::~VideoFFmpeg()
{
}

void VideoFFmpeg::refresh(void)
{
	// a fixed image will not refresh because it is loaded only once at creation
	if (m_isImage) {
		return;
	}
	m_avail = false;
}

// release components
bool VideoFFmpeg::release()
{
	// release
	stopCache();
	m_shownUpload = nullptr;
	m_upload.destroy();
	closeCodec();
	if (m_formatCtx) {
		avformat_close_input(&m_formatCtx);
		m_formatCtx = nullptr;
	}
	if (m_frame) {
#ifdef FFMPEG_NO_STREAM_CODEC
		// Decoded frames are reference counted from FFmpeg 5.0 on.
		av_frame_free(&m_frame);
#else
		av_free(m_frame);
		m_frame = nullptr;
#endif
	}
	if (m_frameDeinterlaced) {
		MEM_freeN(m_frameDeinterlaced->data[0]);
		av_free(m_frameDeinterlaced);
		m_frameDeinterlaced = nullptr;
	}
	if (m_frameRGB) {
		MEM_freeN(m_frameRGB->data[0]);
		av_free(m_frameRGB);
		m_frameRGB = nullptr;
	}
	if (m_imgConvertCtx) {
		sws_freeContext(m_imgConvertCtx);
		m_imgConvertCtx = nullptr;
	}
	m_codec = nullptr;
	m_status = SourceStopped;
	m_lastFrame = -1;
	return true;
}

AVFrame *VideoFFmpeg::allocFrameRGB()
{
	AVFrame *frame;
	frame = av_frame_alloc();
	if (!frame) {
		return nullptr;
	}
	allocFrameBuffer(frame);
	return frame;
}

void VideoFFmpeg::allocFrameBuffer(AVFrame *frame)
{
	if (m_format == RGBA32) {
		avpicture_fill((AVPicture *)frame,
		               (uint8_t *)MEM_callocN(avpicture_get_size(
												  AV_PIX_FMT_RGBA,
												  m_codecCtx->width, m_codecCtx->height),
		                                      "ffmpeg rgba"),
		               AV_PIX_FMT_RGBA, m_codecCtx->width, m_codecCtx->height);
	}
	else {
		avpicture_fill((AVPicture *)frame,
		               (uint8_t *)MEM_callocN(avpicture_get_size(
												  AV_PIX_FMT_RGB24,
												  m_codecCtx->width, m_codecCtx->height),
		                                      "ffmpeg rgb"),
		               AV_PIX_FMT_RGB24, m_codecCtx->width, m_codecCtx->height);
	}
}

// set initial parameters
void VideoFFmpeg::initParams(short width, short height, float rate, bool image)
{
	m_captWidth = width;
	m_captHeight = height;
	m_captRate = rate;
	m_isImage = image;
}


#ifdef VIDEO_HWDECODE
// The CPU decodes smaller videos cheaply, and copying the frames back has a cost of its own.
static const int64_t HW_MIN_PIXELS = 1920 * 1088 + 1;
// Copying and converting takes ~15 ms per 4K frame on one thread, and the decoder of the GPU is
// shared by all the videos: above these rates (pixels per second) the CPU keeps up better.
static const int64_t HW_MAX_RATE = int64_t(3840) * 2160 * 31;
static const int64_t HW_MAX_TOTAL_RATE = HW_MAX_RATE * 2;
static std::atomic<int64_t> hwTotalRate(0);

static AVPixelFormat video_hw_get_format(AVCodecContext *ctx, const AVPixelFormat *formats)
{
	for (const AVPixelFormat *format = formats; *format != AV_PIX_FMT_NONE; ++format) {
		if (*format == AV_PIX_FMT_D3D11) {
			return *format;
		}
	}
	return avcodec_default_get_format(ctx, formats);
}

AVCodecContext *VideoFFmpeg::openHardware(const char *filename, AVFormatContext *formatCtx, int videoStream,
                                          const AVCodec *codec)
{
	AVStream *stream = formatCtx->streams[videoStream];
	const AVCodecParameters *par = stream->codecpar;
	// ANASTACIO_VIDEO_HW=0 always decodes on the CPU, to compare or to work around a driver
	const char *env = getenv("ANASTACIO_VIDEO_HW");
	if ((env && env[0] == '0') || int64_t(par->width) * par->height < HW_MIN_PIXELS ||
	    (par->format != AV_PIX_FMT_YUV420P && par->format != AV_PIX_FMT_YUVJ420P) ||
	    !formatCtx->pb || !formatCtx->pb->seekable || strstr(filename, "://"))
	{
		return nullptr;
	}
	bool supported = false;
	const AVCodecHWConfig *config;
	for (int i = 0; !supported && (config = avcodec_get_hw_config(codec, i)) != nullptr; ++i) {
		supported = config->device_type == AV_HWDEVICE_TYPE_D3D11VA &&
		            (config->methods & AV_CODEC_HW_CONFIG_METHOD_HW_DEVICE_CTX);
	}
	if (!supported) {
		return nullptr;
	}
	double fps = av_q2d(stream->avg_frame_rate);
	if (!(fps > 0.0)) {
		fps = 60.0;
	}
	const int64_t rate = int64_t(double(par->width) * par->height * fps);
	if (rate > HW_MAX_RATE) {
		return nullptr;
	}
	m_hwRate = rate;
	if (hwTotalRate.fetch_add(rate) + rate > HW_MAX_TOTAL_RATE) {
		freeHardware();
		return nullptr;
	}

	AVCodecContext *codecCtx = nullptr;
	AVFormatContext *probe = nullptr;
	bool works = false;
	m_pixFmt = AVPixelFormat(par->format);
	m_hwLost = false;
	m_hwErrors = 0;
	if (av_hwdevice_ctx_create(&m_hwDevice, AV_HWDEVICE_TYPE_D3D11VA, nullptr, nullptr, 0) >= 0 &&
	    (codecCtx = avcodec_alloc_context3(codec)) != nullptr &&
	    avcodec_parameters_to_context(codecCtx, par) >= 0)
	{
		codecCtx->pkt_timebase = stream->time_base;
		codecCtx->workaround_bugs = 1;
		codecCtx->thread_count = 1;
		// the frames must own their surface to be copied
		codecCtx->refcounted_frames = 1;
		codecCtx->get_format = video_hw_get_format;
		codecCtx->hw_device_ctx = av_buffer_ref(m_hwDevice);
		// The driver only tells if it takes this video when it decodes it: try the first frame,
		// from another handle of the file to leave the position of this one alone.
		if (avcodec_open2(codecCtx, codec, nullptr) >= 0 &&
		    avformat_open_input(&probe, filename, nullptr, nullptr) == 0)
		{
			AVCodecContext *savedCtx = m_codecCtx;
			AVFrame *savedFrame = m_frame;
			m_codecCtx = codecCtx;
			m_frame = av_frame_alloc();
			AVPacket packet;
			for (int count = 0; m_frame && count < 200 && !works && !m_hwLost && av_read_frame(probe, &packet) >= 0; ++count) {
				if (packet.stream_index == videoStream) {
					int finished = 0;
					decodePacket(&packet, &finished);
					works = finished && !m_hwLost;
				}
				av_free_packet(&packet);
			}
			av_frame_free(&m_frame);
			m_frame = savedFrame;
			m_codecCtx = savedCtx;
			avcodec_flush_buffers(codecCtx);
		}
	}
	if (probe) {
		avformat_close_input(&probe);
	}
	if (!works) {
		avcodec_free_context(&codecCtx);
		freeHardware();
		return nullptr;
	}
	std::cout << "Video: decoding " << par->width << "x" << par->height << " on the GPU (D3D11VA)" << std::endl;
	return codecCtx;
}

// Replace the GPU surface in m_frame by the same image in main memory, in the format the CPU decoder
// gives, so the rest (deinterlace, colour conversion) is the same.
bool VideoFFmpeg::downloadFrame()
{
	if (!m_hwFrame) {
		m_hwFrame = av_frame_alloc();
		m_hwPlanar = av_frame_alloc();
	}
	const int width = m_frame->width, height = m_frame->height;
	if (!m_hwFrame || !m_hwPlanar || m_frame->crop_left || m_frame->crop_top ||
	    width != m_codecCtx->width || height != m_codecCtx->height)
	{
		return false;
	}
	if (av_hwframe_transfer_data(m_hwFrame, m_frame, 0) < 0 || m_hwFrame->format != AV_PIX_FMT_NV12) {
		return false;
	}
	if (m_hwPlanar->width != width || m_hwPlanar->height != height) {
		av_frame_unref(m_hwPlanar);
		m_hwPlanar->format = m_pixFmt;
		m_hwPlanar->width = width;
		m_hwPlanar->height = height;
		if (av_frame_get_buffer(m_hwPlanar, 32) < 0) {
			m_hwPlanar->width = 0;
			return false;
		}
	}
	// Only splits the chroma plane, the values are the same: swscale has no fast path from NV12 to
	// RGBA with VIDEO_SWS_FLAGS (180 ms per 4K frame).
	m_hwPlanarCtx = sws_getCachedContext(m_hwPlanarCtx, width, height, AV_PIX_FMT_NV12,
	                                     width, height, AV_PIX_FMT_YUV420P, SWS_POINT, nullptr, nullptr, nullptr);
	if (!m_hwPlanarCtx) {
		return false;
	}
	sws_scale(m_hwPlanarCtx, m_hwFrame->data, m_hwFrame->linesize, 0, height, m_hwPlanar->data, m_hwPlanar->linesize);
	av_frame_copy_props(m_hwPlanar, m_frame);
	av_frame_unref(m_frame);
	return av_frame_ref(m_frame, m_hwPlanar) >= 0;
}

void VideoFFmpeg::freeHardware()
{
	av_frame_free(&m_hwFrame);
	av_frame_free(&m_hwPlanar);
	sws_freeContext(m_hwPlanarCtx);
	m_hwPlanarCtx = nullptr;
	av_buffer_unref(&m_hwDevice);
	hwTotalRate -= m_hwRate;
	m_hwRate = 0;
	m_hwLost = false;
}

// Main thread, when the GPU fails while playing (driver reset, unsupported change in the stream).
void VideoFFmpeg::switchToSoftware()
{
	std::cout << "Video: the GPU stopped decoding, using the CPU" << std::endl;
	stopCache();
	closeCodec();
	m_codecCtx = ffmpeg_stream_context_open(m_formatCtx->streams[m_videoStream], m_codec);
	m_codecCtx->workaround_bugs = 1;
	m_codecCtx->thread_count = 0;
	m_codecCtx->thread_type = FF_THREAD_FRAME | FF_THREAD_SLICE;
	if (avcodec_open2(m_codecCtx, m_codec, nullptr) < 0) {
		m_status = SourceError;
	}
	// the new decoder has to start from a keyframe: makes grabFrame() seek
	m_curPosition = std::numeric_limits<long>::max() - 1;
	m_eof = false;
}
#endif  // VIDEO_HWDECODE

int VideoFFmpeg::decodePacket(AVPacket *packet, int *frameFinished)
{
	const int result = avcodec_decode_video2(m_codecCtx, m_frame, frameFinished, packet);
#ifdef VIDEO_HWDECODE
	if (m_hwDevice) {
		// a damaged packet also fails, a lost device fails always
		m_hwErrors = (result < 0) ? m_hwErrors + 1 : 0;
		if (m_hwErrors >= 5 ||
		    (*frameFinished && (m_frame->format != AV_PIX_FMT_D3D11 || !downloadFrame())))
		{
			m_hwLost = true;
			*frameFinished = 0;
		}
	}
#endif
	return result;
}

void VideoFFmpeg::closeCodec()
{
#ifdef VIDEO_HWDECODE
	if (m_hwDevice) {
		if (m_frame) {
			av_frame_unref(m_frame);
		}
		avcodec_free_context(&m_codecCtx);
		freeHardware();
		return;
	}
#endif
	ffmpeg_stream_context_close(&m_codecCtx);
}

int VideoFFmpeg::openStream(const char *filename, FFMPEG_CONST AVInputFormat *inputFormat, AVDictionary **formatParams)
{
	AVFormatContext *formatCtx = nullptr;
	int i, videoStream;
	const AVCodec   *codec;
	AVCodecContext  *codecCtx;

    if (avformat_open_input(&formatCtx, filename, inputFormat, formatParams) != 0) {
        if (avformat_open_input(&formatCtx, filename, inputFormat, nullptr) != 0) {
            return -1;
        }
        else {
            std::cout << "Camera capture: Format not compatible. Capture in default camera format" << std::endl;
        }
    }

	if (avformat_find_stream_info(formatCtx, nullptr) < 0) {
		avformat_close_input(&formatCtx);
		return -1;
	}

	/* Find the first video stream */
	videoStream = -1;
	for (i = 0; i < formatCtx->nb_streams; i++)
	{
		if (formatCtx->streams[i] &&
		    (ffmpeg_stream_codec_type(formatCtx->streams[i]) == AVMEDIA_TYPE_VIDEO)) {
			videoStream = i;
			break;
		}
	}

	if (videoStream == -1) {
		avformat_close_input(&formatCtx);
		return -1;
	}

	/* Find the decoder for the video stream */
	codec = avcodec_find_decoder(ffmpeg_stream_codec_id(formatCtx->streams[videoStream]));
	if (codec == nullptr) {
		avformat_close_input(&formatCtx);
		return -1;
	}
	codecCtx = ffmpeg_stream_context_open(formatCtx->streams[videoStream], codec);
	if (codecCtx == nullptr) {
		avformat_close_input(&formatCtx);
		return -1;
	}
	const AVPixelFormat pixFmt = codecCtx->pix_fmt;
	bool opened = false;
#ifdef VIDEO_HWDECODE
	if (!m_isImage && inputFormat == nullptr) {
		if (AVCodecContext *hwCtx = openHardware(filename, formatCtx, videoStream, codec)) {
			codecCtx = hwCtx;
			opened = true;
		}
	}
#endif
	m_pixFmt = pixFmt;
	if (!opened) {
		codecCtx->workaround_bugs = 1;
		// decode on all cores (0 = auto); frames come out late, timestamps handle the order
		// Only for video files: frame threading holds frames back, a single image would never come
		// out and a camera would lag; those keep slice threading.
		codecCtx->thread_count = 0;
		codecCtx->thread_type = (m_isImage || inputFormat != nullptr) ? FF_THREAD_SLICE :
		                        FF_THREAD_FRAME | FF_THREAD_SLICE;
		if (avcodec_open2(codecCtx, codec, nullptr) < 0) {
			ffmpeg_stream_context_close(&codecCtx);
			avformat_close_input(&formatCtx);
			return -1;
		}
	}

#ifdef FFMPEG_OLD_FRAME_RATE
	if (codecCtx->frame_rate > 1000 && codecCtx->frame_rate_base == 1) {
		codecCtx->frame_rate_base = 1000;
	}
	m_baseFrameRate = (double)codecCtx->frame_rate / (double)codecCtx->frame_rate_base;
#else
	m_baseFrameRate = av_q2d(av_get_r_frame_rate_compat(formatCtx, formatCtx->streams[videoStream]));
	{
		// variable frame rate files (phones, some AVI muxers) report the timebase as the
		// real rate (600, 1000...): the average rate is the one the frames are paced at
		const double avgRate = av_q2d(formatCtx->streams[videoStream]->avg_frame_rate);
		if (avgRate > 0.0 && (m_baseFrameRate <= 0.0 || m_baseFrameRate > avgRate * 1.5)) {
			m_baseFrameRate = avgRate;
		}
	}
#endif
	if (m_baseFrameRate <= 0.0) {
		m_baseFrameRate = defFrameRate;
	}

	m_codec = codec;
	m_codecCtx = codecCtx;
	m_formatCtx = formatCtx;
	m_videoStream = videoStream;
	m_convertSize[0] = codecCtx->width;
	m_convertSize[1] = codecCtx->height;
	m_frame = av_frame_alloc();
	m_frameDeinterlaced = av_frame_alloc();

	if (!m_frame || !m_frameDeinterlaced) {
		closeCodec();
		avformat_close_input(&m_formatCtx);
		m_formatCtx = nullptr;
		av_free(m_frame);
		m_frame = nullptr;
		av_free(m_frameDeinterlaced);
		m_frameDeinterlaced = nullptr;
		return -1;
	}

	// allocate buffer if deinterlacing is required
	avpicture_fill((AVPicture *)m_frameDeinterlaced,
	               (uint8_t *)MEM_callocN(avpicture_get_size(
											  m_pixFmt,
											  m_codecCtx->width, m_codecCtx->height),
	                                      "ffmpeg deinterlace"),
	               m_pixFmt, m_codecCtx->width, m_codecCtx->height);

	// check if the pixel format supports Alpha
	if (m_pixFmt == AV_PIX_FMT_RGB32 ||
	    m_pixFmt == AV_PIX_FMT_BGR32 ||
	    m_pixFmt == AV_PIX_FMT_RGB32_1 ||
	    m_pixFmt == AV_PIX_FMT_BGR32_1) {
		// allocate buffer to store final decoded frame
		m_format = RGBA32;
		// allocate sws context
		m_imgConvertCtx = sws_getContext(
			m_codecCtx->width,
			m_codecCtx->height,
			m_pixFmt,
			m_codecCtx->width,
			m_codecCtx->height,
			AV_PIX_FMT_RGBA,
			VIDEO_SWS_FLAGS,
			nullptr, nullptr, nullptr);
	}
	else {
		// allocate buffer to store final decoded frame
		// RGBA too (opaque alpha), so frames are copied straight to the texture buffer
		m_format = RGBA32;
		// allocate sws context
		m_imgConvertCtx = sws_getContext(
			m_codecCtx->width,
			m_codecCtx->height,
			m_pixFmt,
			m_codecCtx->width,
			m_codecCtx->height,
			AV_PIX_FMT_RGBA,
			VIDEO_SWS_FLAGS,
			nullptr, nullptr, nullptr);
	}
	video_set_colorspace(m_imgConvertCtx, m_codecCtx, m_pixFmt);
	m_frameRGB = allocFrameRGB();

	if (!m_imgConvertCtx || !m_frameRGB) {
		closeCodec();
		avformat_close_input(&m_formatCtx);
		m_formatCtx = nullptr;
		av_free(m_frame);
		m_frame = nullptr;
		MEM_freeN(m_frameDeinterlaced->data[0]);
		av_free(m_frameDeinterlaced);
		m_frameDeinterlaced = nullptr;
		if (m_frameRGB) {
			MEM_freeN(m_frameRGB->data[0]);
			av_free(m_frameRGB);
			m_frameRGB = nullptr;
		}
		return -1;
	}
	return 0;
}

/*
 * This thread is used to load video frame asynchronously.
 * It provides a frame caching service.
 * The main thread is responsible for positioning the frame pointer in the
 * file correctly before calling startCache() which starts this thread.
 * The cache is organized in two layers: 1) a cache of 20-30 undecoded packets to keep
 * memory and CPU low 2) a cache of 5 decoded frames.
 * If the main thread does not find the frame in the cache (because the video has restarted
 * or because the GE is lagging), it stops the cache with StopCache() (this is a synchronous
 * function: it sends a signal to stop the cache thread and wait for confirmation), then
 * change the position in the stream and restarts the cache thread.
 */
void *VideoFFmpeg::cacheThread(void *data)
{
	VideoFFmpeg *video = (VideoFFmpeg *)data;
	// holds the frame that is being decoded
	CacheFrame *currentFrame = nullptr;
	CachePacket *cachePacket;
	bool endOfFile = false;
	int frameFinished = 0;
	double timeBase = av_q2d(video->m_formatCtx->streams[video->m_videoStream]->time_base);
	int64_t startTs = video->m_formatCtx->streams[video->m_videoStream]->start_time;

	if (startTs == AV_NOPTS_VALUE) {
		startTs = 0;
	}

	bool rangeEnded = false;
	// the main thread will play the range again once more (m_repeat counts the plays left,
	// < 0 is forever): this thread may decode ahead into the next loop
	auto canLoop = [&]() -> bool {
		return video->m_isFile &&
		       (video->m_repeat < 0 || video->m_repeat - (video->m_cacheLoop - video->m_playLoop) > 1);
	};
	// convert the frame just decoded into currentFrame and queue it
	auto deliverFrame = [&](int64_t pktDts) -> bool {
		AVFrame *input = video->m_frame;

		/* This means the data wasnt read properly, this check stops crashing */
		if (input->data[0] == 0 && input->data[1] == 0
		    && input->data[2] == 0 && input->data[3] == 0) {
			return false;
		}
		if (video->m_deinterlace) {
			if (avpicture_deinterlace(
					(AVPicture *)video->m_frameDeinterlaced,
					(const AVPicture *)video->m_frame,
					video->m_pixFmt,
					video->m_codecCtx->width,
					video->m_codecCtx->height) >= 0) {
				input = video->m_frameDeinterlaced;
			}
		}
		const long pos = (long)((video_frame_ts(video->m_frame, pktDts) - startTs) * (video->m_baseFrameRate * timeBase) + 0.5);
		if (video->m_cacheLoop > 0 && pos < long(video->m_range[0] * video->m_baseFrameRate)) {
			// decoded from the keyframe before the range start after looping back
			return false;
		}
		if (pos >= video->m_range[1] * video->m_baseFrameRate && canLoop()) {
			// past the play range: loop back now instead of decoding the rest of the file
			rangeEnded = true;
			return false;
		}
		uint8_t *dst[4] = {nullptr, nullptr, nullptr, nullptr};
		int dstStride[4] = {0, 0, 0, 0};
		if (currentFrame->upload) {
			// textures start at the bottom row: write from the last row up
			dstStride[0] = -video->m_convertSize[0] * 4;
			dst[0] = currentFrame->upload->map - ptrdiff_t(dstStride[0]) * (video->m_convertSize[1] - 1);
		}
		else {
			if (currentFrame->frame->data[0] == nullptr) {
				video->allocFrameBuffer(currentFrame->frame);
			}
			dst[0] = currentFrame->frame->data[0];
			dstStride[0] = currentFrame->frame->linesize[0];
		}
		sws_scale(video->m_imgConvertCtx,
		          input->data,
		          input->linesize,
		          0,
		          video->m_codecCtx->height,
		          dst,
		          dstStride);
		video->m_curPosition = pos;
		currentFrame->framePosition = pos + video->m_cacheLoop * video->loopSpan();
		pthread_mutex_lock(&video->m_cacheMutex);
		BLI_addtail(&video->m_frameCacheBase, currentFrame);
		pthread_mutex_unlock(&video->m_cacheMutex);
		return true;
	};
	bool drained = false;

	while (!video->m_stopThread)
	{
		if (video->hardwareLost()) {
			// the main thread changes the decoder and starts the cache again
			break;
		}
		// packet cache is used solely by this thread, no need to lock
		// In case the stream/file contains other stream than the one we are looking for,
		// allow a bit of cycling to get rid quickly of those frames
		frameFinished = 0;
		while (!endOfFile
		       && (cachePacket = (CachePacket *)video->m_packetCacheFree.first) != nullptr
		       && frameFinished < 1000)
		{
			// free packet => packet cache is not full yet, just read more
			if (av_read_frame(video->m_formatCtx, &cachePacket->packet) >= 0) {
				if (cachePacket->packet.stream_index == video->m_videoStream &&
				    cachePacket->packet.size > 0)
				{
					// make sure fresh memory is allocated for the packet and move it to queue.
					// Fill the whole packet cache: reading one packet per loop capped the
					// stream at 100 packets/s (fine-timebase AVI writes ~24 per frame).
					av_dup_packet(&cachePacket->packet);
					BLI_remlink(&video->m_packetCacheFree, cachePacket);
					BLI_addtail(&video->m_packetCacheBase, cachePacket);
					continue;
				}
				else {
					// not a good packet for us (other stream, or an empty "dropped frame"
					// chunk), just leave it on free queue
					// Note: here we could handle sound packet
					av_free_packet(&cachePacket->packet);
					frameFinished++;
				}

			}
			else {
				if (video->m_isFile) {
					// this mark the end of the file
					endOfFile = true;
				}
				// if we cannot read a packet, no need to continue
				break;
			}
		}
		// frame cache is also used by main thread, lock
		bool noUploadSlot = false;
		if (currentFrame == nullptr) {
			// no current frame being decoded, take free one
			pthread_mutex_lock(&video->m_cacheMutex);
			if ((currentFrame = (CacheFrame *)video->m_frameCacheFree.first) != nullptr) {
				if (video->m_uploadWanted) {
					currentFrame->upload = video->m_upload.acquire();
					noUploadSlot = (currentFrame->upload == nullptr);
				}
				if (noUploadSlot) {
					// all in use: same as a full cache, wait for the main thread
					currentFrame = nullptr;
				}
				else {
					BLI_remlink(&video->m_frameCacheFree, currentFrame);
				}
			}
			pthread_mutex_unlock(&video->m_cacheMutex);
		}
		if (currentFrame != nullptr) {
			// this frame is out of free and busy queue, we can manipulate it without locking
			frameFinished = 0;
			while (!frameFinished && !video->hardwareLost() &&
			       (cachePacket = (CachePacket *)video->m_packetCacheBase.first) != nullptr)
			{
				BLI_remlink(&video->m_packetCacheBase, cachePacket);
				// use m_frame because when caching, it is not used in main thread
				// we can't use currentFrame directly because we need to convert to RGB first
				video->decodePacket(&cachePacket->packet, &frameFinished);
				if (frameFinished) {
					if (deliverFrame(cachePacket->packet.dts)) {
						currentFrame = nullptr;
					}
					else if (!rangeEnded) {
						// frame skipped (before the range start, bad data): keep decoding
						frameFinished = 0;
					}
				}
				av_free_packet(&cachePacket->packet);
				BLI_addtail(&video->m_packetCacheFree, cachePacket);
			}
			if (video->hardwareLost()) {
				continue;
			}
			if (currentFrame && endOfFile && !drained && video->m_packetCacheBase.first == nullptr) {
				// threaded decoders hold the last frames back: flush them out
				AVPacket flush;
				av_init_packet(&flush);
				flush.data = nullptr;
				flush.size = 0;
				frameFinished = 0;
				video->decodePacket(&flush, &frameFinished);
				if (frameFinished && deliverFrame(AV_NOPTS_VALUE)) {
					currentFrame = nullptr;
					continue;
				}
				drained = true;
			}
			if (currentFrame && ((endOfFile && drained) || rangeEnded) && canLoop()) {
				// repeat: seek back to the range start from here, the main thread keeps
				// showing frames and the loop has no hitch
				long startPos = long(video->m_range[0] * video->m_baseFrameRate) - video->m_preseek;
				if (startPos < 0) {
					startPos = 0;
				}
				const int64_t seekTs = (int64_t)(startPos / (video->m_baseFrameRate * timeBase)) + startTs;
				if (av_seek_frame(video->m_formatCtx, video->m_videoStream, seekTs, AVSEEK_FLAG_BACKWARD) >= 0) {
					avcodec_flush_buffers(video->m_codecCtx);
					while ((cachePacket = (CachePacket *)video->m_packetCacheBase.first) != nullptr) {
						BLI_remlink(&video->m_packetCacheBase, cachePacket);
						av_free_packet(&cachePacket->packet);
						BLI_addtail(&video->m_packetCacheFree, cachePacket);
					}
					endOfFile = false;
					drained = false;
					rangeEnded = false;
					++video->m_cacheLoop;
					continue;
				}
				// could not seek: end here, the main thread restarts the old way
				endOfFile = true;
			}
			if (currentFrame && (endOfFile || rangeEnded)) {
				// no more packet and end of file => put a special frame that indicates that
				currentFrame->framePosition = -1;
				pthread_mutex_lock(&video->m_cacheMutex);
				BLI_addtail(&video->m_frameCacheBase, currentFrame);
				pthread_mutex_unlock(&video->m_cacheMutex);
				currentFrame = nullptr;
				// no need to stay any longer in this thread
				break;
			}
		}
		// small sleep to avoid unnecessary looping, unless frames are still free to fill:
		// sleeping after every frame capped decoding at 100 fps, no room to catch up
		pthread_mutex_lock(&video->m_cacheMutex);
		const bool cacheFull = noUploadSlot || (video->m_frameCacheFree.first == nullptr);
		pthread_mutex_unlock(&video->m_cacheMutex);
		if (currentFrame != nullptr || cacheFull || video->m_packetCacheBase.first == nullptr) {
			PIL_sleep_ms(currentFrame != nullptr || cacheFull ? 10 : 1);
		}
	}
	// before quitting, put back the current frame to queue to allow freeing
	if (currentFrame) {
		pthread_mutex_lock(&video->m_cacheMutex);
		BLI_addtail(&video->m_frameCacheFree, currentFrame);
		pthread_mutex_unlock(&video->m_cacheMutex);
	}
	return 0;
}

// start thread to cache video frame from file/capture/stream
// this function should be called only when the position in the stream is set for the
// first frame to cache
bool VideoFFmpeg::startCache()
{
	if (!m_cacheStarted && m_isThreaded) {
		m_stopThread = false;
		for (int i = 0; i < CACHE_FRAME_SIZE; i++)
		{
			CacheFrame *frame = new CacheFrame();
			// its buffer is allocated by the cache thread if needed
			frame->frame = av_frame_alloc();
			BLI_addtail(&m_frameCacheFree, frame);
		}
		for (int i = 0; i < CACHE_PACKET_SIZE; i++)
		{
			CachePacket *packet = new CachePacket();
			BLI_addtail(&m_packetCacheFree, packet);
		}
		BLI_threadpool_init(&m_thread, cacheThread, 1);
		BLI_threadpool_insert(&m_thread, this);
		m_cacheStarted = true;
	}
	return m_cacheStarted;
}

void VideoFFmpeg::stopCache()
{
	if (m_cacheStarted) {
		m_stopThread = true;
		BLI_threadpool_end(&m_thread);
		// the queued packets are dropped below and the decoder may have been drained at the
		// end of file: reset it so direct reading starts clean
		avcodec_flush_buffers(m_codecCtx);
		m_cacheLoop = 0;
		m_playLoop = 0;
		// now delete the cache
		auto freeFrame = [this](CacheFrame *frame) {
			if (frame->upload) {
				// never shown, so the GPU is not reading it
				m_upload.recycle(frame->upload);
			}
			if (frame->frame->data[0]) {
				MEM_freeN(frame->frame->data[0]);
			}
			av_free(frame->frame);
			delete frame;
		};
		CacheFrame *frame;
		CachePacket *packet;
		while ((frame = (CacheFrame *)m_frameCacheBase.first) != nullptr)
		{
			BLI_remlink(&m_frameCacheBase, frame);
			freeFrame(frame);
		}
		while ((frame = (CacheFrame *)m_frameCacheFree.first) != nullptr)
		{
			BLI_remlink(&m_frameCacheFree, frame);
			freeFrame(frame);
		}
		while ((packet = (CachePacket *)m_packetCacheBase.first) != nullptr)
		{
			BLI_remlink(&m_packetCacheBase, packet);
			av_free_packet(&packet->packet);
			delete packet;
		}
		while ((packet = (CachePacket *)m_packetCacheFree.first) != nullptr)
		{
			BLI_remlink(&m_packetCacheFree, packet);
			delete packet;
		}
		m_cacheStarted = false;
	}
}

void VideoFFmpeg::releaseFrame(AVFrame *frame)
{
	if (frame == m_frameRGB) {
		// this is not a frame from the cache, ignore
		return;
	}
	// this frame MUST be the first one of the queue
	pthread_mutex_lock(&m_cacheMutex);
	CacheFrame *cacheFrame = (CacheFrame *)m_frameCacheBase.first;
	assert(cacheFrame != nullptr && cacheFrame->frame == frame);
	BLI_remlink(&m_frameCacheBase, cacheFrame);
	BLI_addtail(&m_frameCacheFree, cacheFrame);
	pthread_mutex_unlock(&m_cacheMutex);
}

void VideoFFmpeg::updateUploadWanted()
{
	const bool wanted = m_allowGpu && m_pixelsHold == 0 && m_isThreaded && !m_isImage && m_format == RGBA32 &&
	                    // the frames are written flipped and are not processed anymore
	                    m_flip && m_pyfilter == nullptr && m_exports == 0 &&
	                    m_codecCtx->width == m_convertSize[0] && m_codecCtx->height == m_convertSize[1] &&
	                    VideoUploadBuffers::supported() &&
	                    m_upload.create(size_t(m_convertSize[0]) * m_convertSize[1] * 4);
	m_uploadWanted = wanted;
	if (m_allowGpu) {
		m_upload.poll();
	}
}

void VideoFFmpeg::retireShownUpload()
{
	if (m_shownUpload) {
		m_upload.retire(m_shownUpload);
		m_shownUpload = nullptr;
	}
}

VideoUploadSlot *VideoFFmpeg::takeUpload(AVFrame *frame)
{
	if (frame == m_frameRGB) {
		return nullptr;
	}
	// only the main thread uses the head of the queue
	pthread_mutex_lock(&m_cacheMutex);
	CacheFrame *cacheFrame = (CacheFrame *)m_frameCacheBase.first;
	pthread_mutex_unlock(&m_cacheMutex);
	assert(cacheFrame != nullptr && cacheFrame->frame == frame);
	VideoUploadSlot *upload = cacheFrame->upload;
	cacheFrame->upload = nullptr;
	return upload;
}

bool VideoFFmpeg::bindUpload()
{
	if (!m_avail || !m_shownUpload) {
		return false;
	}
	m_upload.bind(m_shownUpload);
	return true;
}

void VideoFFmpeg::unbindUpload()
{
	m_upload.unbind(m_shownUpload);
}

void VideoFFmpeg::ensurePixels()
{
	// whoever reads the pixels likely does it for each frame, reading them back is slow
	m_pixelsHold = PIXELS_HOLD_FRAMES;
	m_uploadWanted = false;
	if (m_avail && m_shownUpload) {
		// without GL context (script thread) there is no image until the next frame
		m_avail = m_upload.read(m_shownUpload, m_image);
		retireShownUpload();
	}
}

// open video file
void VideoFFmpeg::openFile(char *filename)
{
	if (openStream(filename, nullptr, nullptr) != 0) {
		return;
	}

	if (m_codecCtx->gop_size) {
		m_preseek = (m_codecCtx->gop_size < 25) ? m_codecCtx->gop_size + 1 : 25;
	}
	else if (m_codecCtx->has_b_frames) {
		m_preseek = 25; // should determine gopsize
	}
	else {
		m_preseek = 0;
	}

	// get video time range
	m_range[0] = 0.0;
	m_range[1] = (double)m_formatCtx->duration / AV_TIME_BASE;

	// open base class
	VideoBase::openFile(filename);

	if (
		// ffmpeg reports that http source are actually non stream
		// but it is really not desirable to seek on http file, so force streaming.
		// It would be good to find this information from the context but there are no simple indication
		!strncmp(filename, "http://", 7) ||
		!strncmp(filename, "rtsp://", 7) ||
		(m_formatCtx->pb && !m_formatCtx->pb->seekable)
		) {
		// the file is in fact a streaming source, treat as cam to prevent seeking
		m_isFile = false;
		// but it's not handled exactly like a camera.
		m_isStreaming = true;
		// for streaming it is important to do non blocking read
		m_formatCtx->flags |= AVFMT_FLAG_NONBLOCK;
	}

	if (m_isImage) {
		// the file is to be treated as an image, i.e. load the first frame only
		m_isFile = false;
		// in case of reload, the filename is taken from m_imageName, no need to change it
		if (m_imageName.c_str() != filename) {
			m_imageName = filename;
		}
		m_preseek = 0;
		m_avail = false;
		play();
	}
	// check if we should do multi-threading?
	if (!m_isImage && BLI_system_thread_count() > 1) {
		// never thread image: there are no frame to read ahead
		// no need to thread if the system has a single core
		m_isThreaded =  true;
	}
}


// open video capture device
void VideoFFmpeg::openCam(char *file, short camIdx)
{
	// open camera source
	FFMPEG_CONST AVInputFormat *inputFormat;
	AVDictionary        *formatParams = nullptr;
	char filename[256], rateStr[20];

#ifdef WIN32
	// video capture on windows only through Video For Windows driver
    inputFormat = av_find_input_format("dshow");
	if (!inputFormat) {
		// Video For Windows not supported??
		return;
	}
    BLI_snprintf(filename, sizeof(filename), "video=%s", file);
#else
	// In Linux we support two types of devices: VideoForLinux and DV1394.
	// the user specify it with the filename:
	// [<device_type>][:<standard>]
	// <device_type> : 'v4l' for VideoForLinux, 'dv1394' for DV1394. By default 'v4l'
	// <standard>    : 'pal', 'secam' or 'ntsc'. By default 'ntsc'
	// The driver name is constructed automatically from the device type:
	// v4l   : /dev/video<camIdx>
	// dv1394: /dev/dv1394/<camIdx>
	// If you have different driver name, you can specify the driver name explicitly
	// instead of device type. Examples of valid filename:
	//    /dev/v4l/video0:pal
	//    /dev/ieee1394/1:ntsc
	//    dv1394:secam
	//    v4l:pal
	char *p;

	if (file && strstr(file, "1394") != nullptr) {
		// the user specifies a driver, check if it is v4l or d41394
		inputFormat = av_find_input_format("dv1394");
		sprintf(filename, "/dev/dv1394/%d", camIdx);
	}
	else {
		const char *formats[] = {"video4linux2,v4l2", "video4linux2", "video4linux"};
		int i, formatsCount = sizeof(formats) / sizeof(char *);
		for (i = 0; i < formatsCount; i++) {
			inputFormat = av_find_input_format(formats[i]);
			if (inputFormat) {
				break;
			}
		}
		sprintf(filename, "/dev/video%d", camIdx);
	}
	if (!inputFormat) {
		// these format should be supported, check ffmpeg compilation
		return;
	}
	if (file && strncmp(file, "/dev", 4) == 0) {
		// user does not specify a driver
		strncpy(filename, file, sizeof(filename));
		filename[sizeof(filename) - 1] = 0;
		if ((p = strchr(filename, ':')) != 0) {
			*p = 0;
		}
	}
	if (file && (p = strchr(file, ':')) != nullptr) {
		av_dict_set(&formatParams, "standard", p + 1, 0);
	}
#endif
	//frame rate
	if (m_captRate <= 0.f) {
		m_captRate = defFrameRate;
	}
	sprintf(rateStr, "%f", m_captRate);

	av_dict_set(&formatParams, "framerate", rateStr, 0);

	if (m_captWidth > 0 && m_captHeight > 0) {
		char video_size[64];
		BLI_snprintf(video_size, sizeof(video_size), "%dx%d", m_captWidth, m_captHeight);
		av_dict_set(&formatParams, "video_size", video_size, 0);
	}

	if (openStream(filename, inputFormat, &formatParams) != 0) {
		av_dict_free(&formatParams);
		return;
	}

	// for video capture it is important to do non blocking read
	m_formatCtx->flags |= AVFMT_FLAG_NONBLOCK;
	// open base class
	VideoBase::openCam(file, camIdx);
	// check if we should do multi-threading?
	if (BLI_system_thread_count() > 1) {
		// no need to thread if the system has a single core
		m_isThreaded =  true;
	}

	av_dict_free(&formatParams);
}

// play video
bool VideoFFmpeg::play(void)
{
	try
	{
		// if object is able to play
		if (VideoBase::play()) {
			// set video position
			setPositions();

			if (m_isStreaming) {
				av_read_play(m_formatCtx);
			}

			// return success
			return true;
		}
	}
	CATCH_EXCP;
	return false;
}


// pause video
bool VideoFFmpeg::pause(void)
{
	try
	{
		if (VideoBase::pause()) {
			if (m_isStreaming) {
				av_read_pause(m_formatCtx);
			}
			return true;
		}
	}
	CATCH_EXCP;
	return false;
}

// stop video
bool VideoFFmpeg::stop(void)
{
	try
	{
		VideoBase::stop();
		// force restart when play
		m_lastFrame = -1;
		return true;
	}
	CATCH_EXCP;
	return false;
}


void VideoFFmpeg::seek(double seconds)
{
	if (!m_isFile) {
		return;
	}
	if (seconds < m_range[0]) {
		seconds = m_range[0];
	}
	if (seconds > m_range[1]) {
		seconds = m_range[1];
	}
	// drop the frames read ahead, grabFrame seeks the file from the new clock
	stopCache();
	m_eof = false;
	// play() continues after m_lastFrame; the frame before the target makes the target show
	// the tolerance is for exact frame times: 123 / 30.0 * 30.0 is 122.99999
	m_lastFrame = long(seconds * m_baseFrameRate + 1e-3) - 1;
	m_startTime = PIL_check_seconds_timer() - seconds / m_frameRate;
	// calcImage only decodes while playing: paused or stopped, decode the target now so the
	// jump shows at once (no cache thread here, play() starts it from this frame)
	if (m_status != SourcePlaying && m_codecCtx != nullptr) {
		const long target = m_lastFrame + 1;
		const bool threaded = m_isThreaded;
		m_isThreaded = false;
		m_lastIfPastEnd = true;
		AVFrame *frame = grabFrame(target);
		m_lastIfPastEnd = false;
		m_isThreaded = threaded;
		if (frame != nullptr) {
			// at the end of the file it is the last frame, before the target
			m_lastFrame = m_eof ? long(m_curPosition) : target;
			init(short(m_codecCtx->width), short(m_codecCtx->height));
			// a frame already shown would block process(): this one replaces it
			m_avail = false;
			process((BYTE *)(frame->data[0]));
			// refresh() does not count versions: without this Texture skips the upload when
			// its last one was the image shown before the seek
			++m_imageVersion;
			retireShownUpload();
			releaseFrame(frame);
		}
	}
}

// set video range
void VideoFFmpeg::setRange(double start, double stop)
{
	try
	{
		// set range
		if (m_isFile) {
			VideoBase::setRange(start, stop);
			// set range for video
			setPositions();
		}
	}
	CATCH_EXCP;
}

// set framerate
void VideoFFmpeg::setFrameRate(float rate)
{
	VideoBase::setFrameRate(rate);
}


// image calculation
// load frame from video
void VideoFFmpeg::calcImage(unsigned int texId, double ts, bool mipmap, unsigned int format)
{
	if (m_status == SourcePlaying) {
		updateUploadWanted();
		// get actual time
		double startTime = PIL_check_seconds_timer();
		double actTime;
		// timestamp passed from audio actuators can sometimes be slightly negative
		if (m_isFile && ts >= -0.5) {
			// allow setting timestamp only when not streaming
			actTime = ts;
			if (actTime * actFrameRate() < m_lastFrame) {
				// user is asking to rewind, force a cache clear to make sure we will do a seek
				// note that this does not decrement m_repeat if ts didn't reach m_range[1]
				stopCache();
			}
		}
		else {
			if (m_lastFrame == -1 && !m_isFile) {
				m_startTime = startTime;
			}
			actTime = startTime - m_startTime;
		}
		// if video has ended
		if (m_isFile && actTime * m_frameRate >= m_range[1]) {
			// the cache thread already decodes the next loop: keep it, no seek here
			const bool seamless = m_cacheStarted && (m_repeat < 0 || m_repeat > 1) &&
			                      m_cacheLoop > m_playLoop;
			// otherwise this resets the cache
			if (!seamless) {
				stopCache();
			}
			// if repeats are set, decrease them
			if (m_repeat > 0) {
				--m_repeat;
			}
			// if video has to be replayed
			if (m_repeat != 0) {
				// reset its position
				actTime -= (m_range[1] - m_range[0]) / m_frameRate;
				m_startTime += (m_range[1] - m_range[0]) / m_frameRate;
				if (seamless) {
					++m_playLoop;
				}
			}
			// if video has to be stopped, stop it
			else {
				m_status = SourceStopped;
				return;
			}
		}
		// actual frame
		long actFrame = (m_isImage) ? m_lastFrame + 1 : long(actTime * actFrameRate());
		// if actual frame differs from last frame
		if (actFrame != m_lastFrame) {
			AVFrame *frame;
			// get image
			if ((frame = grabFrame(actFrame)) != nullptr) {
				if (!m_isFile && !m_cacheStarted) {
					// streaming without cache: detect synchronization problem
					double execTime = PIL_check_seconds_timer() - startTime;
					if (execTime > 0.005) {
						// exec time is too long, it means that the function was blocking
						// resynchronize the stream from this time
						m_startTime += execTime;
					}
				}
				// save actual frame
				m_lastFrame = actFrame;
				// init image, if needed
				init(short(m_codecCtx->width), short(m_codecCtx->height));
				VideoUploadSlot *upload = takeUpload(frame);
				if (m_pixelsHold > 0) {
					--m_pixelsHold;
				}
				if (upload && m_uploadWanted) {
					// the image is ready in the buffer, Texture uploads it from there
					retireShownUpload();
					m_shownUpload = upload;
					m_avail = true;
				}
				else {
					BYTE *data = (BYTE *)frame->data[0];
					if (upload) {
						// converted for the GPU before the pixels were requested
						data = (BYTE *)m_frameRGB->data[0];
						if (m_upload.read(upload, data)) {
							video_flip_rows(data, m_convertSize[0], m_convertSize[1]);
						}
						else {
							// no GL context (script thread): skip this frame
							data = nullptr;
						}
						m_upload.recycle(upload);
					}
					// process image
					if (data) {
						process(data);
					}
					retireShownUpload();
				}
				// finished with the frame, release it so that cache can reuse it
				releaseFrame(frame);
				// in case it is an image, automatically stop reading it
				if (m_isImage) {
					m_status = SourceStopped;
					// close the file as we don't need it anymore
					release();
				}
			}
			else if (m_isStreaming) {
				// we didn't get a frame and we are streaming, this may be due to
				// a delay in the network or because we are getting the frame too fast.
				// In the later case, shift time by a small amount to compensate for a drift
				m_startTime += 0.001;
			}
		}
	}
}


// set actual position
void VideoFFmpeg::setPositions(void)
{
	// set video start time
	m_startTime = PIL_check_seconds_timer();
	// if file is played and actual position is before end position
	if (!m_eof && m_lastFrame >= 0 && (!m_isFile || m_lastFrame < m_range[1] * actFrameRate())) {
		// continue from actual position
		m_startTime -= double(m_lastFrame) / actFrameRate();
	}
	else {
		m_startTime -= m_range[0];
		// start from beginning, stop cache just in case
		stopCache();
	}
}

// position pointer in file, position in second
AVFrame *VideoFFmpeg::grabFrame(long position)
{
	AVPacket packet;
	int frameFinished;
	int posFound = 1;
	bool frameLoaded = false;
	int64_t targetTs = 0;
	CacheFrame *frame;
	int64_t dts = 0;

#ifdef VIDEO_HWDECODE
	if (m_hwLost) {
		switchToSoftware();
		if (m_status == SourceError) {
			return nullptr;
		}
	}
#endif
	if (m_cacheStarted) {
		// cached frames of later loops are numbered after the earlier ones
		const long cachePosition = position + m_playLoop * loopSpan();
		// when cache is active, we must not read the file directly
		do {
			pthread_mutex_lock(&m_cacheMutex);
			frame = (CacheFrame *)m_frameCacheBase.first;
			pthread_mutex_unlock(&m_cacheMutex);
			// no need to remove the frame from the queue: the cache thread does not touch the head, only the tail
			if (frame == nullptr) {
				// the cache thread has not decoded this frame yet: wait for it. Stopping the
				// cache here re-seeked to the keyframe on every frame, seconds per frame on
				// videos with far apart keyframes (screen recordings), and never caught up.
				return nullptr;
			}
			if (frame->framePosition == -1) {
				// this frame mark the end of the file (only used for file)
				// leave in cache to make sure we don't miss it
				m_eof = true;
				return nullptr;
			}
			// for streaming, always return the next frame,
			// that's what grabFrame does in non cache mode anyway.
			if (m_isStreaming || frame->framePosition == cachePosition) {
				return frame->frame;
			}
			// for cam, skip old frames to keep image realtime.
			// There should be no risk of clock drift since it all happens on the same CPU
			if (frame->framePosition > cachePosition) {
				// this can happen after rewind if the seek didn't find the first frame
				// the frame in the buffer is ahead of time, just leave it there
				return nullptr;
			}
			// the frame is older than asked: show it unless a newer one is also due.
			// Frames don't land on every position when the timebase is finer than the
			// frame rate (variable frame rate, AVI at 1/600), an exact match never comes.
			pthread_mutex_lock(&m_cacheMutex);
			CacheFrame *next = (CacheFrame *)frame->link.next;
			pthread_mutex_unlock(&m_cacheMutex);
			if (next == nullptr || next->framePosition == -1 || next->framePosition > cachePosition) {
				return frame->frame;
			}
			// this frame is not useful, release it
			if (VideoUploadSlot *upload = takeUpload(frame->frame)) {
				m_upload.recycle(upload);
			}
			pthread_mutex_lock(&m_cacheMutex);
			BLI_remlink(&m_frameCacheBase, frame);
			BLI_addtail(&m_frameCacheFree, frame);
			pthread_mutex_unlock(&m_cacheMutex);
		} while (true);
	}
	double timeBase = av_q2d(m_formatCtx->streams[m_videoStream]->time_base);
	int64_t startTs = m_formatCtx->streams[m_videoStream]->start_time;
	if (startTs == AV_NOPTS_VALUE) {
		startTs = 0;
	}

	// come here when there is no cache or cache has been stopped
	// locate the frame, by seeking if necessary (seeking is only possible for files)
	if (m_isFile) {
		// first check if the position that we are looking for is in the preseek range
		// if so, just read the frame until we get there
		if (position > m_curPosition + 1
		    && m_preseek
		    && position - (m_curPosition + 1) < m_preseek) {
			while (av_read_frame(m_formatCtx, &packet) >= 0)
			{
				if (packet.stream_index == m_videoStream) {
					decodePacket(&packet, &frameFinished);
					if (frameFinished) {
						m_curPosition = (long)((video_frame_ts(m_frame, packet.dts) - startTs) * (m_baseFrameRate * timeBase) + 0.5);
					}
				}
				av_free_packet(&packet);
				if (position == m_curPosition + 1) {
					break;
				}
			}
		}
		// if the position is not in preseek, do a direct jump
		if (position != m_curPosition + 1) {
			int64_t pos = (int64_t)((position - m_preseek) / (m_baseFrameRate * timeBase));

			if (pos < 0) {
				pos = 0;
			}

			pos += startTs;

			if (position <= m_curPosition || !m_eof) {
#if 0
				// Tried to make this work but couldn't: seeking on byte is ignored by the
				// format plugin and it will generally continue to read from last timestamp.
				// Too bad because frame seek is not always able to get the first frame
				// of the file.
				if (position <= m_preseek) {
					// we can safely go the beginning of the file
					if (av_seek_frame(m_formatCtx, m_videoStream, 0, AVSEEK_FLAG_BYTE) >= 0) {
						// binary seek does not reset the timestamp, must do it now
						av_update_cur_dts(m_formatCtx, m_formatCtx->streams[m_videoStream], startTs);
						m_curPosition = 0;
					}
				}
				else
#endif
				{
					// current position is now lost, guess a value.
					if (av_seek_frame(m_formatCtx, m_videoStream, pos, AVSEEK_FLAG_BACKWARD) >= 0) {
						// current position is now lost, guess a value.
						// It's not important because it will be set at this end of this function
						m_curPosition = position - m_preseek - 1;
					}
				}
			}
			// this is the timestamp of the frame we're looking for
			targetTs = (int64_t)(position / (m_baseFrameRate * timeBase)) + startTs;

			posFound = 0;
			avcodec_flush_buffers(m_codecCtx);
		}
	}
	else if (m_isThreaded) {
		// cache is not started but threading is possible
		// better not read the stream => make take some time, better start caching
		if (startCache()) {
			return nullptr;
		}
		// Abnormal!!! could not start cache, fall back on direct read
		m_isThreaded = false;
	}

	// find the correct frame, in case of streaming and no cache, it means just
	// return the next frame. This is not quite correct, may need more work
	bool flushing = false;
	const bool direct = (posFound == 1);
	// last frame before the target, for m_lastIfPastEnd
	AVFrame *previous = m_lastIfPastEnd ? av_frame_alloc() : nullptr;
	int64_t previousTs = 0;
	auto convertFrame = [this]() {
		AVFrame *input = m_frame;
		if (m_deinterlace) {
			if (avpicture_deinterlace(
					(AVPicture *)m_frameDeinterlaced,
					(const AVPicture *)m_frame,
					m_pixFmt,
					m_codecCtx->width,
					m_codecCtx->height) >= 0) {
				input = m_frameDeinterlaced;
			}
		}
		// convert to RGB24
		sws_scale(m_imgConvertCtx,
		          input->data,
		          input->linesize,
		          0,
		          m_codecCtx->height,
		          m_frameRGB->data,
		          m_frameRGB->linesize);
	};
	while (true)
	{
		if (!flushing && av_read_frame(m_formatCtx, &packet) < 0) {
			// end of file: threaded decoders still hold the last frames, empty packets
			// get them out (a seek near the end would find nothing otherwise)
			if (!m_isFile) {
				break;
			}
			flushing = true;
		}
		if (flushing) {
			av_init_packet(&packet);
			packet.data = nullptr;
			packet.size = 0;
			packet.stream_index = m_videoStream;
			packet.dts = AV_NOPTS_VALUE;
		}
		if (packet.stream_index == m_videoStream) {
			AVFrame *input = m_frame;
			short counter = 0;

			/* If m_isImage, while the data is not read properly (png, tiffs, etc formats may need several pass), else don't need while loop*/
			do {
				decodePacket(&packet, &frameFinished);
				counter++;
			} while ((input->data[0] == 0 && input->data[1] == 0 && input->data[2] == 0 && input->data[3] == 0) && counter < 10 && m_isImage);

			// remember dts to compute exact frame number
			dts = frameFinished ? video_frame_ts(m_frame, packet.dts) : packet.dts;
			if (frameFinished && !posFound) {
				if (dts >= targetTs) {
					posFound = 1;
				}
				else if (previous) {
					av_frame_unref(previous);
					if (av_frame_ref(previous, m_frame) >= 0) {
						previousTs = dts;
					}
				}
			}

			if (frameFinished && posFound == 1) {
				AVFrame *input = m_frame;

				/* This means the data wasnt read properly,
				 * this check stops crashing */
				if (input->data[0] == 0 && input->data[1] == 0
				    && input->data[2] == 0 && input->data[3] == 0) {
					av_free_packet(&packet);
					break;
				}

				convertFrame();
				av_free_packet(&packet);
				frameLoaded = true;
				break;
			}
		}
		av_free_packet(&packet);
		if (flushing && !frameFinished) {
			// decoder empty
			break;
		}
	}
#ifdef VIDEO_HWDECODE
	if (m_hwLost && !frameLoaded) {
		av_frame_free(&previous);
		// again with the CPU
		return grabFrame(position);
	}
#endif
	m_eof = m_isFile && !frameLoaded;
	if (previous) {
		const bool usePrevious = m_eof && previous->data[0];
		if (usePrevious) {
			av_frame_unref(m_frame);
			av_frame_move_ref(m_frame, previous);
			convertFrame();
			m_curPosition = (long)((previousTs - startTs) * (m_baseFrameRate * timeBase) + 0.5);
		}
		av_frame_free(&previous);
		if (usePrevious) {
			// m_eof stays set: play() starts over, as at the end of the video
			return m_frameRGB;
		}
		if (m_eof && direct) {
			// the file was already at its end, no frame was read: seek back to find the last one
			m_curPosition = std::numeric_limits<long>::max() - 1;
			m_eof = false;
			return grabFrame(position);
		}
	}
	if (frameLoaded) {
		m_curPosition = (long)((dts - startTs) * (m_baseFrameRate * timeBase) + 0.5);
		if (m_isThreaded) {
			// normal case for file: first locate, then start cache
			if (!startCache()) {
				// Abnormal!! could not start cache, return to non-cache mode
				m_isThreaded = false;
			}
		}
		return m_frameRGB;
	}
	return nullptr;
}


// python methods


// cast Image pointer to VideoFFmpeg
inline VideoFFmpeg *getVideoFFmpeg(PyImage *self)
{
	return static_cast<VideoFFmpeg *>(self->m_image);
}


// object initialization
static int VideoFFmpeg_init(PyObject *pySelf, PyObject *args, PyObject *kwds)
{
	PyImage *self = reinterpret_cast<PyImage *>(pySelf);
	// parameters - video source
	// file name or format type for capture (only for Linux: video4linux or dv1394)
	char *file = nullptr;
	// capture device number
	short capt = -1;
	// capture width, only if capt is >= 0
	short width = 0;
	// capture height, only if capt is >= 0
	short height = 0;
	// capture rate, only if capt is >= 0
	float rate = 25.f;

	static const char *kwlist[] = {"file", "capture", "rate", "width", "height", nullptr};

	// get parameters
	if (!PyArg_ParseTupleAndKeywords(args, kwds, "s|hfhh",
	                                 const_cast<char **>(kwlist), &file, &capt, &rate, &width, &height)) {
		return -1;
	}

	try
	{
		// create video object
		Video_init<VideoFFmpeg>(self);

		// set thread usage
		getVideoFFmpeg(self)->initParams(width, height, rate);

		// open video source
		Video_open(getVideo(self), file, capt);
	}
	catch (Exception & exp)
	{
		exp.report();
		return -1;
	}
	// initialization succeded
	return 0;
}

static PyObject *VideoFFmpeg_getPreseek(PyImage *self, void *closure)
{
	return Py_BuildValue("h", getFFmpeg(self)->getPreseek());
}

// set range
static int VideoFFmpeg_setPreseek(PyImage *self, PyObject *value, void *closure)
{
	// check validity of parameter
	if (value == nullptr || !PyLong_Check(value)) {
		PyErr_SetString(PyExc_TypeError, "The value must be an integer");
		return -1;
	}
	// set preseek
	getFFmpeg(self)->setPreseek(PyLong_AsLong(value));
	// success
	return 0;
}

// get deinterlace
static PyObject *VideoFFmpeg_getDeinterlace(PyImage *self, void *closure)
{
	if (getFFmpeg(self)->getDeinterlace()) {
		Py_RETURN_TRUE;
	}
	else {
		Py_RETURN_FALSE;
	}
}

// set flip
static int VideoFFmpeg_setDeinterlace(PyImage *self, PyObject *value, void *closure)
{
	// check parameter, report failure
	if (value == nullptr || !PyBool_Check(value)) {
		PyErr_SetString(PyExc_TypeError, "The value must be a bool");
		return -1;
	}
	// set deinterlace
	getFFmpeg(self)->setDeinterlace(value == Py_True);
	// success
	return 0;
}

static PyObject *VideoFFmpeg_seek(PyImage *self, PyObject *args)
{
	double seconds;
	if (!PyArg_ParseTuple(args, "d:seek", &seconds)) {
		return nullptr;
	}
	getFFmpeg(self)->seek(seconds);
	Py_RETURN_NONE;
}

static PyObject *VideoFFmpeg_getTime(PyImage *self, void *closure)
{
	return PyFloat_FromDouble(getFFmpeg(self)->getTime());
}

// methods structure
static PyMethodDef videoMethods[] =
{ // methods from VideoBase class
	{"play", (PyCFunction)Video_play, METH_NOARGS, "Play (restart) video"},
	{"pause", (PyCFunction)Video_pause, METH_NOARGS, "pause video"},
	{"stop", (PyCFunction)Video_stop, METH_NOARGS, "stop video (play will replay it from start)"},
	{"refresh", (PyCFunction)Video_refresh, METH_VARARGS, "Refresh video - get its status"},
	{"seek", (PyCFunction)VideoFFmpeg_seek, METH_VARARGS, "seek(seconds): jump to a time of the file, playing or paused"},
	{nullptr}
};
// attributes structure
static PyGetSetDef videoGetSets[] =
{
	{(char *)"time", (getter)VideoFFmpeg_getTime, nullptr, (char *)"time of the frame shown in seconds, -1 before the first one", nullptr},
	// methods from VideoBase class
	{(char *)"status", (getter)Video_getStatus, nullptr, (char *)"video status", nullptr},
	{(char *)"range", (getter)Video_getRange, (setter)Video_setRange, (char *)"replay range", nullptr},
	{(char *)"repeat", (getter)Video_getRepeat, (setter)Video_setRepeat, (char *)"repeat count, -1 for infinite repeat", nullptr},
	{(char *)"framerate", (getter)Video_getFrameRate, (setter)Video_setFrameRate, (char *)"frame rate", nullptr},
	// attributes from ImageBase class
	{(char *)"valid", (getter)Image_valid, nullptr, (char *)"bool to tell if an image is available", nullptr},
	{(char *)"image", (getter)Image_getImage, nullptr, (char *)"image data", nullptr},
	{(char *)"size", (getter)Image_getSize, nullptr, (char *)"image size", nullptr},
	{(char *)"scale", (getter)Image_getScale, (setter)Image_setScale, (char *)"fast scale of image (near neighbor)", nullptr},
	{(char *)"flip", (getter)Image_getFlip, (setter)Image_setFlip, (char *)"flip image vertically", nullptr},
	{(char *)"filter", (getter)Image_getFilter, (setter)Image_setFilter, (char *)"pixel filter", nullptr},
	{(char *)"preseek", (getter)VideoFFmpeg_getPreseek, (setter)VideoFFmpeg_setPreseek, (char *)"nb of frames of preseek", nullptr},
	{(char *)"deinterlace", (getter)VideoFFmpeg_getDeinterlace, (setter)VideoFFmpeg_setDeinterlace, (char *)"deinterlace image", nullptr},
	{nullptr}
};

// python type declaration
PyTypeObject VideoFFmpegType =
{
	PyVarObject_HEAD_INIT(nullptr, 0)
	"VideoTexture.VideoFFmpeg",   /*tp_name*/
	sizeof(PyImage),          /*tp_basicsize*/
	0,                         /*tp_itemsize*/
	(destructor)Image_dealloc, /*tp_dealloc*/
	0,                         /*tp_print*/
	0,                         /*tp_getattr*/
	0,                         /*tp_setattr*/
	0,                         /*tp_compare*/
	0,                         /*tp_repr*/
	0,                         /*tp_as_number*/
	0,                         /*tp_as_sequence*/
	0,                         /*tp_as_mapping*/
	0,                         /*tp_hash */
	0,                         /*tp_call*/
	0,                         /*tp_str*/
	0,                         /*tp_getattro*/
	0,                         /*tp_setattro*/
	&imageBufferProcs,         /*tp_as_buffer*/
	Py_TPFLAGS_DEFAULT,        /*tp_flags*/
	"FFmpeg video source",       /* tp_doc */
	0,                     /* tp_traverse */
	0,                     /* tp_clear */
	0,                     /* tp_richcompare */
	0,                     /* tp_weaklistoffset */
	0,                     /* tp_iter */
	0,                     /* tp_iternext */
	videoMethods,    /* tp_methods */
	0,                   /* tp_members */
	videoGetSets,          /* tp_getset */
	0,                         /* tp_base */
	0,                         /* tp_dict */
	0,                         /* tp_descr_get */
	0,                         /* tp_descr_set */
	0,                         /* tp_dictoffset */
	(initproc)VideoFFmpeg_init,     /* tp_init */
	0,                         /* tp_alloc */
	Image_allocNew,           /* tp_new */
};

// object initialization
static int ImageFFmpeg_init(PyObject *pySelf, PyObject *args, PyObject *kwds)
{
	PyImage *self = reinterpret_cast<PyImage *>(pySelf);
	// parameters - video source
	// file name or format type for capture (only for Linux: video4linux or dv1394)
	char *file = nullptr;

	// get parameters
	if (!PyArg_ParseTuple(args, "s:ImageFFmpeg", &file)) {
		return -1;
	}

	try
	{
		// create video object
		Video_init<VideoFFmpeg>(self);

		getVideoFFmpeg(self)->initParams(0, 0, 1.0, true);

		// open video source
		Video_open(getVideo(self), file, -1);
	}
	catch (Exception & exp)
	{
		exp.report();
		return -1;
	}
	// initialization succeded
	return 0;
}

static PyObject *Image_reload(PyImage *self, PyObject *args)
{
	char *newname = nullptr;
	if (!PyArg_ParseTuple(args, "|s:reload", &newname)) {
		return nullptr;
	}
	if (self->m_image != nullptr) {
		VideoFFmpeg *video = getFFmpeg(self);
		// check type of object
		if (!newname) {
			newname = video->getImageName();
		}
		if (!newname) {
			// if not set, retport error
			PyErr_SetString(PyExc_RuntimeError, "No image file name given");
			return nullptr;
		}
		// make sure the previous file is cleared
		video->release();
		// open the new file
		video->openFile(newname);
	}
	Py_RETURN_NONE;
}

// methods structure
static PyMethodDef imageMethods[] =
{ // methods from VideoBase class
	{"refresh", (PyCFunction)Video_refresh, METH_VARARGS, "Refresh image, i.e. load it"},
	{"reload", (PyCFunction)Image_reload, METH_VARARGS, "Reload image, i.e. reopen it"},
	{nullptr}
};
// attributes structure
static PyGetSetDef imageGetSets[] =
{ // methods from VideoBase class
	{(char *)"status", (getter)Video_getStatus, nullptr, (char *)"video status", nullptr},
	// attributes from ImageBase class
	{(char *)"valid", (getter)Image_valid, nullptr, (char *)"bool to tell if an image is available", nullptr},
	{(char *)"image", (getter)Image_getImage, nullptr, (char *)"image data", nullptr},
	{(char *)"size", (getter)Image_getSize, nullptr, (char *)"image size", nullptr},
	{(char *)"scale", (getter)Image_getScale, (setter)Image_setScale, (char *)"fast scale of image (near neighbor)", nullptr},
	{(char *)"flip", (getter)Image_getFlip, (setter)Image_setFlip, (char *)"flip image vertically", nullptr},
	{(char *)"filter", (getter)Image_getFilter, (setter)Image_setFilter, (char *)"pixel filter", nullptr},
	{nullptr}
};

// python type declaration
PyTypeObject ImageFFmpegType =
{
	PyVarObject_HEAD_INIT(nullptr, 0)
	"VideoTexture.ImageFFmpeg",   /*tp_name*/
	sizeof(PyImage),          /*tp_basicsize*/
	0,                         /*tp_itemsize*/
	(destructor)Image_dealloc, /*tp_dealloc*/
	0,                         /*tp_print*/
	0,                         /*tp_getattr*/
	0,                         /*tp_setattr*/
	0,                         /*tp_compare*/
	0,                         /*tp_repr*/
	0,                         /*tp_as_number*/
	0,                         /*tp_as_sequence*/
	0,                         /*tp_as_mapping*/
	0,                         /*tp_hash */
	0,                         /*tp_call*/
	0,                         /*tp_str*/
	0,                         /*tp_getattro*/
	0,                         /*tp_setattro*/
	&imageBufferProcs,         /*tp_as_buffer*/
	Py_TPFLAGS_DEFAULT,        /*tp_flags*/
	"FFmpeg image source",       /* tp_doc */
	0,                     /* tp_traverse */
	0,                     /* tp_clear */
	0,                     /* tp_richcompare */
	0,                     /* tp_weaklistoffset */
	0,                     /* tp_iter */
	0,                     /* tp_iternext */
	imageMethods,    /* tp_methods */
	0,                   /* tp_members */
	imageGetSets,          /* tp_getset */
	0,                         /* tp_base */
	0,                         /* tp_dict */
	0,                         /* tp_descr_get */
	0,                         /* tp_descr_set */
	0,                         /* tp_dictoffset */
	(initproc)ImageFFmpeg_init,     /* tp_init */
	0,                         /* tp_alloc */
	Image_allocNew,           /* tp_new */
};

#endif  //WITH_FFMPEG


