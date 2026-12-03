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

// Persistent objects in a RAM block the startup code leaves alone, which
// survives a reset; a magic value marks them valid.

#include <stdint.h>

#include "platform.h"

#include "common/utils.h"

#include "drivers/persistent.h"

#include "platform/nxp_clock.h"

#define PERSISTENT_OBJECT_MAGIC_VALUE (('B' << 24) | ('e' << 16) | ('f' << 8) | ('1' << 0))

#if defined(IMX95)

// A RAM block the startup code leaves alone stands in for backup registers.
static PERSISTENT volatile uint32_t persistentWords[PERSISTENT_OBJECT_COUNT];

static volatile uint32_t *persistentObjectSlot(persistentObjectId_e id)
{
    return &persistentWords[id];
}

static uint32_t persistentObjectMask(persistentObjectId_e id)
{
    UNUSED(id);
    return UINT32_MAX;
}

static bool persistentStoreIsMarked(void)
{
    return persistentWords[PERSISTENT_OBJECT_MAGIC] == PERSISTENT_OBJECT_MAGIC_VALUE;
}

static void persistentStoreMark(void)
{
    persistentWords[PERSISTENT_OBJECT_MAGIC] = PERSISTENT_OBJECT_MAGIC_VALUE;
}

#else
#error "Unsupported NXP family: no persistent object store, only IMX95 is supported"
#endif

static void persistentObjectValidate(void)
{
    if (persistentStoreIsMarked()) {
        return;
    }

    for (unsigned i = 0; i < PERSISTENT_OBJECT_COUNT; i++) {
        volatile uint32_t *slot = persistentObjectSlot((persistentObjectId_e)i);
        if (slot) {
            *slot = 0;
        }
    }

    persistentStoreMark();
}

void persistentObjectInit(void)
{
    persistentObjectValidate();
}

uint32_t persistentObjectRead(persistentObjectId_e id)
{
    persistentObjectValidate();

    const volatile uint32_t *slot = ((unsigned)id < PERSISTENT_OBJECT_COUNT) ? persistentObjectSlot(id) : NULL;

    return slot ? (*slot & persistentObjectMask(id)) : 0;
}

void persistentObjectWrite(persistentObjectId_e id, uint32_t value)
{
    persistentObjectValidate();

    volatile uint32_t *slot = ((unsigned)id < PERSISTENT_OBJECT_COUNT) ? persistentObjectSlot(id) : NULL;

    if (slot) {
        const uint32_t mask = persistentObjectMask(id);
        *slot = (*slot & ~mask) | (value & mask);
    }
}
