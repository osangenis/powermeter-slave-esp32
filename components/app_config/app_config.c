#include "app_config.h"
#include "secrets.h" /* generated from .env, see CMakeLists.txt */

/* the trailing empty entry keeps the array valid when no network is configured */
const wifi_network_t APP_WIFI_NETWORKS[] = { SECRET_WIFI_NETWORKS { NULL, NULL } };
const size_t APP_WIFI_NETWORK_COUNT = SECRET_WIFI_NETWORK_COUNT;

const char *const APP_DEMO_SERVER_URL = SECRET_DEMO_SERVER_URL;

const char *const APP_WALLBOX_USER = SECRET_WALLBOX_USER;
const char *const APP_WALLBOX_PASSWORD = SECRET_WALLBOX_PASSWORD;
