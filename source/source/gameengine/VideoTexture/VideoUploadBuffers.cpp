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

/** \file gameengine/VideoTexture/VideoUploadBuffers.cpp
 *  \ingroup bgevideotex
 */

#include "VideoUploadBuffers.h"

#include "GPU_glew.h"

extern "C" {
#include "BLI_threads.h"
}

// OpenGL ES (Web and Android) has no persistent mapping: the video uses the regular upload there.
#if defined(GLEW_ARB_buffer_storage) && !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
#  define WITH_UPLOAD_BUFFERS
#endif

// The decoded frames ahead are what hides a hitch of the game: 10 like the frame cache, plus the
// one shown and the one the GPU may still read. Up to 4K that is 400 MB, bigger videos use the
// regular upload.
static const size_t UPLOAD_SLOTS = 12;
static const size_t UPLOAD_MAX_BYTES = 430 * 1024 * 1024;

#ifdef WITH_UPLOAD_BUFFERS

// Slots of videos freed by a thread without GL context, deleted by the next video.
static std::vector<VideoUploadSlot *> orphanSlots;
static std::mutex orphanMutex;

// Scripts can use or free a video in their own thread, or after the window is closed.
static bool hasContext()
{
	return BLI_thread_is_main() && glGetString(GL_VERSION) != nullptr;
}

static void deleteSlots(std::vector<VideoUploadSlot *>& slots)
{
	for (VideoUploadSlot *slot : slots) {
		if (slot->fence) {
			glDeleteSync((GLsync)slot->fence);
		}
		// this also unmaps the buffer
		glDeleteBuffers(1, &slot->buffer);
		delete slot;
	}
	slots.clear();
}

#endif

VideoUploadBuffers::VideoUploadBuffers()
	:m_size(0),
	m_failed(false)
{
}

VideoUploadBuffers::~VideoUploadBuffers()
{
	destroy();
}

bool VideoUploadBuffers::supported()
{
#ifdef WITH_UPLOAD_BUFFERS
	return (GLEW_VERSION_4_4 || GLEW_ARB_buffer_storage) && (GLEW_VERSION_3_2 || GLEW_ARB_sync) &&
	       (GLEW_VERSION_3_0 || GLEW_ARB_map_buffer_range);
#else
	return false;
#endif
}

bool VideoUploadBuffers::create(size_t size)
{
#ifdef WITH_UPLOAD_BUFFERS
	if (!m_slots.empty()) {
		return size == m_size;
	}
	if (m_failed || size == 0 || size > UPLOAD_MAX_BYTES / UPLOAD_SLOTS || !hasContext()) {
		return false;
	}

	{
		std::lock_guard<std::mutex> lock(orphanMutex);
		deleteSlots(orphanSlots);
	}

	const GLbitfield flags = GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT;
	for (size_t i = 0; i < UPLOAD_SLOTS; ++i) {
		VideoUploadSlot *slot = new VideoUploadSlot();
		glGenBuffers(1, &slot->buffer);
		glBindBuffer(GL_PIXEL_UNPACK_BUFFER, slot->buffer);
		// client storage: keep them in the main memory, some drivers take video memory otherwise
		glBufferStorage(GL_PIXEL_UNPACK_BUFFER, size, nullptr, flags | GL_CLIENT_STORAGE_BIT);
		slot->map = (unsigned char *)glMapBufferRange(GL_PIXEL_UNPACK_BUFFER, 0, size, flags);
		m_slots.push_back(slot);
		if (!slot->map) {
			m_failed = true;
			break;
		}
	}
	glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);

	if (m_failed) {
		// do not leave the out of memory error for someone else to report
		glGetError();
		deleteSlots(m_slots);
		return false;
	}
	m_size = size;
	std::lock_guard<std::mutex> lock(m_mutex);
	m_free = m_slots;
	return true;
#else
	return false;
#endif
}

void VideoUploadBuffers::destroy()
{
#ifdef WITH_UPLOAD_BUFFERS
	if (m_slots.empty()) {
		return;
	}
	m_free.clear();
	m_retired.clear();
	if (hasContext()) {
		deleteSlots(m_slots);
	}
	else {
		std::lock_guard<std::mutex> lock(orphanMutex);
		orphanSlots.insert(orphanSlots.end(), m_slots.begin(), m_slots.end());
		m_slots.clear();
	}
#endif
}

VideoUploadSlot *VideoUploadBuffers::acquire()
{
	std::lock_guard<std::mutex> lock(m_mutex);
	if (m_free.empty()) {
		return nullptr;
	}
	VideoUploadSlot *slot = m_free.back();
	m_free.pop_back();
	return slot;
}

void VideoUploadBuffers::recycle(VideoUploadSlot *slot)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	m_free.push_back(slot);
}

void VideoUploadBuffers::retire(VideoUploadSlot *slot)
{
	if (slot->fence) {
		m_retired.push_back(slot);
	}
	else {
		recycle(slot);
	}
}

void VideoUploadBuffers::poll()
{
#ifdef WITH_UPLOAD_BUFFERS
	for (size_t i = 0; i < m_retired.size(); ) {
		VideoUploadSlot *slot = m_retired[i];
		const GLenum state = glClientWaitSync((GLsync)slot->fence, GL_SYNC_FLUSH_COMMANDS_BIT, 0);
		if (state == GL_TIMEOUT_EXPIRED) {
			++i;
			continue;
		}
		glDeleteSync((GLsync)slot->fence);
		slot->fence = nullptr;
		m_retired.erase(m_retired.begin() + i);
		recycle(slot);
	}
#endif
}

void VideoUploadBuffers::bind(VideoUploadSlot *slot)
{
#ifdef WITH_UPLOAD_BUFFERS
	glBindBuffer(GL_PIXEL_UNPACK_BUFFER, slot->buffer);
#endif
}

void VideoUploadBuffers::unbind(VideoUploadSlot *slot)
{
#ifdef WITH_UPLOAD_BUFFERS
	glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
	if (slot->fence) {
		glDeleteSync((GLsync)slot->fence);
	}
	slot->fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
	if (!slot->fence) {
		// no way to know when the GPU is done, wait for it now
		glFinish();
	}
#endif
}

bool VideoUploadBuffers::read(VideoUploadSlot *slot, void *dst)
{
#ifdef WITH_UPLOAD_BUFFERS
	if (!hasContext()) {
		return false;
	}
	// allowed while mapped because the mapping is persistent
	glBindBuffer(GL_PIXEL_UNPACK_BUFFER, slot->buffer);
	glGetBufferSubData(GL_PIXEL_UNPACK_BUFFER, 0, m_size, dst);
	glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
	return true;
#else
	return false;
#endif
}
