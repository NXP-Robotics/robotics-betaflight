# NXP i.MX95 tools: the arm-none-eabi toolchain plus the mcux-devices-imx,
# OpenAMP and libmetal submodules.

# The i.MX95 M7 needs the i.MX device headers and OpenAMP with libmetal for
# the rpmsg link to Linux.
PLATFORM_SDKS += mcux_imx
PLATFORM_SDK_mcux_imx_SUBMODULE  := lib/modules/mcux-devices-imx lib/modules/open-amp lib/modules/libmetal
PLATFORM_SDK_mcux_imx_HYDRATE    := mcux_imx_sdk
PLATFORM_SDK_mcux_imx_TOOLS      := arm_sdk_install
PLATFORM_SDK_mcux_imx_CC         := $(PLATFORM_SDK_arm_CC)
PLATFORM_SDK_mcux_imx_CC_VERSION := $(PLATFORM_SDK_arm_CC_VERSION)
PLATFORM_SDK_mcux_imx_CC_INSTALL := arm_sdk_install

MCUX_IMX_PATH  ?= $(ROOT_DIR)/lib/modules/mcux-devices-imx
OPENAMP_PATH   ?= $(ROOT_DIR)/lib/modules/open-amp
LIBMETAL_PATH  ?= $(ROOT_DIR)/lib/modules/libmetal
MCUX_IMX_STAMP := $(MCUX_IMX_PATH)/.git
OPENAMP_STAMP  := $(OPENAMP_PATH)/.git
LIBMETAL_STAMP := $(LIBMETAL_PATH)/.git

## mcux_imx_sdk       : Download the NXP i.MX device header, OpenAMP and libmetal submodules
.PHONY: mcux_imx_sdk
mcux_imx_sdk: $(MCUX_IMX_STAMP) $(OPENAMP_STAMP) $(LIBMETAL_STAMP)

$(MCUX_IMX_STAMP) $(OPENAMP_STAMP) $(LIBMETAL_STAMP):
	@echo "Downloading $(patsubst $(ROOT_DIR)/%/.git,%,$@) submodule"
	$(V1) git submodule update --init --checkout -- $(patsubst $(ROOT_DIR)/%/.git,%,$@) || \
		{ echo "Failed to update $(patsubst $(ROOT_DIR)/%/.git,%,$@)"; exit 1; }
