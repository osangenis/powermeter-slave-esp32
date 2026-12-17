idf_component_register(SRCS "power_link.c"
                       INCLUDE_DIRS "include"
                       PRIV_REQUIRES esp_http_client esp_http_server esp_timer net_wifi app_config)
