# Nucleo-F446RE: builds the bootloader and both app slots with arm-none-eabi-gcc.
#   make -f f446.mk          -> bootloader + app slot A + app slot B
#   make -f f446.mk clean
# CubeIDE ships this compiler and make; or install "GNU Arm Embedded Toolchain".

CC      = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy
SIZE    = arm-none-eabi-size

ROOT    = ../..
INC     = -I$(ROOT)/core/common -I$(ROOT)/core/boot -I$(ROOT)/core/app -Iport \
          -IDrivers/CMSIS/Include -IDrivers/CMSIS/Device/ST/STM32F4xx/Include

CPU     = -mcpu=cortex-m4 -mthumb -mfloat-abi=soft
CFLAGS  = $(CPU) -DSTM32F446xx -DAPP_HMI_ENABLE -Os -g -Wall -Wextra -ffunction-sections -fdata-sections $(INC)
LDFLAGS = $(CPU) -specs=nano.specs -specs=nosys.specs -Wl,--gc-sections -Wl,--print-memory-usage

COMMON  = port/port_f446.c startup/system_stm32f4xx.c \
          $(ROOT)/core/common/bl_crc.c $(ROOT)/core/common/bl_bootinfo.c $(ROOT)/core/common/bl_log.c
BL_SRC  = bootloader/main.c $(COMMON) $(ROOT)/core/boot/bl_boot.c $(ROOT)/core/boot/bl_slot.c $(ROOT)/core/boot/bl_jump.c
APP_SRC = app/main.c $(COMMON) $(ROOT)/core/app/app_boot.c $(ROOT)/core/app/app_hmi.c $(ROOT)/core/boot/bl_slot.c
STARTUP = startup/startup_stm32f446xx.s

OUT = build

all: $(OUT)/bootloader.bin $(OUT)/app_slot_a.bin $(OUT)/app_slot_b.bin

$(OUT)/bootloader.elf: $(BL_SRC) $(STARTUP) bootloader/bootloader.ld
	@mkdir -p $(OUT)
	$(CC) $(CFLAGS) $(BL_SRC) $(STARTUP) $(LDFLAGS) -Tbootloader/bootloader.ld -Wl,-Map=$(OUT)/bootloader.map -o $@

$(OUT)/app_slot_a.elf: $(APP_SRC) $(STARTUP) app/app_slot_a.ld
	@mkdir -p $(OUT)
	$(CC) $(CFLAGS) -DSLOT_A $(APP_SRC) $(STARTUP) $(LDFLAGS) -Tapp/app_slot_a.ld -Wl,-Map=$(OUT)/app_slot_a.map -o $@

$(OUT)/app_slot_b.elf: $(APP_SRC) $(STARTUP) app/app_slot_b.ld
	@mkdir -p $(OUT)
	$(CC) $(CFLAGS) -DSLOT_B $(APP_SRC) $(STARTUP) $(LDFLAGS) -Tapp/app_slot_b.ld -Wl,-Map=$(OUT)/app_slot_b.map -o $@

%.bin: %.elf
	$(OBJCOPY) -O binary $< $@
	$(SIZE) $<

clean:
	rm -rf $(OUT)

.PHONY: all clean
