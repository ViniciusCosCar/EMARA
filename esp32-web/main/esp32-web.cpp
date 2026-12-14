// esp32-web.cpp

#include "freertos/FreeRTOS.h"

#include "Arduino.h"
#include "LoRa.hpp"
#include "app_wifi.h"
#include "esp_err.h"
#include "esp_http_server.h"
#include "m5_display.h"
#include "nvs_flash.h"
#include "packet.hpp"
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

volatile bool WRITING_TELEMETRY_JSON = false;

// ---------------------------------------------------------
// HTTP SERVER AND REQUEST HANDLERS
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
        int ret;
        int remaining = req->content_len;

        httpd_resp_set_type(req, "text/plain");

        LOGFI(TAG, "============ TRAJECTORY RECEIVED ============");

        while (remaining > 0)
        {
                if ((ret = httpd_req_recv(req, buf, (remaining < sizeof(buf)) ? remaining : sizeof(buf))) <= 0)
                {
                        if (ret == HTTPD_SOCK_ERR_TIMEOUT) continue;

                        httpd_resp_sendstr(req, "Trajectory reception failed");
                        return ESP_FAIL;
                }

                remaining -= ret;
                LOGFI(TAG, "%.*s", ret, buf);
        }

        LOGFI(TAG, "=============================================");

        httpd_resp_sendstr(req, "Trajectory received successfully");

        return ESP_OK;
}

// ---------------------------------------------------------
// URI DEFINITIONS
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

        esp_err_t ret = httpd_start(&server, &config);

        if (ret == ESP_OK)
        {
                ESP_LOGI(TAG, "Server started successfully, registering URI handlers...");

                httpd_register_uri_handler(server, &index_html_get_uri);
                httpd_register_uri_handler(server, &index_js_get_uri);
                httpd_register_uri_handler(server, &index_css_get_uri);
                httpd_register_uri_handler(server, &telemetry_get_uri);
                httpd_register_uri_handler(server, &trajectory_post_uri);
        }
        else
        {
                ESP_LOGE(TAG, "Failed to start the server");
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

        waypoint_t waypoint = {.lat = static_cast<angle_t>(500), .lng = static_cast<angle_t>(500)};

        // Arduino initialization
        initArduino();

        // Display initialization
        m5_display_start(&waypoint);

        // LoRa initialization
        if (!LoRa_init())
        {
                ESP_LOGE(TAG, "LoRa init failed");
                ESP_ERROR_CHECK(ESP_FAIL);
        }

        ESP_LOGI(TAG, "LoRa initialized successfully");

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

        ESP_LOGI(TAG, "LoRa reception started");

        // -----------------------------------------------------
        // MAIN LOOP
        // -----------------------------------------------------

        while (true)
        {
                uint8_t pck_data[MAX_PACKET_SIZE];

                // Poll LoRa for incoming packets
                size_t datasize = LoRa_receive(pck_data, sizeof(pck_data));

                if (datasize == 0)
                {
                        vTaskDelay(pdMS_TO_TICKS(100));
                        continue;
                }

                ESP_LOGI(TAG, "Received LoRa packet: %u bytes", static_cast<unsigned>(datasize));

                // Deserialize packet
                packet_t* ppck = packet_t::from_buffer(pck_data, datasize);

                if (!ppck)
                {
                        handle_error();
                        continue;
                }

                // Handle packet
                switch (ppck->get_type())
                {
                case TELEMETRY:
                {
                        telemetry_packet_t* ptel = static_cast<telemetry_packet_t*>(ppck);

                        // Update waypoint
                        waypoint.lat = get_angle_t(ptel->get_lat());
                        waypoint.lng = get_angle_t(ptel->get_lng());

                        // Update telemetry ID
                        static uint8_t id = 0;
                        id++;

                        int read =
                            snprintf(CURRENT_TELEMETRY_JSON_BUF, CURRENT_TELEMETRY_JSON_MAXSIZE,
                                     "{\"lat\":%.7f,\"lng\":%.7f,\"id\":%d,\"ok\":1}", waypoint.lat, waypoint.lng, id);

                        if (read < 0 || read >= CURRENT_TELEMETRY_JSON_MAXSIZE)
                        {
                                handle_error();
                                delete ppck;
                                continue;
                        }

                        // Update shared JSON
                        WRITING_TELEMETRY_JSON = true;

                        memcpy(CURRENT_TELEMETRY_JSON, CURRENT_TELEMETRY_JSON_BUF, CURRENT_TELEMETRY_JSON_MAXSIZE);

                        WRITING_TELEMETRY_JSON = false;

                        ESP_LOGI(TAG, "Telemetry updated: %s", CURRENT_TELEMETRY_JSON);

                        break;
                }

                default:
                        ESP_LOGW(TAG, "Unknown packet type: %d", ppck->get_type());
                        break;
                }

                // Free packet
                delete ppck;
        }
}
