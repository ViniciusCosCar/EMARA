// esp32-web.cpp

#include "freertos/FreeRTOS.h"

#include "Arduino.h"
#include "LoRa.hpp"
#include "app_wifi.h"
#include "esp_err.h"
#include "esp_http_server.h"
#include "freertos/idf_additions.h"
#include "freertos/projdefs.h"
#include "m5_display.h"
#include "nvs_flash.h"
#include "packet.hpp"
#include "trajectory.hpp"
#include "utils.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace Packet;
using namespace Trajectory;

const char* TAG = "webserver";

extern const char index_html_start[] asm("_binary_index_html_start");
extern const char index_html_end[] asm("_binary_index_html_end");
extern const char index_js_start[] asm("_binary_index_js_start");
extern const char index_js_end[] asm("_binary_index_js_end");
extern const char index_css_start[] asm("_binary_index_css_start");
extern const char index_css_end[] asm("_binary_index_css_end");

// interrupt source bits
/*
 * The prefix points to the desired receiver task:
 * 	* LORA -> system_lora_machine_state()
 * 	* DB -> system_dashboard_machine_state()
 * */
#define LORA_PACKET_RECEIVED 0x01

#define DB_SEND_TRAJECTORY 0x02
#define DB_CANCEL_SEND 0x03
#define DB_TELEMETRY_RECEIVED 0x04
#define DB_SEND_SUCCESSFULL 0x05
#define DB_SEND_FAILED 0x06

#define CURRENT_TELEMETRY_JSON_MAXSIZE 128
char CURRENT_TELEMETRY_JSON[CURRENT_TELEMETRY_JSON_MAXSIZE]     = "{\"ok\":0}";
char CURRENT_TELEMETRY_JSON_BUF[CURRENT_TELEMETRY_JSON_MAXSIZE] = "{\"ok\":0}";
volatile bool WRITING_TELEMETRY_JSON                            = false;

struct qitem_t
{
        uint8_t source;
        union
        {
                int int_v;
                void* vp_v;
        };
};
#define QUEUE_SIZE 3
QueueHandle_t Queue = xQueueCreate(QUEUE_SIZE, sizeof(qitem_t));
// —————————————————————————————————————————————————————————————————————————
//  webserver and request handlers
// —————————————————————————————————————————————————————————————————————————
// —— GET
// index
esp_err_t index_html_get_handler(httpd_req_t* req)
{
        httpd_resp_set_type(req, "text/html");
        return httpd_resp_send(req, index_html_start, index_html_end - index_html_start);
}
esp_err_t index_js_get_handler(httpd_req_t* req)
{
        httpd_resp_set_type(req, "application/javascript");
        return httpd_resp_send(req, index_js_start, index_js_end - index_js_start);
}
esp_err_t index_css_get_handler(httpd_req_t* req)
{
        httpd_resp_set_type(req, "text/css");
        return httpd_resp_send(req, index_css_start, index_css_end - index_css_start);
}
esp_err_t telemetry_get_handler(httpd_req_t* req)
{
        httpd_resp_set_type(req, "application/json");
        return httpd_resp_sendstr(req, (!WRITING_TELEMETRY_JSON) ? CURRENT_TELEMETRY_JSON
                                                                 : "Failure in returning telemetry data. Try again.");
}

// —— POST
// trajectory
esp_err_t trajectory_post_handler(httpd_req_t* req)
{
        char buf[128];
        int ret, remaining = req->content_len;

        httpd_resp_set_type(req, "text/plain");

        LOGFI(TAG, "============ TRAJECTORY RECEIVED ============");
        while (remaining > 0)
        {
                // read data for the request
                if ((ret = httpd_req_recv(req, buf, (remaining < sizeof buf) ? (remaining) : (sizeof buf))) <= 0)
                {
                        if (ret == HTTPD_SOCK_ERR_TIMEOUT)
                        {
                                // retry receiving if timeout occoured
                                continue;
                        }
                        httpd_resp_sendstr(req, "Trajectory reception failed");
                        return ESP_FAIL;
                }
                remaining -= ret;

                // log data received
                LOGFI(TAG, "%.*s", ret, buf);
        }
        LOGFI(TAG, "=============================================");

        // end response
        httpd_resp_sendstr(req, "Trajectory received successfully");

        return ESP_OK;
}

// —— uri
// index
const httpd_uri_t index_html_get_uri = {
    .uri = "/", .method = HTTP_GET, .handler = index_html_get_handler, .user_ctx = NULL};
const httpd_uri_t index_js_get_uri = {
    .uri = "/dashboard/js/index.js", .method = HTTP_GET, .handler = index_js_get_handler, .user_ctx = NULL};
const httpd_uri_t index_css_get_uri = {
    .uri = "/dashboard/css/index.css", .method = HTTP_GET, .handler = index_css_get_handler, .user_ctx = NULL};
// telemetry
const httpd_uri_t telemetry_get_uri = {
    .uri = "/telemetry", .method = HTTP_GET, .handler = telemetry_get_handler, .user_ctx = NULL};
// trajectory
const httpd_uri_t trajectory_post_uri = {
    .uri = "/trajectory", .method = HTTP_POST, .handler = trajectory_post_handler, .user_ctx = NULL};

// —— webserver
httpd_handle_t start_webserver()
{

        httpd_handle_t server = NULL;
        httpd_config_t config = HTTPD_DEFAULT_CONFIG();
        esp_err_t ret;

        ret = httpd_start(&server, &config);
        if (ret == ESP_OK)
        {
                ESP_LOGI(TAG, "Server started successfully, registering URI handlers...");
                // index
                httpd_register_uri_handler(server, &index_html_get_uri);
                httpd_register_uri_handler(server, &index_js_get_uri);
                httpd_register_uri_handler(server, &index_css_get_uri);
                httpd_register_uri_handler(server, &telemetry_get_uri);
                // trajectory
                httpd_register_uri_handler(server, &trajectory_post_uri);
        }
        else
        {
                ESP_LOGI(TAG, "Failed to start the server");
        }

        return server;
}

// Publishes simulated GPS positions using the same JSON interface as LoRa.
waypoint_t current_pos;
void telemetry_simulation_task(void* pvParameters)
{
        constexpr double CENTER_LAT     = 40.1794797;
        constexpr double CENTER_LNG     = -8.4180974;
        constexpr double RADIUS_DEGREES = 0.0010;

        double angle = 0.0;
        uint32_t id  = 0;

        while (true)
        {
                const double lat = CENTER_LAT + RADIUS_DEGREES * cos(angle);
                const double lng = CENTER_LNG + RADIUS_DEGREES * sin(angle);

                const int written = snprintf(CURRENT_TELEMETRY_JSON_BUF, CURRENT_TELEMETRY_JSON_MAXSIZE,
                                             "{\"lat\":%.7f,\"lng\":%.7f,\"id\":%lu,\"ok\":1}", lat, lng,
                                             static_cast<unsigned long>(id++));

                if (written > 0 && written < CURRENT_TELEMETRY_JSON_MAXSIZE)
                {
                        WRITING_TELEMETRY_JSON = true;
                        memcpy(CURRENT_TELEMETRY_JSON, CURRENT_TELEMETRY_JSON_BUF, static_cast<size_t>(written) + 1);
                        WRITING_TELEMETRY_JSON = false;
                        current_pos.lat        = lat;
                        current_pos.lng        = lng;
                        ESP_LOGI(TAG, "%s", CURRENT_TELEMETRY_JSON);
                }
                else
                {
                        ESP_LOGE(TAG, "Failed to format simulated telemetry");
                }

                angle += 0.10;
                if (angle >= TWO_PI)
                {
                        angle -= TWO_PI;
                }

                vTaskDelay(pdMS_TO_TICKS(1000));
        }
}

// —————————————————————————————————————————————————————————————————————————
//  main application
// —————————————————————————————————————————————————————————————————————————
void handle_error() {}
extern "C" void app_main(void)
{
        esp_err_t ret;

        initArduino();
        m5_display_start(&current_pos);

        // nvs_flash
        ret = nvs_flash_init();
        if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND)
        {
                ESP_ERROR_CHECK(nvs_flash_erase());
                ESP_ERROR_CHECK(nvs_flash_init());
        }
        // wifi
        ESP_ERROR_CHECK(wifi_init_apsta());

        // webserver
        httpd_handle_t server = start_webserver();
        if (!server) ESP_ERROR_CHECK(ESP_FAIL);

        // run the simulator alongside the HTTP server.
        BaseType_t taskCreated = xTaskCreate(telemetry_simulation_task, "telemetry_sim", 4096, nullptr, 5, nullptr);

        if (taskCreated != pdPASS)
        {
                ESP_LOGE(TAG, "Failed to create telemetry simulation task");
                ESP_ERROR_CHECK(ESP_FAIL);
        }

        // the simulator runs in its own task; app_main can now finish.
        vTaskDelete(nullptr);
}
