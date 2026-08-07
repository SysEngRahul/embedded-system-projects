#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "max30100.h"
#include "heart_rate.h"

#define I2C_PORT i2c0
#define SDA_PIN 4
#define SCL_PIN 5

#define MAX30100_ADDR 0x57

#define REG_MODE_CONFIG  0x06
#define REG_SPO2_CONFIG  0x07
#define REG_LED_CONFIG   0x09
#define REG_FIFO_DATA    0x05

uint16_t prev_ir = 0, curr_ir = 0, prev_prev_ir = 0;
uint16_t threshold = 1800;

absolute_time_t last_beat_time;
bool first_beat = true;

// ---------------- I2C ----------------
void write_reg(uint8_t reg, uint8_t value)
{
    uint8_t buf[2] = {reg, value};
    i2c_write_blocking(I2C_PORT, MAX30100_ADDR, buf, 2, false);
}

void read_fifo(uint16_t *ir, uint16_t *red)
{
    uint8_t reg = REG_FIFO_DATA;
    uint8_t data[4];

    i2c_write_blocking(I2C_PORT, MAX30100_ADDR, &reg, 1, true);

    int ret = i2c_read_blocking(I2C_PORT, MAX30100_ADDR, data, 4, false);

    if (ret < 0)
    {
        printf("I2C Error\n");
        return;
    }

    *ir  = (data[0] << 8) | data[1];
    *red = (data[2] << 8) | data[3];
}

// ---------------- INIT ----------------
void max30100_init()
{
    write_reg(REG_MODE_CONFIG, 0x40); // Reset
    sleep_ms(100);

    write_reg(REG_MODE_CONFIG, 0x03); // SpO2 mode
    write_reg(REG_SPO2_CONFIG, 0x27);
    write_reg(REG_LED_CONFIG, 0x24);

    sleep_ms(100);
}

// ---------------- HEARTBEAT ----------------
void process_heartbeat(uint16_t ir)
{
    prev_prev_ir = prev_ir;
    prev_ir = curr_ir;
    curr_ir = ir;

    // Detect peak: middle point is highest (true peak)
    if (prev_ir > prev_prev_ir && prev_ir > curr_ir && prev_ir > threshold)
    {
        absolute_time_t now = get_absolute_time();

        if (!first_beat)
        {
            int64_t diff_us = absolute_time_diff_us(last_beat_time, now);
            float bpm = 60.0f / (diff_us / 1000000.0f);

            if (bpm > 60 && bpm < 90)
            {
                printf("BPM: %.2f\n", bpm);
            }
        }
        else
        {
            first_beat = false;
        }

        last_beat_time = now;
    }
}

// ---------------- MAIN ----------------
int main()
{
    stdio_init_all();
    sleep_ms(3000); // allow USB to connect

    i2c_init(I2C_PORT, 100 * 1000);
    gpio_set_function(SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(SCL_PIN, GPIO_FUNC_I2C);
    gpio_pull_up(SDA_PIN);
    gpio_pull_up(SCL_PIN);

    printf("MAX30100 Starting...\n");

    max30100_init();

    uint16_t ir, red;

    while (1)
    {
        read_fifo(&ir, &red);

        // ALWAYS print IR (debug)
        printf("IR: %d\n", ir);

        process_heartbeat(ir);

        sleep_ms(250);
    }
}
