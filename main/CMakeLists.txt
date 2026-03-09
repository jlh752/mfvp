idf_component_register(SRCS "main.c"
                    INCLUDE_DIRS "."
                    PRIV_REQUIRES 
                        nfc
                        event_bus
                        test_event_consumer
                        hw_spi
                        hw_i2c
                        display
                        touch
                        lvgl_port
                        storage
                        scene
                        ledstrip
                        button_input
                        encoder_input
                        pot_input
                        drv2605
                        sound
                        
)