idf_component_register(
    SRCS "peer_main.c"
    INCLUDE_DIRS "."
    REQUIRES esp_driver_gpio esp_driver_gptimer esp_driver_ledc esp_driver_mcpwm esp_driver_uart esp_timer
)
