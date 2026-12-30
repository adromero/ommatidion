#include "web.h"
#include "esp_crt_bundle.h"

esp_http_client_handle_t web_open(const char *url, int64_t *size, int *status)
{
    esp_http_client_config_t cfg = { .url = url, .crt_bundle_attach = esp_crt_bundle_attach, .timeout_ms = 15000,
                                     .buffer_size = 4096, .buffer_size_tx = 2048, .user_agent = "ommatidion" };
    esp_http_client_handle_t c = esp_http_client_init(&cfg);
    *status = 0;
    for (int hop = 0; c && hop < 5; hop++) {
        if (esp_http_client_open(c, 0) != ESP_OK) break;
        *size = esp_http_client_fetch_headers(c);
        *status = esp_http_client_get_status_code(c);
        if (*status == 200) return c;
        if (*status < 300 || *status >= 400 || esp_http_client_set_redirection(c) != ESP_OK) break;
        esp_http_client_close(c);
    }
    if (c) esp_http_client_cleanup(c);
    return NULL;
}

int web_read(esp_http_client_handle_t c, char *to, int n)
{
    int k = 0;
    while (k < n) {
        int r = esp_http_client_read(c, to + k, n - k);
        if (r < 0) return -1;
        if (!r) break;
        k += r;
    }
    return k;
}
