/*
 * Example glue for integrating LIN_Slave LLD with a user LINIF.
 *
 * This file is a reference only — adapt PID tables / buffers to your LINIF.
 * Do not call LPUART_DRV_Init(INST_LPUART1) together with this driver
 * (same IRQ / same peripheral).
 *
 * BSP sketch:
 *   CLOCK_SYS_Init(...); CLOCK_SYS_UpdateConfiguration(...);
 *   PINS_DRV_Init(...);   // PTD6 RX / PTD7 TX = LPUART2 ALT2 (EVB LIN)
 *   LPTMR 1ms tick -> LIN_Slave_MainFunction();
 *   LIN_Slave_AppInit();
 *
 * Do not confuse with PTC6/PTC7 LPUART1 (OpenSDA console).
 */

#include "lin_slave_hal.h"

/* ---- Example frame buffers (owned by LINIF in real project) ---- */
static uint8_t s_exTxBuf[8];
static uint8_t s_exRxBuf[8];

/* 6-bit frame IDs (parity added on bus; compare with LIN_Slave_GetFrameId) */
#define EX_FRAME_ID_TX   (0x10U)
#define EX_FRAME_ID_RX   (0x20U)

static void Ex_HeaderIndication(uint8_t pid,
                                lin_slave_response_t *respType,
                                uint8_t *length,
                                uint8_t **data,
                                lin_slave_checksum_t *csType)
{
    uint8_t id = LIN_Slave_GetFrameId(pid);

    *csType = LIN_SLAVE_CHECKSUM_ENHANCED;

    if (id == EX_FRAME_ID_TX)
    {
        s_exTxBuf[0] = 0x01U;
        s_exTxBuf[1] = 0x02U;
        s_exTxBuf[2] = 0x03U;
        s_exTxBuf[3] = 0x04U;
        *respType = LIN_SLAVE_RESPONSE_TX;
        *length = 4U;
        *data = s_exTxBuf;
    }
    else if (id == EX_FRAME_ID_RX)
    {
        *respType = LIN_SLAVE_RESPONSE_RX;
        *length = 8U;
        *data = s_exRxBuf;
    }
    else if (id == 0x3CU)
    {
        /* Master request — classic checksum */
        *csType = LIN_SLAVE_CHECKSUM_CLASSIC;
        *respType = LIN_SLAVE_RESPONSE_RX;
        *length = 8U;
        *data = s_exRxBuf;
    }
    else if (id == 0x3DU)
    {
        /* Slave response — fill from your LINIF/TP before returning */
        *csType = LIN_SLAVE_CHECKSUM_CLASSIC;
        *respType = LIN_SLAVE_RESPONSE_TX;
        *length = 8U;
        *data = s_exTxBuf;
    }
    else
    {
        *respType = LIN_SLAVE_RESPONSE_IGNORE;
        *length = 0U;
        *data = NULL;
    }
}

static void Ex_RxIndication(uint8_t pid, const uint8_t *data, uint8_t length)
{
    (void)pid;
    (void)data;
    (void)length;
}

static void Ex_TxConfirmation(uint8_t pid)
{
    (void)pid;
}

static void Ex_ErrorIndication(uint8_t pid, lin_slave_error_t error)
{
    (void)pid;
    (void)error;
}

void LIN_Slave_AppInit(void)
{
    lin_slave_config_t cfg;

    cfg.baudRate = LIN_SLAVE_DEFAULT_BAUD;
    cfg.callbacks.headerIndication = Ex_HeaderIndication;
    cfg.callbacks.rxIndication = Ex_RxIndication;
    cfg.callbacks.txConfirmation = Ex_TxConfirmation;
    cfg.callbacks.errorIndication = Ex_ErrorIndication;

    LIN_Slave_Init(&cfg);
}
