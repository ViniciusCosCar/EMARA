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
#include "sdkconfig.h"
#include "trajectory.hpp"
#include "utils.h"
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

#define CURRENT_TELEMETRY_JSON_MAXSIZE 128
char CURRENT_TELEMETRY_JSON[CURRENT_TELEMETRY_JSON_MAXSIZE]     = "{\"ok\":0}";
char CURRENT_TELEMETRY_JSON_BUF[CURRENT_TELEMETRY_JSON_MAXSIZE] = "{\"ok\":0}";
volatile bool WRITING_TELEMETRY_JSON                            = false;

#if CONFIG_TRACKER_SIMULATION

// ---------------------------------------------------------
// TELEMETRY SIMULATOR
// ---------------------------------------------------------

waypoint_t current_pos;
void telemetry_simulation_task(void*)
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
#else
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

struct qitem_t
{
        uint8_t source;
        union
        {
                int int_v;
                void* vp_v;
        };
};
#define QUEUE_SIZE 10
QueueHandle_t Queue;

// callback to be called on ISR and append to queue
void IRAM_ATTR ISRcallback_on_pck_rx(int packet_len)
{
        qitem_t qitem    = {.source = LORA_PACKET_RECEIVED, .int_v = packet_len};
        BaseType_t woken = pdFALSE;
        xQueueSendFromISR(Queue, &qitem, &woken);
        if (woken) portYIELD_FROM_ISR();
}
#endif

// ---------------------------------------------------------
//  HTTP SERVER AND REQUEST HANDLERS
// ---------------------------------------------------------

// GET: index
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
// GET: telemetry
esp_err_t telemetry_get_handler(httpd_req_t* req)
{
        httpd_resp_set_type(req, "application/json");
        return httpd_resp_sendstr(req, (!WRITING_TELEMETRY_JSON) ? CURRENT_TELEMETRY_JSON
                                                                 : "Failure in returning telemetry data. Try again.");
}

// POST: trajectory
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

// ---------------------------------------------------------
//  URI DEFINITIONS
// ---------------------------------------------------------

const httpd_uri_t index_html_get_uri = {
    .uri = "/", .method = HTTP_GET, .handler = index_html_get_handler, .user_ctx = NULL};
const httpd_uri_t index_js_get_uri = {
    .uri = "/dashboard/js/index.js", .method = HTTP_GET, .handler = index_js_get_handler, .user_ctx = NULL};
const httpd_uri_t index_css_get_uri = {
    .uri = "/dashboard/css/index.css", .method = HTTP_GET, .handler = index_css_get_handler, .user_ctx = NULL};
const httpd_uri_t telemetry_get_uri = {
    .uri = "/telemetry", .method = HTTP_GET, .handler = telemetry_get_handler, .user_ctx = NULL};
const httpd_uri_t trajectory_post_uri = {
    .uri = "/trajectory", .method = HTTP_POST, .handler = trajectory_post_handler, .user_ctx = NULL};

// ---------------------------------------------------------
// WEB SERVER
// ---------------------------------------------------------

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

// ---------------------------------------------------------
// MAIN APPLICATION
// ---------------------------------------------------------

void handle_error() { ESP_LOGE(TAG, "Error somewhere :)"); }

extern "C" void app_main(void)
{
        esp_err_t ret;
        waypoint_t waypoint = {
            .lat = static_cast<angle_t>(500), // Stupid initial values so it's
            .lng = static_cast<angle_t>(500), // easily recognizable
        };

        // Arduino initialization
        initArduino();

        // LoRa initialization
        if (!LoRa_init())
        {
                ESP_LOGE(TAG, "LoRa init failed");
                ESP_ERROR_CHECK(ESP_FAIL);
        }
#if !CONFIG_TRACKER_SIMULATION
        // Register LoRa callback on pck. reception
        LoRa_on_receive(callback_on_pck_rx);

        // Queue initialization
        Queue = xQueueCreate(QUEUE_SIZE, sizeof(qitem_t));
        if (Queue == nullptr)
        {
                ESP_ERROR_CHECK(ESP_FAIL);
        }
#endif

        // Display initialization
        m5_display_start(&waypoint);

        // NVS initialization
        ret = nvs_flash_init();
        if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND)
        {
                ESP_ERROR_CHECK(nvs_flash_erase());
                ESP_ERROR_CHECK(nvs_flash_init());
        }

        // Wi-Fi initialization
        ESP_ERROR_CHECK(wifi_init_apsta());

        // Webserver initialization
        httpd_handle_t server = start_webserver();

        if (!server) ESP_ERROR_CHECK(ESP_FAIL);

        // Start LoRa reception
        LoRa_start_receive();

#if CONFIG_TRACKER_SIMULATION
        // Start telemetry packet simulator task
        BaseType_t taskCreated = xTaskCreate(telemetry_simulation_task, "telemetry_sim", 4096, nullptr, 5, nullptr);

        if (taskCreated != pdPASS)
        {
                ESP_LOGE(TAG, "Failed to create telemetry simulation task");
                ESP_ERROR_CHECK(ESP_FAIL);
        }

        // Nothing more to be done by main
        vTaskDelete(nullptr);
#else
        while (true)
        {
                qitem_t qitem;

                xQueueReceive(Queue, &qitem, portMAX_DELAY); // portMAX_DELAY will make it wait indefinetly
                                                             // since INCLUDE_vTaskSuspend is 1

                if (qitem.source == LORA_PACKET_RECEIVED)
                { // In this case, stored value is an int indicating packet size in bytes

                        uint8_t pck_data[MAX_PACKET_SIZE];
                        int datasize = qitem.int_v;

                        if (datasize > MAX_PACKET_SIZE || datasize <= 0)
                        {
                                handle_error();
                                continue;
                        }

                        // Read data from FIFO register
                        bool failed = false;
                        for (int i = 0; i < datasize; i++)
                        {
                                int intres = LoRa_read_intbyte();
                                if (intres < 0)
                                {
                                        failed = true;
                                        break;
                                        ;
                                };
                                pck_data[i] = static_cast<uint8_t>(intres);
                        }
                        if (failed)
                        {
                                handle_error();
                                continue;
                        }

                        // Load data to packet object
                        packet_t* ppck = packet_t::from_buffer(pck_data, datasize);
                        if (!ppck)
                        {
                                handle_error();
                                continue;
                        }

                        // Specific packet handling
                        switch (ppck->get_type())
                        {
                        case TELEMETRY:
                        { // Update telemetry buffer exposed in /telemetry

                                telemetry_packet_t* ptel = static_cast<telemetry_packet_t*>(ppck);

                                // Update current waypoint
                                waypoint.lat = get_angle_t(ptel->get_lat());
                                waypoint.lng = get_angle_t(ptel->get_lng());

                                // Copy
                                static uint8_t id = 0; // Useful so the client can check if the telemetry was updated;
                                id++;                  // it's fine to overflow

                                int read = snprintf(CURRENT_TELEMETRY_JSON_BUF, CURRENT_TELEMETRY_JSON_MAXSIZE,
                                                    "{\"lat\":%.7f,\"lng\":%.7f,\"id\":%d,\"ok\":1}", waypoint.lat,
                                                    waypoint.lng, id);
                                if (read >= CURRENT_TELEMETRY_JSON_MAXSIZE || read < 0)
                                {
                                        handle_error();
                                        break;
                                }

                                WRITING_TELEMETRY_JSON = true;
                                memcpy(CURRENT_TELEMETRY_JSON, CURRENT_TELEMETRY_JSON_BUF,
                                       CURRENT_TELEMETRY_JSON_MAXSIZE);
                                WRITING_TELEMETRY_JSON = false;

                                break;
                        }
                        default:
                                break;

                                // case TRAJECTORY_INTENTION:
                                // {
                                //         break;
                                // }
                                // case TRAJECTORY_INTENTION_OK:
                                // {
                                //         break;
                                // }
                                // case TRAJECTORY_CHUNK:
                                // {
                                //         break;
                                // }
                                // case TRAJECTORY_CHUNK_OK:
                                // {
                                //         break;
                                // }
                                // case TRAJECTORY_FLASHED:
                                // {
                                //         break;
                                // }
                                // case TRAJECTORY_FLASHED_OK:
                                // {
                                //         break;
                                // }
                                // case COMMUNICATION_FAILURE:
                                // {
                                //         break;
                                // }
                                // case COMMUNICATION_FAILURE_OK:
                                // {
                                //         break;
                                // }
                                // }
                                //
                        }

                        // clear the garbage
                        delete ppck;
                }
        }
#endif
}
