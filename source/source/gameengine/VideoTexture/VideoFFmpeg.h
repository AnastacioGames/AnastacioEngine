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

/** \file VideoFFmpeg.h
 *  \ingroup bgevideotex
 */

#ifndef __VIDEOFFMPEG_H__
#define __VIDEOFFMPEG_H__

#ifdef WITH_FFMPEG
/* this needs to be parsed with __cplusplus defined before included through ffmpeg_compat.h */
#if defined(__FreeBSD__)
#  include <inttypes.h>
#endif
#include <atomic>
extern "C" {
#include <pthread.h>
#include "ffmpeg_compat.h"
#include "DNA_listBase.h"
#include "BLI_threads.h"
#include "BLI_blenlib.h"
}

#if LIBAVFORMAT_VERSION_INT < (49 << 16)
#  define FFMPEG_OLD_FRAME_RATE 1
#else
#  define FFMPEG_CODEC_IS_POINTER 1
#endif


// decode big videos on the GPU (D3D11VA), Windows only
#if defined(_WIN32) && LIBAVCODEC_VERSION_MAJOR == 58 && !defined(FFMPEG_NO_STREAM_CODEC)
#  define VIDEO_HWDECODE
extern "C" {
#include <libavutil/hwcontext.h>
}
#endif

#include "VideoBase.h"
#include "VideoUploadBuffers.h"

#define CACHE_FRAME_SIZE	10
#define CACHE_PACKET_SIZE	30

// type VideoFFmpeg declaration
class VideoFFmpeg : public VideoBase
{
public:
	/// constructor
	VideoFFmpeg (HRESULT * hRslt);
	/// destructor
	virtual ~VideoFFmpeg ();

	/// set initial parameters
	void initParams (short width, short height, float rate, bool image=false);
	/// open video/image file
	virtual void openFile(char *file);
	/// open video capture device
	virtual void openCam(char *driver, short camIdx);

	/// release video source
	virtual bool release (void);
	/// overwrite base refresh to handle fixed image
	virtual void refresh(void);
	virtual bool bindUpload(void);
	virtual void unbindUpload(void);
	/// play video
	virtual bool play (void);
	/// pause video
	virtual bool pause (void);
	/// stop video
	virtual bool stop (void);
	/// set play range
	virtual void setRange (double start, double stop);
	/// jump to a time of the file in seconds, playing or paused
	void seek (double seconds);
	/// time of the frame shown, in seconds of the file (-1 before the first frame)
	double getTime (void) { return (m_lastFrame < 0) ? -1.0 : double(m_lastFrame) / m_baseFrameRate; }
	/// set frame rate
	virtual void setFrameRate (float rate);
	// some specific getters and setters
	int getPreseek(void) { return m_preseek; }
	void setPreseek(int preseek) { if (preseek >= 0) m_preseek = preseek; }
	bool getDeinterlace(void) { return m_deinterlace; }
	void setDeinterlace(bool deinterlace) { m_deinterlace = deinterlace; }
	char *getImageName(void) { return (m_isImage) ? (char *)m_imageName.c_str() : nullptr; }

protected:
	// format and codec information
	const AVCodec *m_codec;
	AVFormatContext *m_formatCtx;
	AVCodecContext *m_codecCtx;
	// raw frame extracted from video file
	AVFrame	*m_frame;
	// deinterlaced frame if codec requires it
	AVFrame	*m_frameDeinterlaced;
	// decoded RGB24 frame if codec requires it
	AVFrame	*m_frameRGB;
	// conversion from raw to RGB is done with sws_scale
	struct SwsContext *m_imgConvertCtx;
	// should the codec be deinterlaced?
	bool m_deinterlace;
	// number of frame of preseek
	int m_preseek;
	// order number of stream holding the video in format context
	int m_videoStream;

	// the actual frame rate
	double m_baseFrameRate;

	/// last displayed frame
	long m_lastFrame;

	/// end of file reached
	bool m_eof;

	/// flag to indicate that time is coming from application
	bool m_externTime;

	/// current file pointer position in file expressed in frame number
	std::atomic<long> m_curPosition;

	/// paused seek: past the last frame of the file, grabFrame() returns that last frame
	bool m_lastIfPastEnd = false;

	/// time of video play start
	double m_startTime;

	/// width of capture in pixel
	short m_captWidth;
	
	/// height of capture in pixel
	short m_captHeight;

	/// frame rate of capture in frames per seconds
	float m_captRate;

	/// is file an image?
	bool m_isImage;

	/// is image loading done in a separate thread?
	bool m_isThreaded;

	/// is streaming or camera?
	bool m_isStreaming;

	/// keep last image name
	std::string m_imageName;

	/// image calculation
	virtual void calcImage (unsigned int texId, double ts, bool mipmap, unsigned int format);

	/// the pixels were requested by a script or another source
	virtual void ensurePixels(void);

	/// set actual position
	void setPositions (void);

	/// get actual framerate
	double actFrameRate (void) { return m_frameRate * m_baseFrameRate; }

	/// common function to video file and capture
	int openStream(const char *filename, FFMPEG_CONST AVInputFormat *inputFormat, AVDictionary **formatParams);

	/// check if a frame is available and load it in pFrame, return true if a frame could be retrieved
	AVFrame* grabFrame(long frame);

	/// in case of caching, put the frame back in free queue
	void releaseFrame(AVFrame* frame);

	/// start thread to load the video file/capture/stream 
	bool startCache();
	void stopCache();

private:
	typedef struct {
		Link link;
		long framePosition;
		/// converted image, its buffer is allocated only if there is no upload slot
		AVFrame *frame;
		/// converted image, already flipped, in a buffer the GPU can read
		VideoUploadSlot *upload;
	} CacheFrame;
	typedef struct {
		Link link;
		AVPacket packet;
	} CachePacket;

	std::atomic<bool> m_stopThread;
	bool m_cacheStarted;
	// seamless repeat: the cache thread seeks back to the range start by itself, frames of loop
	// N are queued with position + N * loopSpan(); m_cacheLoop is the loop the thread decodes,
	// m_playLoop the one being shown. Both reset when the cache stops.
	std::atomic<int> m_cacheLoop;
	std::atomic<int> m_playLoop;
	long loopSpan(void) { return long(m_range[1] * m_baseFrameRate) + 2; }
	ListBase m_thread;
	ListBase m_frameCacheBase;	// list of frames that are ready
	ListBase m_frameCacheFree;	// list of frames that are unused
	ListBase m_packetCacheBase;	// list of packets that are ready for decoding
	ListBase m_packetCacheFree;	// list of packets that are unused
	pthread_mutex_t m_cacheMutex;

	/// frames converted by the cache thread straight into GPU buffers, when the only use of the
	/// video is a texture
	VideoUploadBuffers m_upload;
	/// the cache thread must use m_upload for the next frames
	std::atomic<bool> m_uploadWanted;
	/// slot of the image shown, nullptr if the image is in m_image
	VideoUploadSlot *m_shownUpload;
	/// frames to show before trying the upload buffers again after the pixels were requested
	int m_pixelsHold;
	/// size of the converted frames
	int m_convertSize[2];

	void updateUploadWanted(void);
	void retireShownUpload(void);
	/// detach the upload slot of the frame returned by grabFrame()
	VideoUploadSlot *takeUpload(AVFrame *frame);

	/// pixel format of the frames in m_frame; m_codecCtx->pix_fmt is a GPU surface with VIDEO_HWDECODE
	AVPixelFormat m_pixFmt;
	/// decode a packet into m_frame, always in main memory
	int decodePacket(AVPacket *packet, int *frameFinished);
	void closeCodec(void);
#ifdef VIDEO_HWDECODE
	/// GPU device, nullptr when the CPU decodes
	AVBufferRef *m_hwDevice;
	/// frame copied from the GPU (NV12) and the same frame in m_pixFmt
	AVFrame *m_hwFrame;
	AVFrame *m_hwPlanar;
	struct SwsContext *m_hwPlanarCtx;
	/// the GPU stopped decoding: the main thread goes on with the CPU
	std::atomic<bool> m_hwLost;
	int m_hwErrors;
	/// pixels per second reserved from the decoder of the GPU
	int64_t m_hwRate;

	/// decoder context on the GPU if this file can use it, nullptr otherwise
	AVCodecContext *openHardware(const char *filename, AVFormatContext *formatCtx, int videoStream, const AVCodec *codec);
	bool downloadFrame(void);
	void freeHardware(void);
	void switchToSoftware(void);
	bool hardwareLost(void) const { return m_hwLost; }
#else
	bool hardwareLost(void) const { return false; }
#endif

	AVFrame	*allocFrameRGB();
	void allocFrameBuffer(AVFrame *frame);
	static void *cacheThread(void *);
};

inline VideoFFmpeg *getFFmpeg(PyImage *self)
{
	return static_cast<VideoFFmpeg*>(self->m_image); 
}

#endif  /* WITH_FFMPEG */

#endif  /* __VIDEOFFMPEG_H__ */
