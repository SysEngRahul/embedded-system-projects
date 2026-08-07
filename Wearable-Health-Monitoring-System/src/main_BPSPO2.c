#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "max30100.h"
#include "heart_rate.h"
#include "spo2.h"
#include <math.h>
#define I2C_PORT i2c0
#define SDA_PIN 4
#define SCL_PIN 5

#define MAX30100_ADDR 0x57

#define REG_MODE_CONFIG  0x06
#define REG_SPO2_CONFIG  0x07
#define REG_LED_CONFIG   0x09
#define REG_FIFO_DATA    0x05

// -------- BPM --------
#define BPM_SAMPLES 5
float bpm_buffer[BPM_SAMPLES];
int bpm_index = 0;
bool bpm_filled = false;

// -------- IR tracking --------
uint16_t ir_buffer[50];
uint16_t red_buffer[50];
int sample_index = 0;

absolute_time_t last_beat;
bool first = true;

// -------- I2C --------
void write_reg(uint8_t reg, uint8_t val)
{
    uint8_t buf[2] = {reg, val};
    i2c_write_blocking(I2C_PORT, MAX30100_ADDR, buf, 2, false);
}

void read_fifo(uint16_t *ir, uint16_t *red)
{
    uint8_t reg = REG_FIFO_DATA;
    uint8_t data[4];

    i2c_write_blocking(I2C_PORT, MAX30100_ADDR, &reg, 1, true);
    i2c_read_blocking(I2C_PORT, MAX30100_ADDR, data, 4, false);

    *ir  = (data[0] << 8) | data[1];
    *red = (data[2] << 8) | data[3];
}

// -------- INIT --------
void max30100_init()
{
    write_reg(REG_MODE_CONFIG, 0x40);
    sleep_ms(100);

    write_reg(REG_MODE_CONFIG, 0x03);
    write_reg(REG_SPO2_CONFIG, 0x27);
    write_reg(REG_LED_CONFIG, 0x24);
}

// -------- Moving Average BPM --------
float get_avg_bpm()
{
    float sum = 0;
    int count = bpm_filled ? BPM_SAMPLES : bpm_index;

    for (int i = 0; i < count; i++)
        sum += bpm_buffer[i];

    return sum / count;
}

// -------- SpO2 --------
float calculate_spo2()
{
    float ir_dc = 0, red_dc = 0;
    float ir_ac = 0, red_ac = 0;

    for (int i = 0; i < 50; i++)
    {
        ir_dc += ir_buffer[i];
        red_dc += red_buffer[i];
    }

    ir_dc /= 50;
    red_dc /= 50;

    for (int i = 0; i < 50; i++)
    {
        ir_ac += (ir_buffer[i] - ir_dc) * (ir_buffer[i] - ir_dc);
        red_ac += (red_buffer[i] - red_dc) * (red_buffer[i] - red_dc);
    }

    ir_ac = sqrt(ir_ac / 50);
    red_ac = sqrt(red_ac / 50);

    float ratio = (red_ac / red_dc) / (ir_ac / ir_dc);
    float spo2 = 110 - 25 * ratio;
    if (spo2 > 100) spo2 = 100;
    if (spo2 < 90) spo2 = 90;   // optional lower bound
    return spo2;
}

// -------- HEART --------
void process(uint16_t ir, uint16_t red)
{
    static uint16_t prev = 0, curr = 0, prev2 = 0;

    prev2 = prev;
    prev = curr;
    curr = ir;

    // store for SpO2
    ir_buffer[sample_index] = ir;
    red_buffer[sample_index] = red;
    sample_index = (sample_index + 1) % 50;

    // peak detection
    if (prev > prev2 && prev > curr && prev > 7000)
    {
        absolute_time_t now = get_absolute_time();

        if (!first)
        {
            float bpm = 60.0f / (absolute_time_diff_us(last_beat, now) / 1000000.0f);

            if (bpm > 60 && bpm < 100)
            {
                bpm_buffer[bpm_index++] = bpm;

                if (bpm_index >= BPM_SAMPLES)
                {
                    bpm_index = 0;
                    bpm_filled = true;
                }

                float avg_bpm = get_avg_bpm();
                float spo2 = calculate_spo2();

                printf("BPM: %.1f | SpO2: %.1f%%\n", avg_bpm, spo2);
            }
        }
        else
        {
            first = false;
        }

        last_beat = now;
    }

    // -------- Waveform Output --------
    //printf("%d\n", ir);   // for graph plotting
}

// -------- MAIN --------
int main()
{
    stdio_init_all();
    sleep_ms(3000);

    i2c_init(I2C_PORT, 100000);
    gpio_set_function(SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(SCL_PIN, GPIO_FUNC_I2C);
    gpio_pull_up(SDA_PIN);
    gpio_pull_up(SCL_PIN);

    max30100_init();

    uint16_t ir, red;
    printf ("starting: \n");
    while (1)
    {
        read_fifo(&ir, &red);
        process(ir, red);
        sleep_ms(10);
    }
}
