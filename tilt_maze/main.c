#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "TFTMaster.h"
#include "ts_lcd.h"

// game state def
enum GameState {
    GAME_INIT,
    GAME_PLAYING,
    GAME_OVER,
    GAME_WIN,
    GAME_RESET
} GameState;

// screen and ball setting
#define SCREEN_WIDTH    240
#define SCREEN_HEIGHT   320
#define BALL_RADIUS     6
#define BORDER_THICK    10
#define GOAL_SIZE       22
#define NUM_GATES       6
#define GAP_WIDTH       28
#define NUM_INNER_WALLS (NUM_GATES * 2)
#define NUM_WALLS       (4 + NUM_INNER_WALLS)
#define NUM_TRAPS       3

// MPU6050
#define MPU_ADDR 0x68
#define SDA_PIN  4
#define SCL_PIN  5

// DRV2605L Haptic Driver
#define DRV_ADDR         0x5A
#define DRV_REG_MODE     0x01
#define DRV_REG_LIB      0x03
#define DRV_REG_WAVESEQ1 0x04
#define DRV_REG_WAVESEQ2 0x05
#define DRV_REG_GO       0x0C

// physical movement of the ball
static float ball_x = 25.0f;
static float ball_y = 25.0f;
static float ball_vx = 0.0f;
static float ball_vy = 0.0f;

static int16_t prev_x = 25;
static int16_t prev_y = 25;

// MPU6050 calibration offsets
static float offset_ax = 0.0f;
static float offset_ay = 0.0f;

// haptic timer
static uint32_t last_vib_time = 0;

// maze walls
typedef struct {
    int16_t x, y, w, h;
} Wall;

// moving traps
typedef struct {
    float x, y;
    int16_t w, h;
    float vx;
    int16_t prev_x;
} Trap;

static Wall maze_walls[NUM_WALLS];
static Trap traps[NUM_TRAPS];
static int16_t goal_x = 190;
static int16_t goal_y = 270;

// DRV2605L functions
void drv_write_reg(uint8_t reg, uint8_t val) {
    uint8_t buf[2] = {reg, val};
    i2c_write_blocking(i2c0, DRV_ADDR, buf, 2, false);
}

void drv2605_init() {
    drv_write_reg(DRV_REG_MODE, 0x00);
    drv_write_reg(DRV_REG_LIB, 1);
}

void drv2605_play(uint8_t effect_id) {
    drv_write_reg(DRV_REG_WAVESEQ1, effect_id);
    drv_write_reg(DRV_REG_WAVESEQ2, 0);
    drv_write_reg(DRV_REG_GO, 1);
}

// haptic cooldown
void trigger_wall_haptic() {
    uint32_t now = to_ms_since_boot(get_absolute_time());
    if (now - last_vib_time >= 180) {
        drv2605_play(1);
        last_vib_time = now;
    }
}

static int irand(int min, int max) {
    if (max <= min) {
        return min;
    }
    return min + (rand() % (max - min + 1));
}

// MPU6050 original acceleration function
static bool read_mpu6050_accel(float *ax, float *ay) {
    uint8_t reg = 0x3B;
    uint8_t data[6];
    if (i2c_write_blocking(i2c0, MPU_ADDR, &reg, 1, true) == 1) {
        if (i2c_read_blocking(i2c0, MPU_ADDR, data, 6, false) == 6) {
            int16_t raw_ax = (int16_t)((data[0] << 8) | data[1]);
            int16_t raw_ay = (int16_t)((data[2] << 8) | data[3]);
            *ax = (float)raw_ax / 16384.0f;
            *ay = (float)raw_ay / 16384.0f;
            return true;
        }
    }
    return false;
}

// Prevent the ball from drifting on its own after the board is placed flat.
static void calibrate_mpu6050() {
    sleep_ms(100);
    float sum_x = 0.0f, sum_y = 0.0f;
    int valid_samples = 0;

    for (int i = 0; i < 50; i++) {
        float ax, ay;
        if (read_mpu6050_accel(&ax, &ay)) {
            sum_x += ax;
            sum_y += ay;
            valid_samples++;
        }
        sleep_ms(5);
    }

    if (valid_samples > 0) {
        offset_ax = sum_x / (float)valid_samples;
        offset_ay = sum_y / (float)valid_samples;
    }
}
static void generate_maze() {
    maze_walls[0] = (Wall){0, 0, SCREEN_WIDTH, BORDER_THICK};
    maze_walls[1] = (Wall){0, 0, BORDER_THICK, SCREEN_HEIGHT};
    maze_walls[2] = (Wall){SCREEN_WIDTH - BORDER_THICK, 0, BORDER_THICK, SCREEN_HEIGHT};
    maze_walls[3] = (Wall){0, SCREEN_HEIGHT - BORDER_THICK, SCREEN_WIDTH, BORDER_THICK};

    const int play_x = BORDER_THICK;
    const int play_right = SCREEN_WIDTH - BORDER_THICK;
    const int y_first = 52;
    const int y_last = SCREEN_HEIGHT - BORDER_THICK - GOAL_SIZE - 18;
    int placed = 0;

    for (int i = 0; i < NUM_GATES; i++) {
        int y = y_first;
        if (NUM_GATES > 1) {
            y = y_first + i * (y_last - y_first) / (NUM_GATES - 1);
        }

        int gap_min = play_x + 4;
        int gap_max = play_right - GAP_WIDTH - 4;
        int gap_x;
        if (i % 2 == 0) {
            gap_x = irand(gap_min, gap_min + 45);
        } else {
            gap_x = irand(gap_max - 45, gap_max);
        }

        int left_w = gap_x - play_x;
        if (left_w > 2) {
            maze_walls[4 + placed] = (Wall){(int16_t)play_x, (int16_t)y, (int16_t)left_w, 8};
        } else {
            maze_walls[4 + placed] = (Wall){0, 0, 0, 0};
        }
        placed++;

        int right_x = gap_x + GAP_WIDTH;
        int right_w = play_right - right_x;
        if (right_w > 2) {
            maze_walls[4 + placed] = (Wall){(int16_t)right_x, (int16_t)y, (int16_t)right_w, 8};
        } else {
            maze_walls[4 + placed] = (Wall){0, 0, 0, 0};
        }
        placed++;

        // moving traps
        if (i % 2 == 0 && (i / 2) < NUM_TRAPS) {
            int t_idx = i / 2;
            traps[t_idx].w = 34;
            traps[t_idx].h = 6;
            traps[t_idx].x = (float)irand(play_x + 10, play_right - 44);
            traps[t_idx].y = (float)(y + 16);
            traps[t_idx].vx = (t_idx % 2 == 0) ? 2.2f : -2.6f;
            traps[t_idx].prev_x = (int16_t)traps[t_idx].x;
        }
    }

    goal_x = irand(play_x + 6, play_right - GOAL_SIZE - 6);
    goal_y = y_last + 14;
}

// draw the wall and maze
void draw_maze_screen() {
    tft_fillScreen(ILI9340_BLACK);
    
    // blue boundary of the maze
    for (int i = 0; i < NUM_WALLS; i++) {
        if (maze_walls[i].w > 0 && maze_walls[i].h > 0) {
            tft_fillRect(maze_walls[i].x, maze_walls[i].y, maze_walls[i].w, maze_walls[i].h, ILI9340_BLUE);
        }
    }
    
    // goal zone
    tft_fillRect(goal_x, goal_y, GOAL_SIZE, GOAL_SIZE, ILI9340_GREEN);

    // yellow moving traps
    for (int i = 0; i < NUM_TRAPS; i++) {
        tft_fillRect((int16_t)traps[i].x, (int16_t)traps[i].y, traps[i].w, traps[i].h, ILI9340_YELLOW);
    }
}

// collision detection of the ball
bool check_collision(float x, float y, float r) {
    for (int i = 0; i < NUM_WALLS; i++) {
        if (maze_walls[i].w <= 0 || maze_walls[i].h <= 0) continue;
        if (x + r > maze_walls[i].x && x - r < maze_walls[i].x + maze_walls[i].w &&
            y + r > maze_walls[i].y && y - r < maze_walls[i].y + maze_walls[i].h) {
            return true;
        }
    }
    return false;
}

// trap collision
bool check_trap_collision(float x, float y, float r) {
    for (int i = 0; i < NUM_TRAPS; i++) {
        if (x + r > traps[i].x && x - r < traps[i].x + traps[i].w &&
            y + r > traps[i].y && y - r < traps[i].y + traps[i].h) {
            return true;
        }
    }
    return false;
}

// update traps
void update_traps() {
    const float left_bound = (float)BORDER_THICK + 1.0f;
    const float right_bound = (float)(SCREEN_WIDTH - BORDER_THICK);

    for (int i = 0; i < NUM_TRAPS; i++) {
        traps[i].x += traps[i].vx;
        if (traps[i].x <= left_bound) {
            traps[i].x = left_bound;
            traps[i].vx = -traps[i].vx;
        } else if (traps[i].x + traps[i].w >= right_bound) {
            traps[i].x = right_bound - traps[i].w;
            traps[i].vx = -traps[i].vx;
        }
    }
}

void maze_game_tick(float raw_ax, float raw_ay) {
    const float dt = 0.02f;

    switch (GameState) {
        case GAME_INIT: {
            srand((unsigned)time_us_32());
            generate_maze();
            draw_maze_screen();

            ball_x = 25.0f;
            ball_y = 25.0f;
            ball_vx = 0.0f;
            ball_vy = 0.0f;

            prev_x = (int16_t)ball_x;
            prev_y = (int16_t)ball_y;
            tft_fillCircle(prev_x, prev_y, BALL_RADIUS - 1, ILI9340_RED);

            GameState = GAME_PLAYING;
            break;
        }

        case GAME_PLAYING: {
            update_traps();

            // Subtract the static zero offset
            float clean_ax = raw_ax - offset_ax;
            float clean_ay = raw_ay - offset_ay;

            // Eliminate jitter and micro-drift
            if (fabsf(clean_ax) < 0.04f) clean_ax = 0.0f;
            if (fabsf(clean_ay) < 0.04f) clean_ay = 0.0f;

            // Directional Axis Mapping
            float accel_x = clean_ax;
            float accel_y = -clean_ay;

            // stop the ball function
            if (accel_x * ball_vx < 0.0f) ball_vx *= 0.45f;
            if (accel_y * ball_vy < 0.0f) ball_vy *= 0.45f;

            // refresh the speed and stick
            ball_vx = (ball_vx + accel_x * dt * 360.0f) * 0.83f;
            ball_vy = (ball_vy + accel_y * dt * 360.0f) * 0.83f;

            // max speed limit
            const float max_speed = 5.2f;
            if (ball_vx > max_speed)  ball_vx = max_speed;
            if (ball_vx < -max_speed) ball_vx = -max_speed;
            if (ball_vy > max_speed)  ball_vy = max_speed;
            if (ball_vy < -max_speed) ball_vy = -max_speed;

            // x axis collision
            float next_x = ball_x + ball_vx;
            if (!check_collision(next_x, ball_y, BALL_RADIUS)) {
                ball_x = next_x;
            } else {
                if (fabsf(ball_vx) > 0.15f) {
                    trigger_wall_haptic();
                }
                ball_vx = 0.0f;
            }

            // Y axis collision
            float next_y = ball_y + ball_vy;
            if (!check_collision(ball_x, next_y, BALL_RADIUS)) {
                ball_y = next_y;
            } else {
                if (fabsf(ball_vy) > 0.15f) {
                    trigger_wall_haptic();
                }
                ball_vy = 0.0f;
            }


            // moving trap collision
            if (check_trap_collision(ball_x, ball_y, BALL_RADIUS)) {
                drv2605_play(14);
                tft_setCursor(38, 130);
                tft_setTextColor(ILI9340_RED);
                tft_setTextSize(3);
                tft_writeString("GAME OVER");

                tft_setCursor(35, 175);
                tft_setTextColor(ILI9340_WHITE);
                tft_setTextSize(2);
                tft_writeString("Touch to Retry");

                GameState = GAME_OVER;
                break;
            }

            // destination
            if (ball_x >= goal_x && ball_x <= goal_x + GOAL_SIZE &&
                ball_y >= goal_y && ball_y <= goal_y + GOAL_SIZE) {
                drv2605_play(16);
                tft_setCursor(50, 140);
                tft_setTextColor(ILI9340_YELLOW);
                tft_setTextSize(3);
                tft_writeString("YOU WIN!");

                tft_setCursor(35, 180);
                tft_setTextColor(ILI9340_WHITE);
                tft_setTextSize(2);
                tft_writeString("Touch to Restart");

                GameState = GAME_WIN;
            }
            break;
        }

        case GAME_OVER:
        case GAME_WIN: {
            uint16_t tx, ty, tz;
            if (get_ts_lcd(&tx, &ty, &tz)) {
                sleep_ms(200);
                GameState = GAME_RESET;
            }
            break;
        }

        case GAME_RESET:
            GameState = GAME_INIT;
            break;

        default:
            GameState = GAME_INIT;
            break;
    }
}

// refresh the ball position
void render_ball() {
    // refresh moving traps
    for (int i = 0; i < NUM_TRAPS; i++) {
        int16_t curr_tx = (int16_t)roundf(traps[i].x);
        if (curr_tx != traps[i].prev_x) {
            tft_fillRect(traps[i].prev_x, (int16_t)traps[i].y, traps[i].w, traps[i].h, ILI9340_BLACK);
            tft_fillRect(curr_tx, (int16_t)traps[i].y, traps[i].w, traps[i].h, ILI9340_YELLOW);
            traps[i].prev_x = curr_tx;
        }
    }

    int16_t curr_x = (int16_t)roundf(ball_x);
    int16_t curr_y = (int16_t)roundf(ball_y);

    if (curr_x != prev_x || curr_y != prev_y) {
        // erase old position
        tft_fillCircle(prev_x, prev_y, BALL_RADIUS - 1, ILI9340_BLACK);
        // draw new position
        tft_fillCircle(curr_x, curr_y, BALL_RADIUS - 1, ILI9340_RED);

        prev_x = curr_x;
        prev_y = curr_y;
    }
}

int main() {
    stdio_init_all();
    sleep_ms(500);

    // initialize screen & touch
    ts_lcd_init();

    // initialize I2C conneting MPU6050
    i2c_init(i2c0, 100000);
    gpio_set_function(SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(SCL_PIN, GPIO_FUNC_I2C);
    gpio_pull_up(SDA_PIN);
    gpio_pull_up(SCL_PIN);

    // wake up MPU6050
    uint8_t wake[2] = {0x6B, 0x00};
    i2c_write_blocking(i2c0, MPU_ADDR, wake, 2, false);

    // initialize DRV2605L
    drv2605_init();

    // calibrate MPU6050
    calibrate_mpu6050();

    // initialize game state
    GameState = GAME_INIT;

    while (1) {
        // clk
        sleep_ms(10);

        // read acceleration date given by MPU6050
        float ax = 0.0f, ay = 0.0f;
        read_mpu6050_accel(&ax, &ay);

        // run game state
        maze_game_tick(ax, ay);

        // refresh picture
        if (GameState == GAME_PLAYING) {
            render_ball();
        }
    }
    return 0;
}
