#include "web_server.h"
#include "measure.h"
#include "web_ui.h"   // auto-generated – INDEX_HTML_GZ / INDEX_HTML_GZ_LEN
#include "config.h"
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>
#include <esp_log.h>
#include <math.h>
#include <string>

static const char *TAG = "WEB";

static AsyncWebServer server(HTTP_PORT);

// ---------------------------------------------------------------------------
// HTTP handlers
// ---------------------------------------------------------------------------

static void onIndex(AsyncWebServerRequest *request)
{
    AsyncWebServerResponse *resp = request->beginResponse(
        200, "text/html", INDEX_HTML_GZ, INDEX_HTML_GZ_LEN);
    resp->addHeader("Content-Encoding", "gzip");
    resp->addHeader("Cache-Control", "no-cache");
    request->send(resp);
}

static void onApiData(AsyncWebServerRequest *request)
{
    const MeasSnapshot s = g_measurement.snapshot();

    JsonDocument doc;
    doc["state"]     = s.measuring ? "measuring" : "idle";
    doc["samples"]   = s.n;
    doc["window"]    = s.window;
    doc["threshold"] = s.threshold;

    if (isnan(s.sigma))                              doc["sigma"]      = nullptr;
    else                                             doc["sigma"]      = s.sigma;
    if (isnan(s.angle))                              doc["angle"]      = nullptr;
    else                                             doc["angle"]      = s.angle;
    if (isnan(s.mean))                               doc["mean"]       = nullptr;
    else                                             doc["mean"]       = s.mean;
    if (isnan(s.last_sample))                        doc["last_sample"]= nullptr;
    else                                             doc["last_sample"]= s.last_sample;
    if (isnan(s.reference))                          doc["reference"]        = nullptr;
    else                                             doc["reference"]        = s.reference;
    if (isnan(s.reference_sigma))                    doc["reference_sigma"]  = nullptr;
    else                                             doc["reference_sigma"]  = s.reference_sigma;
    if (isnan(s.angle) || isnan(s.reference))        doc["difference"] = nullptr;
    else                                             doc["difference"] = s.angle - s.reference;
    if (isnan(s.mean) || isnan(s.reference))         doc["live_diff"]  = nullptr;
    else                                             doc["live_diff"]  = s.mean - s.reference;

    JsonObject sensor  = doc["sensor"].to<JsonObject>();
    sensor["ok"]       = s.sensor_ok;
    if (!s.sensor_ok)  sensor["error"] = s.sensor_error;

    std::string body;
    serializeJson(doc, body);
    request->send(200, "application/json", body.c_str());
}

static void onMeasureStart(AsyncWebServerRequest *request)
{
    const float thr = request->hasParam("threshold")
        ? request->getParam("threshold")->value().toFloat()
        : g_measurement.snapshot().threshold;
    g_measurement.requestStart(thr);
    request->send(200);
}

static void onMeasureAbort(AsyncWebServerRequest *request)
{
    g_measurement.requestAbort();
    request->send(200);
}

static void onReset(AsyncWebServerRequest *request)
{
    g_measurement.reset();
    request->send(200);
}

// ---------------------------------------------------------------------------

void webServerBegin()
{
    server.on("/",                  HTTP_GET,  onIndex);
    server.on("/api/data",          HTTP_GET,  onApiData);
    server.on("/api/measure/start", HTTP_POST, onMeasureStart);
    server.on("/api/measure/abort", HTTP_POST, onMeasureAbort);
    server.on("/api/reset",         HTTP_POST, onReset);

    server.onNotFound([](AsyncWebServerRequest *request) {
        request->send(404, "text/plain", "Not found");
    });

    server.begin();
    ESP_LOGI(TAG, "Web server started on port %d", HTTP_PORT);
}
