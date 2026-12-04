
# Copyright 2026 NXP
#
# SPDX-License-Identifier: BSD-3-Clause

mcux_add_configuration(
    CC "-DSDK_DEBUGCONSOLE=1 -DI2C_RETRY_TIMES=1000U"
    CX "-DSDK_DEBUGCONSOLE=1"
)


mcux_add_source(
    SOURCES frdmmcxa156/board.c
            frdmmcxa156/board.h
)

mcux_add_include(
    INCLUDES frdmmcxa156
)

mcux_add_source(
    SOURCES board/clock_config.c
            board/clock_config.h
            board/pin_mux.c
            board/pin_mux.h
            board/keypad.c
            board/keypad.h
            board/keypad_pins.h
            board/non_blocking_uart_rx.c
            board/non_blocking_uart_rx.h
            board/non_blocking_uart_tx.c
            board/non_blocking_uart_tx.h
            board/adc_threshold.c
            board/adc_threshold.h
            board/distance_dac.c
            board/distance_dac.h
            board/hcsr04.c
            board/hcsr04.h
            board/p3t1755.c
            board/p3t1755.h
            board/stepper.c
            board/stepper.h
            board/manual_angle.c
            board/manual_angle.h
            board/calibration_store.c
            board/calibration_store.h
)

mcux_add_include(
    INCLUDES board
)


mcux_add_source(
    SOURCES led_blinky/app.h
            led_blinky/hardware_init.c
)

mcux_add_include(
    INCLUDES led_blinky
)


# Reserve internal Flash from 0x1E000 onward for mflash persistence.
mcux_remove_armgcc_linker_script(
    BASE_PATH ${SdkRootDirPath}
    TARGETS debug release
    LINKER ${device_root}/MCX/MCXA/MCXA156/gcc/MCXA156_flash.ld
)
mcux_add_armgcc_linker_script(
    BASE_PATH ${CMAKE_CURRENT_LIST_DIR}
    TARGETS debug release
    LINKER linker/MCXA156_flash.ld
)