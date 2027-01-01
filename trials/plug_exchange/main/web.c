// SPDX-License-Identifier: MPL-2.0
#include "web.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "plug_task.h"

// Un mot de passe connu de tous : ce réseau ne sert que des données d'essai, et seulement pendant la mesure.
#define NETWORK "Chaudavant-essai"
#define PASSWORD "essai-web"
#define STATION_MAX 2 // Le téléphone et une prise en 2.x.
#define DURATION_MAX_MS (10 * 60 * 1000)
#define PLUG_PERIOD_MS 10000
#define FILLER_SIZE 12000 // Avec le reste, l'ordre de grandeur d'une vraie page.
#define BODY_MAX 1024

static const char PAGE[] =
    "<!doctype html><meta charset=utf-8><meta name=viewport content='width=device-width'>"
    "<title>Essai</title><body style='font:20px sans-serif;margin:2em'><h1>Essai du serveur web</h1>"
    "<p id=s>Ne touchez à rien.</p><progress id=p max=100 value=0 style='width:100%'></progress><script>"
    "const N=100,t=[];let bad=0;const w=ms=>new Promise(r=>setTimeout(r,ms));"
    "async function one(i){const a=performance.now();try{"
    "const r=await fetch('/data?'+i,{cache:'no-store'});const x=await r.text();"
    "const q=await fetch('/save',{method:'POST',body:'x'.repeat(800)});"
    "if(!r.ok||!q.ok||x.length!=12000)throw 0;t.push(performance.now()-a)}catch(e){bad++;await w(500)}}"
    "(async()=>{for(let i=0;i<N;i+=2){await Promise.all([one(i),one(i+1)]);p.value=i+2;await w(600)}"
    "t.sort((a,b)=>a-b);const m=t.length?Math.round(t[t.length>>1])+' ms median, '+Math.round(t[t.length-1])+' ms max':'-';"
    "const text=t.length+' ok, '+bad+' failed, '+m;s.textContent='Fini : '+text;"
    "for(let k=0;k<5;k++){try{await fetch('/result',{method:'POST',body:text});break}catch(e){await w(1000)}}})()</script>";

static volatile bool finished;
static volatile uint32_t served;

static esp_err_t send_page(httpd_req_t *request)
{
    printf("WEB page opened\n");
    return httpd_resp_send(request, PAGE, HTTPD_RESP_USE_STRLEN);
}

static esp_err_t send_data(httpd_req_t *request)
{
    static const char LINE[] = "0123456789012345678901234567890123456789"; // 40 caractères.
    httpd_resp_set_type(request, "text/plain");
    char block[sizeof(LINE) * 10];
    size_t used = 0;
    for (int i = 0; i < 10; i++) {
        memcpy(block + used, LINE, sizeof(LINE) - 1);
        used += sizeof(LINE) - 1;
    }
    for (size_t sent = 0; sent < FILLER_SIZE; sent += used) {
        if (httpd_resp_send_chunk(request, block, used) != ESP_OK) {
            return ESP_FAIL;
        }
    }
    served++;
    return httpd_resp_send_chunk(request, NULL, 0);
}

static bool receive(httpd_req_t *request, char *body)
{
    if (request->content_len >= BODY_MAX) {
        return false;
    }
    size_t used = 0;
    while (used < request->content_len) {
        int count = httpd_req_recv(request, body + used, request->content_len - used);
        if (count <= 0) {
            return false;
        }
        used += count;
    }
    body[used] = 0;
    return true;
}

static esp_err_t save(httpd_req_t *request)
{
    static char body[BODY_MAX]; // Le serveur traite une demande à la fois.
    if (!receive(request, body)) {
        return ESP_FAIL;
    }
    if (strcmp(request->uri, "/result") == 0) {
        printf("WEB RESULT %s\n", body);
        finished = served > 0; // Sinon, un onglet resté ouvert renvoie le résultat de l'essai précédent.
    }
    return httpd_resp_sendstr(request, "ok");
}

static void on_station(void *context, esp_event_base_t base, int32_t id, void *data)
{
    printf("WEB station %s\n", id == WIFI_EVENT_AP_STACONNECTED ? "joined" : "left");
}

static bool open_network(void)
{
    static esp_netif_t *interface;
    const wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    wifi_config_t config = {.ap = {.ssid = NETWORK,
                                   .password = PASSWORD,
                                   .authmode = WIFI_AUTH_WPA2_PSK,
                                   .channel = 6,
                                   .max_connection = STATION_MAX}};
    esp_err_t loop = esp_netif_init() == ESP_OK ? esp_event_loop_create_default() : ESP_FAIL;
    if (loop != ESP_OK && loop != ESP_ERR_INVALID_STATE) {
        return false;
    }
    if (interface == NULL) {
        interface = esp_netif_create_default_wifi_ap();
        esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_AP_STACONNECTED, on_station, NULL);
        esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_AP_STADISCONNECTED, on_station, NULL);
    }
    return interface && esp_wifi_init(&init) == ESP_OK && esp_wifi_set_storage(WIFI_STORAGE_RAM) == ESP_OK &&
           esp_wifi_set_mode(WIFI_MODE_AP) == ESP_OK && esp_wifi_set_config(WIFI_IF_AP, &config) == ESP_OK &&
           esp_wifi_start() == ESP_OK;
}

static bool start_server(httpd_handle_t *server)
{
    static const httpd_uri_t ROUTES[] = {
        {.uri = "/", .method = HTTP_GET, .handler = send_page},
        {.uri = "/data", .method = HTTP_GET, .handler = send_data},
        {.uri = "/save", .method = HTTP_POST, .handler = save},
        {.uri = "/result", .method = HTTP_POST, .handler = save},
    };
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.max_open_sockets = 4;
    config.lru_purge_enable = true;
    if (httpd_start(server, &config) != ESP_OK) {
        return false;
    }
    for (size_t i = 0; i < sizeof(ROUTES) / sizeof(ROUTES[0]); i++) {
        httpd_register_uri_handler(*server, &ROUTES[i]);
    }
    return true;
}

// Une recherche, puis une vraie connexion : comme pendant une mise en service. Le WiFi de la prise est déjà coupé.
static void use_plug(void)
{
    static found_plug_t found[PLUG_FOUND_MAX];
    int64_t start = esp_timer_get_time();
    int count = plug_search(found);
    bool done = !plug_is_known() || plug_switch_wifi(false);
    printf("WEB plug: %d found, connection %s, %d ms, %" PRIu32 " pages served\n", count, done ? "ok" : "FAILED",
           (int)((esp_timer_get_time() - start) / 1000), served);
}

bool web_run(void (*print_memory)(const char *when))
{
    httpd_handle_t server = NULL;
    finished = false;
    served = 0;
    print_memory("before the web server");
    bool open = open_network();
    if (open) {
        print_memory("with the network open");
        open = start_server(&server);
    }
    if (open) {
        print_memory("with the web server");
        printf("WEB READY: join %s, password %s, open http://192.168.4.1\n", NETWORK, PASSWORD);
        int64_t end = esp_timer_get_time() + DURATION_MAX_MS * 1000LL;
        while (!finished && esp_timer_get_time() < end) {
            use_plug();
            print_memory("web server and Bluetooth");
            for (int waited = 0; !finished && waited < PLUG_PERIOD_MS; waited += 200) {
                vTaskDelay(pdMS_TO_TICKS(200));
            }
        }
        printf("WEB %s\n", finished ? "done" : "no result in time");
        httpd_stop(server);
    } else {
        printf("WEB FAILED to start\n");
    }
    esp_wifi_stop();
    esp_wifi_deinit();
    print_memory("after the web server");
    return open;
}
