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
#define PITCH_LIMIT  1.55f
#define THIRD_PITCH_MIN (-1.10f)
#define THIRD_PITCH_MAX 0.20f

#define PLAYER_RADIUS 0.4f
#define PLAYER_HEIGHT 1.4f
#define GRAVITY       26.0f
#define TERMINAL_VEL  (-40.0f)
#define JUMP_SPEED    8.5f
#define JUMP_CUT_MULT 0.5f
#define RUN_SPEED     9.0f

#define FLASH_DISTANCE 4.0f
#define FLASH_MAX_CHARGES 2
#define FLASH_RECHARGE_TIME 5.0f
#define FLASH_FX_DURATION 0.25f
#define FLASH_FOV_PULSE 8.0f

/* Melee punch (LMB) */
#define PUNCH_RANGE 1.1f
#define PUNCH_RADIUS 0.7f
#define PUNCH_KNOCKBACK 7.0f
#define PUNCH_UPWARD 1.5f
#define PUNCH_COOLDOWN 0.35f
#define PUNCH_ANIM_TIME 0.35f
#define GROUND_ACCEL  16.0f
#define AIR_ACCEL     3.5f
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

#define SHADER_DIR "assets/shaders"
#define PLAYER_MODEL "assets/models/player.glb"
#define PLAYER_MODEL_SCALE 1.0f
/* The bundled model faces +Z, which is also our facing-angle convention. */
#define PLAYER_MODEL_YAW_OFFSET 0.0f
#define PLAYER_MODEL_Y_OFFSET 0.0f
#define PLAYER_MODEL_ROT_X 0.0f
#define PLAYER_MODEL_ROT_Y 0.0f
#define PLAYER_MODEL_ROT_Z 0.0f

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
#define PUNCH_COMBO_WINDOW 0.60f

#define DUMMY_PUNCH_RANGE 1.2f
#define DUMMY_PUNCH_RADIUS 0.8f
#define DUMMY_PUNCH_DAMAGE 10.0f
#define DUMMY_PUNCH_KNOCKBACK 8.0f
#define DUMMY_PUNCH_UPWARD 2.0f
#define DUMMY_PUNCH_COOLDOWN 0.90f
#define DUMMY_PUNCH_ANIM_TIME 0.35f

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

/* Abilities */
#define ABILITY_BAR_SLOTS 6
#define UI_SCALE 1.15f

/* Headless runs without --frames stop after this many steps instead of
 * spinning forever with no window to close. */
#define HEADLESS_DEFAULT_FRAMES 600

/* Character defaults / shared */
#define SMASH_PCT_START 0.0f
#define SMASH_PCT_MAX 999.0f
#define KB_BASE 12.0f
#define KB_PCT_SCALE 0.13f
#define KB_UP_BASE 2.0f
#define KB_UP_SCALE 0.012f
#define KB_MAX_SPEED 65.0f
#define RING_OUT_Y -8.0f
#define RING_OUT_X 24.0f
#define RING_OUT_Z 24.0f

/* Ace (soldier/all-rounder) */
#define ACE_NAME "Ace"
#define ACE_WEIGHT 1.00f
#define ACE_SPEED 1.0f
#define ACE_FLASH_MAX 2
#define ACE_FLASH_RECHARGE 5.0f
#define ACE_LASER_ENERGY 18.0f
#define ACE_LASER_DRAIN 6.0f
#define ACE_LASER_REGEN 9.0f
#define ACE_LASER_DPS 10.0f
#define ACE_PUNCH_DAMAGE 10.0f
#define ACE_PUNCH_KB 7.0f
#define ACE_PULSE_DAMAGE 30.0f
#define ACE_PULSE_COOLDOWN 10.0f
#define ACE_PULSE_RADIUS 0.45f

/* Tank (heavy/bruiser) */
#define TANK_NAME "Tank"
#define TANK_WEIGHT 1.30f
#define TANK_SPEED 0.85f
#define TANK_FLASH_MAX 3
#define TANK_FLASH_RECHARGE 5.0f
#define TANK_LASER_ENERGY 16.0f
#define TANK_LASER_DRAIN 7.5f
#define TANK_LASER_REGEN 7.0f
#define TANK_LASER_DPS 16.0f
#define TANK_PUNCH_DAMAGE 14.0f
#define TANK_PUNCH_KB 9.5f
#define TANK_PULSE_DAMAGE 30.0f
#define TANK_PULSE_COOLDOWN 12.0f
#define TANK_PULSE_RADIUS 0.45f

/* Viper (assassin/speedster) */
#define VIPER_NAME "Viper"
#define VIPER_WEIGHT 0.80f
#define VIPER_SPEED 0.60f
#define VIPER_VERTICAL_MULT 1.35f
#define VIPER_FLASH_MAX 4
#define VIPER_FLASH_RECHARGE 3.5f
#define VIPER_LASER_ENERGY 18.0f
#define VIPER_LASER_DRAIN 6.0f
#define VIPER_LASER_REGEN 9.0f
#define VIPER_LASER_DPS 24.0f
#define VIPER_PUNCH_DAMAGE 8.0f
#define VIPER_PUNCH_KB 6.0f
#define VIPER_PULSE_DAMAGE 24.0f
#define VIPER_PULSE_COOLDOWN 10.0f
#define VIPER_PULSE_RADIUS 0.40f

/* Robot companion (hovering near Krisp's head) */
#define ROBOT_OFFSET_X 0.55f
#define ROBOT_OFFSET_Y 1.75f
#define ROBOT_OFFSET_Z 0.15f
#define ROBOT_BOB_AMP 0.06f
#define ROBOT_BOB_SPEED 3.5f
#define ROBOT_BODY_SCALE 0.18f
#define ROBOT_EYE_SCALE 0.06f

/* Laser weapon (toggle E, aim with crosshair, slows target) */
#define LASER_RANGE 10.0f
#define LASER_MAX_ENERGY 5.0f
#define LASER_DRAIN_RATE 1.0f
#define LASER_REGEN_RATE 1.0f
#define LASER_BEAM_TIME 0.12f
#define LASER_BEAM_THICKNESS 0.03f
#define LASER_SLOW_TIME 0.35f
#define LASER_SLOW_FACTOR 0.45f
#define LASER_DAMAGE_PER_SEC 10.0f
#define LASER_MIN_TARGET_DIST 0.35f

/* Pulse (hold E to charge, releases big slow blue sun shot) */
#define PULSE_CAST_TIME 1.0f
#define PULSE_CAST_STILL_SPEED 0.8f
#define PULSE_COOLDOWN 10.0f
#define PULSE_SPEED 7.0f
#define PULSE_RADIUS 1.2f
#define PULSE_DAMAGE 30.0f
#define PULSE_KNOCKBACK 10.0f
#define PULSE_UPWARD 2.5f
#define PULSE_LIFE 3.5f
#define PULSE_MAX 16
#define PULSE_STUN_TIME 2.0f

/* Ace shockwave (Q): close AOE knockback, hitbox active 2 frames) */
#define ACE_SHOCKWAVE_RADIUS 2.2f
#define ACE_SHOCKWAVE_DAMAGE 10.0f
#define ACE_SHOCKWAVE_KB 50.0f
#define ACE_SHOCKWAVE_UPWARD 4.0f
#define ACE_SHOCKWAVE_COOLDOWN 10.0f
#define ACE_SHOCKWAVE_ACTIVE_FRAMES 1
#define ACE_SHOCKWAVE_SELF_LOCK 3.0f

/* Bots / AI */
#define MAX_BOTS 4
#define BOT_DEFAULT_COUNT 1
#define BOT_DEFAULT_AI_LEVEL 3
#define BOT_FLASH_MIN_LEVEL 2
#define BOT_JUMP_CHANCE_BASE 0.15f

/* Smarter bot AI */
#define AI_THINK_DT_MIN 0.10f
#define AI_THINK_DT_MAX 0.32f
#define AI_REACTION_MIN 0.05f
#define AI_REACTION_MAX 0.38f
#define AI_AIM_ERROR_MAX 0.40f
#define AI_AIM_DRIFT_SPEED 1.8f
#define AI_AIM_LEAD_MAX 0.55f
#define AI_STRAFE_SWITCH_MIN 0.35f
#define AI_STRAFE_SWITCH_MAX 1.60f
#define AI_DODGE_COOLDOWN 0.65f
#define AI_STUCK_TIME 0.55f
#define AI_COMMIT_TIME 0.45f
#define AI_RETREAT_PCT 120.0f
#define AI_FINISH_PCT 90.0f
#define AI_CLOSE_RANGE 2.2f
#define AI_MID_RANGE 6.5f
#define AI_FAR_RANGE 10.5f
#define AI_HAZARD_Y_MARGIN 1.5f
#define AI_JUMP_COOLDOWN 0.40f
#define AI_ROCK_AIM_HEIGHT 0.15f
#define AI_ROCK_RESERVE 1
#define AI_ACE_LASER_MIN_ENERGY 0.28f
#define AI_DEBUG 0

/* Humanization */
#define AI_SEEN_MEMORY 1.25f
#define AI_CONFIDENCE_DECAY 0.75f
#define AI_CONFIDENCE_GAIN 2.6f
#define AI_MISS_CHANCE_MAX 0.28f
#define AI_HESITATION_MAX 0.35f
#define AI_DECISION_NOISE 0.22f
#define AI_MOVE_INERTIA 7.0f
#define AI_LOOK_INERTIA 6.0f
#define AI_PANIC_AIM_ADD 0.25f

/* Tank attacks */
#define TANK_SLAM_RANGE 2.0f
#define TANK_SLAM_RADIUS 1.6f
#define TANK_SLAM_DAMAGE 22.0f
#define TANK_SLAM_KB 10.0f
#define TANK_SLAM_COOLDOWN 0.9f
#define TANK_BLAST_RANGE 5.0f
#define TANK_BLAST_PELLETS 6
#define TANK_BLAST_SPREAD 0.18f
#define TANK_BLAST_DAMAGE 7.0f
#define TANK_BLAST_COOLDOWN 1.2f
#define TANK_QUAKE_RADIUS 2.8f
#define TANK_QUAKE_DAMAGE 18.0f
#define TANK_QUAKE_KB 8.0f
#define TANK_QUAKE_COOLDOWN 8.0f
#define TANK_CHARGE_SPEED 10.0f
#define TANK_CHARGE_TIME 0.18f

/* Viper attacks */
#define VIPER_JAB_DAMAGE 7.0f
#define VIPER_JAB_KB 4.5f
#define VIPER_JAB_COOLDOWN 0.18f
#define VIPER_ROCK_SPEED 14.0f
#define VIPER_ROCK_DAMAGE 14.0f
#define VIPER_ROCK_RADIUS 0.45f
#define VIPER_ROCK_EXPLOSION_RADIUS 2.2f
#define VIPER_ROCK_COOLDOWN 0.85f
#define VIPER_ROCK_MAX_CHARGES 4
#define VIPER_ROCK_KB 4.0f
#define ROCK_EXPLOSION_FX_TIME 0.35f
#define VIPER_ROCKET_JUMP_VEL 14.0f
#define VIPER_ROCKET_JUMP_COOLDOWN 6.0f
#define VIPER_FLOAT_MAX_TIME 1.8f
#define VIPER_FLOAT_FALL_SPEED -1.5f
#define VIPER_FLOAT_COOLDOWN 4.0f

/* Nova attacks */
#define NOVA_ZAP_SPEED 18.0f
#define NOVA_ZAP_DAMAGE 9.0f
#define NOVA_ZAP_COOLDOWN 0.35f
#define NOVA_ZAP_RADIUS 0.20f
#define NOVA_SNARE_DPS 10.0f
#define NOVA_ORB_SPEED 10.0f
#define NOVA_ORB_DAMAGE 16.0f
#define NOVA_ORB_RADIUS 2.2f
#define NOVA_ORB_COOLDOWN 8.0f

/* Blitz attacks */
#define BLITZ_RUSH_DAMAGE 9.0f
#define BLITZ_RUSH_KB 7.5f
#define BLITZ_RUSH_COOLDOWN 0.28f
#define BLITZ_RUSH_PUSH 2.5f
#define BLITZ_BURST_RANGE 2.4f
#define BLITZ_BURST_DAMAGE 12.0f
#define BLITZ_BURST_KB 10.0f
#define BLITZ_BURST_COOLDOWN 1.0f
#define BLITZ_LUNGE_SPEED 16.0f
#define BLITZ_LUNGE_TIME 0.22f
#define BLITZ_LUNGE_DAMAGE 24.0f
#define BLITZ_LUNGE_COOLDOWN 7.0f


#define LASER_MUZZLE_OFFSET_X 0.0f
#define LASER_MUZZLE_OFFSET_Y 0.0f
#define LASER_MUZZLE_OFFSET_Z 0.12f

/* Dummy target */
#define DUMMY_POS_X 0.0f
#define DUMMY_POS_Y 2.5f
#define DUMMY_POS_Z -12.0f
#define DUMMY_FACING 0.0f
#define DUMMY_HIT_FLASH_TIME 0.15f
#define DUMMY_RESPAWN_TIME 2.0f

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

#endif
