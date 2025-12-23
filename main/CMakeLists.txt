idf_component_register(SRCS "main.c"
                    INCLUDE_DIRS "."
                    PRIV_REQUIRES 
                        esp_driver_gpio
                        esp_driver_ledc
                        esp_adc
                        esp_driver_spi
                        esp_lcd
                        esp_timer
                        lvgl
                        fatfs
                        lvgl_fs
                        sprite_manager
                        nfc
                        event_bus
                        test_event_consumer
                        ui_demos
                        hw_spi
                        
)