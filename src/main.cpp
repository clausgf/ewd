#include <Arduino.h>
#include <WiFi.h>
#include <ESPmDNS.h>
#include <esp_log.h>
#include <esp_idf_version.h>
#include <esp_arduino_version.h>
#include "config.h"
#include "lis2dh12_platform.h"
#include "web_server.h"
#include "measure.h"

static const char   *TAG       = "EWD";
static stmdev_ctx_t  dev_ctx;
static bool          sensor_ok = false;

// ---------------------------------------------------------------------------

static void wifi_setup()
{
    if (strcmp(WIFI_MODE, "STA") == 0) {
        WiFi.mode(WIFI_STA);
        WiFi.begin(STA_SSID, STA_PASSWORD);
        ESP_LOGI(TAG, "Connecting to Wi-Fi \"%s\"...", STA_SSID);
        const uint32_t t0 = millis();
        while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) {
            delay(250);
        }
        if (WiFi.status() == WL_CONNECTED) {
            ESP_LOGI(TAG, "Wi-Fi connected – IP: %s", WiFi.localIP().toString().c_str());
            return;
        }
        ESP_LOGW(TAG, "STA connection timed out – falling back to AP mode");
    }

    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_PASSWORD);
    ESP_LOGI(TAG, "AP started – SSID: \"%s\"  IP: %s",
             AP_SSID, WiFi.softAPIP().toString().c_str());
}

// ---------------------------------------------------------------------------

void setup()
{
    Serial.begin(115200);
    delay(500);

    esp_log_level_set("*", ESP_LOG_INFO);

    ESP_LOGI(TAG, "=== EWD firmware starting ===");
    ESP_LOGI(TAG, "Arduino %d.%d.%d | IDF %s",
             ESP_ARDUINO_VERSION_MAJOR,
             ESP_ARDUINO_VERSION_MINOR,
             ESP_ARDUINO_VERSION_PATCH,
             esp_get_idf_version());

    sensor_ok = lis2dh12_platform_init(&dev_ctx);

    if (!sensor_ok) {
        g_measurement.setSensorError("Sensor not found – check SPI wiring (WHO_AM_I mismatch)");
    } else {
        lis2dh12_block_data_update_set(&dev_ctx, PROPERTY_ENABLE);
        lis2dh12_data_rate_set(&dev_ctx, LIS2DH12_ODR_10Hz);
        lis2dh12_full_scale_set(&dev_ctx, LIS2DH12_2g);
        lis2dh12_operating_mode_set(&dev_ctx, LIS2DH12_HR_12bit);
        ESP_LOGI(TAG, "Sensor configured: 10 Hz, ±2g, HR 12-bit");
    }

    wifi_setup();

    if (MDNS.begin(MDNS_HOSTNAME)) {
        MDNS.addService("http", "tcp", HTTP_PORT);
        ESP_LOGI(TAG, "mDNS started: http://%s.local", MDNS_HOSTNAME);
    } else {
        ESP_LOGW(TAG, "mDNS init failed");
    }

    webServerBegin();
    ESP_LOGI(TAG, "Ready");
}

// ---------------------------------------------------------------------------

void loop()
{
    if (!sensor_ok) {
        delay(1000);
        return;
    }

    // Poll data-ready flag
    uint8_t drdy = 0;
    lis2dh12_xl_data_ready_get(&dev_ctx, &drdy);
    if (!drdy) return;

    int16_t raw[3] = {};
    if (lis2dh12_acceleration_raw_get(&dev_ctx, raw) != 0) {
        ESP_LOGE(TAG, "Failed to read acceleration data");
        g_measurement.setSensorError("SPI read error");
        sensor_ok = false;
        return;
    }

    const float ax = lis2dh12_from_fs2_hr_to_mg(raw[0]);
    const float ay = lis2dh12_from_fs2_hr_to_mg(raw[1]);
    const float az = lis2dh12_from_fs2_hr_to_mg(raw[2]);

    // EMA low-pass filter on acceleration components (~0.03 Hz cutoff at 10 Hz ODR)
    static float fax = 0, fay = 0, faz = 0;
    static bool ema_init = false;
    static constexpr float ALPHA = 0.02f;
    if (!ema_init) { fax = ax; fay = ay; faz = az; ema_init = true; }
    fax += ALPHA * (ax - fax);
    fay += ALPHA * (ay - fay);
    faz += ALPHA * (az - faz);

    // Tilt angle of the sensor's X-axis relative to horizontal
    // Adjust axis mapping to match physical sensor orientation on the board
    const float angle_deg =
        atan2f(fax, sqrtf(fay * fay + faz * faz)) * 180.0f / (float)M_PI;

    g_measurement.updateSample(angle_deg);
}
