#include <stdio.h>
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "driver/ledc.h"
#include "driver/i2c.h"
// #include "animation.c"
//  Motor A
#define AIN1_GPIO GPIO_NUM_25
#define AIN2_GPIO GPIO_NUM_33
#define A_PWM_GPIO GPIO_NUM_32

// Motor B
#define BIN1_GPIO GPIO_NUM_12
#define BIN2_GPIO GPIO_NUM_14
#define B_PWM_GPIO GPIO_NUM_27

// Standby
#define STBY_GPIO GPIO_NUM_26

#define PWM_FREQ_HZ 20000 // 20 kHz
#define PWM_TIMER LEDC_TIMER_0
#define PWM_MODE LEDC_LOW_SPEED_MODE
#define PWM_RES LEDC_TIMER_10_BIT
#define PWM_MAX_DUTY ((1 << 10) - 1)

#define OLED_CLK_FREQ 1000000
#define OLED_SDA GPIO_NUM_21
#define OLED_SCL GPIO_NUM_22

#define OLED_I2C_ADDR 0x3C
#define OLED_WR_ADDR ((OLED_I2C_ADDR << 1) | I2C_MASTER_WRITE)
#define OLED_RD_ADDR ((OLED_I2C_ADDR << 1) | I2C_MASTER_READ)

#define HEIGHT 64
#define WIDTH 128

//extern const unsigned char fingerWalkAnimation[][1024];

uint8_t buffer[1024];
static const char *TAG = "OLED";
static const char *TAG2 = "MOTOR";

uint8_t Left_eye_x = 35;
uint8_t Right_eye_x = 70;
uint8_t Y_eye = 15;
uint8_t Eye_W = 25;
uint8_t Eye_H = 30;
i2c_cmd_handle_t oledhandle = NULL;

typedef enum
{
    MOTOR_A = 0,
    MOTOR_B
} motor_t;

esp_err_t f_i2c_config(void)
{
    i2c_config_t i2c_conf = {
        .mode = I2C_MODE_MASTER,
        .scl_io_num = OLED_SCL,
        .sda_io_num = OLED_SDA,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = OLED_CLK_FREQ};
    i2c_param_config(0, &i2c_conf);

    return i2c_driver_install(0, i2c_conf.mode, 0, 0, 0);
}

static void motor_gpio_init(void)
{
    gpio_config_t io_conf = {
        .mode = GPIO_MODE_OUTPUT,
        .pin_bit_mask =
            (1ULL << AIN1_GPIO) |
            (1ULL << AIN2_GPIO) |
            (1ULL << BIN1_GPIO) |
            (1ULL << BIN2_GPIO) |
            (1ULL << STBY_GPIO),
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE};

    gpio_config(&io_conf);

    gpio_set_level(STBY_GPIO, 1); // enable driver
}

static void motor_pwm_init(void)
{
    ledc_timer_config_t timer_cfg = {
        .speed_mode = PWM_MODE,
        .timer_num = PWM_TIMER,
        .duty_resolution = PWM_RES,
        .freq_hz = PWM_FREQ_HZ,
        .clk_cfg = LEDC_AUTO_CLK};
    ledc_timer_config(&timer_cfg);

    ledc_channel_config_t ch_a = {
        .gpio_num = A_PWM_GPIO,
        .speed_mode = PWM_MODE,
        .channel = LEDC_CHANNEL_0,
        .timer_sel = PWM_TIMER,
        .duty = 0};

    ledc_channel_config_t ch_b = {
        .gpio_num = B_PWM_GPIO,
        .speed_mode = PWM_MODE,
        .channel = LEDC_CHANNEL_1,
        .timer_sel = PWM_TIMER,
        .duty = 0};

    ledc_channel_config(&ch_a);
    ledc_channel_config(&ch_b);
}

void motor_set_speed(motor_t motor, int8_t speed_percent)
{
    uint32_t duty;

    // Clamp speed
    if (speed_percent > 100)
        speed_percent = 100;
    if (speed_percent < -100)
        speed_percent = -100;

    duty = (abs(speed_percent) * PWM_MAX_DUTY) / 100;

    if (motor == MOTOR_A)
    {
        gpio_set_level(AIN1_GPIO, speed_percent > 0);
        gpio_set_level(AIN2_GPIO, speed_percent < 0);

        ledc_set_duty(PWM_MODE, LEDC_CHANNEL_0, duty);
        ledc_update_duty(PWM_MODE, LEDC_CHANNEL_0);
    }
    else
    {
        gpio_set_level(BIN1_GPIO, speed_percent > 0);
        gpio_set_level(BIN2_GPIO, speed_percent < 0);

        ledc_set_duty(PWM_MODE, LEDC_CHANNEL_1, duty);
        ledc_update_duty(PWM_MODE, LEDC_CHANNEL_1);
    }
}

esp_err_t f_init_oled(void)
{
    oledhandle = i2c_cmd_link_create();

    if (oledhandle == NULL)
    {
        ESP_LOGI(TAG, "Not enough memory");
        while (true)
        {
            ESP_LOGI(TAG, ".");
        }
    }

    ESP_ERROR_CHECK(i2c_master_start(oledhandle));
    ESP_ERROR_CHECK(i2c_master_write_byte(oledhandle, OLED_WR_ADDR, true));
    ESP_ERROR_CHECK(i2c_master_write_byte(oledhandle, 0x00, true));
    ESP_ERROR_CHECK(i2c_master_write_byte(oledhandle, 0xAE, true));
    ESP_ERROR_CHECK(i2c_master_write_byte(oledhandle, 0xD5, true));
    ESP_ERROR_CHECK(i2c_master_write_byte(oledhandle, 0x80, true)); // F0
    ESP_ERROR_CHECK(i2c_master_write_byte(oledhandle, 0xA8, true));
    ESP_ERROR_CHECK(i2c_master_write_byte(oledhandle, 0x3F, true));
    ESP_ERROR_CHECK(i2c_master_write_byte(oledhandle, 0xD3, true));
    ESP_ERROR_CHECK(i2c_master_write_byte(oledhandle, 0x00, true));
    ESP_ERROR_CHECK(i2c_master_write_byte(oledhandle, 0x40, true));
    ESP_ERROR_CHECK(i2c_master_write_byte(oledhandle, 0x8D, true));
    ESP_ERROR_CHECK(i2c_master_write_byte(oledhandle, 0x14, true));
    // Set memory addressing Mode
    ESP_ERROR_CHECK(i2c_master_write_byte(oledhandle, 0x20, true));
    ESP_ERROR_CHECK(i2c_master_write_byte(oledhandle, 0x00, true));
    // Set pade start address: selects page 0
    ESP_ERROR_CHECK(i2c_master_write_byte(oledhandle, 0xB0, true));
    // Set COM output scan direction: 0xC8 (vertically flipped): Most OLED modules are mounted upside down internally
    ESP_ERROR_CHECK(i2c_master_write_byte(oledhandle, 0xC8, true));

    ESP_ERROR_CHECK(i2c_master_write_byte(oledhandle, 0xA1, true));

    ESP_ERROR_CHECK(i2c_master_write_byte(oledhandle, 0x22, true));
    ESP_ERROR_CHECK(i2c_master_write_byte(oledhandle, 0x00, true));
    ESP_ERROR_CHECK(i2c_master_write_byte(oledhandle, 0x07, true));
    ESP_ERROR_CHECK(i2c_master_write_byte(oledhandle, 0xDA, true));
    ESP_ERROR_CHECK(i2c_master_write_byte(oledhandle, 0x12, true));
    ESP_ERROR_CHECK(i2c_master_write_byte(oledhandle, 0x81, true));
    ESP_ERROR_CHECK(i2c_master_write_byte(oledhandle, 0x7F, true)); // FF
    ESP_ERROR_CHECK(i2c_master_write_byte(oledhandle, 0xD9, true));
    ESP_ERROR_CHECK(i2c_master_write_byte(oledhandle, 0xF1, true)); // 22
    ESP_ERROR_CHECK(i2c_master_write_byte(oledhandle, 0xDB, true));
    ESP_ERROR_CHECK(i2c_master_write_byte(oledhandle, 0x20, true));
    ESP_ERROR_CHECK(i2c_master_write_byte(oledhandle, 0xA4, true));
    ESP_ERROR_CHECK(i2c_master_write_byte(oledhandle, 0xA6, true));
    ESP_ERROR_CHECK(i2c_master_write_byte(oledhandle, 0x2E, true));
    ESP_ERROR_CHECK(i2c_master_write_byte(oledhandle, 0xAF, true));
    // set addressing mode
    // Configure display timings & panel size
    // Map segment & COM directions
    // Configure power & contrast
    // Turn the display ON
    ESP_ERROR_CHECK(i2c_master_stop(oledhandle));
    ESP_ERROR_CHECK(i2c_master_cmd_begin(I2C_NUM_0, oledhandle, 50 / portTICK_PERIOD_MS));
    i2c_cmd_link_delete(oledhandle);

    return ESP_OK;
}

void drawPixel(int x, int y, int colour)
{
    int byteLocation = ((y / 8) * WIDTH) + x;
    uint8_t newByte = buffer[byteLocation];
    if (colour)
    {
        newByte |= 1 << (y % 8);
    }
    else
    {
        newByte &= ~(1 << (y % 8));
    }

    buffer[byteLocation] = newByte;
}

void bufToScreen(void)
{
    oledhandle = i2c_cmd_link_create();
    if (oledhandle == NULL)
    {
        ESP_LOGI(TAG, "Not enough memory");
        while (true)
        {
            ESP_LOGI(TAG, ".");
        }
    }
    ESP_ERROR_CHECK(i2c_master_start(oledhandle));
    ESP_ERROR_CHECK(i2c_master_write_byte(oledhandle, OLED_WR_ADDR, false));
    ESP_ERROR_CHECK(i2c_master_write_byte(oledhandle, 0x40, false)); // control byte
    ESP_ERROR_CHECK(i2c_master_write(oledhandle, buffer, 1024, false));
    ESP_ERROR_CHECK(i2c_master_stop(oledhandle));
    ESP_ERROR_CHECK(i2c_master_cmd_begin(I2C_NUM_0, oledhandle, 50 / portTICK_PERIOD_MS));
    i2c_cmd_link_delete(oledhandle);
}

// Clear the entire buffer
void clearBuffer(void)
{
    for (int i = 0; i < 1024; i++)
    {
        buffer[i] = 0x00;
    }
}

// Fill a basic rectangle
void fillRect(int x, int y, int w, int h, int colour)
{
    for (int i = x; i < x + w; i++)
    {
        for (int j = y; j < y + h; j++)
        {
            if (i >= 0 && i < WIDTH && j >= 0 && j < HEIGHT)
            {
                drawPixel(i, j, colour);
            }
        }
    }
}

// Draw a filled circle (useful for pupils)
void fillCircle(int x0, int y0, int r, int colour)
{
    for (int y = -r; y <= r; y++)
    {
        for (int x = -r; x <= r; x++)
        {
            if (x * x + y * y <= r * r)
            {
                drawPixel(x0 + x, y0 + y, colour);
            }
        }
    }
}

// Draw a complete pill/capsule shape (rounded on both ends)
void drawPill(int x, int y, int w, int h, int colour)
{
    // The pill is made of:
    // 1. A rectangle in the middle
    // 2. Two half-circles (top and bottom) if vertical
    // 3. Two half-circles (left and right) if horizontal

    int radius = w / 2; // For vertical pills, width determines the radius

    if (h > w)
    {
        // Vertical pill
        // Draw the middle rectangle
        fillRect(x, y + radius, w, h - 2 * radius, colour);

        // Draw top semicircle
        fillCircle(x + radius, y + radius, radius, colour);

        // Draw bottom semicircle
        fillCircle(x + radius, y + h - radius, radius, colour);
    }
    else
    {
        // Horizontal pill
        radius = h / 2;
        // Draw the middle rectangle
        fillRect(x + radius, y, w - 2 * radius, h, colour);

        // Draw left semicircle
        fillCircle(x + radius, y + radius, radius, colour);

        // Draw right semicircle
        fillCircle(x + w - radius, y + radius, radius, colour);
    }
}

void draw_eyes(int x_offset, int y_offset)
{
    // Clear screen
    clearBuffer();

    // Left eye - vertical pill shape
    drawPill(Left_eye_x + x_offset, Y_eye + y_offset, Eye_W, Eye_H, 1);

    // Right eye - vertical pill shape
    drawPill(Right_eye_x + x_offset, Y_eye + y_offset, Eye_W, Eye_H, 1);
    // Send to display
    bufToScreen();
}

void f_blink_eye(int x_offset, int y_offset)
{

    clearBuffer();

    // Left eye - thin horizontal pill when blinking
    fillRect(Left_eye_x + x_offset, Y_eye + 10 + y_offset, Eye_W, Eye_H - 20, 1);

    // Right eye - thin horizontal pill when blinking
    fillRect(Right_eye_x + x_offset, Y_eye + 10 + y_offset, Eye_W, Eye_H - 20, 1);

    bufToScreen();
}

void f_move_forward()
{
    while (1)
    {
        ESP_LOGI(TAG2, "Motor task");
        motor_set_speed(MOTOR_A, 80);
        motor_set_speed(MOTOR_B, 80);
        vTaskDelay(pdMS_TO_TICKS(2000));

        ESP_LOGI(TAG2, "Motor task");
        motor_set_speed(MOTOR_A, 0);
        motor_set_speed(MOTOR_B, 0);
        vTaskDelay(pdMS_TO_TICKS(500));

        ESP_LOGI(TAG2, "Motor task");
        motor_set_speed(MOTOR_A, 10);
        motor_set_speed(MOTOR_B, 10);
        vTaskDelay(pdMS_TO_TICKS(1000));

        ESP_LOGI(TAG2, "Motor task");
        motor_set_speed(MOTOR_A, -50);
        motor_set_speed(MOTOR_B, -50);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

void f_eye_animation()
{
    while (1)
    {
        ESP_LOGI(TAG, "eye task");
        draw_eyes(0, 0);
        vTaskDelay(1000 / portTICK_PERIOD_MS);
        f_blink_eye(0, 0);
        vTaskDelay(100 / portTICK_PERIOD_MS);
        ESP_LOGI(TAG, "eye task");
        draw_eyes(10, 10);
        vTaskDelay(1000 / portTICK_PERIOD_MS);
        f_blink_eye(10, 10);
        vTaskDelay(100 / portTICK_PERIOD_MS);
        ESP_LOGI(TAG, "eye task");
        draw_eyes(0, 0);
        vTaskDelay(1000 / portTICK_PERIOD_MS);
        f_blink_eye(0, 0);
        vTaskDelay(100 / portTICK_PERIOD_MS);
        ESP_LOGI(TAG, "eye task");
        draw_eyes(-20, -10);
        vTaskDelay(1000 / portTICK_PERIOD_MS);
        f_blink_eye(-20, -10);
        vTaskDelay(100 / portTICK_PERIOD_MS);
        ESP_LOGI(TAG, "eye task");
        draw_eyes(-20, 15);
        vTaskDelay(1000 / portTICK_PERIOD_MS);
        f_blink_eye(-20, 15);
        vTaskDelay(100 / portTICK_PERIOD_MS);
        ESP_LOGI(TAG, "eye task");
        draw_eyes(10, -10);
        vTaskDelay(1000 / portTICK_PERIOD_MS);
        f_blink_eye(10, -10);
        vTaskDelay(100 / portTICK_PERIOD_MS);
    }
}

void directToScreenAnimation(const unsigned char myAnimationBuf[][1024], int frames)
{
    for (int i = 0; i < frames; i++) // change with the number of frames
    {
        oledhandle = i2c_cmd_link_create();
        if (oledhandle == NULL)
        {
            ESP_LOGI(TAG, "Not enough memory");
            while (true)
            {
                ESP_LOGI(TAG, ".");
            }
        }
        ESP_ERROR_CHECK(i2c_master_start(oledhandle));
        ESP_ERROR_CHECK(i2c_master_write_byte(oledhandle, OLED_WR_ADDR, false));
        ESP_ERROR_CHECK(i2c_master_write_byte(oledhandle, 0x40, false)); // control byte
        ESP_ERROR_CHECK(i2c_master_write(oledhandle, myAnimationBuf[i], 1024, false));
        ESP_ERROR_CHECK(i2c_master_stop(oledhandle));
        ESP_ERROR_CHECK(i2c_master_cmd_begin(I2C_NUM_0, oledhandle, 50 / portTICK_PERIOD_MS));
        i2c_cmd_link_delete(oledhandle);
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

void app_main(void)
{
    motor_gpio_init();
    motor_pwm_init();
    ESP_ERROR_CHECK(f_i2c_config());
    ESP_ERROR_CHECK(f_init_oled());
    vTaskDelay(pdMS_TO_TICKS(1000));

    // task 1: Motor Controlling
    xTaskCreate(f_move_forward, "Motor Control", 2048, NULL, 1, NULL);

    // task 2: oled display animation
    xTaskCreate(f_eye_animation, "Robo Eye", 2084, NULL, 2, NULL);
}



// Move forward
    // draw_eyes(0, 0);
    // motor_set_speed(MOTOR_A, 60);
    // motor_set_speed(MOTOR_B, 60);
    // vTaskDelay(pdMS_TO_TICKS(5000)); // 5 seconds

    // Stop
    // motor_set_speed(MOTOR_A, 0);
    // motor_set_speed(MOTOR_B, 0);
    // vTaskDelay(pdMS_TO_TICKS(2000)); // wait 2 seconds
    /*while (1)
    {
        motor_set_speed(MOTOR_A, 0);
        motor_set_speed(MOTOR_B, 0);
        vTaskDelay(pdMS_TO_TICKS(2000));

        draw_eyes(0, 0);
        vTaskDelay(1000 / portTICK_PERIOD_MS);
        f_blink_eye(0, 0);
        vTaskDelay(200 / portTICK_PERIOD_MS);
        draw_eyes(0, 0);

        f_move_forward();

        draw_eyes(10, 10);
        vTaskDelay(1000 / portTICK_PERIOD_MS);
        f_blink_eye(10, 10);
        vTaskDelay(200 / portTICK_PERIOD_MS);
        draw_eyes(10, 10);

        f_move_forward();

        draw_eyes(0, 0);
        vTaskDelay(1000 / portTICK_PERIOD_MS);
        f_blink_eye(0, 0);
        vTaskDelay(200 / portTICK_PERIOD_MS);
        draw_eyes(0, 0);

        f_move_forward();

        draw_eyes(-20, -10);
        vTaskDelay(1000 / portTICK_PERIOD_MS);
        f_blink_eye(-20, -10);
        vTaskDelay(100 / portTICK_PERIOD_MS);
        draw_eyes(-20, -10);

        f_move_forward();

        draw_eyes(-20, 15);
        vTaskDelay(1000 / portTICK_PERIOD_MS);
        f_blink_eye(-20, 15);
        vTaskDelay(100 / portTICK_PERIOD_MS);
        draw_eyes(-20, 15);

        f_move_forward();

        draw_eyes(10, -10);
        vTaskDelay(1000 / portTICK_PERIOD_MS);
        f_blink_eye(10, -10);
        vTaskDelay(100 / portTICK_PERIOD_MS);
        draw_eyes(10, -10);

        f_move_forward();
    }*/

    /*while (1)
    {
        for (int i = 0; i < 5; i++)
        {
            directToScreenAnimation(fingerWalkAnimation, 37);
        }
    }*/