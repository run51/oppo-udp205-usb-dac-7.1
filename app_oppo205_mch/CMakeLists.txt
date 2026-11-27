cmake_minimum_required(VERSION 3.21)
include($ENV{XMOS_CMAKE_PATH}/xcommon.cmake)
project(app_oppo205_mch)

# Replacement USB DAC firmware for the XMOS XU216 of the OPPO UDP-205 (stereo audio board 7UDP1605):
# USB (XUD) on tile 1, I2S 8 channels on tile 0, the OPPO player's I2C interface on tile 1. No MQA.
set(APP_HW_TARGET oppo205.xn)
set(APP_DEPENDENT_MODULES "lib_xua(5.2.0)"
                          "lib_i2c(6.4.0)")
set(OPPO_FLAGS -O3 -report -lflash -g -Wall -DXUD_OSC_MHZ=12)
# Two builds, each in its own folder so that the simulator one can never be flashed by mistake:
# - diag: the board firmware (bin/diag/app_oppo205_mch_diag.xe), start-up report as the USB product name;
# - sim:  for xsim only (bin/sim/...): short settling times, report printed on the console.
set(APP_COMPILER_FLAGS_diag ${OPPO_FLAGS} -DOPPO_DIAG=1)
set(APP_COMPILER_FLAGS_sim ${OPPO_FLAGS} -DOPPO_DIAG=1 -DOPPO_SIM_PRINT)
# - mch:  the multichannel firmware (bin/mch/...), version 0x0300: 8 channels, MCLK select, interrupt to the player.
set(APP_COMPILER_FLAGS_mch ${OPPO_FLAGS})
set(APP_COMPILER_FLAGS_mch1l ${OPPO_FLAGS} -DOPPO_ONE_LINE=1)
set(APP_COMPILER_FLAGS_mch2u ${OPPO_FLAGS} -DOPPO_TWO_USB=1)        # test 3.91: two USB channels   # test: OPPO 0118 line usage (3.90)
set(APP_COMPILER_FLAGS_mchsim ${OPPO_FLAGS} -DOPPO_SIM_PRINT)
set(APP_COMPILER_FLAGS_mchsim0 ${OPPO_FLAGS} -DOPPO_SIM_PRINT -DXUA_I2S_CLK_FROM_PIN=0 -DXUA_I2S_BCLK_SOFT=0)   # xsim only: 3.13 clocking, for comparison      # xsim only
set(APP_COMPILER_FLAGS_dsdsim ${OPPO_FLAGS} -DOPPO_SIM_PRINT -DXUA_SIM_FORCE_DSD)   # xsim only: starts in native DSD64
set(APP_INCLUDES src)
# The XMOS libraries (sw_usb_audio v9.2.0 versions) live in ../sandbox; lib_xua there carries our change
# (XUA_MCLK_COUNT_ON_AUDIO_TILE, see ../patches).
set(XMOS_SANDBOX_DIR ${CMAKE_CURRENT_LIST_DIR}/../sandbox)

XMOS_REGISTER_APP()
