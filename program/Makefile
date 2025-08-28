# ------------------------------------------------
# @author Adrian Szczepanski
# @date 06-03-2023
# ------------------------------------------------

# Platform
# Uncomment if program platform must be diffrent than the solution
# PLATFORM := Pc32
# Uncomment if program support only specific platforms and otherwise must be skipped
# supported_platforms := Pc32 Pc64 ArmA7-Linux ArmA9-Linux Rpi64

# Target
target := program

# Directories
project_dir ?= ..
make_dir := $(project_dir)/make
external_dir := $(project_dir)/external

# Sources 
cxx_sources :=  \
$(wildcard *.cpp) \

c_sources := \
$(wildcard *.c) \
$(wildcard ../Src/*.c) \
$(wildcard ../Drivers/STM32F7xx_HAL_Driver/Src/*.c) \
$(wildcard ../Middlewares/ST/STM32_USB_Host_Library/Class/MSC/Src/*.c) \
$(wildcard ../Middlewares/ST/STM32_USB_Host_Library/Class/CCID/Src/*.c) \
$(wildcard ../Middlewares/ST/STM32_USB_Host_Library/Core/Src/*.c) \
$(wildcard ../Middlewares/Third_Party/FatFs/src/*.c) \
$(wildcard ../Drivers/BSP/STM32746G-Discovery/*.c) \
$(wildcard ../Utilities/Log/*.c) \
../SW4STM32/syscalls.c \
# $(wildcard ../Middlewares/Third_Party/FatFs/src/drivers/*.c) \


asm_sources := \
../SW4STM32/startup_stm32f746xx.s

# Includes
cxx_includes := \
-I. \
-I../Inc \
-I../Drivers/STM32F7xx_HAL_Driver/Inc \
-I../Drivers/CMSIS/Device/ST/STM32F7xx/Include \
-I../Drivers/CMSIS/Include \
-I../Middlewares/ST/STM32_USB_Host_Library/Class/MSC/Inc \
-I../Middlewares/ST/STM32_USB_Host_Library/Class/CCID/Inc \
-I../Middlewares/ST/STM32_USB_Host_Library/Core/Inc \
-I../Middlewares/Third_Party/FatFs/src \
-I../Middlewares/Third_Party/FatFs/src/drivers \
-I../Drivers/BSP/STM32746G-Discovery \
-I../Utilities/Log \

# Defines
cxx_defs := \
-DUSE_HAL_DRIVER \
-DSTM32F746xx \
-DUSE_USB_FS \

# Additional objects
# additional_objects := \

# internal libraries
required_internal_libraries = \

# libraries
required_libraries = \

# external libraries
#	e.g. if include flag is '-I$(external_dir)/libFoo'
#	write 'libFoo'
external_library_include_path = \

external_library_flags = \

#	e.g. if link flag is '-L$(external_dir)/libFoo/lib'
#	write 'libFoo/lib'
external_library_paths = \

# Linker script
ldscript = ../SW4STM32/STM32746G-DISCOVERY_USBH-FS/STM32F746NGHx_FLASH.ld

# Uncomment if gcc should be used for compilation *.c files
use_gcc_for_c_files := 1

# Uncomment if you want to add custom flags for gcc or g++
# custom_c_flags :=
# custom_cxx_flags :=

# Uncomment if you want to add library flags and the end of the linking command (e.g. -pthread)
# terminating_libs := 

# Append rest of Makefile from template
include $(make_dir)/Program.mk