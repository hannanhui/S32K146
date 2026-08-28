/*
 * ===== Port your LINIF here =====
 *
 * This file is already called by the BSP:
 *   LIN_BSP_Init()        -> LinIf_Init()
 *   LIN_BSP_MainFunction() (1 ms) -> LinIf_MainFunction()
 *   LPUART2 IRQ           -> Header / Rx / Tx / Error indications
 *
 * Replace the bodies with your LinIf (or #include / call into it).
 * Keep the function names — they match lin_if_port.h.
 */

#include "lin_if_port.h"

void LinIf_Init(void)
{
    /* TODO: your LinIf_Init / schedule / PDU table init */
}

void LinIf_MainFunction(void)
{
    /* TODO: your LinIf_MainFunction */
}

void LinIf_HeaderIndication(uint8_t pid,
                            lin_slave_response_t *respType,
                            uint8_t *length,
                            uint8_t **data,
                            lin_slave_checksum_t *csType)
{
    (void)pid;
    (void)data;

    /*
     * TODO: look up PID in your frame table, then set:
     *   *respType = LIN_SLAVE_RESPONSE_TX / RX / IGNORE;
     *   *length   = 1..8;
     *   *data     = pointer to your buffer;
     *   *csType   = CLASSIC or ENHANCED;
     *
     * IRQ context — keep short.
     */
    *respType = LIN_SLAVE_RESPONSE_IGNORE;
    *length = 0U;
    *csType = LIN_SLAVE_CHECKSUM_ENHANCED;
}

void LinIf_RxIndication(uint8_t pid, const uint8_t *data, uint8_t length)
{
    (void)pid;
    (void)data;
    (void)length;
    /* TODO: copy / notify upper layer */
}

void LinIf_TxConfirmation(uint8_t pid)
{
    (void)pid;
    /* TODO: mark TX done */
}

void LinIf_ErrorIndication(uint8_t pid, lin_slave_error_t error)
{
    (void)pid;
    (void)error;
    /* TODO: error handling */
}
