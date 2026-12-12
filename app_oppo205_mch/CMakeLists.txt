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
# 768 kHz hunt (12/12): test builds of the release firmware with one change each
set(APP_COMPILER_FLAGS_t1 ${OPPO_FLAGS} -DXUA_PIPELINED_MAX_CHANS=1 -DOPPO_TEST_N=1)      # t1: no pipelined sample transfers (stereo too)
set(APP_COMPILER_FLAGS_t2 ${OPPO_FLAGS} -DOPPO_TEST_N=2)      # t2: the extra data line 1H is idle above 705.6 kHz
set(APP_COMPILER_FLAGS_mch1l ${OPPO_FLAGS} -DOPPO_ONE_LINE=1)
set(APP_COMPILER_FLAGS_mch2u ${OPPO_FLAGS} -DOPPO_TWO_USB=1)        # test 3.91: two USB channels   # test: OPPO 0118 line usage (3.90)
set(APP_COMPILER_FLAGS_mchsim ${OPPO_FLAGS} -DOPPO_SIM_PRINT)
set(APP_COMPILER_FLAGS_mchsim0 ${OPPO_FLAGS} -DOPPO_SIM_PRINT -DXUA_I2S_CLK_FROM_PIN=0 -DXUA_I2S_BCLK_SOFT=0)   # xsim only: 3.13 clocking, for comparison      # xsim only
set(APP_COMPILER_FLAGS_dsdsim ${OPPO_FLAGS} -DOPPO_SIM_PRINT -DXUA_SIM_FORCE_DSD)   # xsim only: starts in native DSD64
set(APP_COMPILER_FLAGS_sim768 ${OPPO_FLAGS} -DOPPO_SIM_PRINT -DXUA_SIM_FORCE_RATE=768000 -DXUA_SIM_FORCE_CHANS=2)   # xsim: stereo 768 kHz
set(APP_COMPILER_FLAGS_sim768p ${OPPO_FLAGS} -DOPPO_SIM_PRINT -DXUA_SIM_FORCE_RATE=768000 -DXUA_SIM_FORCE_CHANS=2 -DXUA_SIM_PROBE -DXUA_PIPELINED_XFER=0)   # xsim: stereo 768 kHz, transfer probes on 1I (tile 0) and 1A (tile 1)
set(APP_COMPILER_FLAGS_sim768q ${OPPO_FLAGS} -DOPPO_SIM_PRINT -DXUA_SIM_FORCE_RATE=768000 -DXUA_SIM_FORCE_CHANS=2 -DXUA_SIM_PROBE)   # xsim: stereo 768 kHz, one frame ahead, probes
set(APP_COMPILER_FLAGS_sim768d ${OPPO_FLAGS} -DOPPO_SIM_PRINT -DXUA_SIM_FORCE_RATE=768000 -DXUA_SIM_FORCE_CHANS=2 -DXUA_SIM_UNDERFLOW_WORD=0xF0CC00AA)   # xsim: stereo 768 kHz, pattern on the data lines
set(APP_COMPILER_FLAGS_sim192d ${OPPO_FLAGS} -DOPPO_SIM_PRINT -DXUA_SIM_FORCE_RATE=192000 -DXUA_SIM_FORCE_CHANS=8 -DXUA_SIM_UNDERFLOW_WORD=0xF0CC00AA)   # xsim: 7.1 192 kHz, pattern on the data lines
set(APP_COMPILER_FLAGS_simd512d ${OPPO_FLAGS} -DOPPO_SIM_PRINT -DXUA_SIM_FORCE_DSD -DXUA_SIM_FORCE_RATE=705600 -DXUA_SIM_FORCE_CHANS=2 -DXUA_SIM_UNDERFLOW_WORD=0xF0CC00AA)   # xsim: DSD512 stereo, pattern
set(APP_COMPILER_FLAGS_simd128d ${OPPO_FLAGS} -DOPPO_SIM_PRINT -DXUA_SIM_FORCE_DSD -DXUA_SIM_FORCE_RATE=176400 -DXUA_SIM_FORCE_CHANS=6 -DXUA_SIM_UNDERFLOW_WORD=0xF0CC00AA)   # xsim: DSD128 5.1, pattern
set(APP_COMPILER_FLAGS_simd128id ${OPPO_FLAGS} -DOPPO_SIM_PRINT -DXUA_SIM_FORCE_DSD -DXUA_SIM_FORCE_RATE=176400 -DXUA_SIM_FORCE_CHANS=6 -DXUA_SIM_CHAN_ID)   # xsim: DSD128 5.1, channel i = i+1 one bits per word
set(APP_COMPILER_FLAGS_simd128id8 ${OPPO_FLAGS} -DOPPO_SIM_PRINT -DXUA_SIM_FORCE_DSD -DXUA_SIM_FORCE_RATE=176400 -DXUA_SIM_FORCE_CHANS=8 -DXUA_SIM_CHAN_ID)   # xsim: DSD128 from the 8-channel raw format, channel signatures
set(APP_COMPILER_FLAGS_sim384d ${OPPO_FLAGS} -DOPPO_SIM_PRINT -DXUA_SIM_FORCE_RATE=384000 -DXUA_SIM_FORCE_CHANS=6 -DXUA_SIM_UNDERFLOW_WORD=0xF0CC00AA)   # xsim: 5.1 384 kHz, pattern
set(APP_COMPILER_FLAGS_sim384p ${OPPO_FLAGS} -DOPPO_SIM_PRINT -DXUA_SIM_FORCE_RATE=384000 -DXUA_SIM_FORCE_CHANS=6 -DXUA_SIM_PROBE)   # xsim: 5.1 384 kHz, transfer probes
set(APP_COMPILER_FLAGS_sim768a ${OPPO_FLAGS} -DOPPO_SIM_PRINT -DXUA_SIM_FORCE_RATE=768000 -DXUA_SIM_FORCE_CHANS=2 -DXUA_COMPACT_OUT_EXTRA_WIRE=-1)   # xsim: stereo 768 kHz, no 1H copy
set(APP_COMPILER_FLAGS_sim192 ${OPPO_FLAGS} -DOPPO_SIM_PRINT -DXUA_SIM_FORCE_RATE=192000 -DXUA_SIM_FORCE_CHANS=8)   # xsim: 7.1 192 kHz
set(APP_COMPILER_FLAGS_simd512 ${OPPO_FLAGS} -DOPPO_SIM_PRINT -DXUA_SIM_FORCE_DSD -DXUA_SIM_FORCE_RATE=705600 -DXUA_SIM_FORCE_CHANS=2)   # xsim: DSD512 stereo
set(APP_COMPILER_FLAGS_simd128 ${OPPO_FLAGS} -DOPPO_SIM_PRINT -DXUA_SIM_FORCE_DSD -DXUA_SIM_FORCE_RATE=176400 -DXUA_SIM_FORCE_CHANS=6)   # xsim: DSD128 5.1
set(APP_INCLUDES src)
# The XMOS libraries (sw_usb_audio v9.2.0 versions) live in ../sandbox; lib_xua there carries our change
# (XUA_MCLK_COUNT_ON_AUDIO_TILE, see ../patches).
set(XMOS_SANDBOX_DIR ${CMAKE_CURRENT_LIST_DIR}/../sandbox)

XMOS_REGISTER_APP()
