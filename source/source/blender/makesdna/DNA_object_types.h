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

/** \file DNA_object_types.h
 *  \ingroup DNA
 *  \brief Object is a sort of wrapper for general info.
 */

#ifndef __DNA_OBJECT_TYPES_H__
#define __DNA_OBJECT_TYPES_H__

#include "DNA_object_enums.h"

#include "DNA_defs.h"
#include "DNA_listBase.h"
#include "DNA_ID.h"
#include "DNA_action_types.h" /* bAnimVizSettings */

#ifdef __cplusplus
extern "C" {
#endif

struct AnimData;
struct BoundBox;
struct DerivedMesh;
struct FluidsimSettings;
struct Group;
struct Ipo;
struct Material;
struct Object;
struct PartDeflect;
struct ParticleSystem;
struct Path;
struct RigidBodyOb;
struct SculptSession;
struct SoftBody;
struct bGPdata;
struct CurveMapping;


/* Vertex Groups - Name Info */
typedef struct bDeformGroup {
	struct bDeformGroup *next, *prev;
	char name[64];	/* MAX_VGROUP_NAME */
	/* need this flag for locking weights */
	char flag, pad[7];
} bDeformGroup;
#define MAX_VGROUP_NAME 64

/* bDeformGroup->flag */
#define DG_LOCK_WEIGHT 1

/**
 * The following illustrates the orientation of the
 * bounding box in local space
 *
 * <pre>
 *
 * Z  Y
 * | /
 * |/
 * .-----X
 *     2----------6
 *    /|         /|
 *   / |        / |
 *  1----------5  |
 *  |  |       |  |
 *  |  3-------|--7
 *  | /        | /
 *  |/         |/
 *  0----------4
 * </pre>
 */
typedef struct BoundBox {
	float vec[8][3];
	int flag, pad;
} BoundBox;

/* boundbox flag */
enum {
	BOUNDBOX_DISABLED = (1 << 0),
	BOUNDBOX_DIRTY  = (1 << 1),
};

typedef struct LodLevel {
	struct LodLevel *next, *prev;
	struct Object *source;
	int flags;
	float distance, pad;
	int obhysteresis;
	short atlas_cols, atlas_rows;
	int pad2;
} LodLevel;

/* Native vehicle wheel reference: identifies which child/scene objects act as
 * wheels for this chassis object, valid only when gameflag2 & OB_VEHICLE.
 * Every tunable float below follows the same "0 = use Bullet's built-in
 * default" convention as radius/suspension_rest_length. */
enum {
	WHEEL_SHOW_EXPANDED = (1 << 0)
};

typedef struct bWheelSettings {
	struct bWheelSettings *next, *prev;
	struct Object *ob;
	float radius;
	float suspension_rest_length;
	int has_steering;
	int has_drive;
	int flags;
	float suspension_stiffness;
	float suspension_damping;
	float suspension_compression;
	float friction;
	float roll_influence;
	float max_suspension_travel_cm;
	float max_suspension_force;
	float pad2;
	int pad3;
} bWheelSettings;

/* Object.gearbox_type values. */
enum {
	OB_GEARBOX_AUTOMATIC = 0,
	OB_GEARBOX_MANUAL    = 1
};

/* Native vehicle gearbox ratio entry: one entry per gear, ordered as the
 * driver shifts through them. A negative ratio is reverse gear; there is no
 * separate reverse flag, matching docs/vehicle-system-plan-2.md. */
typedef struct bGearRatio {
	struct bGearRatio *next, *prev;
	float ratio;
	int pad;
} bGearRatio;

typedef struct AnimationEvent {
	struct AnimationEvent *next, *prev;
	struct bAction *action;
	ListBase triggers;
	char eventcall[64];
	int flag, pad;
} AnimationEvent;

typedef struct AnimationEventTrigger {
	struct AnimationEventTrigger *next, *prev;
	char custom_arg[64];
	int frame, pad;
} AnimationEventTrigger;

typedef struct ObjectActivityCulling {
	/* For game engine, values around active camera where physics or logic are suspended */
	float physicsRadius;
	float logicRadius;

	int flags;
	int pad;
} ObjectActivityCulling;

/* Per-object GPU particle emitter settings (RAS_ParticleBuffer), used to seed it at game
 * start when Object.use_gpu_particles is on. See KX_ParticleSystem for the matching runtime
 * attributes (object.particles.*). Moved here from Scene in Fase I (was Scene.gpu_particles). */
typedef struct RangeGPUParticleSettings {
	float gravity[3];
	float lifetime;
	float emitter_position[3];
	float emitter_radius;
	float velocity[3];
	float velocity_randomness;
	float size;
	float color[4];
	float end_color[4];
	float end_size;
	int particle_count;
	int pad;
	char texture_path[1024]; /* FILE_MAX */
	float emission_direction[3];
	float emission_angle;
	/* Fase K: optional curve-driven size/color over lifetime.
	 * NULL-safe: falls back to linear mix(start, end) when use_* flags are off. */
	struct CurveMapping *size_curve;
	struct CurveMapping *color_curve;
	short use_size_curve, use_color_curve;
	/* Fase L: live in-game debug UI (Range.imgui overlay), toggled per-object. */
	short use_debug_ui;
	/* Fase M: blend mode for the particle draw (RAS_ParticleBuffer). 0 = Alpha, 1 = Additive. */
	short blend_mode;
	/* Billboard orientation mode for the particle draw. 0 = Camera Facing, 1 = Vertical. */
	short billboard_mode;
	/* Collision mode for the particle simulation shader. 0 = None, 1 = Ground Plane, 2 = Screen-Space. */
	short collision_mode;
	/* Fase N: seeds RAS_ParticleBuffer's runtime enabled flag at game start. Stored inverted
	 * (0 = enabled) so pre-existing .blend files, whose gpu_particles struct predates this
	 * field and is zeroed, keep emitting instead of silently going dark. */
	char disable_emission;
	/* Backface culling for the particle quad. 0 = off (default, both sides visible), 1 = on. */
	char use_backface_culling;
	char pad2[2];
	/* Ground Plane collision: world-space Z height of the analytic ground. */
	float collision_height;
	/* Bounce restitution (0 = sticks, 1 = bounces at equal velocity) applied on collision. */
	float collision_bounce;
	/* Velocity damping applied tangentially on collision. */
	float collision_friction;
	int pad3;
	/* Ground Plane collision: optional object whose world-space Z overrides collision_height
	 * every frame. NULL falls back to the fixed collision_height float above. */
	struct Object *collision_ground_object;
	/* Fase P: optional custom GLSL fragment shader, replacing the built-in sprite color/mask
	 * logic (round soft mask + linear/curve color mix). Path to an external .glsl file (same
	 * blend-relative "//" convention as texture_path above), not embedded in the .blend --
	 * RAS_ParticleBuffer polls its mtime at runtime and hot-reloads on change, so it can be
	 * edited in a real text editor while the game is running. Empty or use_custom_frag_shader ==
	 * 0 = default look. Must define its own `void main()` writing `fragColor`; see
	 * drawFragmentPreamble in RAS_ParticleShaderCache.cpp for the varyings/uniforms available
	 * (v_uv, v_lifeFrac, v_alpha, u_color, u_endColor, u_texture, u_useTexture, u_time, ...). */
	char frag_shader_path[1024]; /* FILE_MAX */
	short use_custom_frag_shader;
	/* Fase Q: built-in look baked into the engine (GPU_PARTICLE_LOOK_*), used by the Mix GPU
	 * Particle System panel instead of an external .glsl file. Independent of
	 * use_custom_frag_shader/frag_shader_path above -- LOOK_DEFAULT (0) keeps the normal
	 * texture/round-sprite draw. */
	short particle_look;
	/* Fase R: vortex/cone motion (tornado funnel). When enabled, each particle's XY position is
	 * snapped every frame onto a rotating cone around the emitter's vertical (Z) axis: radius
	 * grows from emitter_radius at the emitter up to vortex_radius_top at vortex_height, while
	 * the angle advances by vortex_rotation_speed (degrees/sec). Z motion still comes from the
	 * usual gravity/velocity integration -- this only reshapes XY into a funnel. */
	short use_vortex;
	/* Where particles come from (GPU_PARTICLE_EMIT_*). VERTICES pins one static, never-dying
	 * particle on each vertex of the object's own mesh (e.g. road reflectors along a track). */
	short emit_from;
	float vortex_rotation_speed;
	float vortex_radius_top;
	float vortex_height;
	/* GPU_PARTICLE_EMISSION_*: CONTINUOUS respawns each particle when it dies; BURST keeps dead
	 * particles dead and respawns the whole pool at once (explosions), on start (burst_flags &
	 * GPU_PARTICLE_BURST_ON_START), every burst_interval seconds (0 = never) or from Python
	 * (object.particles.burst()). Zero (old files) = CONTINUOUS. */
	short emission_mode;
	short burst_flags;
	float burst_interval;
	/* Air drag: the velocity loses this fraction per second (exp(-drag * t)), 0 = none. */
	float drag;
	/* Flipbook: texture_path is an atlas of flipbook_cols x flipbook_rows frames (frame 0 top
	 * left) played flipbook_cycles times over each particle's life, the two nearest frames
	 * blended. 0/1 x 0/1 (old files) = plain texture. flipbook_random starts each sprite on a
	 * random frame; with 0 cycles that gives a still, random variant per sprite. */
	short flipbook_cols, flipbook_rows;
	float flipbook_cycles;
	short flipbook_random;
	/* Gravity, velocity, emission direction, emitter offset and the vortex axis follow the
	 * owner's rotation (object space). 0 (old files) = world space, as before. */
	short use_object_rotation;
	short pad5[2];
} RangeGPUParticleSettings;

/* Native reverb area (opt-in on an Empty via gameflag2 & OB_REVERB_AREA). While the active camera
 * (the audio listener) is inside the area, KX_Scene applies this reverb/filter to every playing
 * 3D speaker, fading it in between the outer bounds (empty_drawsize * scale) and the inner bounds
 * (outer * inner_factor). Replaces the old RanGE-SoundReverb Python component. The params below
 * always hold the resolved values: picking a preset copies its values in (rna_object.c), editing
 * any of them switches the preset to REVERB_AREA_PRESET_CUSTOM. */
typedef struct RangeReverbAreaSettings {
	short shape;        /* REVERB_AREA_SHAPE_* */
	short preset;       /* REVERB_AREA_PRESET_* */
	short use_filter;
	short filter_type;  /* REVERB_AREA_FILTER_*, same values as aud::SoundFilterType */
	float inner_factor; /* 0.4..0.99, 0 = not initialized yet (old files) */
	int priority;       /* wins over lower priorities when both have full influence */

	float density;
	float diffusion;
	float gain;
	float gain_hf;
	float decay_time;
	float decay_hf_ratio;
	float reflections_gain;
	float reflections_delay;
	float late_reverb_gain;
	float late_reverb_delay;
	float air_absorption_gain_hf;
	float room_rolloff_factor;
	int decay_limit_hf;

	float filter_gain;
	float filter_gain_lf;
	float filter_gain_hf;
} RangeReverbAreaSettings;

/* RangeReverbAreaSettings.shape */
enum {
	REVERB_AREA_SHAPE_SPHERE = 0,
	REVERB_AREA_SHAPE_BOX    = 1,
};

/* RangeReverbAreaSettings.preset */
enum {
	REVERB_AREA_PRESET_CUSTOM     = 0,
	REVERB_AREA_PRESET_GENERIC    = 1,
	REVERB_AREA_PRESET_UNDERWATER = 2,
	REVERB_AREA_PRESET_CAVERN     = 3,
	REVERB_AREA_PRESET_HALL       = 4,
	REVERB_AREA_PRESET_FOREST     = 5,
};

/* RangeReverbAreaSettings.filter_type */
enum {
	REVERB_AREA_FILTER_LOWPASS  = 1,
	REVERB_AREA_FILTER_HIGHPASS = 2,
	REVERB_AREA_FILTER_BANDPASS = 3,
};

/* Native explosive (opt-in via gameflag2 & OB_EXPLOSIVE): radial impulse with linear falloff,
 * breaks destructibles and detonates other explosives in range. radius == 0 means not initialized
 * yet (old files): rna_object.c fills the defaults on first enable. */
typedef struct RangeExplosiveSettings {
	struct Object *effect; /* optional object (inactive layer) spawned at the blast */
	float radius;
	float force;           /* impulse at the center, falls to 0 at the radius */
	float up_bias;         /* extra upward component of the push direction */
	float fuse;            /* seconds after entering the game, 0 = no fuse */
	float impact_impulse;  /* summed contact appliedImpulse that detonates (impact / chain) */
	float effect_life;     /* seconds the effect object lives */
	int flags;             /* EXPLOSIVE_* */
	short particle_size;   /* EXPLOSIVE_PARTICLES_*: built-in fire/smoke/debris burst (EXPLOSIVE_PARTICLES) */
	short particle_style;  /* EXPLOSIVE_STYLE_*: what the burst is made of */
	/* Particle Explosion colors, valid once EXPLOSIVE_PARTICLE_COLORS is set (filled with the
	 * defaults the first time Particle Explosion is enabled; older files use the defaults). */
	float fire_color[3];   /* tint of the fire ramp, white = natural */
	float smoke_color[3];
	float spark_color[3];
	/* Multipliers of the size preset (1 = preset), also valid once EXPLOSIVE_PARTICLE_COLORS is set. */
	float fire_amount;     /* particle count, 0 = no fireball */
	float smoke_amount;    /* 0 = no smoke */
	float spark_amount;    /* 0 = no sparks */
	float smoke_duration;  /* smoke lifetime */
	float blast_speed;     /* how far everything is thrown */
	/* Ground Mark (EXPLOSIVE_GROUND_MARK): the material of this object (Impact Decal style) projected
	 * on the surface under the blast. */
	struct Object *mark;
	float mark_size;       /* multiplier of the size preset (0 = 1) */
	float mark_life;       /* seconds, 0 = stays */
	/* Light Flash (EXPLOSIVE_LIGHT_FLASH). flash_strength == 0: not set yet (older files), the light
	 * uses the style color and strength; filled with those the first time Light Flash is enabled. */
	float flash_color[3];
	float flash_strength;  /* multiplier of the size preset */
	float flash_duration;  /* multiplier of the size preset */
	float _pad_flash;
} RangeExplosiveSettings;

/* Native pre-fractured destruction (opt-in via gameflag2 & OB_DESTRUCTIBLE). On a strong enough
 * impact (or explosion) the object is replaced in game by the objects of the 'fragments' group,
 * which were fractured around the origin (see "Generate Fragments..."). break_impulse == 0 means
 * not initialized yet (old files): rna_object.c fills the defaults on first enable. */
typedef struct RangeDestructionSettings {
	struct Group *fragments;
	float break_impulse;   /* summed contact appliedImpulse that breaks the object */
	float burst_speed;     /* outward speed (m/s) added to every fragment */
	float debris_lifetime; /* seconds before fragments disappear, 0 = permanent */
	int flags;             /* DESTRUCTION_* */
	/* Effect, Particle Explosion and Ground Mark when it breaks: only the effect fields are used
	 * (effect, effect_life, particle_*, colors, amounts, mark*, EXPLOSIVE_PARTICLES / GROUND_MARK /
	 * MARK_NEARBY / PARTICLE_COLORS). Zeroed in older files: nothing extra happens. */
	struct RangeExplosiveSettings fx;
} RangeDestructionSettings;

/* RangeDestructionSettings.flags */
enum {
	DESTRUCTION_BREAK_ON_COLLISION = 1 << 0,
	DESTRUCTION_INHERIT_VELOCITY   = 1 << 1,
};

/* RangeExplosiveSettings.flags */
enum {
	EXPLOSIVE_OCCLUSION      = 1 << 0,
	EXPLOSIVE_ON_IMPACT      = 1 << 1,
	EXPLOSIVE_CHAIN_REACTION = 1 << 2,
	EXPLOSIVE_PARTICLES      = 1 << 3,  /* GPU particle fireball + smoke + debris at the blast */
	EXPLOSIVE_PARTICLE_COLORS = 1 << 4, /* fire/smoke/spark_color initialized */
	EXPLOSIVE_GROUND_MARK    = 1 << 5,  /* project the mark object on the ground */
	EXPLOSIVE_MARK_NEARBY    = 1 << 6,  /* Ground Mark also on the objects around the blast */
	EXPLOSIVE_NO_SOUND       = 1 << 7,  /* no World Sound > Effects sound (Explosion/Destruction); 0 = with sound */
	EXPLOSIVE_LIGHT_FLASH    = 1 << 8,  /* a point light flashes at the blast (one shared lamp per scene) */
};

/* RangeExplosiveSettings.particle_size */
enum {
	EXPLOSIVE_PARTICLES_SMALL  = 0,
	EXPLOSIVE_PARTICLES_MEDIUM = 1,
	EXPLOSIVE_PARTICLES_LARGE  = 2,
	EXPLOSIVE_PARTICLES_HUGE   = 3,
	EXPLOSIVE_PARTICLES_TINY   = 4,  /* added later, kept last so saved values don't shift */
};

/* RangeExplosiveSettings.particle_style: the three layers (core, smoke, debris) of the burst */
enum {
	EXPLOSIVE_STYLE_FIRE     = 0,  /* fireball, dark smoke, sparks */
	EXPLOSIVE_STYLE_ELECTRIC = 1,  /* plasma flash, thin smoke, fast electric sparks */
	EXPLOSIVE_STYLE_CONCRETE = 2,  /* dust ring, big dust cloud, falling debris */
	EXPLOSIVE_STYLE_WATER    = 3,  /* foam splash thrown up, mist, falling droplets */
};

/* Native impact deformation (opt-in via gameflag2 & OB_DEFORMABLE): a hit stronger than
 * dent_impulse pushes the vertices around the contact point along the hit, with a smooth falloff,
 * in a private copy of the mesh (KX_DentDeformer). radius == 0 means not initialized yet (old
 * files): rna_object.c fills the defaults on first enable. */
typedef struct RangeDeformSettings {
	float dent_impulse;    /* summed contact appliedImpulse that starts denting */
	float radius;          /* distance from the contact point reached by a dent */
	float depth;           /* dent depth (m) per N*s above dent_impulse */
	float max_depth;       /* most a vertex moves away from its rest position */
	int flags;             /* DEFORM_* */
	short mode;            /* DEFORM_MODE_* */
	short bend_axis;       /* local long axis of a bending object: 0 X, 1 Y, 2 Z */
	float bend_angle;      /* bend (radians) per N*s above dent_impulse */
	float bend_max_angle;  /* most the object bends, all hits summed (radians) */
	struct Object *decal;  /* optional mark (inactive layer, its material) projected on the hit surface */
	float decal_size;      /* width of the projected mark, 0 = not initialized yet (old files) */
	float decal_life;      /* seconds the mark lives, 0 = permanent */
	int max_decals;        /* most marks on the object, past it the oldest goes */
	float scrape_speed;    /* sliding speed (m/s) of a contact that leaves scrape marks */
	float scrape_spacing;  /* distance between two scrape marks, 0 = not initialized yet (old files) */
	int pad;
} RangeDeformSettings;

/* RangeDeformSettings.flags */
enum {
	DEFORM_ON_COLLISION    = 1 << 0,
	DEFORM_UPDATE_PHYSICS  = 1 << 1,
	DEFORM_SCRAPE          = 1 << 2,
	DEFORM_SCRAPE_STRIP    = 1 << 3,  /* scrape trail as one continuous strip instead of stamps */
};

/* RangeDeformSettings.mode */
enum {
	DEFORM_MODE_DENT = 0,
	DEFORM_MODE_BEND = 1,
};

/* Lightning emitter (opt-in on an Empty via gameflag2 & OB_LIGHTNING): strikes fall inside the
 * area of the Empty (circle or box of empty_drawsize, following its scale and rotation), from
 * `height` meters above it, automatically (rate per minute inside a time window) or only when the
 * logic asks (obj.strikeLightning() / Edit Object > Lightning Strike). Independent from World >
 * Rain > Lightning, which keeps its strikes in front of the camera. height == 0 means not
 * initialized yet (old files): rna_object.c fills the defaults on first enable. */
typedef struct RangeLightningSettings {
	struct Object *target; /* optional: bolts go from the area to this object instead of cloud to ground */
	int flags;            /* LIGHTNING_* */
	short mode;           /* LIGHTNING_MODE_* */
	short shape;          /* LIGHTNING_SHAPE_* */
	float rate;           /* automatic strikes per minute */
	float big_chance;     /* share of strikes with a visible bolt (the others are a flash only) */
	float start_time;     /* seconds of game time before the first automatic strike */
	float end_time;       /* seconds of game time after which it stops, 0 = never */
	float height;         /* cloud height above the strike point (m) */
	float intensity;
	float width;
	float color[3];       /* glow tint of the bolt */
	float flash_distance; /* the flash fades with the camera distance past this (m) */
	int pad;
} RangeLightningSettings;

/* RangeLightningSettings.flags */
enum {
	LIGHTNING_HIT_GROUND = 1 << 0,  /* in game, the bolt ends on the first static surface below */
	LIGHTNING_PREVIEW    = 1 << 1,  /* strikes also shown in the 3D View */
	LIGHTNING_NO_SOUND   = 1 << 2,  /* no thunder (World Sound > Effects); 0 = with sound */
};

/* RangeLightningSettings.mode */
enum {
	LIGHTNING_MODE_AUTOMATIC = 0,
	LIGHTNING_MODE_MANUAL    = 1,
};

/* RangeLightningSettings.shape */
enum {
	LIGHTNING_SHAPE_CIRCLE = 0,
	LIGHTNING_SHAPE_BOX    = 1,
};

enum {
	GPU_PARTICLE_LOOK_DEFAULT = 0,
	GPU_PARTICLE_LOOK_SMOKE = 1,
	GPU_PARTICLE_LOOK_SPARKLE = 2,
	GPU_PARTICLE_LOOK_DISSOLVE = 3,
	GPU_PARTICLE_LOOK_RAINBOW_TRAIL = 4,
	GPU_PARTICLE_LOOK_TORNADO = 5,
	GPU_PARTICLE_LOOK_WIND = 6,
	GPU_PARTICLE_LOOK_AURORA = 7,
	/* Retroreflector (road cat's eye): glows when the camera/headlight looks at it. */
	GPU_PARTICLE_LOOK_REFLECTOR = 8,
	/* Flame tongues colored by temperature over the lifetime (additive). */
	GPU_PARTICLE_LOOK_FIRE = 9,
};

/* RangeGPUParticleSettings.emit_from */
enum {
	GPU_PARTICLE_EMIT_VOLUME = 0,
	GPU_PARTICLE_EMIT_VERTICES = 1,
};

/* RangeGPUParticleSettings.emission_mode */
enum {
	GPU_PARTICLE_EMISSION_CONTINUOUS = 0,
	GPU_PARTICLE_EMISSION_BURST = 1,
};

/* RangeGPUParticleSettings.burst_flags */
enum {
	GPU_PARTICLE_BURST_ON_START = 1 << 0,
};

enum {
	GPU_PARTICLE_BLEND_ALPHA = 0,
	GPU_PARTICLE_BLEND_ADDITIVE = 1,
};

enum {
	GPU_PARTICLE_COLLISION_NONE = 0,
	GPU_PARTICLE_COLLISION_GROUND = 1,
	GPU_PARTICLE_COLLISION_DEPTH = 2,
};

enum {
	GPU_PARTICLE_BILLBOARD_CAMERA_FACING = 0,
	GPU_PARTICLE_BILLBOARD_VERTICAL = 1,
	/* Quad lies flat in world XY, facing down (world -Z) -- e.g. clouds seen from below. Fixed
	 * orientation, no camera dependency at all. */
	GPU_PARTICLE_BILLBOARD_HORIZONTAL = 2,
};

/* object activity flags */
enum {
	OB_ACTIVITY_PHYSICS = (1 << 0),
	OB_ACTIVITY_PHYSICS_SLEEPVELOCITY = (1 << 1),
	OB_ACTIVITY_LOGIC = (1 << 2),
	OB_ACTIVITY_LOGIC_COMPONENTS = (1 << 3)
};

/* Multiplayer: per-object replication settings (Object properties > Game > Network). Zeroed on objects
 * created before it existed; the first "Replicate" enable seeds the defaults and generates the net_id. */
typedef struct RangeNetObjectSettings {
	unsigned int net_id;   /* id in the .range file, 1..0x7FFFFFFF; 0 = not generated yet */
	int flags;             /* NET_OBJ_* */
	float priority;        /* added to the replication priority of the object on every snapshot it waits */
	int pad;
} RangeNetObjectSettings;

/* RangeNetObjectSettings.flags */
enum {
	NET_OBJ_REPLICATE        = 1 << 0,
	NET_OBJ_SYNC_TRANSFORM   = 1 << 1,
	NET_OBJ_SYNC_VELOCITY    = 1 << 2,
	NET_OBJ_SYNC_ANGULAR     = 1 << 3,
	NET_OBJ_ALWAYS_RELEVANT  = 1 << 4,  /* sent to every client whatever the distance */
	NET_OBJ_INTERPOLATE      = 1 << 5,  /* clients render it between snapshots */
};

typedef struct Object {
	ID id;
	struct AnimData *adt;		/* animation data (must be immediately after id for utilities to use it) */

	struct SculptSession *sculpt;

	short type, partype;
	int par1, par2, par3;	/* can be vertexnrs */
	char parsubstr[64];	/* String describing subobject info, MAX_ID_NAME-2 */
	struct Object *parent, *track;
	/* if ob->proxy (or proxy_group), this object is proxy for object ob->proxy */
	/* proxy_from is set in target back to the proxy. */
	struct Object *proxy, *proxy_group, *proxy_from;
	struct Ipo *ipo  DNA_DEPRECATED;  /* old animation system, deprecated for 2.5 */
	/* struct Path *path; */
	struct BoundBox *bb;  /* axis aligned boundbox (in localspace) */
	struct bAction *action  DNA_DEPRECATED;	 // XXX deprecated... old animation system
	struct bAction *poselib;
	struct bPose *pose;  /* pose data, armature objects only */
	void *data;  /* pointer to objects data - an 'ID' or NULL */

	struct bGPdata *gpd;	/* Grease Pencil data */

	bAnimVizSettings avs;	/* settings for visualization of object-transform animation */
	bMotionPath *mpath;		/* motion path cache for this object */

	struct Object *collision_bound; /* Range: Object used as Collision Bounds */
	void *pad1[2];

	ListBase constraintChannels  DNA_DEPRECATED; // XXX deprecated... old animation system
	ListBase effect  DNA_DEPRECATED;             // XXX deprecated... keep for readfile
	ListBase defbase;   /* list of bDeformGroup (vertex groups) names and flag only */
	ListBase modifiers; /* list of ModifierData structures */

	int mode;           /* Local object mode */
	int restore_mode;   /* Keep track of what mode to return to after toggling a mode */

	/* materials */
	struct Material **mat;	/* material slots */
	char *matbits;			/* a boolean field, with each byte 1 if corresponding material is linked to object */
	int totcol;				/* copy of mesh, curve & meta struct member of same name (keep in sync) */
	int actcol;				/* currently selected material in the UI */

	/* rot en drot have to be together! (transform('r' en 's')) */
	float loc[3], dloc[3], orig[3];
	float size[3];              /* scale in fact */
	float dsize[3] DNA_DEPRECATED ; /* DEPRECATED, 2.60 and older only */
	float dscale[3];            /* ack!, changing */
	float rot[3], drot[3];		/* euler rotation */
	float quat[4], dquat[4];	/* quaternion rotation */
	float rotAxis[3], drotAxis[3];	/* axis angle rotation - axis part */
	float rotAngle, drotAngle;	/* axis angle rotation - angle part */
	float obmat[4][4];		/* final worldspace matrix with constraints & animsys applied */
	float parentinv[4][4]; /* inverse result of parent, so that object doesn't 'stick' to parent */
	float constinv[4][4]; /* inverse result of constraints. doesn't include effect of parent or object local transform */
	float imat[4][4];	/* inverse matrix of 'obmat' for any other use than rendering! */
	                    /* note: this isn't assured to be valid as with 'obmat',
	                     *       before using this value you should do...
	                     *       invert_m4_m4(ob->imat, ob->obmat); */

	/* Previously 'imat' was used at render time, but as other places use it too
	 * the interactive ui of 2.5 creates problems. So now only 'imat_ren' should
	 * be used when ever the inverse of ob->obmat * re->viewmat is needed! - jahka
	 */
	float imat_ren[4][4];

	unsigned int lay;	/* copy of Base's layer in the scene */

	short flag;			/* copy of Base */
	short colbits DNA_DEPRECATED;		/* deprecated, use 'matbits' */

	short transflag, protectflag;	/* transformation settings and transform locks  */
	short trackflag, upflag;
	short nlaflag;				/* used for DopeSheet filtering settings (expanded/collapsed) */
	short scaflag;				/* ui state for game logic */
	char scavisflag;			/* more display settings for game logic */
	char depsflag;

	/* did last modifier stack generation need mapping support? */
	char lastNeedMapping;  /* bool */
	char pad;

	/* dupli-frame settings */
	int dupon, dupoff, dupsta, dupend;

	/* during realtime */

	/* note that inertia is only called inertia for historical reasons
	 * and is not changed to avoid DNA surgery. It actually reflects the
	 * Size value in the GameButtons (= radius) */

	float mass, damping, inertia;
	/* The form factor k is introduced to give the user more control
	 * and to fix incompatibility problems.
	 * For rotational symmetric objects, the inertia value can be
	 * expressed as: Theta = k * m * r^2
	 * where m = Mass, r = Radius
	 * For a Sphere, the form factor is by default = 0.4
	 */

	float formfactor;
	float rdamping;
	float margin;
	float max_vel; /* clamp the maximum velocity 0.0 is disabled */
	float min_vel; /* clamp the minimum velocity 0.0 is disabled */
	float max_angvel; /* clamp the maximum angular velocity, 0.0 is disabled */
	float min_angvel; /* clamp the minimum angular velocity, 0.0 is disabled */
	float obstacleRad;

	/* "Character" physics properties */
	float step_height;
	float jump_speed;
	float fall_speed;
	float max_slope;
	float smooth_movement;
	float jump_direction[3];
	/* Character posture: crouch/crawl height and jump tuck, fractions of the standing height */
	float crouch_height;
	unsigned char max_jumps;
	char posture_flag; /* OB_POSTURE_* */
	char crawl_axis; /* OB_CRAWL_AXIS_*: character front when lying down */
	char pad2[1];
	float crawl_height;
	float jump_tuck;
	/* Walk speed factor while crouched / crawling */
	float crouch_speed, crawl_speed;
	/* Walk speed factor while running (standing only) */
	float run_speed, pad_run;
	/* Game property kept up to date with the posture name ("STAND", "CROUCH", ...) */
	char posture_prop[64]; /* MAX_NAME */

	/** Collision mask settings */
	unsigned short col_group, col_mask;

	short rotmode;		/* rotation mode - uses defines set out in DNA_action_types.h for PoseChannel rotations... */

	char boundtype;            /* bounding box use for drawing */
	char collision_boundtype;  /* bounding box type used for collision */
	
	short dtx;			/* viewport draw extra settings */
	char dt;			/* viewport draw type */
	char empty_drawtype;
	float empty_drawsize;
	float dupfacesca;	/* dupliface scale */

	ListBase prop;			/* game logic property list (not to be confused with IDProperties) */
	ListBase sensors;		/* game logic sensors */
	ListBase controllers;	/* game logic controllers */
	ListBase actuators;		/* game logic actuators */
	ListBase components;	/* python components */

	struct ObjectActivityCulling activityCulling;

	float sf; /* sf is time-offset */

	short index;			/* custom index, for renderpasses */
	unsigned short actdef;	/* current deformation group, note: index starts at 1 */
	float col[4];			/* object color */

	int gameflag;
	int gameflag2;

	char restrictflag;		/* for restricting view, select, render etc. accessible in outliner */
	char recalc;			/* dependency flag */
	short softflag;			/* softbody settings */
	float anisotropicFriction[3];

	/* dynamic properties */
	float friction, rolling_friction, fh, reflect;
	float fhdist, xyfrict;
	short dynamode, pad6[3];

	ListBase constraints;		/* object constraints */
	ListBase nlastrips  DNA_DEPRECATED;			// XXX deprecated... old animation system
	ListBase hooks  DNA_DEPRECATED;				// XXX deprecated... old animation system
	ListBase particlesystem;	/* particle systems */

	struct BulletSoftBody *bsoft;	/* settings for game engine bullet soft body */
	struct PartDeflect *pd;		/* particle deflector/attractor/collision data */
	struct SoftBody *soft;		/* if exists, saved in file */
	struct Group *dup_group;	/* object duplicator for group */

	char  body_type;			/* for now used to temporarily holds the type of collision object */
	char  shapeflag;			/* flag for pinning */
	short shapenr;				/* current shape key for menu or pinned */
	float smoothresh;			/* smoothresh is phong interpolation ray_shadow correction in render */

	struct FluidsimSettings *fluidsimSettings; /* if fluidsim enabled, store additional settings */

	/* Runtime valuated curve-specific data, not stored in the file */
	struct CurveCache *curve_cache;

	struct DerivedMesh *derivedDeform, *derivedFinal;
	uint64_t lastDataMask;   /* the custom data layer mask that was last used to calculate derivedDeform and derivedFinal */
	uint64_t customdata_mask; /* (extra) custom data layer mask to use for creating derivedmesh, set by depsgraph */
	unsigned int state;			/* bit masks of game controllers that are active */
	unsigned int init_state;	/* bit masks of initial state as recorded by the users */

	ListBase gpulamp;		/* runtime, for glsl lamp display only */
	ListBase pc_ids;
	ListBase *duplilist;	/* for temporary dupli list storage, only for use by RNA API */

	struct RigidBodyOb *rigidbody_object;		/* settings for Bullet rigid body */
	struct RigidBodyCon *rigidbody_constraint;	/* settings for Bullet constraint */

	/* contains bWheelSettings, valid only when gameflag2 & OB_VEHICLE */
	ListBase vehicle_wheels;

	/* PHY_IVehicle::SetRayCastMask() collision mask for the suspension
	 * raycasts, valid only when gameflag2 & OB_VEHICLE. 0 = use the physics
	 * backend's built-in default (all layers). */
	short vehicle_ray_cast_mask;
	short pad_vehicle_a;
	int pad_vehicle_b;

	/* Native vehicle steering-wheel visual: child object rotated by game logic
	 * on its local Y axis based on the current steering value. Optional,
	 * valid only when gameflag2 & OB_VEHICLE. */
	struct Object *vehicle_steering_wheel;

	/* Powertrain "arcade feel" params, valid only when gameflag2 & OB_VEHICLE.
	 * Pure feeling tuning consumed by Python (vehicle_player_component.py) to
	 * scale engine force; never touches Bullet's btRaycastVehicle tire model. */
	float vehicle_max_torque;
	float vehicle_max_rpm;

	/* contains bGearRatio, valid only when gameflag2 & OB_VEHICLE. Gear
	 * selection (Automatic/Manual) is gearbox_type below; both are pure
	 * Python "arcade feel" like vehicle_max_torque/vehicle_max_rpm. */
	ListBase vehicle_gears;
	short gearbox_type;
	short gearbox_pad;
	int gearbox_pad2;

	/* Chassis Center of Mass local offset, valid only when gameflag2 &
	 * OB_VEHICLE. Non-zero values make the converter wrap the chassis
	 * collision shape in a btCompoundShape with this local transform, since
	 * Bullet has no direct local-COM setter. Zero (default) keeps the
	 * existing single-shape path untouched. */
	float vehicle_com_offset[3];
	int pad_vehicle_com_offset;

	float ima_ofs[2];		/* offset for image empties */
	ImageUser *iuser;		/* must be non-null when oject is an empty image */
	void *pad3;

	ListBase lodlevels;		/* contains data for levels of detail */
	LodLevel *currentlod;
	float lodfactor, pad4;

	ListBase animevents; /* contains data for animation events */

	struct PreviewImage *preview;

	struct Mesh *gamePredefinedBound;

	/* GPU particle emitter (RAS_ParticleBuffer), opt-in per object via gameflag2 & OB_GPU_PARTICLES */
	struct RangeGPUParticleSettings gpu_particles;
	/* Fase Q: second GPU particle emitter, opt-in via gameflag2 & OB_GPU_PARTICLES_MIX, drawn
	 * together with gpu_particles above (see "Mix GPU Particle System" panel). */
	struct RangeGPUParticleSettings gpu_particles_mix;
	/* Native reverb area, opt-in via gameflag2 & OB_REVERB_AREA (Empty objects). */
	struct RangeReverbAreaSettings reverb_area;
	/* Native destruction, opt-in via gameflag2 & OB_DESTRUCTIBLE. */
	struct RangeDestructionSettings destruction;
	/* Native explosive, opt-in via gameflag2 & OB_EXPLOSIVE. */
	struct RangeExplosiveSettings explosive;
	/* Native impact deformation, opt-in via gameflag2 & OB_DEFORMABLE. */
	struct RangeDeformSettings deform;
	/* Lightning emitter, opt-in via gameflag2 & OB_LIGHTNING (Empty objects). */
	struct RangeLightningSettings lightning;

	/* User names for the 30 logic states (empty = unnamed). */
	char state_names[30][32];

	/* Brick groups of the Logic Editor (bLogicBrickGroup), offered by the group field of the bricks. */
	ListBase brick_groups;
	int actbrickgroup, pad_brickgroup;	/* active row of the Brick Groups list */

	/* Multiplayer replication, opt-in via net.flags & NET_OBJ_REPLICATE. */
	struct RangeNetObjectSettings net;

	/* Light Probe Group of a Range 1.8 file (same names, so its DNA loads them): gain of the baked
	 * light and how much the baked sky visibility darkens the World light (docs/plano-gi-range18.md). */
	float probe_exposure, probe_sky_occlusion;

	/* Depth of the underwater volume below a water surface (same name as Range 1.8). */
	float water_volume_depth;
	int _pad_water_volume;
} Object;

typedef struct bLogicBrickGroup {
	struct bLogicBrickGroup *next, *prev;
	char name[32];	/* same size as the group of the bricks */
} bLogicBrickGroup;

/* Warning, this is not used anymore because hooks are now modifiers */
typedef struct ObHook {
	struct ObHook *next, *prev;

	struct Object *parent;
	float parentinv[4][4];	/* matrix making current transform unmodified */
	float mat[4][4];		/* temp matrix while hooking */
	float cent[3];			/* visualization of hook */
	float falloff;			/* if not zero, falloff is distance where influence zero */

	char name[64];	/* MAX_NAME */

	int *indexar;
	int totindex, curindex; /* curindex is cache for fast lookup */
	short type, active;		/* active is only first hook, for button menu */
	float force;
} ObHook;

/* runtime only, but include here for rna access */
typedef struct DupliObject {
	struct DupliObject *next, *prev;
	struct Object *ob;
	float mat[4][4];
	float orco[3], uv[2];

	short type; /* from Object.transflag */
	char no_draw, animated;

	/* persistent identifier for a dupli object, for inter-frame matching of
	 * objects with motion blur, or inter-update matching for syncing */
	int persistent_id[16]; /* 2*MAX_DUPLI_RECUR */

	/* particle this dupli was generated from */
	struct ParticleSystem *particle_system;
	unsigned int random_id;
	unsigned int pad;
} DupliObject;

/* **************** OBJECT ********************* */

/* dynamode */
#define OB_FH_NOR	        2

/* used many places... should be specialized  */
#define SELECT          1

/* type */
enum {
	OB_EMPTY      = 0,
	OB_MESH       = 1,
	OB_CURVE      = 2,
	OB_SURF       = 3,
	OB_FONT       = 4,
	OB_MBALL      = 5,

	OB_LAMP       = 10,
	OB_CAMERA     = 11,

	OB_SPEAKER    = 12,

/*	OB_WAVE       = 21, */
	OB_LATTICE    = 22,

/* 23 and 24 are for life and sector (old file compat.) */
	OB_ARMATURE   = 25,
};

/* check if the object type supports materials */
#define OB_TYPE_SUPPORT_MATERIAL(_type) \
	((_type) >= OB_MESH && (_type) <= OB_MBALL)
#define OB_TYPE_SUPPORT_VGROUP(_type) \
	(ELEM(_type, OB_MESH, OB_LATTICE))
#define OB_TYPE_SUPPORT_EDITMODE(_type) \
	(ELEM(_type, OB_MESH, OB_FONT, OB_CURVE, OB_SURF, OB_MBALL, OB_LATTICE, OB_ARMATURE))
#define OB_TYPE_SUPPORT_PARVERT(_type) \
	(ELEM(_type, OB_MESH, OB_SURF, OB_CURVE, OB_LATTICE))

/** Matches #OB_TYPE_SUPPORT_EDITMODE. */
#define OB_DATA_SUPPORT_EDITMODE(_type) \
	(ELEM(_type, ID_ME, ID_CU, ID_MB, ID_LT, ID_AR))

/* is this ID type used as object data */
#define OB_DATA_SUPPORT_ID(_id_type) \
	(ELEM(_id_type, ID_ME, ID_CU, ID_MB, ID_LA, ID_SPK, ID_CA, ID_LT, ID_AR))

#define OB_DATA_SUPPORT_ID_CASE \
	ID_ME: case ID_CU: case ID_MB: case ID_LA: case ID_SPK: case ID_CA: case ID_LT: case ID_AR

/* partype: first 4 bits: type */
enum {
	PARTYPE       = (1 << 4) - 1,
	PAROBJECT     = 0,
#ifdef DNA_DEPRECATED
	PARCURVE      = 1,  /* Deprecated. */
#endif
	PARKEY        = 2,  /* XXX Unused, deprecated? */

	PARSKEL       = 4,
	PARVERT1      = 5,
	PARVERT3      = 6,
	PARBONE       = 7,

	/* slow parenting - is not threadsafe and/or may give errors after jumping  */
	PARSLOW       = 16,
};

/* (short) transflag */
/* flags 1 and 2 were unused or relics from past features */
enum {
	OB_NEG_SCALE        = 1 << 2,
	OB_DUPLIFRAMES      = 1 << 3,
	OB_DUPLIVERTS       = 1 << 4,
	OB_DUPLIROT         = 1 << 5,
	OB_DUPLINOSPEED     = 1 << 6,
	OB_DUPLICALCDERIVED = 1 << 7, /* runtime, calculate derivedmesh for dupli before it's used */
	OB_DUPLIGROUP       = 1 << 8,
	OB_DUPLIFACES       = 1 << 9,
	OB_DUPLIFACES_SCALE = 1 << 10,
	OB_DUPLIPARTS       = 1 << 11,
	OB_RENDER_DUPLI     = 1 << 12,
	OB_NO_CONSTRAINTS   = 1 << 13,  /* runtime constraints disable */
	OB_NO_PSYS_UPDATE   = 1 << 14,  /* hack to work around particle issue */

	OB_DUPLI            = OB_DUPLIFRAMES | OB_DUPLIVERTS | OB_DUPLIGROUP | OB_DUPLIFACES | OB_DUPLIPARTS,
};

/* (short) trackflag / upflag */
enum {
	OB_POSX = 0,
	OB_POSY = 1,
	OB_POSZ = 2,
	OB_NEGX = 3,
	OB_NEGY = 4,
	OB_NEGZ = 5,
};

/* gameflag in game.h */

/* dt: no flags */
enum {
	OB_BOUNDBOX  = 1,
	OB_WIRE      = 2,
	OB_SOLID     = 3,
	OB_MATERIAL  = 4,
	OB_TEXTURE   = 5,
	OB_RENDER    = 6,

	OB_PAINT     = 100,  /* temporary used in draw code */
};

/* dtx: flags (short) */
enum {
	OB_DRAWBOUNDOX    = 1 << 0,
	OB_AXIS           = 1 << 1,
	OB_TEXSPACE       = 1 << 2,
	OB_DRAWNAME       = 1 << 3,
	OB_DRAWIMAGE      = 1 << 4,
	/* for solid+wire display */
	OB_DRAWWIRE       = 1 << 5,
	/* for overdraw s*/
	OB_DRAWXRAY       = 1 << 6,
	/* enable transparent draw */
	OB_DRAWTRANSP     = 1 << 7,
	OB_DRAW_ALL_EDGES = 1 << 8,  /* only for meshes currently */
};

/* empty_drawtype: no flags */
enum {
	OB_ARROWS        = 1,
	OB_PLAINAXES     = 2,
	OB_CIRCLE        = 3,
	OB_SINGLE_ARROW  = 4,
	OB_CUBE          = 5,
	OB_EMPTY_SPHERE  = 6,
	OB_EMPTY_CONE    = 7,
	OB_EMPTY_IMAGE   = 8,
};

/* boundtype */
enum {
	OB_BOUND_BOX           = 0,
	OB_BOUND_SPHERE        = 1,
	OB_BOUND_CYLINDER      = 2,
	OB_BOUND_CONE          = 3,
	OB_BOUND_TRIANGLE_MESH = 4,
	OB_BOUND_CONVEX_HULL   = 5,
/*	OB_BOUND_DYN_MESH      = 6, */ /*UNUSED*/
	OB_BOUND_CAPSULE       = 7,
	OB_BOUND_EMPTY         = 8,
	OB_BOUND_ORIENTED_BOX  = 9, /* game engine only: smallest rotated box */
};

/* lod flags */
enum {
	OB_LOD_USE_MESH			= 1 << 0,
	OB_LOD_USE_MAT			= 1 << 1,
	OB_LOD_USE_HYST			= 1 << 2,
	OB_LOD_USE_INVISIBLE	= 1 << 3,
	OB_LOD_USE_BILLBOARD	= 1 << 4,
	OB_LOD_USE_ATLAS		= 1 << 5,
};


/* **************** BASE ********************* */

/* also needed for base!!!!! or rather, they interfere....*/
/* base->flag and ob->flag */
enum {
	BA_WAS_SEL = (1 << 1),
	/* NOTE: BA_HAS_RECALC_DATA can be re-used later if freed in readfile.c. */
	// BA_HAS_RECALC_OB = (1 << 2),  /* DEPRECATED */
	// BA_HAS_RECALC_DATA =  (1 << 3),  /* DEPRECATED */
	BA_SNAP_FIX_DEPS_FIASCO = (1 << 2),  /* Yes, re-use deprecated bit, all fine since it's runtime only. */
};

	/* NOTE: this was used as a proper setting in past, so nullify before using */
#define BA_TEMP_TAG         (1 << 5)

/* #define BA_FROMSET          (1 << 7) */ /*UNUSED*/

#define BA_TRANSFORM_CHILD  (1 << 8)  /* child of a transformed object */
#define BA_TRANSFORM_PARENT (1 << 13)  /* parent of a transformed object */


/* an initial attempt as making selection more specific! */
#define BA_DESELECT     0
#define BA_SELECT       1


#define OB_FROMDUPLI        (1 << 9)
#define OB_DONE             (1 << 10)  /* unknown state, clear before use */
/* #define OB_RADIO            (1 << 11) */  /* deprecated */
#define OB_FROMGROUP        (1 << 12)

/* WARNING - when adding flags check on PSYS_RECALC */
/* ob->recalc (flag bits!) */
enum {
	OB_RECALC_OB        = 1 << 0,
	OB_RECALC_DATA      = 1 << 1,
/* time flag is set when time changes need recalc, so baked systems can ignore it */
	OB_RECALC_TIME      = 1 << 2,
/* only use for matching any flag, NOT as an argument since more flags may be added. */
	OB_RECALC_ALL       = OB_RECALC_OB | OB_RECALC_DATA | OB_RECALC_TIME,
};

/* controller state */
#define OB_MAX_STATES       30

/* collision masks */
#define OB_MAX_COL_MASKS    16

/* ob->gameflag */
enum {
	OB_DYNAMIC               = 1 << 0,
	OB_CHILD                 = 1 << 1,
	OB_ACTOR                 = 1 << 2,
	OB_INERTIA_LOCK_X        = 1 << 3,
	OB_INERTIA_LOCK_Y        = 1 << 4,
	OB_INERTIA_LOCK_Z        = 1 << 5,
	OB_DO_FH                 = 1 << 6,
	OB_ROT_FH                = 1 << 7,
	OB_ANISOTROPIC_FRICTION  = 1 << 8,
	OB_GHOST                 = 1 << 9,
	OB_RIGID_BODY            = 1 << 10,
	OB_BOUNDS                = 1 << 11,

	OB_COLLISION_RESPONSE    = 1 << 12,
	OB_SECTOR                = 1 << 13,
	OB_PROP                  = 1 << 14,
	OB_MAINACTOR             = 1 << 15,

	OB_COLLISION             = 1 << 16,
	OB_SOFT_BODY             = 1 << 17,
	OB_OCCLUDER              = 1 << 18,
	OB_SENSOR                = 1 << 19,
	OB_NAVMESH               = 1 << 20,
	OB_HASOBSTACLE           = 1 << 21,
	OB_CHARACTER             = 1 << 22,

	OB_LOD_UPDATE_PHYSICS	 = 1 << 25,

	OB_TASK_CONVERT			 = 1 << 26,
	/* Never converted, not even by scene.convertObject(): editor-only helper. Clears OB_TASK_CONVERT. */
	OB_TASK_EDITOR_ONLY		 = 1 << 27,
	/* Game Library: left out of its own scene, converted once at game start into the hidden
	 * persistent library scene, where addObject() of any scene finds it. Clears the two above. */
	OB_TASK_LIBRARY			 = 1 << 28,
};

/* ob->gameflag2 */
enum {
	OB_LOCK_RIGID_BODY_X_AXIS       = 1 << 2,
	OB_LOCK_RIGID_BODY_Y_AXIS       = 1 << 3,
	OB_LOCK_RIGID_BODY_Z_AXIS       = 1 << 4,
	OB_LOCK_RIGID_BODY_X_ROT_AXIS   = 1 << 5,
	OB_LOCK_RIGID_BODY_Y_ROT_AXIS   = 1 << 6,
	OB_LOCK_RIGID_BODY_Z_ROT_AXIS   = 1 << 7,

	OB_GPU_PARTICLES                = 1 << 8,
	/* Marks this object as a depth-collider for GPU particle Screen-Space collision:
	 * rendered into a dedicated depth-only pass (see RAS_COLLISION_DEPTH), independent of
	 * material flags like Depth Transparency. */
	OB_GPU_PARTICLE_COLLIDER        = 1 << 9,

	/* Opt-out: excludes this object from the Sun/CSM static shadow cache even if its
	 * body_type would otherwise classify it as static (e.g. a scripted moving platform
	 * with Static physics). Forces it into the per-frame dynamic shadow caster list. */
	OB_FORCE_DYNAMIC_SHADOW          = 1 << 10,

	/* Marks this object as a vehicle chassis: ob->vehicle_wheels lists the wheel
	 * objects. Native designer-facing marker only; runtime vehicle creation still
	 * goes through KX_VehicleWrapper/vehicle preset. */
	OB_VEHICLE                       = 1 << 11,

	/* Fase Q: second, independent GPU particle emitter on the same object (gpu_particles_mix),
	 * drawn together with the primary one instead of replacing it -- lets two looks (e.g. Fire
	 * + Smoke) mix on one emitter object. */
	OB_GPU_PARTICLES_MIX             = 1 << 12,

	/* Marks this Empty as a reverb area: ob->reverb_area holds shape, preset and params,
	 * applied by KX_Scene to 3D speakers while the listener is inside it. */
	OB_REVERB_AREA                   = 1 << 13,

	/* ob->destruction: replaced in game by its pre-fractured fragments group on a strong hit. */
	OB_DESTRUCTIBLE                  = 1 << 14,
	/* ob->explosive: detonates (fuse, impact, chain reaction or Python) with a radial impulse. */
	OB_EXPLOSIVE                     = 1 << 15,
	/* ob->deform: hits dent its mesh (per instance copy) around the contact point. */
	OB_DEFORMABLE                    = 1 << 16,
	/* ob->lightning: this Empty is a lightning emitter (where and when strikes fall). */
	OB_LIGHTNING                     = 1 << 17,
	/* Merged at game start with the other flagged static meshes into one KX_BatchGroup. */
	OB_STATIC_BATCH                  = 1 << 18,
	/* Dynamic/Rigid Body starts asleep (no jitter, ~no cost) until an awake body touches it. */
	OB_START_ASLEEP                  = 1 << 19,
	/* Capsule bounds use the old Range height (2 * half Z between the cap centers, so the
	 * capsule sticks out one radius above and below the mesh). Set by versioning on files
	 * made before the mesh-fitting capsule, so their characters keep the tuned behavior. */
	OB_CAPSULE_LEGACY_HEIGHT         = 1 << 20,

/*	OB_LIFE     = OB_PROP | OB_DYNAMIC | OB_ACTOR | OB_MAINACTOR | OB_CHILD, */
};

/* ob->body_type */
enum {
	OB_BODY_TYPE_NO_COLLISION   = 0,
	OB_BODY_TYPE_STATIC         = 1,
	OB_BODY_TYPE_DYNAMIC        = 2,
	OB_BODY_TYPE_RIGID          = 3,
	OB_BODY_TYPE_SOFT           = 4,
	OB_BODY_TYPE_OCCLUDER       = 5,
	OB_BODY_TYPE_SENSOR         = 6,
	OB_BODY_TYPE_NAVMESH        = 7,
	OB_BODY_TYPE_CHARACTER      = 8,
};

/* ob->depsflag */
enum {
	OB_DEPS_EXTRA_OB_RECALC     = 1 << 0,
	OB_DEPS_EXTRA_DATA_RECALC   = 1 << 1,
};

/* ob->scavisflag */
enum {
	OB_VIS_SENS     = 1 << 0,
	OB_VIS_CONT     = 1 << 1,
	OB_VIS_ACT      = 1 << 2,
};

/* ob->scaflag */
enum {
	OB_SHOWSENS     = 1 << 6,
	OB_SHOWACT      = 1 << 7,
	OB_ADDSENS      = 1 << 8,
	OB_ADDCONT      = 1 << 9,
	OB_ADDACT       = 1 << 10,
	OB_SHOWCONT     = 1 << 11,
	OB_ALLSTATE     = 1 << 12,
	OB_INITSTBIT    = 1 << 13,
	OB_DEBUGSTATE   = 1 << 14,
	OB_SHOWSTATE    = 1 << 15,
};

/* ob->restrictflag */
enum {
	OB_RESTRICT_VIEW    = 1 << 0,
	OB_RESTRICT_SELECT  = 1 << 1,
	OB_RESTRICT_RENDER  = 1 << 2,
};

/* ob->shapeflag */
enum {
	OB_SHAPE_LOCK       = 1 << 0,
	// OB_SHAPE_TEMPLOCK   = 1 << 1,  /* deprecated */
	OB_SHAPE_EDIT_MODE  = 1 << 2,
};

/* ob->nlaflag */
enum {
	/* WARNING: flags (1 << 0) and (1 << 1) were from old animsys */
	/* object-channel expanded status */
	OB_ADS_COLLAPSED    = 1 << 10,
	/* object's ipo-block */
	OB_ADS_SHOWIPO      = 1 << 11,
	/* object's constraint channels */
	OB_ADS_SHOWCONS     = 1 << 12,
	/* object's material channels */
	OB_ADS_SHOWMATS     = 1 << 13,
	/* object's marticle channels */
	OB_ADS_SHOWPARTS    = 1 << 14,
};

/* ob->animevents */
enum {
	ANIMEVENT_SHOW = (1 << 0)
};

/* ob->protectflag */
enum {
	OB_LOCK_LOCX    = 1 << 0,
	OB_LOCK_LOCY    = 1 << 1,
	OB_LOCK_LOCZ    = 1 << 2,
	OB_LOCK_LOC     = OB_LOCK_LOCX | OB_LOCK_LOCY | OB_LOCK_LOCZ,
	OB_LOCK_ROTX    = 1 << 3,
	OB_LOCK_ROTY    = 1 << 4,
	OB_LOCK_ROTZ    = 1 << 5,
	OB_LOCK_ROT     = OB_LOCK_ROTX | OB_LOCK_ROTY | OB_LOCK_ROTZ,
	OB_LOCK_SCALEX  = 1 << 6,
	OB_LOCK_SCALEY  = 1 << 7,
	OB_LOCK_SCALEZ  = 1 << 8,
	OB_LOCK_SCALE   = OB_LOCK_SCALEX | OB_LOCK_SCALEY | OB_LOCK_SCALEZ,
	OB_LOCK_ROTW    = 1 << 9,
	OB_LOCK_ROT4D   = 1 << 10,
};

#define MAX_DUPLI_RECUR 8

/* Object.posture_flag */
#define OB_POSTURE_JUMP_TUCK	(1 << 0)
#define OB_POSTURE_AUTO_CROUCH	(1 << 1) /* crouch by itself under a low ceiling */
#define OB_POSTURE_FACE_MOVE	(1 << 2) /* turn towards the walk direction */

/* Object.crawl_axis */
#define OB_CRAWL_AXIS_POS_Y	0
#define OB_CRAWL_AXIS_NEG_Y	1
#define OB_CRAWL_AXIS_POS_X	2
#define OB_CRAWL_AXIS_NEG_X	3

#ifdef __cplusplus
}
#endif

#endif
