/*
 * Port header for user LINIF (and above).
 *
 * Replace the weak stubs in lin_slave_bsp.c by providing these symbols
 * in your LinIf sources — then Init / MainFunction / indications connect
 * automatically to the LLD.
 */

#ifndef LIN_IF_PORT_H
#define LIN_IF_PORT_H

#include "lin_slave_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

/*!
 * @brief Your LinIf init (called from LIN_BSP_Init after LLD is ready).
 * Provide this in your LinIf .c (overrides weak stub).
 */
void LinIf_Init(void);

/*!
 * @brief Your LinIf periodic task (called every 1 ms from LIN_BSP_MainFunction).
 */
void LinIf_MainFunction(void);

/*!
 * @brief Header received — fill response like LLD headerIndication.
 * @note Runs in LPUART2 IRQ context.
 */
void LinIf_HeaderIndication(uint8_t pid,
                            lin_slave_response_t *respType,
                            uint8_t *length,
                            uint8_t **data,
                            lin_slave_checksum_t *csType);

/*! @brief RX frame complete (checksum OK). IRQ context. */
void LinIf_RxIndication(uint8_t pid, const uint8_t *data, uint8_t length);

/*! @brief TX response finished. IRQ context. */
void LinIf_TxConfirmation(uint8_t pid);

/*! @brief LLD error. IRQ or 1ms context. */
void LinIf_ErrorIndication(uint8_t pid, lin_slave_error_t error);

#ifdef __cplusplus
}
#endif

#endif /* LIN_IF_PORT_H */
