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
    GAME_WIN,
    GAME_RESET } GameState;

// screen and ball setting
#define SCREEN_WIDTH  240
#define SCREEN_HEIGHT 320
#define BALL_RADIUS   6
#define BORDER_THICK  10
#define GOAL_SIZE     30
#define NUM_INNER_WALLS 5
#define NUM_WALLS     (4 + NUM_INNER_WALLS)

// MPU6050
#define MPU_ADDR 0x68
#define SDA_PIN  4
#define SCL_PIN  5

// physical movement of the ball
static float ball_x = 30.0f;
static float ball_y = 30.0f;
static float ball_vx = 0.0f;
static float ball_vy = 0.0f;

static int16_t prev_x = 30;
static int16_t prev_y = 30;

// maze xyz
typedef struct {
    int16_t x, y, w, h; } Wall;

static Wall maze_walls[NUM_WALLS];
static int16_t goal_x = 190;
static int16_t goal_y = 270;

static int irand(int min, int max) {
    if (max <= min) {
        return min;
    }
    return min + (rand() % (max - min + 1));
}

static bool rects_overlap(int x1, int y1, int w1, int h1,
                          int x2, int y2, int w2, int h2) {
    return x1 < x2 + w2 && x1 + w1 > x2 &&
           y1 < y2 + h2 && y1 + h1 > y2;
}

static bool wall_blocked(int x, int y, int w, int h,
                         int start_x, int start_y, int start_w, int start_h,
                         int placed_count) {
    const int pad = 16;

    if (rects_overlap(x, y, w, h, start_x, start_y, start_w, start_h)) {
        return true;
    }
    if (rects_overlap(x, y, w, h,
                      goal_x - 8, goal_y - 8, GOAL_SIZE + 16, GOAL_SIZE + 16)) {
        return true;
    }
    for (int i = 0; i < placed_count; i++) {
        Wall *p = &maze_walls[4 + i];
        if (rects_overlap(x - pad, y - pad, w + 2 * pad, h + 2 * pad,
                          p->x, p->y, p->w, p->h)) {
            return true;
        }
    }
    return false;
}

static void generate_maze() {
    maze_walls[0] = (Wall){0, 0, SCREEN_WIDTH, BORDER_THICK};
    maze_walls[1] = (Wall){0, 0, BORDER_THICK, SCREEN_HEIGHT};
    maze_walls[2] = (Wall){SCREEN_WIDTH - BORDER_THICK, 0, BORDER_THICK, SCREEN_HEIGHT};
    maze_walls[3] = (Wall){0, SCREEN_HEIGHT - BORDER_THICK, SCREEN_WIDTH, BORDER_THICK};

    // keep the spawn corner open
    const int start_x = 10, start_y = 10, start_w = 50, start_h = 50;

    goal_x = irand(BORDER_THICK + 8, SCREEN_WIDTH - BORDER_THICK - GOAL_SIZE - 8);
    goal_y = irand(140, SCREEN_HEIGHT - BORDER_THICK - GOAL_SIZE - 8);
    if (rects_overlap(goal_x - 8, goal_y - 8, GOAL_SIZE + 16, GOAL_SIZE + 16,
                      start_x, start_y, start_w, start_h)) {
        goal_x = SCREEN_WIDTH - BORDER_THICK - GOAL_SIZE - 8;
        goal_y = SCREEN_HEIGHT - BORDER_THICK - GOAL_SIZE - 8;
    }

    const int zone_cols = 3;
    const int zone_rows = 3;
    const int zone_count = zone_cols * zone_rows;
    const int play_x = BORDER_THICK + 6;
    const int play_y = 40;
    const int play_w = SCREEN_WIDTH - BORDER_THICK - play_x - 6;
    const int play_h = SCREEN_HEIGHT - BORDER_THICK - play_y - 6;
    const int zone_w = play_w / zone_cols;
    const int zone_h = play_h / zone_rows;
    const int inset = 10;

    int zones[9];
    for (int i = 0; i < zone_count; i++) {
        zones[i] = i;
    }
    for (int i = zone_count - 1; i > 0; i--) {
        int j = irand(0, i);
        int tmp = zones[i];
        zones[i] = zones[j];
        zones[j] = tmp;
    }

    int placed = 0;
    for (int z = 0; z < zone_count && placed < NUM_INNER_WALLS; z++) {
        int col = zones[z] % zone_cols;
        int row = zones[z] / zone_cols;
        int zx = play_x + col * zone_w + inset;
        int zy = play_y + row * zone_h + inset;
        int zw = zone_w - 2 * inset;
        int zh = zone_h - 2 * inset;
        if (zw < 20 || zh < 20) {
            continue;
        }

        int x = zx, y = zy, w = 10, h = 10;
        bool ok = false;
        for (int attempt = 0; attempt < 25 && !ok; attempt++) {
            if (rand() & 1) {
                h = BORDER_THICK;
                w = irand(28, zw);
                x = irand(zx, zx + zw - w);
                y = irand(zy, zy + zh - h);
            } else {
                w = BORDER_THICK;
                h = irand(28, zh);
                x = irand(zx, zx + zw - w);
                y = irand(zy, zy + zh - h);
            }

            if (!wall_blocked(x, y, w, h, start_x, start_y, start_w, start_h, placed)) {
                ok = true;
            }
        }

        if (ok) {
            maze_walls[4 + placed] = (Wall){(int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h};
            placed++;
        }
    }

    while (placed < NUM_INNER_WALLS) {
        maze_walls[4 + placed] = (Wall){0, 0, 0, 0};
        placed++;
    }
}

// draw the wall and maze
void draw_maze_screen() {
    tft_fillScreen(ILI9340_BLACK);
    
    // blue boundry of the maze
    for (int i = 0; i < NUM_WALLS; i++) {
        tft_fillRect(maze_walls[i].x, maze_walls[i].y, maze_walls[i].w, maze_walls[i].h, ILI9340_BLUE);
    }
    
    // the final place need to go
    tft_fillRect(goal_x, goal_y, GOAL_SIZE, GOAL_SIZE, ILI9340_GREEN);
}

// collision detection of the ball
bool check_collision(float x, float y, float r) {
    for (int i = 0; i < NUM_WALLS; i++) {
        if (x + r > maze_walls[i].x && x - r < maze_walls[i].x + maze_walls[i].w &&
            y + r > maze_walls[i].y && y - r < maze_walls[i].y + maze_walls[i].h) {
            return true;
        }
    }
    return false;
}

// I use something similar to our calculator tick
void maze_game_tick(float ax, float ay) {
    const float dt = 0.02f; // 20ms 周期

    switch (GameState) {
        case GAME_INIT:
            generate_maze();
            draw_maze_screen();
            ball_x = 25.0f;
            ball_y = 25.0f;
            ball_vx = 0.0f;
            ball_vy = 0.0f;
            GameState = GAME_PLAYING;
            break;

        case GAME_PLAYING:
            // update the MCU 6050 acceleration
            ball_vx += ay * dt * 140.0f; 
            ball_vy += ax * dt * 140.0f;

            ball_vx *= 0.92f;
            ball_vy *= 0.92f;

            // X axis rebound and collision
            float next_x = ball_x + ball_vx;
            if (!check_collision(next_x, ball_y, BALL_RADIUS)) {
                ball_x = next_x;
            } else {
                ball_vx = -ball_vx * 0.3f; 
            }

            // Y axis
            float next_y = ball_y + ball_vy;
            if (!check_collision(ball_x, next_y, BALL_RADIUS)) {
                ball_y = next_y;
            } else {
                ball_vy = -ball_vy * 0.3f;
            }

            // finish game setting
            if (ball_x >= goal_x && ball_x <= goal_x + GOAL_SIZE &&
                ball_y >= goal_y && ball_y <= goal_y + GOAL_SIZE) {
                GameState = GAME_WIN;
            }
            break;

        case GAME_WIN:
            tft_setCursor(50, 140);
            tft_setTextColor(ILI9340_YELLOW);
            tft_setTextSize(3);
            tft_writeString("YOU WIN!");
            break;

        case GAME_RESET:
            GameState = GAME_INIT;
            break;

        default:
            GameState = GAME_INIT;
            break;
    }
}

// to refresh the ball place
void render_ball() {
    int16_t curr_x = (int16_t)ball_x;
    int16_t curr_y = (int16_t)ball_y;

    if (curr_x != prev_x || curr_y != prev_y) {
        // erase the oled place
        tft_fillCircle(prev_x, prev_y, BALL_RADIUS, ILI9340_BLACK);
        
        // draw new place
        tft_fillCircle(curr_x, curr_y, BALL_RADIUS, ILI9340_RED);
        
        prev_x = curr_x;
        prev_y = curr_y;
    }
}

int main() {
    stdio_init_all();
    sleep_ms(1500);
    srand((unsigned)time_us_32());

    // initialize the screen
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

    // initialize game state
    GameState = GAME_INIT;

    while (1) {
        // clk
        sleep_ms(20);

        // read acceleration date given by MPU6050
        uint8_t reg = 0x3B;
        uint8_t data[6];
        float ax = 0.0f, ay = 0.0f;

        if (i2c_write_blocking(i2c0, MPU_ADDR, &reg, 1, true) == 1) {
            if (i2c_read_blocking(i2c0, MPU_ADDR, data, 6, false) == 6) {
                int16_t raw_ax = (int16_t)(data[0] << 8 | data[1]);
                int16_t raw_ay = (int16_t)(data[2] << 8 | data[3]);
                ax = (float)raw_ax / 16384.0f;
                ay = (float)raw_ay / 16384.0f;
            }
        }

        // run game state
        maze_game_tick(ax, ay);

        // refresh picture
        if (GameState == GAME_PLAYING) {
            render_ball();
        }
    }
    return 0;
}
