idf_component_register(SRCS "main.c" "hal_esp32.c"
                       INCLUDE_DIRS "."
                       REQUIRES gbcore
                       PRIV_REQUIRES esp_timer
                       EMBED_FILES "rom.gb")