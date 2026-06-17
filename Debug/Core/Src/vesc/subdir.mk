################################################################################
# Automatically-generated file. Do not edit!
# Toolchain: GNU Tools for STM32 (14.3.rel1)
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../Core/Src/vesc/buffer.c \
../Core/Src/vesc/crc.c \
../Core/Src/vesc/vescuart.c 

OBJS += \
./Core/Src/vesc/buffer.o \
./Core/Src/vesc/crc.o \
./Core/Src/vesc/vescuart.o 

C_DEPS += \
./Core/Src/vesc/buffer.d \
./Core/Src/vesc/crc.d \
./Core/Src/vesc/vescuart.d 


# Each subdirectory must supply rules for building sources it contributes
Core/Src/vesc/%.o Core/Src/vesc/%.su Core/Src/vesc/%.cyclo: ../Core/Src/vesc/%.c Core/Src/vesc/subdir.mk
	arm-none-eabi-gcc "$<" -mcpu=cortex-m4 -std=gnu11 -g3 -DDEBUG -DUSE_HAL_DRIVER -DSTM32F401xC -c -I../Core/Inc -I../Drivers/STM32F4xx_HAL_Driver/Inc -I../Drivers/STM32F4xx_HAL_Driver/Inc/Legacy -I../Drivers/CMSIS/Device/ST/STM32F4xx/Include -I../Drivers/CMSIS/Include -O0 -ffunction-sections -fdata-sections -Wall -fstack-usage -fcyclomatic-complexity -MMD -MP -MF"$(@:%.o=%.d)" -MT"$@" --specs=nano.specs -mfpu=fpv4-sp-d16 -mfloat-abi=hard -mthumb -o "$@"

clean: clean-Core-2f-Src-2f-vesc

clean-Core-2f-Src-2f-vesc:
	-$(RM) ./Core/Src/vesc/buffer.cyclo ./Core/Src/vesc/buffer.d ./Core/Src/vesc/buffer.o ./Core/Src/vesc/buffer.su ./Core/Src/vesc/crc.cyclo ./Core/Src/vesc/crc.d ./Core/Src/vesc/crc.o ./Core/Src/vesc/crc.su ./Core/Src/vesc/vescuart.cyclo ./Core/Src/vesc/vescuart.d ./Core/Src/vesc/vescuart.o ./Core/Src/vesc/vescuart.su

.PHONY: clean-Core-2f-Src-2f-vesc

