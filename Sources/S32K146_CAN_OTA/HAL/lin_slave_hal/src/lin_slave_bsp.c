/*
 * LIN BSP — wires LLD to LinIf (see LinIf_User.c / your LinIf port).
 */

#include "lin_slave_bsp.h"
#include "lin_slave_hal_cfg.h"

static void LIN_BSP_OnHeader(uint8_t pid,
                             lin_slave_response_t *respType,
                             uint8_t *length,
                             uint8_t **data,
                             lin_slave_checksum_t *csType)
{
    LinIf_HeaderIndication(pid, respType, length, data, csType);
}

static void LIN_BSP_OnRx(uint8_t pid, const uint8_t *data, uint8_t length)
{
    LinIf_RxIndication(pid, data, length);
}

static void LIN_BSP_OnTx(uint8_t pid)
{
    LinIf_TxConfirmation(pid);
}

static void LIN_BSP_OnError(uint8_t pid, lin_slave_error_t error)
{
    LinIf_ErrorIndication(pid, error);
}

void LIN_BSP_Init(void)
{
    lin_slave_config_t cfg;

    cfg.baudRate = LIN_SLAVE_DEFAULT_BAUD;
    cfg.callbacks.headerIndication = LIN_BSP_OnHeader;
    cfg.callbacks.rxIndication = LIN_BSP_OnRx;
    cfg.callbacks.txConfirmation = LIN_BSP_OnTx;
    cfg.callbacks.errorIndication = LIN_BSP_OnError;

    LIN_Slave_Init(&cfg);
    LinIf_Init();
}

void LIN_BSP_Deinit(void)
{
    LIN_Slave_Deinit();
}

void LIN_BSP_MainFunction(void)
{
    LIN_Slave_MainFunction();
    LinIf_MainFunction();
}

void LIN_BSP_Abort(void)
{
    LIN_Slave_Abort();
}
