idf_component_register(SRCS "pump_control.c" "pump_schedule.c" INCLUDE_DIRS
                       "include" REQUIRES esp_driver_gpio PRIV_REQUIRES esp_timer wifi_utils)
