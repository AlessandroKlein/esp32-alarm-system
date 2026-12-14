idf_component_register(SRCS "web_server.c"
                               "api_handlers.c"
                               "mqtt_ha.c"
                               "auth_jwt.c"
                               "credential_security.c"
                               "web_ui_embedded.c"
                       INCLUDE_DIRS "."
                       REQUIRES alarm_core sensor_interface comm_protocols storage rtc_driver
                       PRIV_REQUIRES esp_http_server esp_https_server mqtt cjson freertos mbedtls
                       EMBED_FILES "web_ui/index.html.gz"
                                   "web_ui/app.js.gz"
                                   "web_ui/style.css.gz"
                                   "web_ui/manifest.json"
                                   "web_ui/favicon.ico")