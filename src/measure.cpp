#include "measure.h"
#include <freertos/task.h>
#include <esp_log.h>
#include <math.h>

static const char *TAG = "MEASURE";

Measurement g_measurement;

Measurement::Measurement()
    : m_mux(portMUX_INITIALIZER_UNLOCKED)
    , m_state(State::IDLE)
    , m_angle(NAN)
    , m_reference(NAN)
    , m_reference_sigma(NAN)
    , m_threshold(0.2f)
    , m_sigma(NAN)
    , m_mean(NAN)
    , m_last_sample(NAN)
    , m_buf{}
    , m_head(0)
    , m_count(0)
    , m_start_req(false)
    , m_start_thr(0.2f)
    , m_abort_req(false)
    , m_reset_req(false)
{
}

void Measurement::setSensorError(const std::string& msg)
{
    m_sensor_error = msg;
    if (!msg.empty())
        ESP_LOGE(TAG, "Sensor error: %s", msg.c_str());
}

void Measurement::requestStart(float threshold)
{
    m_start_thr = threshold;
    m_start_req = true;
    ESP_LOGI(TAG, "Measurement start requested, threshold=%.3f°", threshold);
}

void Measurement::requestAbort()
{
    m_abort_req = true;
    ESP_LOGI(TAG, "Measurement aborted");
}

void Measurement::reset()
{
    m_reset_req = true;
    ESP_LOGI(TAG, "Reset requested");
}

void Measurement::updateSample(float angle_deg)
{
    if (m_reset_req) {
        m_reset_req = false;
        m_abort_req = false;
        m_start_req = false;
        taskENTER_CRITICAL(&m_mux);
        m_state           = State::IDLE;
        m_angle           = m_reference = m_reference_sigma = NAN;
        m_sigma           = m_mean = m_last_sample = NAN;
        m_head            = m_count = 0;
        taskEXIT_CRITICAL(&m_mux);
        ESP_LOGI(TAG, "Reset");
        return;
    }

    if (m_abort_req) {
        m_abort_req = false;
        taskENTER_CRITICAL(&m_mux);
        m_state  = State::IDLE;
        m_head   = m_count = 0;
        m_mean   = m_sigma = NAN;
        taskEXIT_CRITICAL(&m_mux);
        return;
    }

    if (m_start_req) {
        m_start_req = false;
        taskENTER_CRITICAL(&m_mux);
        m_state     = State::MEASURING;
        m_threshold = m_start_thr;
        m_head      = m_count = 0;
        m_mean      = m_sigma = NAN;
        taskEXIT_CRITICAL(&m_mux);
    }

    if (m_state != State::MEASURING) return;

    // Update circular buffer
    m_last_sample  = angle_deg;
    m_buf[m_head]  = angle_deg;
    m_head         = (m_head + 1) % WINDOW;
    if (m_count < WINDOW) m_count++;

    // Two-pass mean and sample std dev over the window
    float sum = 0;
    for (int i = 0; i < m_count; i++) sum += m_buf[i];
    const float mean = sum / m_count;
    float sq_sum = 0;
    for (int i = 0; i < m_count; i++) {
        const float d = m_buf[i] - mean;
        sq_sum += d * d;
    }
    const float sigma = (m_count > 1) ? sqrtf(sq_sum / (m_count - 1)) : NAN;

    taskENTER_CRITICAL(&m_mux);
    m_mean  = mean;
    m_sigma = sigma;
    taskEXIT_CRITICAL(&m_mux);

    if (m_count >= WINDOW && !isnan(sigma) && sigma <= m_threshold) {
        taskENTER_CRITICAL(&m_mux);
        m_angle = mean;
        if (isnan(m_reference)) {
            m_reference       = m_angle;
            m_reference_sigma = sigma;
        }
        m_state = State::IDLE;
        taskEXIT_CRITICAL(&m_mux);
        ESP_LOGI(TAG, "Measurement complete: angle=%.3f° σ=%.4f° (%d samples)",
                 mean, sigma, m_count);
    }
}

MeasSnapshot Measurement::snapshot() const
{
    MeasSnapshot s;
    taskENTER_CRITICAL(&m_mux);
    s.measuring   = (m_state == State::MEASURING);
    s.angle       = m_angle;
    s.mean        = s.measuring ? m_mean : NAN;
    s.last_sample = m_last_sample;
    s.reference   = m_reference;
    s.sigma       = m_sigma;
    s.n           = m_count;
    s.threshold   = m_threshold;
    taskEXIT_CRITICAL(&m_mux);

    s.reference_sigma = m_reference_sigma;
    s.window       = WINDOW;
    s.sensor_ok    = m_sensor_error.empty();
    s.sensor_error = m_sensor_error;
    return s;
}
