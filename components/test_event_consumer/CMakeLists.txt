idf_component_register(
    SRCS
        "test_event_consumer.c"
    INCLUDE_DIRS
        "include"
    PRIV_REQUIRES
        event_bus
)
