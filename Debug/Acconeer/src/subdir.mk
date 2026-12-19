################################################################################
# Automatically-generated file. Do not edit!
# Toolchain: GNU Tools for STM32 (14.3.rel1)
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../Acconeer/src/acc_hal_integration_stm32cube_xe121_single_sensor.c \
../Acconeer/src/acc_integration_log.c \
../Acconeer/src/acc_integration_stm32.c 

OBJS += \
./Acconeer/src/acc_hal_integration_stm32cube_xe121_single_sensor.o \
./Acconeer/src/acc_integration_log.o \
./Acconeer/src/acc_integration_stm32.o 

C_DEPS += \
./Acconeer/src/acc_hal_integration_stm32cube_xe121_single_sensor.d \
./Acconeer/src/acc_integration_log.d \
./Acconeer/src/acc_integration_stm32.d 


# Each subdirectory must supply rules for building sources it contributes
Acconeer/src/%.o Acconeer/src/%.su Acconeer/src/%.cyclo: ../Acconeer/src/%.c Acconeer/src/subdir.mk
	arm-none-eabi-gcc "$<" -mcpu=cortex-m4 -std=gnu11 -g3 -DDEBUG -DUSE_HAL_DRIVER -DSTM32F446xx -c -I../Core/Inc -I"C:/Users/Debde/OneDrive/Documents/PAVANASTERC/A121_M1_Bringup/Acconeer/include" -I../Drivers/STM32F4xx_HAL_Driver/Inc -I../Drivers/STM32F4xx_HAL_Driver/Inc/Legacy -I../Drivers/CMSIS/Device/ST/STM32F4xx/Include -I../Drivers/CMSIS/Include -O0 -ffunction-sections -fdata-sections -Wall -fstack-usage -fcyclomatic-complexity -MMD -MP -MF"$(@:%.o=%.d)" -MT"$@" --specs=nano.specs -mfpu=fpv4-sp-d16 -mfloat-abi=softfp -mthumb -o "$@"

clean: clean-Acconeer-2f-src

clean-Acconeer-2f-src:
	-$(RM) ./Acconeer/src/acc_hal_integration_stm32cube_xe121_single_sensor.cyclo ./Acconeer/src/acc_hal_integration_stm32cube_xe121_single_sensor.d ./Acconeer/src/acc_hal_integration_stm32cube_xe121_single_sensor.o ./Acconeer/src/acc_hal_integration_stm32cube_xe121_single_sensor.su ./Acconeer/src/acc_integration_log.cyclo ./Acconeer/src/acc_integration_log.d ./Acconeer/src/acc_integration_log.o ./Acconeer/src/acc_integration_log.su ./Acconeer/src/acc_integration_stm32.cyclo ./Acconeer/src/acc_integration_stm32.d ./Acconeer/src/acc_integration_stm32.o ./Acconeer/src/acc_integration_stm32.su

.PHONY: clean-Acconeer-2f-src

