#pragma once

#include <SPI.h>
#include "lis2dh12_reg.h"
#include "config.h"

/**
 * Initialises the SPI bus and the LIS2DH12 driver context.
 * Performs a WHO_AM_I check to verify communication.
 * Call once in setup() before using the sensor.
 *
 * @param ctx  Pointer to the ST driver context to initialise.
 * @return     true if the sensor responded correctly, false on error.
 */
bool lis2dh12_platform_init(stmdev_ctx_t *ctx);
