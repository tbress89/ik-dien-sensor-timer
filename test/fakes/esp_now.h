#pragma once
// Fake ESP-NOW: sent messages are recorded, received ones are delivered by the test.
#include <cstdint>
#include "WiFi.h"
typedef int esp_err_t;
#define ESP_OK 0
struct esp_now_recv_info_t { uint8_t* src_addr; uint8_t* des_addr; void* rx_ctrl; };
struct esp_now_peer_info_t { uint8_t peer_addr[6]; uint8_t lmk[16]; uint8_t channel; wifi_interface_t ifidx; bool encrypt; void* priv; };
typedef void (*esp_now_recv_cb_t)(const esp_now_recv_info_t*, const uint8_t*, int);
esp_err_t esp_now_init();
esp_err_t esp_now_register_recv_cb(esp_now_recv_cb_t cb);
esp_err_t esp_now_send(const uint8_t* mac, const uint8_t* data, size_t len);
bool esp_now_is_peer_exist(const uint8_t* mac);
esp_err_t esp_now_add_peer(const esp_now_peer_info_t* p);
