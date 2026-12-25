/*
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
 * along with this program; if not, write to the Free Software Foundation,
 * Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301, USA.
 *
 * The Original Code is Copyright (C) 2001-2002 by NaN Holding BV.
 * All rights reserved.
 */

#ifndef __BKE_WRITEFFMPEG_H__
#define __BKE_WRITEFFMPEG_H__

/** \file BKE_writeffmpeg.h
 *  \ingroup bke
 */

#ifdef WITH_FFMPEG

#ifdef __cplusplus
extern "C" {
#endif

/* Pseudo codec id stored in RenderData.ffcodecdata.codec: H.264 encoded as 10-bit 4:2:0 (BT.709). */
#define FFMPEG_CODEC_H264_10BIT 0x2640010

enum {
	FFMPEG_MPEG1    = 0,
	FFMPEG_MPEG2    = 1,
	FFMPEG_MPEG4    = 2,
	FFMPEG_AVI      = 3,
	FFMPEG_MOV      = 4,
	FFMPEG_DV       = 5,
	FFMPEG_H264     = 6,
	FFMPEG_XVID     = 7,
	FFMPEG_FLV      = 8,
	FFMPEG_MKV      = 9,
	FFMPEG_OGG      = 10,
	FFMPEG_INVALID  = 11,
};

enum {
	FFMPEG_PRESET_NONE      = 0,
	FFMPEG_PRESET_DVD       = 1,
	FFMPEG_PRESET_SVCD      = 2,
	FFMPEG_PRESET_VCD       = 3,
	FFMPEG_PRESET_DV        = 4,
	FFMPEG_PRESET_H264      = 5,
	FFMPEG_PRESET_THEORA    = 6,
	FFMPEG_PRESET_XVID      = 7,
};

struct RenderData;
struct ReportList;
struct Scene;

int BKE_ffmpeg_start(void *context_v, struct Scene *scene, struct RenderData *rd, int rectx, int recty, struct ReportList *reports, bool preview, const char *suffix);
void BKE_ffmpeg_end(void *context_v);
/* 10-bit outputs take the linear float render result and convert it to 16-bit sRGB themselves. */
bool BKE_ffmpeg_wants_float(void *context_v);
int BKE_ffmpeg_append_float(void *context_v, struct RenderData *rd, int start_frame, int frame, const float *rectf,
                            int rectx, int recty, const char *suffix, struct ReportList *reports);
int BKE_ffmpeg_append(void *context_v, struct RenderData *rd, int start_frame, int frame, int *pixels,
                      int rectx, int recty, const char *suffix, struct ReportList *reports);
void BKE_ffmpeg_filepath_get(char *string, struct RenderData *rd, bool preview, const char *suffix);

void BKE_ffmpeg_preset_set(struct RenderData *rd, int preset);
void BKE_ffmpeg_image_type_verify(struct RenderData *rd, struct ImageFormatData *imf);
void BKE_ffmpeg_codec_settings_verify(struct RenderData *rd);
bool BKE_ffmpeg_alpha_channel_is_supported(struct RenderData *rd);

int BKE_ffmpeg_property_add_string(struct RenderData *rd, const char *type, const char *str);
void BKE_ffmpeg_property_del(struct RenderData *rd, void *type, void *prop_);

void *BKE_ffmpeg_context_create(void);
void BKE_ffmpeg_context_free(void *context_v);
void BKE_ffmpeg_context_realtime_set(void *context_v, bool realtime);
void BKE_ffmpeg_screencast_settings(struct RenderData *rd, int fps, int crf, int audio_rate);

/* Live audio source used instead of the scene mixdown. Fills samples * channels interleaved
 * floats, or returns false when they aren't available yet (never when flush is set, then
 * missing samples are silence). Called from the thread that appends the video frames. */
typedef bool (*BKE_ffmpeg_audio_read_fn)(void *data, float *dst, int samples, int channels, bool flush);
/* Before BKE_ffmpeg_start(). */
void BKE_ffmpeg_context_audio_source_set(void *context_v, BKE_ffmpeg_audio_read_fn read, void *data);
/* Writes the audio up to to_time seconds, padding with silence; before BKE_ffmpeg_end(). */
void BKE_ffmpeg_audio_flush(void *context_v, double to_time);
/* True when some audio packet could not be encoded or written: the file has missing sound. */
bool BKE_ffmpeg_audio_failed(void *context_v);

#ifdef __cplusplus
}
#endif

#endif

#endif
