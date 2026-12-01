################################################################################
# Automatically-generated file. Do not edit!
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../src/can_driver.c \
../src/dtc.c \
../src/main.c \
../src/obd.c 

OBJS += \
./src/can_driver.o \
./src/dtc.o \
./src/main.o \
./src/obd.o 

C_DEPS += \
./src/can_driver.d \
./src/dtc.d \
./src/main.d \
./src/obd.d 


# Each subdirectory must supply rules for building sources it contributes
src/%.o: ../src/%.c
	@echo 'Building file: $<'
	@echo 'Invoking: Standard S32DS C Compiler'
	arm-none-eabi-gcc "@src/can_driver.args" -MMD -MP -MF"$(@:%.o=%.d)" -MT"$(@)" -o "$@" "$<"
	@echo 'Finished building: $<'
	@echo ' '


