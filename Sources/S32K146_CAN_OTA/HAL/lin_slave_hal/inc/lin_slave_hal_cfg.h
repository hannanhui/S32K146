/*
 * LIN Slave low-level driver configuration for S32K146 (LPUART2).
 *
 * S32K146EVB official LIN transceiver (TJA1027):
 *   PTD6 = LPUART2_RX = LIN RX
 *   PTD7 = LPUART2_TX = LIN TX
 * (ALT2 mux — see pin_mux.c)
 *
 * Note: PTC6/PTC7 + LPUART1 is OpenSDA debug UART, NOT LIN.
 */

#ifndef LIN_SLAVE_HAL_CFG_H
#define LIN_SLAVE_HAL_CFG_H

#include "Cpu.h"

/* LPUART instance used as LIN PHY (S32K146EVB LIN = LPUART2) */
#ifndef LIN_SLAVE_LPUART_INSTANCE
#define LIN_SLAVE_LPUART_INSTANCE   (2U)
#endif

#define LIN_SLAVE_LPUART_BASE       (LPUART2)
#define LIN_SLAVE_LPUART_IRQn       (LPUART2_RxTx_IRQn)
#define LIN_SLAVE_LPUART_CLK_NAME   (LPUART2_CLK)

/* Default LIN baud rate (common: 9600 / 19200) */
#ifndef LIN_SLAVE_DEFAULT_BAUD
#define LIN_SLAVE_DEFAULT_BAUD      (19200U)
#endif

/* Max LIN frame payload (ISO 17987 / LIN 2.x) */
#define LIN_SLAVE_MAX_DATA_LEN      (8U)

/*
 * Frame timeout (ms) from header (PID) to end of response.
 * Used by LIN_Slave_MainFunction() for stuck-state recovery.
 */
#ifndef LIN_SLAVE_FRAME_TIMEOUT_MS
#define LIN_SLAVE_FRAME_TIMEOUT_MS  (20U)
#endif

/* IRQ priority for LPUART2 RxTx (0 = highest on Cortex-M4) */
#ifndef LIN_SLAVE_IRQ_PRIORITY
#define LIN_SLAVE_IRQ_PRIORITY      (2U)
#endif

#endif /* LIN_SLAVE_HAL_CFG_H */
