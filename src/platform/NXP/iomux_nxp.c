/*
 * This file is part of Betaflight.
 *
 * Betaflight is free software. You can redistribute this software
 * and/or modify this software under the terms of the GNU General
 * Public License as published by the Free Software Foundation,
 * either version 3 of the License, or (at your option) any later
 * version.
 *
 * Betaflight is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 *
 * See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public
 * License along with this software.
 *
 * If not, see <http://www.gnu.org/licenses/>.
 */

/* Copyright 2026 NXP */

/*
 * Pin muxing for the NXP parts. A pad has a mux register (mode and SION) and a pad
 * control register. An input also
 * has a select register, zero in the five tuple for an output.
 */

#include <stdbool.h>
#include <stdint.h>

#include "platform.h"

#include "common/utils.h"
#include "drivers/io.h"
#include "drivers/io_impl.h"

#include "iomux_nxp.h"

#include "iomux_signal_def.h"

#if defined(NXP_CLOCKS_OVER_SCMI)
#include "scmi_imx95.h"

// Read over SWD only: pad requests the System Manager refused, and the register of the last one.
static volatile uint16_t nxpIomuxRefusedCount;
static volatile uint32_t nxpIomuxRefusedRegister;

static void nxpIomuxCheck(int32_t status, uint32_t muxOrConfigRegister)
{
    if (status != SCMI_SUCCESS) {
        nxpIomuxRefusedCount++;
        nxpIomuxRefusedRegister = muxOrConfigRegister;
    }
}
#else
static void iomuxWrite(uint32_t address, uint32_t value)
{
    *(volatile uint32_t *)(uintptr_t)address = value;
}
#endif

#if defined(IMX95)

// Every pad control register has the same fields: DSE is a thermometer code of
// up to six driver legs, FSEL1 the slew rate from slow (0) to fast (3).
#define nxpPadGroupOf(configRegister) 0

static uint32_t nxpPadControlValue(ioConfig_t cfg, uint8_t padGroup)
{
    UNUSED(padGroup);

    if (IOCFG_MODE(cfg) == IOCFG_MODE_ANALOG) {
        return 0;
    }

    static const uint8_t dseByDrive[4] = { 0x01, 0x03, 0x0f, 0x3f };
    static const uint8_t fselByDrive[4] = { 0, 1, 2, 3 };
    const unsigned drive = IOCFG_DRIVE(cfg);

    return IOMUXC_SW_PAD_CTL_PAD_DSE(dseByDrive[drive])
         | IOMUXC_SW_PAD_CTL_PAD_FSEL1(fselByDrive[drive])
         | IOMUXC_SW_PAD_CTL_PAD_PU(IOCFG_PULL(cfg) == IOCFG_PULL_UP)
         | IOMUXC_SW_PAD_CTL_PAD_PD(IOCFG_PULL(cfg) == IOCFG_PULL_DOWN)
         | IOMUXC_SW_PAD_CTL_PAD_OD(IOCFG_OD(cfg))
         | IOMUXC_SW_PAD_CTL_PAD_HYS(IOCFG_HYS(cfg));
}

#else
#error "Unsupported NXP family: no pad control encoder, only IMX95 is supported"
#endif

// SION on open drain pads, so the line can be read back.
static uint32_t nxpMuxValue(uint32_t muxMode, ioConfig_t cfg)
{
    return muxMode | (IOCFG_OD(cfg) ? IOMUXC_SW_MUX_CTL_PAD_SION_MASK : 0);
}

// NXP_RESERVED_PINS, such as the XIP flash bus, are muxed by the boot ROM and never touched here.
#ifdef NXP_RESERVED_PINS
static const ioTag_t nxpReservedPins[] = { NXP_RESERVED_PINS };
#endif

static bool nxpMuxReserved(uint32_t muxRegister)
{
#ifdef NXP_RESERVED_PINS
    for (unsigned i = 0; i < ARRAYLEN(nxpReservedPins); i++) {
        const int port = DEFIO_TAG_GPIOID(nxpReservedPins[i]);
        const int pin = DEFIO_TAG_PIN(nxpReservedPins[i]);
        if (nxpIomuxPortBase[port] + nxpGpioPads[port][pin].muxRegOffset == muxRegister) {
            return true;
        }
    }
#else
    UNUSED(muxRegister);
#endif
    return false;
}

void nxpIomuxClaimReserved(void)
{
#ifdef NXP_RESERVED_PINS
    for (unsigned i = 0; i < ARRAYLEN(nxpReservedPins); i++) {
        IOInit(IOGetByTag(nxpReservedPins[i]), OWNER_SYSTEM, 0);
    }
#endif
}

void nxpIomuxConfigPin(const nxpPinMux_t *mux, ioConfig_t cfg)
{
    if (!mux || !mux->muxRegister || nxpMuxReserved(mux->muxRegister)) {
        return;
    }

#if defined(NXP_CLOCKS_OVER_SCMI)
    nxpIomuxCheck(scmiPinConfigure(mux->muxRegister, nxpMuxValue(mux->muxMode, cfg),
                                   mux->inputRegister, mux->inputDaisy, mux->configRegister,
                                   nxpPadControlValue(cfg, nxpPadGroupOf(mux->configRegister))),
                  mux->muxRegister);
#else
    // The mux goes first, so a transmitter already on drives the pad before its
    // GPIO pull is taken away.
    iomuxWrite(mux->muxRegister, nxpMuxValue(mux->muxMode, cfg));

    if (mux->configRegister) {
        iomuxWrite(mux->configRegister, nxpPadControlValue(cfg, nxpPadGroupOf(mux->configRegister)));
    }

    // Only peripheral inputs have a select register. Outputs leave it zero.
    if (mux->inputRegister) {
        iomuxWrite(mux->inputRegister, mux->inputDaisy);
    }
#endif
}

void nxpIomuxConfigGpio(IO_t io, ioConfig_t cfg)
{
    const int port = IO_GPIOPortIdx(io);
    const int pin = IO_GPIOPinIdx(io);

    if (port < 0 || port >= NXP_IOMUX_PORT_COUNT
        || pin < 0 || pin >= NXP_IOMUX_PORT_PINS) {
        return;
    }

    const nxpGpioPad_t *pad = &nxpGpioPads[port][pin];
    if (!pad->padCtlRegOffset) {
        // The port has this bit but the package bonds no pad to it.
        return;
    }

    const uint32_t base = nxpIomuxPortBase[port];
    if (nxpMuxReserved(base + pad->muxRegOffset)) {
        return;
    }

#if defined(NXP_CLOCKS_OVER_SCMI)
    if (IOCFG_MODE(cfg) == IOCFG_MODE_AF) {
        nxpIomuxCheck(scmiPadConfigure(base + pad->padCtlRegOffset, nxpPadControlValue(cfg, pad->padGroup)),
                      base + pad->padCtlRegOffset);
    } else {
        // The i.MX95 pad reaches PDIR only with SION set.
        nxpIomuxCheck(scmiPinConfigure(base + pad->muxRegOffset,
                                       nxpMuxValue(pad->gpioMuxMode, cfg) | IOMUXC_SW_MUX_CTL_PAD_SION_MASK, 0, 0,
                                       base + pad->padCtlRegOffset, nxpPadControlValue(cfg, pad->padGroup)),
                      base + pad->muxRegOffset);
    }
#else
    // The pad control goes first, so a pad leaving a peripheral already has its
    // pull when it becomes a GPIO input.
    iomuxWrite(base + pad->padCtlRegOffset, nxpPadControlValue(cfg, pad->padGroup));

    // A pin in alternate function mode was already pointed at its peripheral by
    // nxpIomuxConfigPin(); taking the mux back to GPIO would cut it off.
    if (IOCFG_MODE(cfg) != IOCFG_MODE_AF) {
        iomuxWrite(base + pad->muxRegOffset, nxpMuxValue(pad->gpioMuxMode, cfg));
    }
#endif
}
