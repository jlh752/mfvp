idf_component_register(SRCS "main.c"
                    INCLUDE_DIRS "."
                    PRIV_REQUIRES 
                        nfc
                        event_bus
                        test_event_consumer
                        ui_demos
                        hw_spi
                        display
                        touch
                        lvgl_port
                        storage
                        scene
                        ledstrip
                        button_input
                        
)