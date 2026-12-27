@echo off
rem ============================================================
rem  build.bat - build STM32F429ZI red LED blink (bare-metal)
rem  outputs blink_red_led.hex and blink_red_led.bin
rem  requires arm-none-eabi-gcc on PATH
rem ============================================================
setlocal
set TARGET=blink_red_led
set MCU=-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard

echo [1/4] Compiling main.c ...
arm-none-eabi-gcc %MCU% -Icmsis -DSTM32F429xx -Os -g -Wall -Wextra -ffunction-sections -fdata-sections -c main.c -o main.o
if errorlevel 1 goto :err

echo [2/4] Assembling startup_stm32f429.s ...
arm-none-eabi-gcc %MCU% -c startup_stm32f429.s -o startup_stm32f429.o
if errorlevel 1 goto :err

echo [3/4] Linking ...
arm-none-eabi-gcc %MCU% -T STM32F429ZITx_FLASH.ld -Wl,--gc-sections -Wl,-Map=%TARGET%.map --specs=nosys.specs main.o startup_stm32f429.o -o %TARGET%.elf
if errorlevel 1 goto :err

echo [4/4] Generating hex and bin ...
arm-none-eabi-objcopy -O ihex   %TARGET%.elf %TARGET%.hex
arm-none-eabi-objcopy -O binary %TARGET%.elf %TARGET%.bin
arm-none-eabi-size %TARGET%.elf

echo.
echo ============================================================
echo   Build OK!
echo     %TARGET%.hex   (Intel HEX, for STM32CubeProgrammer / Keil)
echo     %TARGET%.bin   (binary image, flash at 0x08000000)
echo ============================================================
goto :eof

:err
echo.
echo Build FAILED - see errors above (is arm-none-eabi-gcc on PATH?)
exit /b 1
