#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/portmacro.h>
#include <string>

struct MeasSnapshot {
    bool        measuring;
    float       angle;           // final mean after completion (NAN while measuring)
    float       mean;            // current window mean while measuring (NAN otherwise)
    float       last_sample;     // last single sample fed to the window (always, NAN after reset)
    float       reference;
    float       reference_sigma; // sigma of the measurement that set the reference (NAN if none)
    float       sigma;
    int         n;               // samples currently in the window (0..WINDOW)
    int         window;          // WINDOW constant
    float       threshold;
    bool        sensor_ok;
    std::string sensor_error;
};

class Measurement {
public:
    Measurement();

    // Called from loop() task on every sensor reading
    void updateSample(float angle_deg);

    // Set or clear a sensor error message (pass "" to clear)
    void setSensorError(const std::string& msg);

    // Called from web handlers (TCP task)
    void requestStart(float threshold);
    void requestAbort();
    void reset();

    MeasSnapshot snapshot() const;

private:
    enum class State : uint8_t { IDLE, MEASURING };

    static constexpr int WINDOW      = 10 * 10;  // 10 seconds at 10Hz

    mutable portMUX_TYPE m_mux;
    State     m_state;
    float     m_angle;
    float     m_reference;
    float     m_reference_sigma;
    float     m_threshold;
    float     m_sigma;
    float     m_mean;
    float     m_last_sample;
    float     m_buf[WINDOW];
    int       m_head;
    int       m_count;
    std::string m_sensor_error;

    volatile bool  m_start_req;
    volatile float m_start_thr;
    volatile bool  m_abort_req;
    volatile bool  m_reset_req;
};

extern Measurement g_measurement;
