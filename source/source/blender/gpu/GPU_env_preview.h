/*
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

/** \file GPU_env_preview.h
 *  \ingroup gpu
 *
 * Environment preview of the 3D View Material shading: the built in HDRIs are Worlds of a private
 * Main (never saved, no undo). While one is active the materials and the background of that draw use
 * it instead of the Scene World; the GPU materials are cached as separate variants.
 */

#ifndef __GPU_ENV_PREVIEW_H__
#define __GPU_ENV_PREVIEW_H__

#include <stdbool.h>

struct Scene;
struct View3D;
struct World;

#ifdef __cplusplus
extern "C" {
#endif

/* Activates the preview of this viewport, if it has one, until GPU_env_preview_end(). */
void GPU_env_preview_begin(const struct View3D *v3d);
void GPU_env_preview_end(void);
struct World *GPU_env_preview_active(void); /* NULL: no preview */
bool GPU_env_preview_no_lights(void);
struct World *GPU_env_preview_world(const struct Scene *scene); /* the preview, else the Scene World */

/* The two reference balls, in region pixel space: "right"/"bottom" is the corner they start from. */
void GPU_env_preview_draw_balls(
        const struct View3D *v3d, const float viewinv[4][4], int right, int bottom, int size);

/* Image chosen by the user for the "Custom" environment (kept for the session, not in the file). */
const char *GPU_env_preview_custom_path(void);
void GPU_env_preview_set_custom_path(const char *path);

void GPU_env_preview_materials_free(void);
/* A scene is being freed: its variants must not match a new scene at the same address. */
void GPU_env_preview_free_scene(struct Scene *scene);
void GPU_env_preview_exit(void);

#ifdef __cplusplus
}
#endif

#endif
