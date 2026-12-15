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

/** \file DNA_world_types.h
 *  \ingroup DNA
 */

#ifndef __DNA_WORLD_TYPES_H__
#define __DNA_WORLD_TYPES_H__

#include "DNA_defs.h"
#include "DNA_ID.h"

struct AnimData;
struct Ipo;
struct MTex;
struct bNodeTree;

#ifndef MAX_MTEX
#define MAX_MTEX	18
#endif


/* World Sound: sound bank of the game, edited in the World Sound tab and played in the game
 * engine by KX_AudioManager, which outlives the scenes. A module is one kind of sound (music,
 * ambient...) with its own volume; an entry is one audio file of the module, played by name. */
typedef struct WorldSoundEntry {
	struct WorldSoundEntry *next, *prev;
	char name[64];
	char filepath[1024];   /* FILE_MAX, may be relative to the file */
	float volume, pitch;
	int flag;
	int event;             /* WO_SOUND_EVENT_*: the engine plays it by itself (Effects modules) */
} WorldSoundEntry;

typedef struct WorldSoundModule {
	struct WorldSoundModule *next, *prev;
	char name[64];
	short type;            /* WO_SOUND_MODULE_* */
	short flag;            /* WO_SOUND_* */
	float volume;
	float fade_time;       /* seconds of fade in/out and of the crossfade between tracks */
	int active_sound;
	ListBase sounds;       /* WorldSoundEntry */
} WorldSoundModule;

/**
 * World defines general modeling data such as a background fill,
 * gravity, color model etc. It mixes game-data, rendering
 * data and modeling data. */
typedef struct World {
	ID id;
	struct AnimData *adt;	/* animation data (must be immediately after id for utilities to use it) */

	short colormodel, totex;
	short texact, mistype;

	float horr, horg, horb;
	float zenr, zeng, zenb;
	float nadr, nadg, nadb;
	float ambr, ambg, ambb;
	float pad1;

	/**
	 * Exposure= mult factor. unused now, but maybe back later. Kept in to be upward compat.
	 * New is exp/range control. linfac & logfac are constants... don't belong in
	 * file, but allocating 8 bytes for temp mem isn't useful either.
	 */
	float exposure, exp, range;
	float linfac, logfac;

	float sun_size, turbidity, ground;
	/* Visual moon only: it mirrors the World Sun and never creates a Lamp. */
	float moon_enabled, moon_size, moon_brightness;
	short star_style; /* WO_STARS_SIMPLE/REALISTIC/CONSTELLATIONS (era pad2[0]; arquivos antigos = 0 = simples) */
	short aurora_flag;   /* WO_AURORA_ENABLE (era pad2[0]; 0 = desligada) */
	short aurora_colors; /* WO_AURORA_GREEN/CLASSIC/RAINBOW */
	short sky_quality;   /* WO_SKY_QUALITY_AUTO/HIGH/LOW (era pad2[0]; 0 = Auto) */

	/**
	 * Gravitation constant for the game world
	 */
	float gravity; // XXX moved to scene->gamedata in 2.5

	/**
	 * Radius of the activity bubble, in Manhattan length. Objects
	 * outside the box are activity-culled. */
	float activityBoxRadius; // XXX moved to scene->gamedata in 2.5

	short skytype;
	/**
	 * Some world modes
	 * bit 0: Do mist
	 * bit 1: Do stars
	 * bit 2: (reserved) depth of field
	 * bit 3: (gameengine): Activity culling is enabled.
	 * bit 4: ambient occlusion
	 * bit 5: (gameengine) : enable Bullet DBVT tree for view frustum culling
	 */
	short mode;												// partially moved to scene->gamedata in 2.5
	short occlusionRes;		/* resolution of occlusion Z buffer in pixel */	// XXX moved to scene->gamedata in 2.5
	short physicsEngine;	/* here it's aligned */					// XXX moved to scene->gamedata in 2.5
	short ticrate, maxlogicstep, physubstep, maxphystep;	// XXX moved to scene->gamedata in 2.5

	float misi, miststa, mistdist, misthi;
	float mistheight, mistdensity; // height fog exp parameters

	float starr  DNA_DEPRECATED, starg  DNA_DEPRECATED, starb  DNA_DEPRECATED, stark  DNA_DEPRECATED; /* Deprecated */
	float starsize DNA_DEPRECATED, starmindist DNA_DEPRECATED;
	float stardist DNA_DEPRECATED, starcolnoise DNA_DEPRECATED;

	/* unused now: DOF */
	short dofsta, dofend, dofmin, dofmax;

	/* ambient occlusion */
	float aodist, aodistfac, aoenergy, aobias;
	short aomode, aosamp, aomix, aocolor;
	float ao_adapt_thresh, ao_adapt_speed_fac;
	float ao_approx_error, ao_approx_correction;
	float ao_indirect_energy, ao_env_energy;
	float env_rotation; /* radians around Z, image environment (background and lighting) */
	short ao_indirect_bounces, ao_pad;
	short ao_samp_method, ao_gather_method, ao_approx_passes;

	/* assorted settings (in the middle of ambient occlusion settings for padding reasons) */
	short flag;

	/* ambient occlusion (contd...) */
	float *aosphere, *aotables;


	struct Ipo *ipo  DNA_DEPRECATED;  /* old animation system, deprecated for 2.5 */
	struct MTex *mtex[18];		/* MAX_MTEX */
	short pr_texture, use_nodes;
	short sky_cube_quality; /* WO_SKY_CUBE_MEDIUM/LOW/HIGH (0 = Medium) */
	short pad;

	/* previews */
	struct PreviewImage *preview;

	/* nodes */
	struct bNodeTree *nodetree;

	/* weather */
	short weather_flag;      /* WO_WEATHER_RAIN, WO_WEATHER_CLOUDS, WO_WEATHER_LENSFLARE (bits) */
	short rain_style;        /* WO_RAIN_STYLE_CLASSIC, WO_RAIN_STYLE_VOLUMETRIC */
	short weather_expand_flag; /* show_expanded_* dos efeitos de weather na UI, reusa os bits WO_WEATHER_* */
	short earthquake_mode;   /* WO_EARTHQUAKE_HORIZONTAL/VERTICAL/BOTH (era weather_pad3; arquivos antigos = 0 = horizontal) */

	float rain_intensity, rain_density, rain_speed, rain_wind, rain_darken, rain_ripple;
	float rain_ripple_distance, rain_ripple_min_up;
	float rain_ripple_normal; /* forca da normal das ondas (era rain_weather_pad; 0 = arquivo antigo = 1.0) */
	float rain_color[3];
	/* respingo nas superficies de cima e aura de riscos na silhueta, ver WO_WEATHER_RAIN_SPLASH/AURA */
	float rain_splash_size, rain_splash_rate, rain_splash_intensity, rain_splash_distance;
	float rain_aura_size, rain_aura_rate, rain_aura_intensity, rain_aura_distance;
	float rain_streak_width; /* largura dos riscos da chuva Classic (1 = original) */
	float rain_lightning_rate; /* raios por minuto no modo automatico, ver WO_WEATHER_RAIN_LIGHTNING */
	char  rain_aura_prop[64]; /* propriedade de jogo que marca os objetos com aura */
	float rain_lightning_intensity, rain_lightning_distance, rain_lightning_width;
	short rain_aura_style; /* WO_RAIN_AURA_STATIC/ANIMATED; ocupa o antigo pad, 0 = Static */
	short weather_sound_mute; /* bits WO_WEATHER_RAIN (loop da chuva) e WO_WEATHER_RAIN_LIGHTNING (trovao) sem som; era rain_aura_pad, 0 = com som */
	/* Ripples e Splash com a mesma lista de ajustes (tamanho/taxa/normal/superficie de cima) */
	float rain_ripple_size, rain_ripple_rate;
	float rain_splash_normal, rain_splash_min_up;
	/* Pocas de agua nas superficies de cima, ver WO_WEATHER_RAIN_PUDDLES */
	float rain_puddle_amount, rain_puddle_size, rain_puddle_darkness;
	float rain_puddle_reflection, rain_puddle_distance, rain_puddle_min_up;

	float cloud_coverage, cloud_scale, cloud_speed;
	float cloud_color[3];
	/* Sky Layers (Ceu em Camadas): nuvens em plano com duas camadas, independentes das Clouds */
	float sky_layer_coverage, sky_layer_scale, sky_layer_speed;
	float sky_layer_color[3];

	/* Volumetric Clouds (RDR2-style, Stage 1 scaffolding): terceiro modo de nuvens,
	 * independente de Clouds e Sky Layers. Stage 1 usa shading achatado reaproveitando o
	 * mesmo FBM; raymarch 3D real fica para a Stage 2. */
	float vcloud_coverage, vcloud_scale, vcloud_speed;
	float vcloud_color[3];
	float vcloud_altitude, vcloud_thickness;
	float vcloud_density, vcloud_detail_scale;
	float vcloud_silver_intensity;
	short vcloud_quality;      /* 0=Low,1=Medium,2=High */
	short vcloud_flag;         /* WO_VCLOUDS_* bits */
	float vcloud_shadow_strength;
	/* Qualidade do Lens Flare e das estrelas Realistic/Constellations: WO_FX_QUALITY_* (era vcloud_pad;
	 * 0 = High, entao arquivos antigos ficam iguais). Mantem o World alinhado em 8 bytes. */
	short flare_quality, star_quality;
	/* Qualidade de Clouds e Sky Layers; os botoes Low/Medium/High do painel so preenchem estes valores */
	short cloud_detail;        /* oitavas do ruido das Clouds, 1-8 (0 = arquivo antigo -> 5) */
	short sky_layer_detail;    /* oitavas do ruido das Sky Layers, 1-8 (0 = arquivo antigo -> 5) */
	float sky_layer_relief;    /* forca do relevo das Sky Layers, 0 desliga (sentinela em sky_layer_detail) */

	int   earthquake_level; /* 0 (off) a 5 (extremo), ver WO_WEATHER_EARTHQUAKE */
	float earthquake_scale;  /* multiplicador da forca do terremoto, 0.1 a 5 (0 = arquivo antigo, tratado como 1) */
	short weather_editor_hide; /* bits WO_WEATHER_* (+ WO_WEATHER_FOG) escondidos so na viewport; era earthquake_pad2, 0 = tudo visivel */
	short sky_layer_flag; /* WO_SKY_LAYERS_*; era weather_editor_pad, 0 = desligado */
	float earthquake_camera; /* tremor da camera ativa, 0 (off) a 2 (era earthquake_pad; arquivos antigos = 0) */

	char  sun_object_name[64]; /* nome do objeto Lamp, resolvido em runtime */
	float flare_scale, flare_intensity;

	/* Atmospheric sky (WO_SKYATMOSPHERIC): own parameters, independent of the sun lamp energy */
	float atmo_intensity;          /* brilho do ceu */
	float atmo_rayleigh_col[3];    /* cor do espalhamento Rayleigh (azul do ceu) */
	float atmo_rayleigh_density;   /* 1 = ar da Terra */
	float atmo_mie_density;        /* neblina/poeira, 1 = Terra */
	float atmo_mie_g;              /* direcao do Mie: brilho em volta do sol */
	float atmo_altitude;           /* altura da camera em metros */

	/* Volumetric Fog: neblina de altura com ruido, iluminada pelo sol e tingida pelas lampadas
	 * Point/Spot proximas; Fog Volumes (objetos com a propriedade de jogo "fog_volume") limitam
	 * a neblina a caixas. vfog_falloff == 0 marca arquivo antigo (readfile.c). */
	float vfog_density, vfog_base, vfog_falloff, vfog_distance;
	float vfog_noise_scale, vfog_noise_amount, vfog_speed, vfog_anisotropy;
	float vfog_color[3], vfog_light_intensity;
	float vfog_sun_intensity, vfog_ambient, vfog_edge, vfog_shaft_intensity;
	short vfog_quality;    /* 0=Low,1=Medium,2=High */
	short vfog_flag;       /* WO_VFOG_* */
	short vfog_max_lights; /* 1-8 lampadas que tingem a neblina */
	short vfog_lod;        /* resolucao do raymarch: 0=Half (padrao),1=Full,2=Quarter */
	/* Mais neblina ao amanhecer (World Property sun_hour) e direcao do vento (graus em Z, forca
	 * vem de rain_wind). vfog_morning_boost == 0 marca arquivo antigo (readfile.c). */
	float vfog_morning_boost, vfog_wind_dir;
	/* Poeira no feixe: pontinhos claros so onde a luz passa (0 = desligado, arquivos antigos). */
	float vfog_dust;
	float env_gain; /* image environment strength - 1 (0 = old files) */
	/* Chuva com velocidade: as gotas vem de encontro a camera quando ela anda (carro, nitro).
	 * rain_velocity 0 desliga; rain_velocity_stretch alonga os riscos com a velocidade;
	 * rain_velocity_max e a velocidade (m/s) em que o efeito chega ao maximo.
	 * rain_shelter_ground: quanto das gotas/poças no chão fica sob um rain_shelter (0 = seco). */
	float rain_velocity, rain_velocity_stretch, rain_velocity_max, rain_shelter_ground;

	/* Rain > Wet Surfaces: while it rains every surface darkens and gets a wet sheen with the
	 * sky reflected, then dries over rain_wet_dry_time seconds after the rain stops.
	 * rain_wet_level/rain_wet_time are runtime (cleared on load). */
	float rain_wet_darkness, rain_wet_gloss, rain_wet_distance, rain_wet_dry_time;
	double rain_wet_time;
	float rain_wet_level;
	short rain_wet_flag; /* WO_RAIN_WET_* */
	/* Smooth Normals: the wet sheen rebuilds the normal from depth, flat per triangle;
	 * these blur it over 0-3 steps (Off/Low/Medium/High) of radius px * rain_wet_smooth_radius,
	 * keeping edges sharper than rain_wet_smooth_angle (radians), up to rain_wet_smooth_distance. */
	short rain_wet_smooth_steps;
	float rain_wet_smooth_radius, rain_wet_smooth_angle, rain_wet_smooth_distance;
	float rain_wet_smooth_strength; /* 0 = flat normal .. 1 = fully smoothed */

	ListBase gpumaterial;		/* runtime */

	/* game engine: properties shared by all objects through the World ("World Properties") */
	ListBase prop;

	/* game engine: World Sound modules (WorldSoundModule) */
	ListBase sound_modules;
	int active_sound_module;
	int sound_flag;            /* reserved; its presence marks files that already got the Effects module */
} World;

/* **************** WORLD ********************* */

/* WorldSoundModule.type */
#define WO_SOUND_MODULE_MUSIC   0  /* one track at a time, crossfade, playlist */
#define WO_SOUND_MODULE_AMBIENT 1  /* looping layers playing together */
#define WO_SOUND_MODULE_EFFECTS 2  /* one-shots: every play is a new voice, nothing is cut */

/* WorldSoundEntry.event: what makes the engine play the sound. Sounds with the same event are
 * variations, one is picked at random (never the last one twice in a row). */
#define WO_SOUND_EVENT_NONE              0
#define WO_SOUND_EVENT_EXPLOSION_TINY    1  /* Explosive detonating, by Particle Explosion size */
#define WO_SOUND_EVENT_EXPLOSION_SMALL   2
#define WO_SOUND_EVENT_EXPLOSION_MEDIUM  3
#define WO_SOUND_EVENT_EXPLOSION_LARGE   4
#define WO_SOUND_EVENT_EXPLOSION_HUGE    5
#define WO_SOUND_EVENT_DESTRUCTION_TINY  6  /* Destruction breaking, by Break Effect size */
#define WO_SOUND_EVENT_DESTRUCTION_SMALL 7
#define WO_SOUND_EVENT_DESTRUCTION_MEDIUM 8
#define WO_SOUND_EVENT_DESTRUCTION_LARGE 9
#define WO_SOUND_EVENT_DESTRUCTION_HUGE  10
#define WO_SOUND_EVENT_RAIN              11 /* loops while World > Rain is on */
#define WO_SOUND_EVENT_THUNDER           12 /* each lightning strike */

/* WorldSoundModule.flag */
#define WO_SOUND_AUTOPLAY       (1 << 0)  /* starts playing when the module is loaded */
#define WO_SOUND_SHUFFLE        (1 << 1)  /* music: random track order */
#define WO_SOUND_LOOP           (1 << 2)  /* music: starts over after the last track */
#define WO_SOUND_MUTE           (1 << 3)
#define WO_SOUND_EXPANDED       (1 << 4)  /* UI: module (or WorldSoundEntry.flag: sound) open in the World Sound tab */
#define WO_SOUND_USE_REVERB     (1 << 5)  /* gets the echo of the Reverb Area the camera is in */

/* skytype */
#define WO_SKYBLEND             (1 << 0)
#define WO_SKYREAL              (1 << 1)
#define WO_SKYPAPER             (1 << 2)
#define WO_SKYATMOSPHERIC       (1 << 3)
#define WO_SKYATMOSPHERIC_STARS (1 << 4) // Draw stars
#define WO_SKY_MOON_PRECOMPUTED (1 << 7) /* Reuse the visual moon's surface texture. */
#define WO_SKY_NO_CUBE          (1 << 8) /* Game: sky light computed per pixel instead of read from the cached cube. */

/* star_style */
#define WO_STARS_SIMPLE         0
#define WO_STARS_REALISTIC      1
#define WO_STARS_CONSTELLATIONS 2

/* flare_quality / star_quality */
#define WO_FX_QUALITY_HIGH   0
#define WO_FX_QUALITY_MEDIUM 1
#define WO_FX_QUALITY_LOW    2

/* sky_cube_quality */
#define WO_SKY_CUBE_MEDIUM      0
#define WO_SKY_CUBE_LOW         1
#define WO_SKY_CUBE_HIGH        2

/* sky_quality: passos do raymarch do ceu Atmospheric (Auto = Low na Web/Android) */
#define WO_SKY_QUALITY_AUTO     0
#define WO_SKY_QUALITY_HIGH     1
#define WO_SKY_QUALITY_LOW      2
#define WO_SKY_QUALITY_VERY_LOW 3

/* aurora_flag / aurora_colors */
#define WO_AURORA_ENABLE        (1 << 0)
#define WO_AURORA_GREEN         0
#define WO_AURORA_CLASSIC       1
#define WO_AURORA_RAINBOW       2
/* while render: */
#define WO_SKYTEX               (1 << 5)
#define WO_ZENUP                (1 << 6)

/* mode */
#define WO_MIST                (1 << 0)
//#define WO_STARS               (1 << 1) /* deprecated */
/*#define WO_DOF                 (1 << 2) */
#define WO_ACTIVITY_CULLING    (1 << 3)
#define WO_ENV_LIGHT          (1 << 4)
#define WO_DBVT_CULLING       (1 << 5)
#define WO_MIST_FIXED_COLOR   (1 << 8) /* Game: mist color does not follow the horizon color (0 = it does). */
#define WO_AMB_OCC            (1 << 6)
#define WO_INDIRECT_LIGHT     (1 << 7)

/* weather_flag */
#define WO_WEATHER_RAIN            (1 << 0)
#define WO_WEATHER_CLOUDS          (1 << 1)

/* World.sky_layer_flag */
#define WO_SKY_LAYERS_ENABLE       (1 << 0)
#define WO_SKY_LAYERS_EXPANDED     (1 << 1)
#define WO_SKY_LAYERS_EDITOR_HIDE  (1 << 2)
#define WO_WEATHER_LENSFLARE       (1 << 2)
#define WO_WEATHER_RAIN_DROPLETS   (1 << 3)
#define WO_WEATHER_RAIN_RIPPLE     (1 << 4)
#define WO_WEATHER_EARTHQUAKE      (1 << 5)
#define WO_WEATHER_RAIN_SPLASH     (1 << 6)
#define WO_WEATHER_RAIN_AURA       (1 << 7)

/* rain_aura_style */
#define WO_RAIN_AURA_STATIC   0
#define WO_RAIN_AURA_ANIMATED 1
#define WO_WEATHER_RAIN_LIGHTNING  (1 << 8)
/* So em weather_expand_flag/weather_editor_hide: o Fog continua sendo World.mode & WO_MIST. */
#define WO_WEATHER_FOG             (1 << 9)
/* Lightning: alguns raios correm na horizontal (nuvem a nuvem), nao so para baixo */
#define WO_WEATHER_RAIN_LIGHTNING_SIDE (1 << 10)
/* Pocas de agua no chao (Rain > Puddles) */
#define WO_WEATHER_RAIN_PUDDLES    (1 << 11)
/* Pocas refletem a cena por screen-space (SSR) antes de cair no ceu */
#define WO_WEATHER_RAIN_PUDDLE_SSR (1 << 12)
/* Ripples so dentro da agua das pocas (liga as Pocas junto) */
#define WO_WEATHER_RAIN_RIPPLE_PUDDLE (1 << 13)
/* Splash so dentro da agua das pocas (liga as Pocas junto) */
#define WO_WEATHER_RAIN_SPLASH_PUDDLE (1 << 14)
/* Volumetric Clouds (3o modo de nuvens): bits 0-14 de weather_flag ja estavam ocupados
 * (checado lendo todo o bloco acima), unico bit livre em short e o 15. */
#define WO_WEATHER_VOLUMETRIC_CLOUDS  (1 << 15)

/* World.rain_wet_flag */
#define WO_RAIN_WET_ENABLE    (1 << 0)
#define WO_RAIN_WET_EXPANDED  (1 << 1)

/* World.vcloud_flag */
#define WO_VCLOUDS_ENABLE          (1 << 0)
#define WO_VCLOUDS_EXPANDED        (1 << 1)
#define WO_VCLOUDS_EDITOR_HIDE     (1 << 2)
#define WO_VCLOUDS_SHADOW_ENABLE   (1 << 3)

/* World.vfog_flag */
#define WO_VFOG_ENABLE        (1 << 0)
#define WO_VFOG_EXPANDED      (1 << 1)
#define WO_VFOG_EDITOR_HIDE   (1 << 2)
#define WO_VFOG_LAMPS         (1 << 3)
#define WO_VFOG_SHAFTS        (1 << 4)
#define WO_VFOG_VOLUMES_ONLY  (1 << 5)
#define WO_VFOG_WIND          (1 << 6)
#define WO_VFOG_TIME_OF_DAY   (1 << 7)
#define WO_VFOG_SUN_SHAFTS    (1 << 8)
#define WO_VFOG_LAYER         (1 << 9)  /* camada densa ate vfog_base, topo ondulado (enche vales) */
#define WO_VFOG_REACH_CLOUDS  (1 << 10) /* bruma fina subindo ate a base das nuvens */

/* earthquake_mode */
#define WO_EARTHQUAKE_HORIZONTAL   0
#define WO_EARTHQUAKE_VERTICAL     1
#define WO_EARTHQUAKE_BOTH         2

/* rain_style */
#define WO_RAIN_STYLE_CLASSIC      0
#define WO_RAIN_STYLE_VOLUMETRIC   1

/* aomix */
enum {
	WO_AOADD    = 0,
#ifdef DNA_DEPRECATED
	WO_AOSUB    = 1,  /* deprecated */
	WO_AOADDSUB = 2,  /* deprecated */
#endif
	WO_AOMUL    = 3,
};

/* ao_samp_method - methods for sampling the AO hemi */
#define WO_AOSAMP_CONSTANT			0
#define WO_AOSAMP_HALTON			1
#define WO_AOSAMP_HAMMERSLEY		2

/* aomode (use distances & random sampling modes) */
#define WO_AODIST       (1 << 0)
#define WO_AORNDSMP     (1 << 1)
#define WO_AOCACHE      (1 << 2)

/* aocolor */
#define WO_AOPLAIN	0
#define WO_AOSKYCOL	1
#define WO_AOSKYTEX	2

/* ao_gather_method */
#define WO_AOGATHER_RAYTRACE	0
#define WO_AOGATHER_APPROX		1

/* texco (also in DNA_material_types.h) */
#define TEXCO_ANGMAP      (1 << 6)
#define TEXCO_H_SPHEREMAP (1 << 8)
#define TEXCO_H_TUBEMAP   (1 << 10)
#define TEXCO_EQUIRECTMAP (1 << 11)

/* mapto */
#define WOMAP_BLEND     (1 << 0)
#define WOMAP_HORIZ     (1 << 1)
#define WOMAP_ZENUP     (1 << 2)
#define WOMAP_ZENDOWN   (1 << 3)
// #define WOMAP_MIST   (1 << 4) /* Deprecated */

/* flag */
#define WO_DS_EXPAND	(1<<0)
	/* NOTE: this must have the same value as MA_DS_SHOW_TEXS,
	 * otherwise anim-editors will not read correctly
	 */
#define WO_DS_SHOW_TEXS	(1<<2)

#endif
