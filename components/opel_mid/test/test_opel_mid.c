#include "unity.h"
#include "opel_mid.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "rom/ets_sys.h"

static esp_err_t mock_gpio_config(const gpio_config_t *io);
static esp_err_t mock_gpio_set_level(gpio_num_t pin, uint32_t level);
static int mock_gpio_get_level(gpio_num_t pin);
static void mock_delay_us(uint32_t us);
static void mock_task_delay(TickType_t ticks);

/* Include the implementation to exercise internal handshakes with mocked GPIOs. */
#define gpio_config mock_gpio_config
#define gpio_set_level mock_gpio_set_level
#define gpio_get_level mock_gpio_get_level
#define ets_delay_us mock_delay_us
#define vTaskDelay mock_task_delay
#include "../opel_mid.c"
#undef gpio_config
#undef gpio_set_level
#undef gpio_get_level
#undef ets_delay_us
#undef vTaskDelay

static const opel_mid_config_t config = {
    .pin_sda_in = GPIO_NUM_1,
    .pin_sda_out = GPIO_NUM_2,
    .pin_scl_in = GPIO_NUM_4,
    .pin_scl_out = GPIO_NUM_5,
    .pin_mrq_in = GPIO_NUM_9,
    .pin_mrq_out = GPIO_NUM_10,
    .type = OPEL_MID_TYPE_TID_10,
};

static gpio_mode_t modes[GPIO_NUM_MAX];
static int output_levels[GPIO_NUM_MAX];
static int slave_sda;
static int stuck_scl;
static unsigned config_calls;
static unsigned fail_config_call;
static uint16_t clocked_bits;
static unsigned clock_edges;
static int time_sync_slave;
static uint8_t transmitted_bytes[8];
static unsigned transmitted_count;

static void reset_mocks(void)
{
    memset(modes, 0, sizeof(modes));
    memset(output_levels, 0, sizeof(output_levels));
    slave_sda = 1;
    stuck_scl = 0;
    config_calls = 0;
    fail_config_call = 0;
    clocked_bits = 0;
    clock_edges = 0;
    time_sync_slave = 0;
    memset(transmitted_bytes, 0, sizeof(transmitted_bytes));
    transmitted_count = 0;
}

static esp_err_t mock_gpio_config(const gpio_config_t *io)
{
    ++config_calls;
    if (config_calls == fail_config_call)
    {
        return ESP_FAIL;
    }
    TEST_ASSERT_EQUAL(GPIO_PULLUP_DISABLE, io->pull_up_en);
    TEST_ASSERT_EQUAL(GPIO_PULLDOWN_DISABLE, io->pull_down_en);
    for (int pin = 0; pin < GPIO_NUM_MAX; ++pin)
    {
        if (io->pin_bit_mask & (1ULL << pin))
        {
            if (io->mode == GPIO_MODE_OUTPUT)
            {
                TEST_ASSERT_EQUAL(0, output_levels[pin]);
            }
            modes[pin] = io->mode;
        }
    }
    return ESP_OK;
}

static esp_err_t mock_gpio_set_level(gpio_num_t pin, uint32_t level)
{
    TEST_ASSERT_TRUE(pin == config.pin_sda_out ||
                     pin == config.pin_scl_out || pin == config.pin_mrq_out);
    if (pin == config.pin_scl_out && output_levels[pin] == 1 && level == 0)
    {
        clocked_bits = (uint16_t)((clocked_bits << 1) | !output_levels[config.pin_sda_out]);
        ++clock_edges;
        if (time_sync_slave && clock_edges % 9 == 0)
        {
            TEST_ASSERT_LESS_THAN(sizeof(transmitted_bytes), transmitted_count);
            transmitted_bytes[transmitted_count++] = (uint8_t)(clocked_bits >> 1);
        }
    }
    output_levels[pin] = level;
    return ESP_OK;
}

static int mock_gpio_get_level(gpio_num_t pin)
{
    TEST_ASSERT_EQUAL(GPIO_MODE_INPUT, modes[pin]);
    if (pin == config.pin_sda_in)
    {
        if (time_sync_slave)
        {
            return clock_edges == 0 ? !output_levels[config.pin_mrq_out] : 0;
        }
        return !output_levels[config.pin_sda_out] && slave_sda;
    }
    if (pin == config.pin_scl_in)
    {
        return !output_levels[config.pin_scl_out] && !stuck_scl;
    }
    TEST_ASSERT_EQUAL(config.pin_mrq_in, pin);
    return !output_levels[config.pin_mrq_out];
}

static void mock_delay_us(uint32_t us)
{
    (void)us;
}

static void mock_task_delay(TickType_t ticks)
{
    (void)ticks;
}

TEST_CASE("MID separate GPIO initialization and invalid assignments", "[opel_mid]")
{
    reset_mocks();
    opel_mid_handle_t handle = NULL;
    TEST_ASSERT_EQUAL(ESP_OK, opel_mid_init(&config, &handle));
    TEST_ASSERT_EQUAL(GPIO_MODE_INPUT, modes[config.pin_sda_in]);
    TEST_ASSERT_EQUAL(GPIO_MODE_INPUT, modes[config.pin_scl_in]);
    TEST_ASSERT_EQUAL(GPIO_MODE_INPUT, modes[config.pin_mrq_in]);
    TEST_ASSERT_EQUAL(GPIO_MODE_OUTPUT, modes[config.pin_sda_out]);
    TEST_ASSERT_EQUAL(GPIO_MODE_OUTPUT, modes[config.pin_scl_out]);
    TEST_ASSERT_EQUAL(GPIO_MODE_OUTPUT, modes[config.pin_mrq_out]);
    TEST_ASSERT_EQUAL(ESP_OK, expect_bus_levels(&config, 1, 1, 1, "idle"));
    TEST_ASSERT_EQUAL(ESP_OK, opel_mid_deinit(handle));

    opel_mid_config_t invalid = config;
    invalid.pin_mrq_out = config.pin_sda_in;
    handle = NULL;
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_ARG, opel_mid_init(&invalid, &handle));
    TEST_ASSERT_NULL(handle);
    invalid = config;
    invalid.pin_sda_in = GPIO_NUM_NC;
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_ARG, opel_mid_init(&invalid, &handle));
    TEST_ASSERT_NULL(handle);

    reset_mocks();
    fail_config_call = 2;
    TEST_ASSERT_EQUAL(ESP_FAIL, opel_mid_init(&config, &handle));
    TEST_ASSERT_NULL(handle);
}

TEST_CASE("MID transistor outputs invert bus levels and release SDA", "[opel_mid]")
{
    reset_mocks();
    opel_mid_handle_t handle = NULL;
    TEST_ASSERT_EQUAL(ESP_OK, opel_mid_init(&config, &handle));
    sda_low(&config);
    scl_low(&config);
    mrq_low(&config);
    TEST_ASSERT_EQUAL(1, output_levels[config.pin_sda_out]);
    TEST_ASSERT_EQUAL(1, output_levels[config.pin_scl_out]);
    TEST_ASSERT_EQUAL(1, output_levels[config.pin_mrq_out]);
    TEST_ASSERT_EQUAL(ESP_OK, expect_bus_levels(&config, 0, 0, 0, "low"));

    sda_release(&config);
    TEST_ASSERT_EQUAL(0, output_levels[config.pin_sda_out]);
    TEST_ASSERT_EQUAL(GPIO_MODE_OUTPUT, modes[config.pin_sda_out]);
    TEST_ASSERT_EQUAL(1, get_sda(&config));
    slave_sda = 0;
    TEST_ASSERT_EQUAL(0, get_sda(&config));
    TEST_ASSERT_EQUAL(ESP_OK, wait_sda(&config, 0));

    bus_reset_to_idle(&config);
    TEST_ASSERT_EQUAL(0, output_levels[config.pin_sda_out]);
    TEST_ASSERT_EQUAL(0, output_levels[config.pin_scl_out]);
    TEST_ASSERT_EQUAL(0, output_levels[config.pin_mrq_out]);
    TEST_ASSERT_EQUAL(ESP_OK, opel_mid_deinit(handle));
}

TEST_CASE("MID byte clocking uses inverted outputs and SDA IN for ACK", "[opel_mid]")
{
    reset_mocks();
    opel_mid_handle_t handle = NULL;
    TEST_ASSERT_EQUAL(ESP_OK, opel_mid_init(&config, &handle));
    scl_low(&config);
    slave_sda = 0;
    TEST_ASSERT_EQUAL(ESP_OK, bus_send_byte(&config, 0xA5, false));
    TEST_ASSERT_EQUAL(9, clock_edges);
    TEST_ASSERT_EQUAL_HEX8(0xA5, clocked_bits >> 1);
    TEST_ASSERT_EQUAL(0, output_levels[config.pin_sda_out]);
    TEST_ASSERT_EQUAL(GPIO_MODE_OUTPUT, modes[config.pin_sda_out]);

    slave_sda = 1;
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_RESPONSE, bus_send_byte(&config, 0x5A, true));
    TEST_ASSERT_EQUAL(ESP_OK, opel_mid_deinit(handle));
}

TEST_CASE("MID power-on checks IN feedback and releases outputs on failure", "[opel_mid]")
{
    reset_mocks();
    opel_mid_handle_t handle = NULL;
    TEST_ASSERT_EQUAL(ESP_OK, opel_mid_init(&config, &handle));
    TEST_ASSERT_EQUAL(ESP_OK, opel_mid_power_on(handle));
    TEST_ASSERT_EQUAL(ESP_OK, expect_bus_levels(&config, 1, 1, 1, "power-on idle"));

    stuck_scl = 1;
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_RESPONSE, opel_mid_power_on(handle));
    TEST_ASSERT_EQUAL(0, output_levels[config.pin_sda_out]);
    TEST_ASSERT_EQUAL(0, output_levels[config.pin_scl_out]);
    TEST_ASSERT_EQUAL(0, output_levels[config.pin_mrq_out]);
    TEST_ASSERT_EQUAL(ESP_OK, opel_mid_deinit(handle));
}

TEST_CASE("MID time sync preserves RDS dates and signed offsets", "[opel_mid]")
{
    const uint8_t rds_blocks[][5] = {
        {0x77, 0xE4, 0xDF, 0x78, 0x80}, /* MJD 61385, 23:55, UTC-01:00 */
        {0x77, 0xE4, 0x5F, 0x70, 0x80}, /* MJD 61384, 23:55, UTC+01:00 */
        {0xFF, 0xFF, 0x80, 0x07, 0x00}, /* MJD 131071, 00:00, UTC+14:00 */
        {0x00, 0x00, 0x00, 0x00, 0x00}, /* MJD 0, 00:00, UTC */
    };
    const uint8_t frames[][8] = {
        {0x47, 0x22, 55, 23, 0x77, 0x72, 0x23, 0x03},
        {0x47, 0x02, 55, 23, 0x77, 0x72, 0x03, 0x03},
        {0x47, 0x1C, 0, 0, 0x7F, 0x7F, 0x63, 0x07},
        {0x47, 0x00, 0, 0, 0x00, 0x00, 0x03, 0x00},
    };
    for (size_t i = 0; i < sizeof(rds_blocks) / sizeof(rds_blocks[0]); ++i)
    {
        reset_mocks();
        opel_mid_handle_t handle = NULL;
        TEST_ASSERT_EQUAL(ESP_OK, opel_mid_init(&config, &handle));
        time_sync_slave = 1;
        TEST_ASSERT_EQUAL(ESP_OK, opel_mid_set_time(handle, rds_blocks[i]));
        TEST_ASSERT_EQUAL(8, transmitted_count);
        for (size_t j = 0; j < sizeof(frames[i]); ++j)
        {
            TEST_ASSERT_EQUAL_HEX8(apply_odd_parity(frames[i][j]), transmitted_bytes[j]);
        }
        TEST_ASSERT_EQUAL(ESP_OK, opel_mid_deinit(handle));
    }
}

TEST_CASE("MID time sync rejects invalid UTC fields before transmission", "[opel_mid]")
{
    reset_mocks();
    opel_mid_handle_t handle = NULL;
    TEST_ASSERT_EQUAL(ESP_OK, opel_mid_init(&config, &handle));
    const uint8_t invalid_hour[5] = {0, 0, 0x60, 0, 0}; /* 24:00 */
    const uint8_t invalid_minute[5] = {0, 0, 0x03, 0xC0, 0}; /* 00:60 */
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_ARG, opel_mid_set_time(handle, invalid_hour));
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_ARG, opel_mid_set_time(handle, invalid_minute));
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_ARG, opel_mid_set_time(handle, NULL));
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_ARG, opel_mid_set_time(NULL, invalid_hour));
    TEST_ASSERT_EQUAL(0, clock_edges);
    TEST_ASSERT_EQUAL(ESP_OK, opel_mid_deinit(handle));
}
