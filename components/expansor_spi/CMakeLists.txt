idf_component_register(SRCS "expansor_spi.c"
                               "expansor_mcp23s17.c"
                               "expansor_mcp3008.c"
                               "expansor_max31855.c"
                       INCLUDE_DIRS "."
                       REQUIRES sensor_interface
                       PRIV_REQUIRES driver freertos spi_master)