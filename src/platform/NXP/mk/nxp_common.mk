#
# NXP shared make file include, included by each family .mk after it
# sets PLATFORM_SDK, NXP_FAMILY and the per part settings.
#

DEFAULT_OUTPUT := hex

# Cortex-M7 with the double precision FPU.
ARCH_FLAGS      = -mthumb -mcpu=cortex-m7 -mfpu=fpv5-d16 -mfloat-abi=hard

# The flash writer runs while flash is unreadable and the clock code re-locks the PLL that
# feeds it, so neither may call memcpy or memset; the MPU setup is held to the same rule.
NXP_NO_LIBCALL_TARGETS := %/clocks_$(NXP_FAMILY).o %/mpu_$(NXP_FAMILY).o %/flexspi_nor_imx95.o
$(NXP_NO_LIBCALL_TARGETS): CFLAGS += -fno-tree-loop-distribute-patterns \
                                       -fno-builtin-memcpy -fno-builtin-memset

# LTO moves functions between translation units and breaks the per file ITCM
# and RAM section placement.
LTO             := no

# Section layout shared by every board; LD_SCRIPT holds only the MEMORY block.
LD_SCRIPTS       = $(LINKER_DIR)/nxp_itcm256k_sections.ld

# Vendor CMSIS device headers from the mcux-devices-imx submodule. This is the
# only place their paths are recorded; the family .mk sets MCUX_IMX_SERIES, the
# series directory, which does not always match the part number.
MCUX_IMX_DIR         := $(LIB_MODULES_DIR)/mcux-devices-imx
MCUX_IMX_FAMILY_DIR  := $(MCUX_IMX_DIR)/$(MCUX_IMX_SERIES)
MCUX_IMX_DEVICE_DIR  := $(MCUX_IMX_FAMILY_DIR)/$(TARGET_MCU)

CMSIS_DIR           := $(LIB_MAIN_DIR)/CMSIS
CMSIS_SRC           :=

INCLUDE_DIRS += \
            $(TARGET_PLATFORM_DIR) \
            $(TARGET_PLATFORM_DIR)/include \
            $(TARGET_PLATFORM_DIR)/startup

# Vendor and CMSIS headers go in through -isystem so -Werror skips them.
SYS_INCLUDE_DIRS += \
            $(CMSIS_DIR)/Core/Include \
            $(MCUX_IMX_DEVICE_DIR) \
            $(MCUX_IMX_DEVICE_DIR)/drivers \
            $(MCUX_IMX_FAMILY_DIR)/periph

# DroneCAN for the FlexCAN controllers; mk/dronecan.mk does the rest.
LIB_SUBMODULES   += $(DRONECAN_LIB_DIR)

# Platform sources built for every NXP target.
MCU_COMMON_SRC = \
            common/stm32/can_pinconfig.c \
            drivers/adc.c \
            drivers/bus_spi_config.c \
            drivers/inverter.c \
            drivers/serial_pinconfig.c \
            NXP/bus_i2c_nxp.c \
            NXP/bus_spi_nxp.c \
            NXP/can_nxp.c \
            NXP/config_flash.c \
            NXP/debug.c \
            NXP/dshot_flexio_nxp.c \
            NXP/dshot_flexio_decode.c \
            NXP/fault_handlers.c \
            NXP/iomux_nxp.c \
            NXP/persistent.c \
            NXP/serial_uart_nxp.c

# The MPU window is sized from TARGET_FLASH_SIZE, so nxp_itcm256k_sections.ld checks it
# against the flash the linker script describes.
EXTRA_LD_FLAGS += -Wl,--defsym=__target_flash_size=$(or $(TARGET_FLASH_SIZE),$(MCU_FLASH_SIZE))

# The core temperature driver is built where the family has one.
MCU_COMMON_SRC += \
            NXP/adc_$(NXP_FAMILY).c \
            $(if $(wildcard $(TARGET_PLATFORM_DIR)/coretemp_$(NXP_FAMILY).c),NXP/coretemp_$(NXP_FAMILY).c) \
            NXP/startup/clocks_$(NXP_FAMILY).c \
            NXP/startup/mpu_$(NXP_FAMILY).c

STARTUP_SRC = NXP/startup/startup_$(NXP_FAMILY).S \
              NXP/startup/startup_nxp_common.S

# After each link, print ITCM and DTCM use and fail on a stale rule in nxp_itcm256k_sections.ld.
ELF_LINK_CMD += && { command -v $(PYTHON) >/dev/null 2>&1 || { echo "check_placement.py needs $(PYTHON)" >&2; false; }; } \
    && $(PYTHON) $(LINKER_DIR)/check_placement.py $(TARGET_MAP) $(LD_SCRIPTS) \
    || { rm -f $@; exit 1; }
