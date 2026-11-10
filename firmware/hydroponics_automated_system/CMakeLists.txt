cmake_minimum_required(VERSION 3.22)

#
# This file is generated only once,
# and is not re-generated if converter is called multiple times.
#
# User is free to modify the file as much as necessary
#

# Setup compiler settings
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)


# Define the build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

# Set the project name
set(CMAKE_PROJECT_NAME hydroponics_automated_system)

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Core project settings
project(${CMAKE_PROJECT_NAME})
message("Build type: " ${CMAKE_BUILD_TYPE})

# Enable CMake support for ASM and C languages
enable_language(C ASM)

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME})

target_link_options(${PROJECT_NAME} PRIVATE
    -u _printf_float
)

# Add STM32CubeMX generated sources
add_subdirectory(cmake/stm32cubemx)

# Link directories setup
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined library search paths
)

# Add sources to executable
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user sources here
    ${CMAKE_SOURCE_DIR}/my_drivers/ds3231/ds3231.c
    ${CMAKE_SOURCE_DIR}/interfaces/rtc/rtc.c
    ${CMAKE_SOURCE_DIR}/my_drivers/sht30/sht30.c
    ${CMAKE_SOURCE_DIR}/my_drivers/onewire/onewire.c
    ${CMAKE_SOURCE_DIR}/my_drivers/ds18b20/ds18b20.c
    ${CMAKE_SOURCE_DIR}/interfaces/water_temp_sensor/water_temp_sensor.c
    ${CMAKE_SOURCE_DIR}/interfaces/temp_hum_sensor_iface/temp_hum_sensor_iface.c
    ${CMAKE_SOURCE_DIR}/my_drivers/fatfs_sd/fatfs_sd.c
    ${CMAKE_SOURCE_DIR}/my_middleware/fatfs/diskio.c
    ${CMAKE_SOURCE_DIR}/my_middleware/fatfs/ff.c
    ${CMAKE_SOURCE_DIR}/my_middleware/fatfs/ffsystem.c
    ${CMAKE_SOURCE_DIR}/my_middleware/fatfs/ffunicode.c
    ${CMAKE_SOURCE_DIR}/my_middleware/analog_manager/analog_manager.c
    ${CMAKE_SOURCE_DIR}/interfaces/logger/logger.c
    ${CMAKE_SOURCE_DIR}/common/filters/moving_average.c
    ${CMAKE_SOURCE_DIR}/interfaces/ec_sensor_iface/ec_sensor_iface.c
    ${CMAKE_SOURCE_DIR}/interfaces/ph_sensor_iface/ph_sensor_iface.c
    ${CMAKE_SOURCE_DIR}/interfaces/light_sensor_iface/light_sensor_iface.c
    ${CMAKE_SOURCE_DIR}/my_drivers/st7066u_lcd_controller/st7066u_lcd_controller.c
    ${CMAKE_SOURCE_DIR}/interfaces/display_iface/display_iface.c
    ${CMAKE_SOURCE_DIR}/my_utils/delay_us/delay_us.c
    ${CMAKE_SOURCE_DIR}/my_middleware/i2c_manager/i2c_manager.c
    ${CMAKE_SOURCE_DIR}/my_drivers/bh1750/bh1750.c
    ${CMAKE_SOURCE_DIR}/my_drivers/ky_040/ky_040.c
)

# Add include paths
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined include paths
    ${CMAKE_SOURCE_DIR}/my_drivers
    ${CMAKE_SOURCE_DIR}/interfaces
    ${CMAKE_SOURCE_DIR}/my_middleware
    ${CMAKE_SOURCE_DIR}/my_utils
    ${CMAKE_SOURCE_DIR}/common
)

# Add project symbols (macros)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined symbols
)

# Remove wrong libob.a library dependency when using cpp files
list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
    stm32cubemx

    # Add user defined libraries
)
