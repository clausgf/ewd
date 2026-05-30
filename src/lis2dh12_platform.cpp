#include "lis2dh12_platform.h"
#include <Arduino.h>
#include <esp_log.h>

static const char *TAG = "SENSOR";

// LIS2DH12 SPI protocol (see datasheet section 6):
//   Address byte: bit7 = RW (0=write, 1=read)
//                 bit6 = MS (1=multi-byte / address auto-increment)
//                 bit5..0 = register address

static int32_t platform_write(void *handle, uint8_t reg, const uint8_t *bufp, uint16_t len)
{
    if (len > 1) reg |= 0x40;  // set MS bit for multi-byte write

    digitalWrite(PIN_SPI_CS, LOW);
    SPI.transfer(reg);
    for (uint16_t i = 0; i < len; i++) {
        SPI.transfer(bufp[i]);
    }
    digitalWrite(PIN_SPI_CS, HIGH);
    return 0;
}

static int32_t platform_read(void *handle, uint8_t reg, uint8_t *bufp, uint16_t len)
{
    reg |= 0x80;               // set RW bit for read
    if (len > 1) reg |= 0x40;  // set MS bit for multi-byte read

    digitalWrite(PIN_SPI_CS, LOW);
    SPI.transfer(reg);
    for (uint16_t i = 0; i < len; i++) {
        bufp[i] = SPI.transfer(0x00);
    }
    digitalWrite(PIN_SPI_CS, HIGH);
    return 0;
}

bool lis2dh12_platform_init(stmdev_ctx_t *ctx)
{
    pinMode(PIN_SPI_CS, OUTPUT);
    digitalWrite(PIN_SPI_CS, HIGH);

    SPI.begin(PIN_SPI_SCK, PIN_SPI_MISO, PIN_SPI_MOSI, PIN_SPI_CS);
    // LIS2DH12 supports SPI mode 0 and mode 3; mode 3 is more common for ST sensors
    SPI.beginTransaction(SPISettings(2000000, MSBFIRST, SPI_MODE3));

    ctx->write_reg = platform_write;
    ctx->read_reg  = platform_read;
    ctx->handle    = nullptr;

    // Verify communication via WHO_AM_I register (expected: 0x33)
    uint8_t id = 0;
    lis2dh12_device_id_get(ctx, &id);
    if (id != LIS2DH12_ID) {
        ESP_LOGE(TAG, "WHO_AM_I mismatch: got 0x%02x, expected 0x%02x", id, LIS2DH12_ID);
        return false;
    }

    ESP_LOGI(TAG, "LIS2DH12 detected (WHO_AM_I=0x%02x)", id);
    return true;
}
