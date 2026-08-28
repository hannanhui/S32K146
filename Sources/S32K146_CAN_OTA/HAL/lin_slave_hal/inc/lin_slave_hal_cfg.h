/*
 * LIN Slave low-level driver configuration for S32K146 (LPUART1).
 * Pins (from pin_mux): PTC6 = LPUART1_RX, PTC7 = LPUART1_TX
 */

#ifndef LIN_SLAVE_HAL_CFG_H
#define LIN_SLAVE_HAL_CFG_H

#include "Cpu.h"

/* LPUART instance used as LIN PHY (matches Generated_Code/lpuart1) */
#define LIN_SLAVE_LPUART_INSTANCE   (INST_LPUART1)

/* Default LIN baud rate (common: 9600 / 19200) */
#ifndef LIN_SLAVE_DEFAULT_BAUD
#define LIN_SLAVE_DEFAULT_BAUD      (19200U)
#endif

/* Max LIN frame payload (ISO 17987 / LIN 2.x) */
#define LIN_SLAVE_MAX_DATA_LEN      (8U)

/*
 * Frame timeout (ms) from header (PID) to end of response.
 * Used by LIN_Slave_MainFunction() for stuck-state recovery.
 * ~ (1+8+1)*10 bit times @ 19200 ≈ 5.2ms; leave margin for inter-byte.
 */
#ifndef LIN_SLAVE_FRAME_TIMEOUT_MS
#define LIN_SLAVE_FRAME_TIMEOUT_MS  (20U)
#endif

/* IRQ priority for LPUART1 RxTx (0 = highest on Cortex-M4) */
#ifndef LIN_SLAVE_IRQ_PRIORITY
#define LIN_SLAVE_IRQ_PRIORITY      (2U)
#endif

#endif /* LIN_SLAVE_HAL_CFG_H */
