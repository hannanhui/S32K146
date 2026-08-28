/*
 * LIN slave board support: clock/pins assumed done by BSP_init,
 * then LLD init + LinIf_Init, and 1ms MainFunction chain.
 */

#ifndef LIN_SLAVE_BSP_H
#define LIN_SLAVE_BSP_H

#include "lin_if_port.h"

#ifdef __cplusplus
extern "C" {
#endif

/*!
 * @brief Init LIN LLD (LPUART2) and call LinIf_Init().
 * Call after CLOCK_SYS + PINS_DRV (PTD6/PTD7 already muxed).
 */
void LIN_BSP_Init(void);

/*!
 * @brief De-init LLD (LinIf deinit is yours if needed).
 */
void LIN_BSP_Deinit(void);

/*!
 * @brief Call every 1 ms:
 *   LIN_Slave_MainFunction() + LinIf_MainFunction()
 */
void LIN_BSP_MainFunction(void);

/*! @brief Abort current LIN frame (for TP abort hook if used). */
void LIN_BSP_Abort(void);

#ifdef __cplusplus
}
#endif

#endif /* LIN_SLAVE_BSP_H */
