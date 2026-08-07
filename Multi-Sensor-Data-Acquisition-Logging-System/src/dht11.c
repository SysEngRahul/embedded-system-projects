

// dht11.c
#include "dht11.h"
#include "config.h"
#include "pico/stdlib.h"
#include "hardware/gpio.h"

// Wait up to timeout_us for the pin to reach target level.
// Returns true if successful, false on timeout.
static bool wait_level(uint pin, bool level, uint32_t timeout_us) {
    uint32_t deadline = time_us_32() + timeout_us;
    while (gpio_get(pin) != level) {
        if (time_us_32() > deadline) return false;
    }
    return true;
}

void dht11_init(void) {
    gpio_init(DHT11_PIN);
    gpio_set_dir(DHT11_PIN, GPIO_OUT);
    gpio_put(DHT11_PIN, 1);
    sleep_ms(1000);    // DHT11 needs 1 s stabilisation after power-on
}

bool dht11_read(dht11_data_t *out) {
    uint8_t data[5] = {0};

    // ── Start signal ───────────────────────────────────
    gpio_set_dir(DHT11_PIN, GPIO_OUT);
    gpio_put(DHT11_PIN, 0);
    sleep_ms(18);                       // pull low ≥ 18 ms
    gpio_put(DHT11_PIN, 1);
    sleep_us(40);
    gpio_set_dir(DHT11_PIN, GPIO_IN);   // release bus

    // ── DHT11 response ─────────────────────────────────
    // Sensor pulls low 80 µs then high 80 µs
    if (!wait_level(DHT11_PIN, 0, 100)) return false;
    if (!wait_level(DHT11_PIN, 1, 100)) return false;
    if (!wait_level(DHT11_PIN, 0, 100)) return false;

    // ── Read 40 bits (5 bytes) ─────────────────────────
    for (int i = 0; i < 40; i++) {
        // Each bit starts with ~50 µs low
        if (!wait_level(DHT11_PIN, 1, 100)) return false;

        // Measure high pulse: < 30 µs = '0', ≥ 70 µs = '1'
        sleep_us(35);
        bool bit = gpio_get(DHT11_PIN);

        if (!wait_level(DHT11_PIN, 0, 100)) return false;

        data[i / 8] <<= 1;
        if (bit) data[i / 8] |= 1;
    }

    // ── Checksum ───────────────────────────────────────
    uint8_t sum = data[0] + data[1] + data[2] + data[3];
    if (sum != data[4]) return false;

    out->hum_int  = data[0];
    out->hum_dec  = data[1];
    out->temp_int = data[2];
    out->temp_dec = data[3];
    return true;
}