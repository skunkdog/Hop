#ifndef CONFIG_H
#define CONFIG_H

#define WINDOW_WIDTH  1280
#define WINDOW_HEIGHT 720

#define FIXED_DT     (1.0 / 60.0)
#define MAX_FRAME_DT 0.25
#define MAX_STEPS    8

#define CAMERA_FOV   60.0f
#define CAMERA_NEAR  0.05f
#define CAMERA_FAR   200.0f
/* Hard bounds on the vertical FOV in radians (~20..120 degrees). */
#define CAMERA_FOV_MIN_RAD 0.349f
#define CAMERA_FOV_MAX_RAD 2.094f
#define FOV_LERP_SPEED 8.0f
#define MOUSE_SENS   0.0025f
/* Controller: digital movement parity with keyboard, analog camera look. */
#define PAD_STICK_DEADZONE    0.25f
#define PAD_TRIGGER_THRESHOLD 0.35f
#define PAD_LOOK_SPEED        900.0f /* virtual mouse pixels per second */
#define PAD_LOOK_Y_SCALE      0.72f
#define PITCH_LIMIT  1.55f
#define THIRD_PITCH_MIN (-1.10f)
#define THIRD_PITCH_MAX 0.20f

#define PLAYER_RADIUS 0.4f
#define PLAYER_HEIGHT 1.4f
#define GRAVITY       26.0f
#define TERMINAL_VEL  (-40.0f)
#define JUMP_SPEED    8.5f
#define JUMP_CUT_MULT 0.5f
#define RUN_SPEED     6.5f

#define GROUND_ACCEL  11.5f
#define AIR_ACCEL     2.5f
#define COYOTE_TIME   0.05f
#define JUMP_BUFFER   0.1f
#define JUMP_SUSTAIN_TIME 0.15f
#define JUMP_SUSTAIN_IMPULSE 1.2f
#define AIR_DAMP 6.0f
#define SLIDE_MAX_ANGLE 0.7f
#define SLIDE_FRICTION 0.1f
#define SLIDE_GRAVITY_SCALE 0.3f

#define CAM_DISTANCE      4.8f
#define CAM_TARGET_HEIGHT 2.2f
#define CAM_SMOOTH        10.0f
/* Third-person camera collision: keep the camera out of level geometry. */
#define CAM_COLLIDE_PAD     0.30f
#define CAM_MIN_DIST        0.90f
#define CAM_ZOOM_IN_SPEED  22.0f
#define CAM_ZOOM_OUT_SPEED  5.0f

#define SPAWN_X 0.0f
#define SPAWN_Y 1.0f
#define SPAWN_Z 6.0f
#define RESPAWN_Y -20.0f

/* Battlefield 3D map spawns: player on the right slab, bots on the left. */
#define BATTLEFIELD_PLAYER_SPAWN_X 5.6f
#define BATTLEFIELD_PLAYER_SPAWN_Y 2.2f
#define BATTLEFIELD_PLAYER_SPAWN_Z 0.0f
#define BATTLEFIELD_PLAYER_FACING (-1.57079632679f)
#define BATTLEFIELD_BOT_SPAWN_X (-6.3f)
#define BATTLEFIELD_BOT_SPAWN_Y 2.2f
#define BATTLEFIELD_BOT_SPAWN_Z 0.9f
#define BATTLEFIELD_BOT_FACING 1.57079632679f
#define BATTLEFIELD_BOT_SPACING_X 1.4f
#define BATTLEFIELD_BOT_SPACING_Z 0.6f

#define SHADER_DIR "assets/shaders"
#define PLAYER_MODEL "assets/models/player.glb"
#define PLAYER_MODEL_SCALE 1.0f
/* The bundled model faces +Z, which is also our facing-angle convention. */
#define PLAYER_MODEL_YAW_OFFSET 0.0f
#define PLAYER_MODEL_Y_OFFSET 0.0f
#define PLAYER_MODEL_ROT_X 0.0f
#define PLAYER_MODEL_ROT_Y 0.0f
#define PLAYER_MODEL_ROT_Z 0.0f

/* Super Mario 64-style opening: letter card -> camera tour -> title logo. */
#define INTRO_LETTER_TIME      6.5f
#define INTRO_TOUR_TIME        9.0f
#define INTRO_TYPE_SPEED       44.0f
#define INTRO_FADE_TIME        0.55f
#define INTRO_STARS            64
#define INTRO_CAM_START_ANGLE  0.65f
#define INTRO_CAM_SPEED        0.34f
#define INTRO_CAM_RADIUS_MULT  1.08f
#define INTRO_CAM_MIN_RADIUS   9.0f
#define INTRO_CAM_FOV          1.10f
#define INTRO_LOGO_TIME        0.9f

/* Old monitor / CRT post effect (Options menu toggles it). */
#define CRT_SCENE_SAMPLES       4
#define CRT_SCANLINE_COUNT      260.0f
#define CRT_SCANLINE_STRENGTH   0.26f
#define CRT_CURVATURE_MIN       0.0f
#define CRT_CURVATURE_MAX       0.12f
#define CRT_CURVATURE_STEP      0.01f
#define CRT_CURVATURE_DEFAULT   0.055f
#define CRT_VIGNETTE_STRENGTH   0.28f
#define CRT_ABERRATION          0.0009f
#define CRT_NOISE_STRENGTH      0.018f
#define CRT_FLICKER_STRENGTH    0.012f
#define CRT_FLICKER_SPEED       37.0f
#define CRT_TINT_R              1.02f
#define CRT_TINT_G              1.00f
#define CRT_TINT_B              0.94f

/* Clip name preferences (substring, case-insensitive). Missing clips fall back. */
#define PLAYER_ANIM_IDLE_NAME "Idle head center"
#define PLAYER_ANIM_IDLE_FALLBACK "A pose"
#define PLAYER_ANIM_IDLE_LEFT_NAME "Idle head left"
#define PLAYER_ANIM_IDLE_RIGHT_NAME "Idle head right"
#define IDLE_LOOK_SLOT_TIME 2.5f
#define IDLE_LOOK_CLIP_EPS 0.02f
#define PLAYER_ANIM_RUN_NAME "Running"
#define PLAYER_ANIM_WALK_NAME "Walking"
#define PLAYER_ANIM_JUMP_NAME "General fall"
#define PLAYER_ANIM_LEDGE_GRAB_NAME "Fast ledge grab"
#define PLAYER_ANIM_LEDGE_IDLE_NAME "Idle on ledge"
#define PLAYER_ANIM_LEDGE_CLIMB_NAME "Slow ledge climb up"
#define PLAYER_ANIM_PUNCH1_NAME "First punch fast"
#define PLAYER_ANIM_PUNCH1_FALLBACK "First punch"
#define PLAYER_ANIM_PUNCH2_NAME "Second punch fast"
#define PLAYER_ANIM_PUNCH2_FALLBACK "Second punch"
#define PLAYER_ANIM_PUNCH3_NAME "Ground kick"
#define PLAYER_ANIM_PUNCH3_FALLBACK "Second punch fast"
#define PLAYER_ANIM_GRAB_STARTUP_NAME "Grab"
#define PLAYER_ANIM_GRAB_STARTUP_FALLBACK "First punch fast"
#define PLAYER_ANIM_GRAB_HOLD_NAME "Grab hold"
#define PLAYER_ANIM_GRAB_HOLD_FALLBACK "Grab"
#define PLAYER_ANIM_GRAB_THROW_NAME "Throw"
#define PLAYER_ANIM_GRAB_THROW_FALLBACK "Second punch fast"

#define PLAYER_ANIM_IDLE_SPEED 1.0f
#define PLAYER_ANIM_RUN_SPEED  2.4f
#define PLAYER_ANIM_MAX_RATE   4.0f
#define PLAYER_START_FACING 3.14159265359f

/* Ledge grab/climb (tuned for PLAYER_HEIGHT 1.4). */
#define LEDGE_GRAB_MIN_NORM_Y 0.55f /* hand window, as fraction of player height */
#define LEDGE_GRAB_MAX_NORM_Y 1.05f
#define LEDGE_GRAB_REACH 0.35f      /* how close (horiz) player must be to box side */
#define LEDGE_GRAB_MIN_VY (-18.0f)  /* don't grab when falling too fast */
#define LEDGE_GRAB_MAX_VY 5.0f
#define LEDGE_HANG_Y_OFFSET 0.1f   /* player.pos.y = ledge_top - height*offset (hands at ledge top) */
#define LEDGE_HANG_WALL_DIST 0.05f  /* extra gap from wall when hanging */
#define LEDGE_CLIMB_TIME 0.45f

/* Step-up (walk over small bumps/slopes without jumping) */
#define STEP_UP_MAX 0.2f
#define LEDGE_CLIMB_FORWARD 0.45f
#define LEDGE_GRAB_COOLDOWN 0.20f

/* HUD */
#define MOVE_BAR_SLOTS 4
#define UI_SCALE 1.15f

/* Headless runs without --frames stop after this many steps instead of
 * spinning forever with no window to close. */
#define HEADLESS_DEFAULT_FRAMES 600

/* Match defaults / shared bounds */
#define SMASH_PCT_START 0.0f
#define SMASH_PCT_MAX 999.0f
#define KB_BASE 12.0f
#define KB_PCT_SCALE 0.30f
#define KB_UP_BASE 2.0f
#define KB_UP_SCALE 0.012f
#define KB_MAX_SPEED 65.0f
#define RING_OUT_Y -8.0f
#define RING_OUT_X 24.0f
#define RING_OUT_Z 24.0f

/* Melee-style combat: hitlag, hitstun, DI, tech, shield, dodge, staling */
#define COMBAT_KB_TO_SPEED 0.20f
#define COMBAT_HITSTUN_SCALE 0.42f
#define COMBAT_HITSTUN_MAX 2.8f
#define COMBAT_HITLAG_BASE 0.035f
#define COMBAT_HITLAG_PER_DMG 0.007f
#define COMBAT_HITLAG_MAX 0.24f
#define COMBAT_KBG_BASE 55.0f
#define COMBAT_KBG_PER_DAMAGE 2.0f
#define COMBAT_KBG_MAX 140.0f
#define COMBAT_LAUNCH_HORIZ_REF 6.0f
#define COMBAT_DI_STRENGTH 0.55f
#define COMBAT_GROUND_FRICTION 9.0f
#define COMBAT_SHIELD_FRICTION 14.0f
#define COMBAT_STALE_SLOTS 9
#define COMBAT_STALE_DMG_STEP 0.06f
#define COMBAT_STALE_DMG_MIN 0.55f
#define COMBAT_STALE_KB_STEP 0.045f
#define COMBAT_STALE_KB_MIN 0.65f

/* Shield */
#define SHIELD_MAX_HEALTH 36.0f
#define SHIELD_DRAIN_RATE 8.0f
#define SHIELD_REGEN_RATE 5.0f
#define SHIELD_REGEN_DELAY 1.0f
#define SHIELD_DAMAGE_MULT 1.60f
#define SHIELD_STUN_BASE 0.08f
#define SHIELD_STUN_PER_DMG 0.022f
#define SHIELD_STUN_MAX 0.60f
#define SHIELD_PUSHBACK_BASE 1.2f
#define SHIELD_PUSHBACK_PER_DMG 0.16f
#define SHIELD_POWERSHIELD_WINDOW 0.07f
#define SHIELD_POWERSHIELD_STUN 0.05f
#define SHIELD_BREAK_STUN 2.4f
#define SHIELD_BREAK_POP 7.5f
#define SHIELD_SIZE_MIN 0.45f
#define SHIELD_ARC_DEG 75.0f
#define SHIELD_DROP_LAG 0.08f

/* Dodges / wavedash */
#define DODGE_ROLL_TIME 0.40f
#define DODGE_ROLL_SPEED 14.0f
#define DODGE_ROLL_INTANGIBLE 0.22f
#define DODGE_ROLL_COOLDOWN 0.75f
#define DODGE_SPOT_TIME 0.34f
#define DODGE_SPOT_INTANGIBLE 0.18f
#define DODGE_SPOT_COOLDOWN 0.55f
#define DODGE_AIR_TIME 0.40f
#define DODGE_AIR_INTANGIBLE 0.22f
#define DODGE_AIR_SPEED 10.0f
#define DODGE_AIR_COOLDOWN 0.60f
#define DODGE_LANDING_LAG 0.12f
#define WAVEDASH_SPEED 12.5f
#define WAVEDASH_TIME 0.20f
#define WAVEDASH_MIN_SPEED 3.0f

/* L-cancel / tech */
#define L_CANCEL_WINDOW 0.18f
#define L_CANCEL_LANDING_LAG 0.06f
#define AIR_ATTACK_LANDING_LAG 0.22f
#define TECH_WINDOW 0.14f
#define TECH_INTANGIBLE_TIME 0.20f
#define TECH_WALL_PUSH 5.0f
#define TECH_LOCKOUT 0.30f
#define LEDGE_INVINCIBLE_TIME 0.38f

/* Grab / throw (C + LMB) */
#define GRAB_RANGE 1.15f
#define GRAB_RADIUS 0.65f
#define GRAB_STARTUP 0.10f
#define GRAB_WHIFF_RECOVERY 0.28f
#define GRAB_COOLDOWN 0.50f
#define GRAB_HOLD_TIME 0.70f
#define GRAB_IMMUNITY 0.35f
#define GRAB_THROW_DAMAGE 8.0f
#define GRAB_THROW_KB 5.0f
#define GRAB_THROW_UPWARD 1.4f
#define GRAB_THROW_UP_UPWARD 12.0f
#define GRAB_THROW_DOWN_UPWARD 0.25f
#define GRAB_MOVE_ID 6
#define GRAB_THROW_ANIM_TIME 0.28f

/* Stocks / respawn (Smash-style within each round) */
#define HOP_STOCKS_DEFAULT 3
#define HOP_STOCKS_MAX 9
#define HOP_RESPAWN_INVULN 2.0f
#define HOP_RESPAWN_FLASH_PERIOD 0.10f

/* Combat feel FX (visual only) */
#define HOP_HITSPARK_MAX 96
#define HOP_HITSPARK_LIFE 0.28f
#define HOP_HITSPARK_SPEED 5.5f
#define HOP_HITSPARK_GRAVITY 10.0f
#define HOP_HITSPARK_SIZE 0.08f
#define HOP_HITSPARK_HIT_COUNT 8
#define HOP_HITSPARK_KO_COUNT 18
#define HOP_SHAKE_HIT_BASE 0.035f
#define HOP_SHAKE_HIT_PER_DAMAGE 0.0015f
#define HOP_SHAKE_KO 0.22f
#define HOP_SHAKE_MAX 0.35f
#define HOP_SHAKE_DECAY 14.0f
#define HOP_KO_ZOOM_AMOUNT 1.8f
#define HOP_KO_ZOOM_DECAY 8.0f
#define HOP_RESPAWN_FX_TIME 0.45f
#define HOP_RESPAWN_FX_RADIUS 1.2f
#define GRAB_HIT_FLASH_TIME 0.15f

/* Original roster stats */
#define ROOK_WEIGHT 1.00f
#define ROOK_SPEED 1.00f
#define ROOK_GRAVITY 1.00f
#define ROOK_JUMP 1.00f
#define ROOK_SCALE 1.00f
#define ROOK_PREFERRED_RANGE 3.8f

#define VESPER_WEIGHT 0.78f
#define VESPER_SPEED 1.22f
#define VESPER_GRAVITY 1.22f
#define VESPER_JUMP 1.00f
#define VESPER_SCALE 1.00f
#define VESPER_PREFERRED_RANGE 2.2f

#define KESTREL_WEIGHT 0.95f
#define KESTREL_SPEED 0.95f
#define KESTREL_GRAVITY 1.00f
#define KESTREL_JUMP 1.00f
#define KESTREL_SCALE 1.00f
#define KESTREL_PREFERRED_RANGE 3.0f

#define BOULDER_WEIGHT 1.38f
#define BOULDER_SPEED 0.72f
#define BOULDER_GRAVITY 1.00f
#define BOULDER_JUMP 0.88f
#define BOULDER_SCALE 1.12f
#define BOULDER_PREFERRED_RANGE 2.6f

/* Rook moves: 3-hit jab, strong palm, bouncing orb, rising spin */
#define ROOK_JAB1_STARTUP 0.05f
#define ROOK_JAB1_ACTIVE 0.07f
#define ROOK_JAB1_RECOVERY 0.12f
#define ROOK_JAB1_DAMAGE 4.0f
#define ROOK_JAB1_KB 5.0f
#define ROOK_JAB1_UPWARD 1.2f
#define ROOK_JAB1_RANGE 1.05f
#define ROOK_JAB1_RADIUS 0.65f
#define ROOK_JAB1_ID 10
#define ROOK_JAB2_STARTUP 0.05f
#define ROOK_JAB2_ACTIVE 0.07f
#define ROOK_JAB2_RECOVERY 0.13f
#define ROOK_JAB2_DAMAGE 4.0f
#define ROOK_JAB2_KB 5.5f
#define ROOK_JAB2_UPWARD 1.3f
#define ROOK_JAB2_RANGE 1.10f
#define ROOK_JAB2_RADIUS 0.65f
#define ROOK_JAB2_ID 11
#define ROOK_JAB3_STARTUP 0.08f
#define ROOK_JAB3_ACTIVE 0.09f
#define ROOK_JAB3_RECOVERY 0.20f
#define ROOK_JAB3_DAMAGE 7.0f
#define ROOK_JAB3_KB 9.0f
#define ROOK_JAB3_UPWARD 2.0f
#define ROOK_JAB3_RANGE 1.25f
#define ROOK_JAB3_RADIUS 0.72f
#define ROOK_JAB3_ID 12
#define ROOK_NORMAL_COOLDOWN 0.10f
#define ROOK_NORMAL_COMBO_WINDOW 0.50f
#define ROOK_STRONG_STARTUP 0.10f
#define ROOK_STRONG_ACTIVE 0.10f
#define ROOK_STRONG_RECOVERY 0.24f
#define ROOK_STRONG_DAMAGE 13.0f
#define ROOK_STRONG_KB 12.0f
#define ROOK_STRONG_UPWARD 3.2f
#define ROOK_STRONG_RANGE 1.30f
#define ROOK_STRONG_RADIUS 0.80f
#define ROOK_STRONG_COOLDOWN 0.45f
#define ROOK_STRONG_ID 13
#define ROOK_SPECIAL_STARTUP 0.14f
#define ROOK_SPECIAL_ACTIVE 0.04f
#define ROOK_SPECIAL_RECOVERY 0.22f
#define ROOK_SPECIAL_DAMAGE 8.0f
#define ROOK_SPECIAL_KB 7.0f
#define ROOK_SPECIAL_UPWARD 2.0f
#define ROOK_SPECIAL_COOLDOWN 1.10f
#define ROOK_SPECIAL_ID 14
#define ROOK_ORB_SPEED 13.0f
#define ROOK_ORB_RADIUS 0.28f
#define ROOK_ORB_LIFE 2.6f
#define ROOK_ORB_BOUNCES 3
#define ROOK_ORB_GRAVITY 12.0f
#define ROOK_ORB_BOUNCE_DAMP 0.90f
#define ROOK_RECOVERY_STARTUP 0.04f
#define ROOK_RECOVERY_ACTIVE 0.26f
#define ROOK_RECOVERY_RECOVERY 0.18f
#define ROOK_RECOVERY_DAMAGE 6.0f
#define ROOK_RECOVERY_KB 7.0f
#define ROOK_RECOVERY_UPWARD 3.5f
#define ROOK_RECOVERY_RADIUS 1.70f
#define ROOK_RECOVERY_COOLDOWN 1.60f
#define ROOK_RECOVERY_RISE 11.5f
#define ROOK_RECOVERY_LIFT 0.26f
#define ROOK_RECOVERY_DRIFT 5.0f
#define ROOK_RECOVERY_DRIFT_TIME 0.32f
#define ROOK_RECOVERY_ID 15

/* Vesper moves: fast jab, dash kick, quick bolt, steerable up-dash */
#define VESPER_JAB1_STARTUP 0.035f
#define VESPER_JAB1_ACTIVE 0.05f
#define VESPER_JAB1_RECOVERY 0.09f
#define VESPER_JAB1_DAMAGE 3.0f
#define VESPER_JAB1_KB 4.0f
#define VESPER_JAB1_UPWARD 1.0f
#define VESPER_JAB1_RANGE 0.95f
#define VESPER_JAB1_RADIUS 0.55f
#define VESPER_JAB1_ID 20
#define VESPER_NORMAL_COOLDOWN 0.08f
#define VESPER_STRONG_STARTUP 0.07f
#define VESPER_STRONG_ACTIVE 0.14f
#define VESPER_STRONG_RECOVERY 0.20f
#define VESPER_STRONG_DAMAGE 10.0f
#define VESPER_STRONG_KB 11.0f
#define VESPER_STRONG_UPWARD 2.8f
#define VESPER_STRONG_RANGE 1.00f
#define VESPER_STRONG_RADIUS 0.65f
#define VESPER_STRONG_COOLDOWN 0.55f
#define VESPER_STRONG_DASH_SPEED 15.0f
#define VESPER_STRONG_DASH_TIME 0.19f
#define VESPER_STRONG_ID 21
#define VESPER_SPECIAL_STARTUP 0.09f
#define VESPER_SPECIAL_ACTIVE 0.03f
#define VESPER_SPECIAL_RECOVERY 0.16f
#define VESPER_SPECIAL_DAMAGE 6.0f
#define VESPER_SPECIAL_KB 6.5f
#define VESPER_SPECIAL_UPWARD 1.8f
#define VESPER_SPECIAL_COOLDOWN 0.55f
#define VESPER_SPECIAL_ID 22
#define VESPER_BOLT_SPEED 23.0f
#define VESPER_BOLT_RADIUS 0.16f
#define VESPER_BOLT_LIFE 1.5f
#define VESPER_RECOVERY_STARTUP 0.03f
#define VESPER_RECOVERY_ACTIVE 0.22f
#define VESPER_RECOVERY_RECOVERY 0.14f
#define VESPER_RECOVERY_DAMAGE 7.0f
#define VESPER_RECOVERY_KB 8.0f
#define VESPER_RECOVERY_UPWARD 3.0f
#define VESPER_RECOVERY_RADIUS 1.30f
#define VESPER_RECOVERY_COOLDOWN 1.50f
#define VESPER_RECOVERY_RISE 13.0f
#define VESPER_RECOVERY_LIFT 0.20f
#define VESPER_RECOVERY_DRIFT 10.0f
#define VESPER_RECOVERY_DRIFT_TIME 0.26f
#define VESPER_RECOVERY_ID 23

/* Kestrel moves: 3-hit arc with tip sweetspot, lunge thrust, counter, rising slash */
#define KESTREL_ARC1_STARTUP 0.08f
#define KESTREL_ARC1_ACTIVE 0.10f
#define KESTREL_ARC1_RECOVERY 0.16f
#define KESTREL_ARC1_DAMAGE 5.0f
#define KESTREL_ARC1_KB 5.0f
#define KESTREL_ARC1_UPWARD 1.3f
#define KESTREL_ARC1_RANGE 1.85f
#define KESTREL_ARC1_RADIUS 0.55f
#define KESTREL_ARC1_SWEET_RANGE 1.75f
#define KESTREL_ARC1_SWEET_DAMAGE 7.0f
#define KESTREL_ARC1_SWEET_KB 7.5f
#define KESTREL_ARC1_SWEET_UPWARD 2.0f
#define KESTREL_ARC1_ID 30
#define KESTREL_ARC2_STARTUP 0.08f
#define KESTREL_ARC2_ACTIVE 0.10f
#define KESTREL_ARC2_RECOVERY 0.17f
#define KESTREL_ARC2_DAMAGE 5.5f
#define KESTREL_ARC2_KB 5.5f
#define KESTREL_ARC2_UPWARD 1.4f
#define KESTREL_ARC2_RANGE 1.85f
#define KESTREL_ARC2_RADIUS 0.55f
#define KESTREL_ARC2_SWEET_RANGE 1.75f
#define KESTREL_ARC2_SWEET_DAMAGE 8.0f
#define KESTREL_ARC2_SWEET_KB 8.0f
#define KESTREL_ARC2_SWEET_UPWARD 2.1f
#define KESTREL_ARC2_ID 31
#define KESTREL_ARC3_STARTUP 0.11f
#define KESTREL_ARC3_ACTIVE 0.12f
#define KESTREL_ARC3_RECOVERY 0.24f
#define KESTREL_ARC3_DAMAGE 8.0f
#define KESTREL_ARC3_KB 9.0f
#define KESTREL_ARC3_UPWARD 2.2f
#define KESTREL_ARC3_RANGE 1.95f
#define KESTREL_ARC3_RADIUS 0.58f
#define KESTREL_ARC3_SWEET_RANGE 1.80f
#define KESTREL_ARC3_SWEET_DAMAGE 11.0f
#define KESTREL_ARC3_SWEET_KB 12.0f
#define KESTREL_ARC3_SWEET_UPWARD 3.2f
#define KESTREL_ARC3_ID 32
#define KESTREL_NORMAL_COOLDOWN 0.10f
#define KESTREL_NORMAL_COMBO_WINDOW 0.55f
#define KESTREL_STRONG_STARTUP 0.11f
#define KESTREL_STRONG_ACTIVE 0.14f
#define KESTREL_STRONG_RECOVERY 0.25f
#define KESTREL_STRONG_DAMAGE 12.0f
#define KESTREL_STRONG_KB 12.5f
#define KESTREL_STRONG_UPWARD 2.8f
#define KESTREL_STRONG_RANGE 2.10f
#define KESTREL_STRONG_RADIUS 0.50f
#define KESTREL_STRONG_SWEET_RANGE 2.00f
#define KESTREL_STRONG_SWEET_DAMAGE 15.0f
#define KESTREL_STRONG_SWEET_KB 15.0f
#define KESTREL_STRONG_SWEET_UPWARD 3.2f
#define KESTREL_STRONG_COOLDOWN 0.65f
#define KESTREL_STRONG_DASH_SPEED 13.0f
#define KESTREL_STRONG_DASH_TIME 0.21f
#define KESTREL_STRONG_ID 33
#define KESTREL_COUNTER_STARTUP 0.04f
#define KESTREL_COUNTER_ACTIVE 0.34f
#define KESTREL_COUNTER_RECOVERY 0.22f
#define KESTREL_COUNTER_DAMAGE 11.0f
#define KESTREL_COUNTER_KB 12.0f
#define KESTREL_COUNTER_UPWARD 3.0f
#define KESTREL_COUNTER_COOLDOWN 1.00f
#define KESTREL_COUNTER_ID 34
#define KESTREL_RECOVERY_STARTUP 0.05f
#define KESTREL_RECOVERY_ACTIVE 0.20f
#define KESTREL_RECOVERY_RECOVERY 0.16f
#define KESTREL_RECOVERY_DAMAGE 7.0f
#define KESTREL_RECOVERY_KB 7.5f
#define KESTREL_RECOVERY_UPWARD 3.2f
#define KESTREL_RECOVERY_RADIUS 1.60f
#define KESTREL_RECOVERY_COOLDOWN 1.60f
#define KESTREL_RECOVERY_RISE 12.0f
#define KESTREL_RECOVERY_LIFT 0.22f
#define KESTREL_RECOVERY_DRIFT 6.0f
#define KESTREL_RECOVERY_DRIFT_TIME 0.30f
#define KESTREL_RECOVERY_ID 35

/* Boulder moves: 2-hit heavy normals, shoulder charge, ground slam AOE, armored recovery */
#define BOULDER_HIT1_STARTUP 0.10f
#define BOULDER_HIT1_ACTIVE 0.08f
#define BOULDER_HIT1_RECOVERY 0.18f
#define BOULDER_HIT1_DAMAGE 8.0f
#define BOULDER_HIT1_KB 7.0f
#define BOULDER_HIT1_UPWARD 1.5f
#define BOULDER_HIT1_RANGE 1.20f
#define BOULDER_HIT1_RADIUS 0.85f
#define BOULDER_HIT1_ID 40
#define BOULDER_HIT2_STARTUP 0.14f
#define BOULDER_HIT2_ACTIVE 0.10f
#define BOULDER_HIT2_RECOVERY 0.28f
#define BOULDER_HIT2_DAMAGE 13.0f
#define BOULDER_HIT2_KB 13.0f
#define BOULDER_HIT2_UPWARD 3.0f
#define BOULDER_HIT2_RANGE 1.35f
#define BOULDER_HIT2_RADIUS 0.90f
#define BOULDER_HIT2_ID 41
#define BOULDER_NORMAL_COOLDOWN 0.15f
#define BOULDER_NORMAL_COMBO_WINDOW 0.55f
#define BOULDER_STRONG_STARTUP 0.13f
#define BOULDER_STRONG_ACTIVE 0.18f
#define BOULDER_STRONG_RECOVERY 0.28f
#define BOULDER_STRONG_DAMAGE 15.0f
#define BOULDER_STRONG_KB 14.5f
#define BOULDER_STRONG_UPWARD 2.8f
#define BOULDER_STRONG_RANGE 1.00f
#define BOULDER_STRONG_RADIUS 0.90f
#define BOULDER_STRONG_COOLDOWN 0.80f
#define BOULDER_STRONG_DASH_SPEED 12.0f
#define BOULDER_STRONG_DASH_TIME 0.25f
#define BOULDER_STRONG_ID 42
#define BOULDER_SPECIAL_STARTUP 0.16f
#define BOULDER_SPECIAL_ACTIVE 0.06f
#define BOULDER_SPECIAL_RECOVERY 0.30f
#define BOULDER_SPECIAL_DAMAGE 14.0f
#define BOULDER_SPECIAL_KB 13.0f
#define BOULDER_SPECIAL_UPWARD 4.0f
#define BOULDER_SPECIAL_RADIUS 2.70f
#define BOULDER_SPECIAL_Y_OFFSET (-0.30f)
#define BOULDER_SPECIAL_COOLDOWN 1.80f
#define BOULDER_SPECIAL_ID 43
#define BOULDER_RECOVERY_STARTUP 0.05f
#define BOULDER_RECOVERY_ACTIVE 0.18f
#define BOULDER_RECOVERY_RECOVERY 0.18f
#define BOULDER_RECOVERY_DAMAGE 6.0f
#define BOULDER_RECOVERY_KB 6.0f
#define BOULDER_RECOVERY_UPWARD 2.5f
#define BOULDER_RECOVERY_RADIUS 1.30f
#define BOULDER_RECOVERY_COOLDOWN 1.80f
#define BOULDER_RECOVERY_RISE 10.0f
#define BOULDER_RECOVERY_LIFT 0.24f
#define BOULDER_RECOVERY_DRIFT 3.0f
#define BOULDER_RECOVERY_DRIFT_TIME 0.24f
#define BOULDER_RECOVERY_ID 44

/* Shared move defaults */
#define MOVE_SPAWN_FORWARD 0.80f
#define MOVE_PROJECTILE_REFLECT_MULT 1.15f
#define MOVE_MAX_CHAIN 3

/* 3D melee hit volumes + soft aim assist (shared by players and bots). */
#define MOVE_MELEE_HIT_RANGE_MULT     1.10f
#define MOVE_MELEE_HIT_RADIUS_MULT    1.15f
#define MOVE_MELEE_VERTICAL_TOLERANCE 1.20f
#define MOVE_MELEE_ASSIST_CONE_COS    0.82f
#define MOVE_MELEE_ASSIST_RANGE_PAD   2.50f
#define MOVE_MELEE_ASSIST_STRENGTH    0.85f
/* Projectiles get only a slight initial nudge in a tight forward cone. */
#define MOVE_PROJECTILE_ASSIST_CONE_COS   0.975f
#define MOVE_PROJECTILE_ASSIST_RANGE      10.0f
#define MOVE_PROJECTILE_ASSIST_STRENGTH   0.18f

/* Projectiles / FX */
#define MAX_PROJECTILES 32
#define EXPLOSION_FX_SLOTS 16
#define EXPLOSION_FX_TIME 0.45f
#define MAX_ACTORS 5

/* Bots / AI */
#define MAX_BOTS 4
#define BOT_DEFAULT_COUNT 1
#define BOT_DEFAULT_AI_LEVEL 3
#define BOT_JUMP_CHANCE_BASE 0.15f

/* Bot AI (human-like embodied brain) */
#define BOT_REACT_MIN 0.10f
#define BOT_REACT_MAX 0.42f
#define BOT_VISION_RANGE 28.0f
#define BOT_VISION_FOV_DEG 120.0f
#define BOT_AIM_TURN_MIN 2.2f
#define BOT_AIM_TURN_MAX 7.5f
#define BOT_MISTAKE_MAX 0.35f
#define BOT_MISTAKE_MIN_L5 0.02f

/* Bot spawn / hit feedback */
#define BOT_SPAWN_X 0.0f
#define BOT_SPAWN_Y 2.5f
#define BOT_SPAWN_Z -12.0f
#define BOT_SPAWN_FACING 0.0f
#define BOT_SPAWN_SPACING_Z 2.0f
#define BOT_SPAWN_SPACING_X 1.5f
#define HIT_FLASH_TIME 0.15f
/* (legacy aliases removed: use BOT_SPAWN_* and SPAWN_*) */

/* HUD */
#define HUD_MARGIN 16.0f
#define HUD_AVATAR_SIZE 72.0f
#define HUD_BAR_W 180.0f
#define HUD_BAR_H 16.0f
#define HUD_BAR_GAP 8.0f

/* Font (stb_truetype baked atlas) */
#define FONT_PATH "assets/fonts/Monocraft.ttf"
#define FONT_BAKE_SIZE 48.0f
#define FONT_ATLAS_W 512
#define FONT_ATLAS_H 512


/* LAN 1v1 netplay (host authoritative + client prediction) */
#define HOP_LAN_PORT                 47777
#define HOP_LAN_MAGIC                0x484F504Cu /* "HOPL" */
#define HOP_LAN_VERSION              1
#define HOP_LAN_BUILD_ID             4u  /* bump when LAN/net/gameplay compat changes */
#define HOP_LAN_MAX_PACKET           1400
#define HOP_LAN_INPUT_REDUNDANCY     8
#define HOP_LAN_INPUT_HISTORY        128
#define HOP_LAN_SNAPSHOT_RING        8
#define HOP_LAN_INTERP_TIME          0.090f
#define HOP_LAN_HELLO_INTERVAL       0.15
#define HOP_LAN_LOBBY_INTERVAL       0.20
#define HOP_LAN_PING_INTERVAL        0.50
#define HOP_LAN_START_REPEAT         0.10
#define HOP_LAN_START_WINDOW         2.00
#define HOP_LAN_CONNECT_TIMEOUT      5.0
#define HOP_LAN_TIMEOUT              5.0
#define HOP_LAN_DEFAULT_IP           "127.0.0.1"
#define HOP_LAN_IP_TEXT_MAX          32
#define HOP_LAN_STATUS_MAX           128
#define HOP_LAN_SNAPSHOT_MAX         8192
#define HOP_LAN_FRAG_SIZE            1150
#define HOP_LAN_MAX_FRAGS            32
#define HOP_LAN_CORRECTION_SMOOTH    18.0f
#define HOP_LAN_CORRECTION_SNAP      2.5f
#define HOP_LAN_REMOTE_SMOOTH        22.0f
#define HOP_LAN_JITTER_SMOOTH        0.20f
#define HOP_LAN_LINK_GOOD_MS         70.0f
#define HOP_LAN_LINK_OK_MS           150.0f
#define HOP_LAN_INPUT_FALLBACK_MS    120.0f  /* ms before host advances past a missing guest input */
#define HOP_LAN_DISCOVERY_INTERVAL   0.75f
#define HOP_LAN_DISCOVERY_MAX        8
#define HOP_LAN_DISCOVERY_TIMEOUT    3.5f

#endif
