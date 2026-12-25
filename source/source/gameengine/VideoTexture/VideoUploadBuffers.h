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
 * This source file is part of VideoTexture library
 *
 * Contributor(s):
 *
 * ***** END GPL LICENSE BLOCK *****
 */

/** \file VideoUploadBuffers.h
 *  \ingroup bgevideotex
 */

#ifndef __VIDEOUPLOADBUFFERS_H__
#define __VIDEOUPLOADBUFFERS_H__

#include <cstddef>
#include <mutex>
#include <vector>

/// One frame sized buffer the GPU reads from, permanently mapped so any thread can fill it.
struct VideoUploadSlot
{
	unsigned int buffer;
	unsigned char *map;
	/// GLsync of the last upload, nullptr if the GPU never read the current content
	void *fence;
};

/** Pool of persistently mapped pixel unpack buffers (GL 4.4 or ARB_buffer_storage).
 * The decoding thread writes the frame straight into a slot, the main thread only asks the
 * GPU to copy it. Only acquire() and recycle() may be called without a GL context.
 */
class VideoUploadBuffers
{
public:
	VideoUploadBuffers();
	~VideoUploadBuffers();

	static bool supported();

	/// Allocate the slots, does nothing if already done. Returns false if not possible.
	bool create(size_t size);
	/// Free all the slots, none may be in use by the decoding thread.
	void destroy();

	/// Get a slot free for writing, nullptr if none.
	VideoUploadSlot *acquire();
	/// Give back a slot the GPU is not reading.
	void recycle(VideoUploadSlot *slot);
	/// Give back a slot once the GPU is finished with it.
	void retire(VideoUploadSlot *slot);
	/// Free the retired slots the GPU is finished with.
	void poll();

	/// Use the slot as source of the next texture uploads.
	void bind(VideoUploadSlot *slot);
	/// End of the uploads from this slot.
	void unbind(VideoUploadSlot *slot);
	/// Copy the content of a slot to memory, slow. Returns false without a GL context.
	bool read(VideoUploadSlot *slot, void *dst);

private:
	std::vector<VideoUploadSlot *> m_slots;
	std::vector<VideoUploadSlot *> m_free;
	std::vector<VideoUploadSlot *> m_retired;
	/// protects m_free
	std::mutex m_mutex;
	size_t m_size;
	/// allocation failed, do not try again on each frame
	bool m_failed;
};

#endif  /* __VIDEOUPLOADBUFFERS_H__ */
