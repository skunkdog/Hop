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
#define SPRINT_FOV_KICK 4.0f
#define FOV_LERP_SPEED 8.0f
#define MOUSE_SENS   0.0025f
#define PITCH_LIMIT  1.55f
#define THIRD_PITCH_MIN (-1.45f)
#define THIRD_PITCH_MAX 0.55f

#define PLAYER_RADIUS 0.4f
#define PLAYER_HEIGHT 1.4f
#define GRAVITY       26.0f
#define TERMINAL_VEL  (-40.0f)
#define JUMP_SPEED    8.5f
#define JUMP_CUT_MULT 0.5f
#define RUN_SPEED     7.5f
#define SPRINT_SPEED  12.0f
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

#define CAM_DISTANCE      5.5f
#define CAM_TARGET_HEIGHT 1.5f
#define CAM_SMOOTH        10.0f

#define SPAWN_X 0.0f
#define SPAWN_Y 1.0f
#define SPAWN_Z 6.0f
#define RESPAWN_Y -20.0f

#define SHADER_DIR "assets/shaders"
#define PLAYER_MODEL "assets/models/player/model.glb"
#define PLAYER_MODEL_SCALE 1.0f
#define PLAYER_MODEL_YAW_OFFSET -1.57079632679f
#define PLAYER_MODEL_Y_OFFSET 0.0f
#define PLAYER_ANIM_SPEED 0.5f
#define PLAYER_RUN_ANIM_SPEED 2.0f
#define PLAYER_MODEL_ROT_X 0.0f
#define PLAYER_MODEL_ROT_Y 1.57079632679f
#define PLAYER_MODEL_ROT_Z 0.0f

#define STAMINA_MAX 1.0f
#define STAMINA_DRAIN_RATE 0.55f
#define STAMINA_REGEN_RATE 0.75f
#define STAMINA_IDLE_REGEN_MULT 1.5f

#endif
