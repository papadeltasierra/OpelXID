#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "driver/gpio.h"

static const char *TAG = "boardtest";

#define PIN_SDA_IN CONFIG_OPEL_BOARDTEST_PIN_SDA_IN
#define PIN_SDA_OUT CONFIG_OPEL_BOARDTEST_PIN_SDA_OUT
#define PIN_SCL_IN CONFIG_OPEL_BOARDTEST_PIN_SCL_IN
#define PIN_SCL_OUT CONFIG_OPEL_BOARDTEST_PIN_SCL_OUT
#define PIN_MRQ_IN CONFIG_OPEL_BOARDTEST_PIN_MRQ_IN
#define PIN_MRQ_OUT CONFIG_OPEL_BOARDTEST_PIN_MRQ_OUT

#define SDA_SCL_MRQ_TOGGLE_PERIOD_MS 1000

static void configure_pins(void)
{
    const gpio_num_t inputs[] = {PIN_SDA_IN, PIN_SCL_IN, PIN_MRQ_IN};
    const gpio_num_t outputs[] = {PIN_SDA_OUT, PIN_SCL_OUT, PIN_MRQ_OUT};
    uint64_t input_mask = 0;
    uint64_t output_mask = 0;
    for (size_t i = 0; i < 3; ++i)
    {
        if (!GPIO_IS_VALID_GPIO(inputs[i]) || !GPIO_IS_VALID_OUTPUT_GPIO(outputs[i]))
        {
            ESP_LOGE(TAG, "Invalid GPIO pair: IN=%d OUT=%d", inputs[i], outputs[i]);
            ESP_ERROR_CHECK(ESP_ERR_INVALID_ARG);
        }
        uint64_t input_bit = 1ULL << inputs[i];
        uint64_t output_bit = 1ULL << outputs[i];
        if (input_bit == output_bit ||
            ((input_mask | output_mask) & (input_bit | output_bit)))
        {
            ESP_LOGE(TAG, "All six IN/OUT GPIOs must be distinct");
            ESP_ERROR_CHECK(ESP_ERR_INVALID_ARG);
        }
        input_mask |= input_bit;
        output_mask |= output_bit;
    }

    gpio_config_t io = {
        .pin_bit_mask = input_mask | output_mask,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };

    ESP_ERROR_CHECK(gpio_config(&io));
    for (size_t i = 0; i < 3; ++i)
    {
        ESP_ERROR_CHECK(gpio_set_level(outputs[i], 0));
    }
    io.pin_bit_mask = output_mask;
    io.mode = GPIO_MODE_OUTPUT;
    ESP_ERROR_CHECK(gpio_config(&io));
}

void app_main(void)
{
    configure_pins();
    int bus_level = 1;

    ESP_LOGI(TAG,
             "Board test started. Pins IN/OUT: SDA=%d/%d SCL=%d/%d MRQ=%d/%d",
             PIN_SDA_IN, PIN_SDA_OUT, PIN_SCL_IN, PIN_SCL_OUT, PIN_MRQ_IN, PIN_MRQ_OUT);

    while (1)
    {
        ESP_ERROR_CHECK(gpio_set_level((gpio_num_t)PIN_SDA_OUT, !bus_level));
        ESP_ERROR_CHECK(gpio_set_level((gpio_num_t)PIN_SCL_OUT, !bus_level));
        ESP_ERROR_CHECK(gpio_set_level((gpio_num_t)PIN_MRQ_OUT, !bus_level));
        vTaskDelay(pdMS_TO_TICKS(10));

        int sda = gpio_get_level((gpio_num_t)PIN_SDA_IN);
        int scl = gpio_get_level((gpio_num_t)PIN_SCL_IN);
        int mrq = gpio_get_level((gpio_num_t)PIN_MRQ_IN);

        ESP_LOGI(TAG,
                 "Bus target=%d, OUT GPIOs=%d, IN SDA/SCL/MRQ=%d/%d/%d",
                 bus_level, !bus_level, sda, scl, mrq);
        if (sda != bus_level || scl != bus_level || mrq != bus_level)
        {
            ESP_LOGE(TAG, "Bus feedback does not match target; check wiring and pull-ups");
        }

        vTaskDelay(pdMS_TO_TICKS(SDA_SCL_MRQ_TOGGLE_PERIOD_MS - 10));
        bus_level = !bus_level;
    }
}
