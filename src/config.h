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
#define MOUSE_SENS   0.0025f
#define PITCH_LIMIT  1.55f

#define MOVE_SPEED   6.0f
#define SPRINT_SPEED 14.0f

#define SPAWN_X 0.0f
#define SPAWN_Y 2.0f
#define SPAWN_Z 6.0f

#define SHADER_DIR "assets/shaders"

#endif
