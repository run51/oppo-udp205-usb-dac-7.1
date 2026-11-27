cmake_minimum_required(VERSION 3.21)
include($ENV{XMOS_CMAKE_PATH}/xcommon.cmake)
project(app_oppo205_mch)

# Replacement USB DAC firmware for the XMOS XU216 of the OPPO UDP-205 (stereo audio board 7UDP1605):
# USB (XUD) on tile 1, I2S 8 channels on tile 0, the OPPO player's I2C interface on tile 1. No MQA.
set(APP_HW_TARGET oppo205.xn)
set(APP_DEPENDENT_MODULES "lib_xua(5.2.0)"
                          "lib_i2c(6.4.0)")
set(APP_COMPILER_FLAGS -O3 -report -lflash -g -Wall -DXUD_OSC_MHZ=12)
set(APP_INCLUDES src)
# The XMOS libraries (sw_usb_audio v9.2.0 versions) live in ../sandbox; lib_xua there carries our change
# (XUA_MCLK_COUNT_ON_AUDIO_TILE, see ../patches).
set(XMOS_SANDBOX_DIR ${CMAKE_CURRENT_LIST_DIR}/../sandbox)

XMOS_REGISTER_APP()
