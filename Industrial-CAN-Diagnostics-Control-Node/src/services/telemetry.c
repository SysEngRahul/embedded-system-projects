#include "services/telemetry.h"
#include "can/can_manager.h"
#include "board/board_config.h"

#if defined(PICO_SDK_VERSION_MAJOR)
#include "hardware/adc.h"
#endif

static uint32_t        s_last_sent_ms = 0;
static bool             s_first = true;
static can_telemetry_t  s_last_sample;

#define RPM_MAX 5000u

void telemetry_init(void)
{
    s_last_sent_ms = 0;
    s_first = true;
    s_last_sample = (can_telemetry_t){0};

#if defined(PICO_SDK_VERSION_MAJOR)
    adc_init();
    adc_gpio_init(BOARD_ADC_POT_GPIO);
    adc_set_temp_sensor_enabled(true);
#endif
}

/** Potentiometer 0..4095 -> simulated motor load, 0..RPM_MAX RPM. */
static uint16_t sample_rpm(void)
{
#if defined(PICO_SDK_VERSION_MAJOR)
    adc_select_input(BOARD_ADC_POT_CHANNEL);
    uint16_t raw = adc_read(); /* 12-bit, 0..4095 */
    return (uint16_t)(((uint32_t)raw * RPM_MAX) / 4095u);
#else
    return 1500; /* host-build stub */
#endif
}

/** RP2350 internal die temperature, in degrees C * 10. */
static int16_t sample_temperature_x10(void)
{
#if defined(PICO_SDK_VERSION_MAJOR)
    adc_select_input(BOARD_ADC_TEMP_CHANNEL);
    uint16_t raw = adc_read();
    const float conversion_factor = 3.3f / 4096.0f;
    float voltage = (float)raw * conversion_factor;
    /* Formula from the RP2040/RP2350 datasheet temperature sensor section. */
    float temp_c = 27.0f - (voltage - 0.706f) / 0.001721f;
    return (int16_t)(temp_c * 10.0f);
#else
    return 250; /* 25.0 C, host-build stub */
#endif
}

void telemetry_poll(uint32_t now_ms, uint8_t motor_state, uint8_t fault_flags)
{
    if (!s_first && (now_ms - s_last_sent_ms) < TELEMETRY_PERIOD_MS) {
        return;
    }
    s_first = false;
    s_last_sent_ms = now_ms;

    s_last_sample.rpm              = sample_rpm();
    s_last_sample.temperature_x10  = sample_temperature_x10();
    s_last_sample.motor_state      = motor_state;
    s_last_sample.fault_flags       = fault_flags;

    can_frame_t frame;
    can_protocol_encode_telemetry(&s_last_sample, &frame);
    can_manager_send(&frame);
}

void telemetry_get_last_sample(can_telemetry_t *out)
{
    if (out) {
        *out = s_last_sample;
    }
}
