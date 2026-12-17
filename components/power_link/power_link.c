#include "power_link.h"
#include "app_config.h"

size_t power_link_encode(const power_reading_t *reading, uint8_t *buf, size_t buf_size)
{
    return 0; /* TODO */
}

esp_err_t power_link_decode(const uint8_t *buf, size_t len, power_reading_t *out)
{
    return ESP_ERR_NOT_SUPPORTED; /* TODO */
}

esp_err_t power_link_sender_start(void)
{
    return ESP_ERR_NOT_SUPPORTED; /* TODO */
}

esp_err_t power_link_send(const power_reading_t *reading)
{
    return ESP_ERR_NOT_SUPPORTED; /* TODO */
}

esp_err_t power_link_receiver_start(power_link_on_reading_t on_reading, void *user_ctx)
{
    return ESP_ERR_NOT_SUPPORTED; /* TODO */
}
