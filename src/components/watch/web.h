#pragma once
#include <stdint.h>
#include "esp_http_client.h"
esp_http_client_handle_t web_open(const char *url, int64_t *size, int *status);
int web_read(esp_http_client_handle_t c, char *to, int n);
